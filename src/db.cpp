#include "db.hpp"

#include <cerrno>
#include <chrono>
#include <poll.h>
#include <stdexcept>

#include <libpq-fe.h>

#include "nlohmann/json.hpp"
#include "util/log.hpp"
#include "util/pg_recover.hpp"

namespace {

// Встроенный набор имён параметров, чьи значения ВСЕГДА маскируются в логе
// (см. mask_param_names_/exec() в db.hpp), даже когда log_params_ включён —
// работает, только если вызывающий код указал это имя параметру через
// param_names. Общие секреты, а не то, что реально хранится в этой БД сейчас
// (в wallets секретов нет вовсе) — задел на будущее, чтобы решение о
// маскировке не принималось заново в каждом месте, которое такую колонку
// когда-нибудь заведёт.
const std::unordered_set<std::string>& builtin_mask_param_names() {
    static const std::unordered_set<std::string> names = {
        "password", "client_secret", "refresh_token", "access_token", "id_token", "token", "secret",
    };
    return names;
}

} // namespace

namespace db {

namespace {
thread_local ClientGoneProbe g_client_gone;

bool client_gone() { return g_client_gone && g_client_gone(); }

// PQsendQueryParams + опрос сокета с проверкой "клиент ушёл": при обрыве — PQcancel и ожидание
// ответа сервера об отмене (иначе соединение вернулось бы в пул занятым). nullptr — соединение
// потеряно; cancelled == true — запрос отменён нами.
PGresult* exec_cancellable(PGconn* conn, const std::string& sql, int n_params, const char* const* values,
                           bool* cancelled) {
    *cancelled = false;
    if (PQsendQueryParams(conn, sql.c_str(), n_params, nullptr, values, nullptr, nullptr, 0) == 0) return nullptr;
    bool cancel_sent = false;
    for (;;) {
        pollfd pfd{PQsocket(conn), POLLIN, 0};
        int pr = ::poll(&pfd, 1, 100);
        if (pr < 0 && errno != EINTR) break;
        if (pr > 0 && PQconsumeInput(conn) == 0) break; // соединение умерло
        if (PQisBusy(conn) == 0) break;
        if (!cancel_sent && client_gone()) {
            if (PGcancel* cn = PQgetCancel(conn)) {
                char errbuf[256];
                PQcancel(cn, errbuf, sizeof(errbuf));
                PQfreeCancel(cn);
            }
            cancel_sent = true;
            *cancelled = true;
        }
    }
    // Забираем все результаты до конца (иначе соединение остаётся занятым); возвращаем первый.
    PGresult* first = nullptr;
    while (PGresult* r = PQgetResult(conn)) {
        if (first == nullptr) first = r; else PQclear(r);
    }
    return first;
}
} // namespace

void set_client_gone_probe(ClientGoneProbe probe) { g_client_gone = std::move(probe); }

Database::Database(const std::string& conninfo, bool log_params,
                    const std::unordered_set<std::string>& mask_param_names)
    : log_params_(log_params), mask_param_names_(builtin_mask_param_names()) {
    mask_param_names_.insert(mask_param_names.begin(), mask_param_names.end());
    conn_ = PQconnectdb(conninfo.c_str());
    if (PQstatus(conn_) != CONNECTION_OK) {
        std::string err = PQerrorMessage(conn_);
        PQfinish(conn_);
        conn_ = nullptr;
        throw std::runtime_error("не удалось подключиться к Postgres: " + err);
    }
    // Раз в минуту проверяем простаивающее соединение и переоткрываем его, если
    // оно умерло. mutex_ занят — запрос идёт прямо сейчас, соединение живо.
    keepalive_ = std::make_unique<pg_recover::Keepalive>([this] {
        std::unique_lock<std::mutex> lock(mutex_, std::try_to_lock);
        if (lock.owns_lock()) pg_recover::probe(conn_);
    });
}

Database::~Database() {
    keepalive_.reset(); // остановить поток до PQfinish
    if (conn_ != nullptr) PQfinish(conn_);
}

void Database::verify_schema() {
    // Раньше здесь был CREATE TABLE IF NOT EXISTS wallets — теперь эта роль
    // её создать не может (нет DDL, см. db.hpp). Схема живёт в версионированных
    // миграциях (wallet-api/migrations/, см. infra/db/README.md,
    // "Миграции") — этот метод только проверяет, что она уже накачена.
    //
    // 'wallets' — демо-таблица первой миграции (000001), 'ledger' — маркер
    // домена синка (000002_ledger_sync, org/docs/TODO_mobile_sync.md, Фаза 2);
    // без второй /sync/push и /sync/pull падали бы на каждом запросе с сырой
    // ошибкой Postgres "relation does not exist" вместо понятного сообщения
    // при самом старте сервиса.
    for (const char* table : {"wallets", "ledger"}) {
        auto res = exec("SELECT to_regclass('public." + std::string(table) + "')::text");
        if (res.rows.empty() || res.rows[0].fields.at(0).empty()) {
            throw std::runtime_error(
                "таблица '" + std::string(table) + "' не найдена — схема ещё не накачена. "
                "Запустите infra/db/migrate.sh wallet up (см. infra/db/README.md, \"Миграции\").");
        }
    }
}

Result Database::exec(const std::string& sql, const std::vector<std::string>& params,
                       const std::vector<std::string>& param_names) {
    std::lock_guard<std::mutex> lock(mutex_);
    return exec_locked(sql, params, param_names);
}

Result Database::exec_locked(const std::string& sql, const std::vector<std::string>& params,
                              const std::vector<std::string>& param_names) {
    // Мёртвое соединение (рестарт Postgres, обрыв сети) обрабатывает
    // pg_recover::exec_params (util/pg_recover.hpp): проверка сокета ПЕРЕД
    // запросом, а не только PQstatus (он не видит умерший сокет до первой
    // неудачной записи), и один повтор для чтения, оборванного в ходе запроса.
    // Запись автоматически не повторяется, внутри транзакции PQreset не
    // вызывается.
    std::vector<const char*> values;
    values.reserve(params.size());
    for (const auto& p : params) values.push_back(p.c_str());

    // steady_clock — для длительности, а не system_clock: последний может
    // скакнуть назад (NTP-коррекция, перевод времени), тогда latency ушла бы
    // в отрицательную. Мьютекс уже захвачен выше — таймер меряет время
    // именно самого PQexecParams, а не ожидания на mutex_ перед ним (тут
    // конкуренция за одно соединение и так означала бы, что latency в логе
    // одного запроса включала бы чужое время выполнения — вводило бы в
    // заблуждение).
    auto started = std::chrono::steady_clock::now();
    PGresult* res = nullptr;
    bool cancelled = false;
    if (g_client_gone && !in_transaction_) {
        // Та же проверка сокета перед запросом, что внутри exec_params (мёртвое соединение).
        std::string revive_error;
        pg_recover::revive(conn_, &revive_error);
        res = exec_cancellable(conn_, sql, static_cast<int>(values.size()), values.data(), &cancelled);
        if (cancelled) {
            if (res != nullptr) PQclear(res);
            applog::info("db query cancelled: client gone", {{"event", "db_query_cancelled"}, {"sql", sql}});
            throw Cancelled();
        }
        // Соединение оборвалось посреди запроса — прежний путь с повтором чтения.
        if (res == nullptr) {
            res = pg_recover::exec_params(conn_, sql, static_cast<int>(values.size()), values.data(), in_transaction_);
        }
    } else {
        res = pg_recover::exec_params(conn_, sql, static_cast<int>(values.size()), values.data(),
                                      in_transaction_);
    }
    double duration_ms =
        std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - started)
            .count();

    // sql — безопасно логировать всегда: это текст с $1/$2/... плейсхолдерами
    // (PQexecParams, не конкатенация строк), литеральных значений в нём нет.
    // Сами params — потенциально чувствительные данные приложения (email,
    // суммы и т.п.) — попадают в лог, только если явно попросили (см.
    // log_params_ в db.hpp); из них те, чьё имя (param_names, по позиции)
    // входит в mask_param_names_, всё равно маскируются "***" — секрет не
    // должен осесть в логе в открытом виде, даже когда параметры логируются
    // намеренно для отладки (см. db.hpp).
    // "event" здесь — та же машиночитаемая метка, что и "request_finished"
    // на строке set_logger (см. main.cpp) — отличает СТРОКУ ПРО ДЛИТЕЛЬНОСТЬ
    // ОДНОГО SQL-ВЫЗОВА от строки про длительность ВСЕГО запроса целиком:
    // у обеих есть duration_ms, но это разные величины, агрегировать их
    // вместе в Dashboards без разбора msg (см. main.cpp) нельзя.
    nlohmann::json details = {{"event", "db_query"}, {"sql", sql}, {"duration_ms", duration_ms}};
    if (log_params_) {
        nlohmann::json logged = nlohmann::json::array();
        for (std::size_t i = 0; i < params.size(); ++i) {
            bool masked = i < param_names.size() && !param_names[i].empty() &&
                          mask_param_names_.count(param_names[i]) != 0;
            logged.push_back(masked ? std::string("***") : params[i]);
        }
        details["params"] = std::move(logged);
    }

    ExecStatusType status = PQresultStatus(res);
    if (status != PGRES_TUPLES_OK && status != PGRES_COMMAND_OK) {
        // res == nullptr — соединение потеряно и не переоткрылось: причина в
        // PQerrorMessage(conn_), а не в результате.
        std::string err = res != nullptr ? PQresultErrorMessage(res) : "";
        if (err.empty()) err = PQerrorMessage(conn_);
        // Готовые, отдельные поля вместо разбора текста ошибки (см. QueryError
        // в db.hpp, зачем) — оба могут быть nullptr, если Postgres не заполнил
        // их для этого класса ошибки (не всякая ошибка — про constraint).
        const char* sqlstate_field = PQresultErrorField(res, PG_DIAG_SQLSTATE);
        const char* constraint_field = PQresultErrorField(res, PG_DIAG_CONSTRAINT_NAME);
        std::string sqlstate = sqlstate_field != nullptr ? sqlstate_field : "";
        std::string constraint_name = constraint_field != nullptr ? constraint_field : "";
        PQclear(res);
        details["event"] = "db_query_failed";
        details["error"] = err;
        details["sqlstate"] = sqlstate;
        applog::error("db query failed", details);
        throw QueryError("Postgres: " + err, sqlstate, constraint_name);
    }

    Result out;
    int nrows = PQntuples(res);
    int ncols = PQnfields(res);
    out.rows.reserve(static_cast<size_t>(nrows));
    for (int r = 0; r < nrows; ++r) {
        Row row;
        row.fields.reserve(static_cast<size_t>(ncols));
        for (int c = 0; c < ncols; ++c) {
            row.fields.emplace_back(PQgetisnull(res, r, c) != 0 ? std::string{}
                                                                 : std::string(PQgetvalue(res, r, c)));
        }
        out.rows.push_back(std::move(row));
    }
    PQclear(res);

    // rows — сколько строк ВЕРНУЛОСЬ (PQntuples): для SELECT и для
    // INSERT/UPDATE/DELETE ... RETURNING (весь repo.cpp написан именно так)
    // это и есть содержательное число. Для гипотетического будущего запроса
    // без RETURNING здесь было бы 0 даже при реально изменённых строках
    // (PQcmdTuples() показал бы их) — сейчас в кодовой базе таких нет, так
    // что не усложняем ради случая, которого не существует.
    details["rows"] = out.rows.size();
    // debug, не info — строка на КАЖДЫЙ SQL-вызов: сев нагрузочного контура
    // (seed_loadtest.cpp, тот же db.cpp) печатал её на каждый INSERT прямо в
    // консоль Jenkins — 7 ГБ лога за один билд. Отключается LOG_LEVEL=info
    // (см. log.hpp); db_query_failed выше — по-прежнему error.
    applog::debug("db query", details);

    return out;
}

Database::Transaction::Transaction(Database& db) : db_(db), lock_(db.mutex_) {
    db_.exec_locked("BEGIN");
    db_.in_transaction_ = true; // с этого момента PQreset запрещён (потерял бы BEGIN)
}

Database::Transaction::~Transaction() {
    if (committed_) return;
    try {
        db_.exec_locked("ROLLBACK");
        db_.in_transaction_ = false;
    } catch (const std::exception& ex) {
        db_.in_transaction_ = false; // соединение мертво: транзакции на сервере уже нет
        // Деструктор не имеет права бросать — если соединение уже развалилось
        // (та же причина, по которой упал предыдущий exec() в этой
        // транзакции), ROLLBACK тоже не пройдёт; просто фиксируем в лог.
        applog::error(std::string("ROLLBACK failed: ") + ex.what());
    }
}

Result Database::Transaction::exec(const std::string& sql, const std::vector<std::string>& params,
                                    const std::vector<std::string>& param_names) {
    return db_.exec_locked(sql, params, param_names);
}

void Database::Transaction::commit() {
    db_.exec_locked("COMMIT");
    db_.in_transaction_ = false;
    committed_ = true;
}

Pool::Pool(const std::string& conninfo, std::size_t size, bool log_params,
           const std::unordered_set<std::string>& mask_param_names) {
    if (size == 0) throw std::runtime_error("db::Pool: size должен быть хотя бы 1");
    conns_.reserve(size);
    // Каждая Database сама бросает std::runtime_error при неудаче (см. её
    // конструктор) — падаем здесь же, при старте процесса (main.cpp), а не
    // тихо остаёмся с пулом меньше запрошенного размера.
    for (std::size_t i = 0; i < size; ++i) {
        conns_.push_back(std::make_unique<Database>(conninfo, log_params, mask_param_names));
    }
    idle_.reserve(size);
    for (auto& c : conns_) idle_.push_back(c.get());
}

Pool::Lease::Lease(Lease&& other) noexcept : pool_(other.pool_), conn_(other.conn_) {
    other.pool_ = nullptr;
    other.conn_ = nullptr;
}

Pool::Lease::~Lease() {
    // pool_ == nullptr — из этого Lease уже переместили (см. move-конструктор
    // выше): ему возвращать соединение в пул не нужно, это сделает тот Lease,
    // в который его переместили.
    if (pool_ != nullptr) pool_->release(conn_);
}

Pool::Lease Pool::acquire() {
    std::unique_lock<std::mutex> lock(mutex_);
    if (!g_client_gone) {
        cv_.wait(lock, [this] { return !idle_.empty(); });
    } else {
        // Ждём слот короткими отрезками: клиент ушёл — не занимать очередь (и потом слот) впустую.
        while (!cv_.wait_for(lock, std::chrono::milliseconds(100), [this] { return !idle_.empty(); })) {
            if (client_gone()) {
                applog::info("pool acquire cancelled: client gone", {{"event", "pool_acquire_cancelled"}});
                throw Cancelled();
            }
        }
        if (client_gone()) throw Cancelled(); // слот есть, но клиента уже нет — не запускать запрос
    }
    Database* conn = idle_.back();
    idle_.pop_back();
    return Lease(this, conn);
}

void Pool::release(Database* conn) {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        idle_.push_back(conn);
    }
    // notify_one, не _all — ровно одно соединение освободилось, будить всех
    // ожидающих acquire() ради него было бы лишней работой (проснулись бы,
    // проверили условие, все кроме одного заснули бы обратно).
    cv_.notify_one();
}

} // namespace db

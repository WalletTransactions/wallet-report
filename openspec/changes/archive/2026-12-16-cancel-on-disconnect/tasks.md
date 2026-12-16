# Tasks

## 1. Код

- [x] 1.1 `db::set_client_gone_probe`, `db::Cancelled`, отмена в `Pool::acquire` и в `Database::exec_locked` (`PQsendQueryParams` + `PQcancel`)
- [x] 1.2 `main.cpp`: проба в pre-routing, `Cancelled` → 499 в обработчике исключений
- [x] 1.3 VERSION 0.3.6

## 2. Проверка

- [x] 2.1 Отдельная программа на Postgres 16: `pg_sleep(20)` отменён за 311 мс, соединение пригодно, ожидание слота отменено за 300 мс, запрос без ухода выполняется
- [x] 2.2 CI PR #39 зелёный; Pi 1 (report 0.4.0): запрос отменён при обрыве клиента за 3 с, в журнале `db_query_cancelled` и 499, активных запросов в Postgres нет. Через гейтвей отмена не доходит: гейтвей не замечает уход клиента, пока ждёт апстрим (отдельная задача)

## 3. Закрытие

- [x] 3.1 Change архивирован, требования синхронизированы в `openspec/specs/request-cancellation`

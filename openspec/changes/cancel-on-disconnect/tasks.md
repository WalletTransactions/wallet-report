# Tasks

## 1. Код

- [x] 1.1 `db::set_client_gone_probe`, `db::Cancelled`, отмена в `Pool::acquire` и в `Database::exec_locked` (`PQsendQueryParams` + `PQcancel`)
- [x] 1.2 `main.cpp`: проба в pre-routing, `Cancelled` → 499 в обработчике исключений
- [x] 1.3 VERSION 0.3.6

## 2. Проверка

- [x] 2.1 Отдельная программа на Postgres 16: `pg_sleep(20)` отменён за 311 мс, соединение пригодно, ожидание слота отменено за 300 мс, запрос без ухода выполняется
- [ ] 2.2 CI PR (Docker Hub не отдавал токен на момент PR), выкат на test и Pi, проверка по логам `db_query_cancelled`

## 3. Закрытие

- [ ] 3.1 Change архивирован, требования синхронизированы в `openspec/specs/request-cancellation`

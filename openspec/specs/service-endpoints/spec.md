# service-endpoints Specification

## Purpose
Служебная часть сервиса, общая с другими C++-сервисами проекта: liveness,
версия, метрики, самоописание API и сквозное логирование.

## Requirements

### Requirement: Liveness
`GET /healthz` SHALL без аутентификации отвечать 200 `{"status":"ok"}`,
проверяя только то, что процесс обслуживает HTTP; доступность БД не проверяется.

#### Scenario: Probe compose
- **WHEN** healthcheck вызывает `/healthz`
- **THEN** 200, а запрос не пишется в access-лог

### Requirement: Версия билда
`GET /version` SHALL без аутентификации возвращать `service`, `version` (из
файла `VERSION`), `build` (тег образа из `APP_BUILD`, без него `<VERSION>-dev`),
`git_commit` (короткий хэш, `unknown` при сборке без git) и `started_at` (время
запуска процесса, ISO-8601 UTC). `service`, `version`, `build` и `git_commit`
SHALL отдаваться в `build_info` метрик и в строке лога при старте, а время
запуска — в `process_start_time_seconds`.

#### Scenario: Сборка без git
- **WHEN** сервис собран без информации о коммите
- **THEN** `git_commit` равен `unknown`

#### Scenario: Сборка без тега
- **WHEN** образ собран без `APP_BUILD`
- **THEN** `build` равен `<VERSION>-dev`

#### Scenario: Время запуска
- **WHEN** `/version` вызван дважды без перезапуска, а затем после перезапуска контейнера
- **THEN** первые два `started_at` равны, третий — время нового запуска

### Requirement: Метрики Prometheus
`GET /metrics` SHALL отдавать метрики, включая гистограмму HTTP-запросов по
методу, маршруту и статусу и счётчик `jwt_claims_total`. Маршрут в лейбле —
шаблон эндпоинта, у запросов без маршрута — `(unset)`.

#### Scenario: Скрейп
- **WHEN** Prometheus запрашивает `/metrics`
- **THEN** ответ содержит метрики, а запрос не пишется в access-лог

### Requirement: Самоописание API
`GET /openapi.yaml` SHALL отдавать файл спецификации как есть, `GET /docs` —
Swagger UI из вендоренного бандла `third_party/swagger-ui/` без обращения к CDN.

#### Scenario: Открытие документации
- **WHEN** браузер открывает `/docs`
- **THEN** загружается Swagger UI поверх `/openapi.yaml` только с ресурсов самого сервиса

### Requirement: Структурированные логи и trace_id
Сервис SHALL писать логи JSON-строками (stdout на Linux, по файлу в день в
`LOG_DIR`). `trace_id` SHALL браться из заголовка `X-Trace-Id`, выставленного
wallet-gateway, и возвращаться в ответе; сам сервис trace_id не порождает.
Уровень задаёт `LOG_LEVEL` (по умолчанию `info`). Debug-строка `request_body`
несёт размеры тел запроса и ответа; сами тела (до 1024 байт) — только при
`LOG_BODIES=1`.

#### Scenario: Запрос через гейтвей
- **WHEN** запрос пришёл с заголовком `X-Trace-Id`
- **THEN** все записи лога этого запроса содержат этот `trace_id`, а ответ содержит тот же заголовок

#### Scenario: Завершение запроса
- **WHEN** запрос к API завершён
- **THEN** в лог пишется `request_finished` с методом, путём, статусом и `duration_ms`

#### Scenario: Debug без LOG_BODIES
- **WHEN** `LOG_LEVEL=debug`, `LOG_BODIES` не задан, приходит `GET /api/reports/balance`
- **THEN** в debug-строке есть `request_bytes` и `response_bytes`, сумм нет

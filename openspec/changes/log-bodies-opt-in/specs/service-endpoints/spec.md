## MODIFIED Requirements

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

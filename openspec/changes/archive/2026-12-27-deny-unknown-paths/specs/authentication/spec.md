## ADDED Requirements

### Requirement: Неизвестный путь закрыт
Путь, для которого не задан ни scope, ни признак служебного (открытого без
токена), сервис SHALL отклонять до хендлеров ответом `404`
`{"error":"not_found"}` — с токеном и без него. Каждый зарегистрированный
маршрут SHALL относиться ровно к одной из двух групп; это проверяет юнит-тест
по исходникам.

#### Scenario: Маршрут забыли внести в таблицу scope
- **WHEN** хендлер зарегистрирован, а пути нет ни в таблице scope, ни среди служебных
- **THEN** юнит-тест падает с именем маршрута, а сервис отвечает на этот путь `404`, хендлер не вызывается

#### Scenario: Похожий на служебный путь
- **WHEN** приходит `GET /healthzx`
- **THEN** ответ `404` с `error` = `not_found`

## MODIFIED Requirements

### Requirement: Адресат и scope токена
Для путей `/api/reports/*` сервис SHALL до хендлеров проверять, что токен с
верной подписью выпущен для audience `wallet-report` (и верным issuer) и
содержит scope `reports:read`. Служебные пути (`/healthz`, `/version`,
`/metrics`, `/openapi.yaml`, `/docs`, `/vendor/swagger-ui/*`) токена и scope не
требуют.

#### Scenario: Токен для другого сервиса
- **WHEN** токен с верной подписью имеет чужой `aud` или `iss`
- **THEN** сервис отвечает 401 `invalid_token`, событие `jwt_rejected` пишется в лог

#### Scenario: Нет нужного scope
- **WHEN** токен адресован wallet-report, но не содержит `reports:read`
- **THEN** сервис отвечает 403 `insufficient_scope`

#### Scenario: Токен старого формата без aud
- **WHEN** токен с верной подписью не содержит `aud`
- **THEN** сервис отвечает 401 `invalid_token` («токен старого формата — войдите заново»), событие `jwt_rejected` с `reason: legacy` пишется в лог, метрика `jwt_claims_total{result="legacy"}` растёт

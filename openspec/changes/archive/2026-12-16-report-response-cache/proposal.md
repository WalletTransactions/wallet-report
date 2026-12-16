## Why

[wallet-report#31](https://github.com/WalletTransactions/wallet-report/issues/31), [wallet-api#71](https://github.com/WalletTransactions/wallet-api/issues/71): каждый показ «Отчётов» заново считает все отчёты, хотя данные меняются только при синхронизации. На Raspberry Pi 1 один тяжёлый отчёт — 10 с.

## What Changes

- Кэш ответов `GET /api/reports/*` в памяти процесса: ключ — пользователь + путь + параметры, валидатор — seq потока леджера и общего потока справочников из `change_stream`. Запись выделяет seq, поэтому устаревший ответ не выдаётся; явной инвалидации нет.
- Кэшируются тяжёлые отчёты (balance, balance-at-dates, balance-series, income, expense, expense-structure, expense-by-category-by-month, income-expense-by-month, expense-by-weekday, expense-biggest-moves, operations, assets, debts, counterparties, wallet-turnover, data-range). Не кэшируются currencies (читает настройки пользователя, не seq), accounts, icons, admin.
- `REPORT_CACHE_MAX_BYTES` (по умолчанию 16 МиБ, 0 — выключен), LRU по сумме размеров тел, запись больше четверти лимита не кэшируется.
- Заголовок ответа `X-Report-Cache: hit|miss`.
- VERSION 0.4.0.

## Capabilities

### New Capabilities
- `response-cache`

## Impact

- `wallet-report`: `src/report_cache.{hpp,cpp}`, `src/reports.cpp`, `src/reports_repo.*`, `src/main.cpp`, `src/app_state.hpp`, README. Ответы идентичны ответам без кэша.

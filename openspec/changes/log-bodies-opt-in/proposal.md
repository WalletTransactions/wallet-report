# Тела запросов не попадают в журнал по умолчанию

Задача: [wallet-api#79](https://github.com/WalletTransactions/wallet-api/issues/79) (CWE-532, medium).

## Why

Первые 1024 байта тел запроса и ответа писались в debug-лог безусловно, а debug был уровнем по умолчанию. В журнал попадали суммы и комментарии.

## What Changes

- Debug-строка `request_body` несёт размеры; тела — только при `LOG_BODIES=1`.
- `LOG_LEVEL` по умолчанию `info` (wallet-common 0.3.4).

## Capabilities

### Modified Capabilities

- `service-endpoints` — тела запросов не попадают в журнал по умолчанию.

## Impact

- `src/body_log.hpp` (новый), `src/main.cpp`, `tests/test_body_log.cpp`, VERSION 0.4.5.

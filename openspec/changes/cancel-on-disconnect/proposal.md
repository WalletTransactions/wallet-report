## Why

[wallet-api#71](https://github.com/WalletTransactions/wallet-api/issues/71): на слабом хосте (Raspberry Pi 1, одно ядро) тяжёлый отчёт считается 10–70 с, гейтвей обрывает запрос по таймауту, а report досчитывает его до конца и держит ядро; очередь за слотом пула копится из запросов, ответ на которые уже никому не нужен.

## What Changes

- Проба «клиент закрыл соединение» (`req.is_connection_closed`) хранится в `thread_local`, выставляется в pre-routing, опрашивается db-слоем раз в ~100 мс.
- `Pool::acquire` ждёт слот отрезками и бросает `db::Cancelled`, если клиент ушёл (и не начинает запрос, если слот освободился после ухода).
- Запрос идёт через `PQsendQueryParams` с опросом сокета; при уходе клиента — `PQcancel`, соединение возвращается в пул чистым.
- `Cancelled` → ответ 499 без тела и без error-лога. Транзакции, фоновые потоки и запросы без пробы — как раньше.
- VERSION 0.3.6.

## Capabilities

### New Capabilities
- `request-cancellation`: отмена работы по запросу, когда клиент ушёл.

## Impact

- `wallet-report`: `src/db.hpp`, `src/db.cpp`, `src/main.cpp`. Контракт API не меняется.

# Tasks

## 1. Код

- [x] 1.1 `report_cache::Cache` (LRU по байтам, валидатор), `stream_validator`, `handle_cached` вокруг 16 отчётов, `REPORT_CACHE_MAX_BYTES`, README, VERSION 0.4.0

## 2. Проверка

- [x] 2.1 Сборка, юнит-проверка кэша (вытеснение, смена валидатора, лимит, выключен)
- [ ] 2.2 На test: запись (операция/курс) → `miss`; другой пользователь не получает чужое (не проверено вручную: ключ содержит пользователя, validator — seq потоков)
- [x] 2.3 На Pi 1: `expense` 10,8 с (`miss`) → 0,06 с (`hit`), `expense-by-category-by-month` 10,4 → 0,06 с

## 3. Закрытие

- [x] 3.1 CI PR #40 зелёный, rc v0.4.0-rc.1 на test и Pi, change архивирован

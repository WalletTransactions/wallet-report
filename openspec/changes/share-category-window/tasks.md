# Tasks

## 1. Код

- [x] 1.1 `window_memo::Memo` (валидатор, single-flight, лимит записей), `CategoryMemo` в `expense_structure_for_period` / `expense_biggest_moves`, `WINDOW_MEMO_MAX_ENTRIES`, README, VERSION 0.4.1

## 2. Проверка

- [x] 2.1 Юнит-проверка Memo (один расчёт на ключ+валидатор, параллельные, ошибка, лимит)
- [ ] 2.2 Интеграционные тесты wallet-report в CI без изменений ответов
- [ ] 2.3 На test: `pg_stat_statements` — вызовов `f_expanse_by_category_for_period` на открытие вкладки 4 → 2

## 3. Закрытие

- [ ] 3.1 PR зелёный, rc на test, change архивирован

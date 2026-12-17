# Tasks

## 1. Код

- [x] 1.1 `window_memo::Memo` (валидатор, single-flight, лимит записей), `CategoryMemo` в `expense_structure_for_period` / `expense_biggest_moves`, `WINDOW_MEMO_MAX_ENTRIES`, README, VERSION 0.4.1

## 2. Проверка

- [x] 2.1 Юнит-проверка Memo (один расчёт на ключ+валидатор, параллельные, ошибка, лимит)
- [x] 2.2 CI wallet-report (в т.ч. интеграционные тесты) зелёный на PR #42
- [x] 2.3 На test (0.4.1-rc.1): параллельные `/expense-structure` + `/expense-biggest-moves` по новому окну — `pg_stat_statements` +2 вызова `f_expanse_by_category_for_period` вместо 4, оба ответа 200

## 3. Закрытие

- [x] 3.1 PR #42 влит, rc v0.4.1-rc.1 на test (`ok`), change архивирован

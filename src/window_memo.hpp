#pragma once

// Общий расчёт «расход по категориям за окно» между эндпоинтами (wallet-report#32).
//
// Вкладка «Отчёты» открывается пачкой отдельных HTTP-запросов, и /expense-structure с
// /expense-biggest-moves считают одни и те же два окна (текущее и сравнения) —
// f_expanse_by_category_for_period вызывался 4 раза вместо 2. Кэш ответов (report_cache.hpp)
// тут не помогает: у эндпоинтов разные пути и параметры, ответы разные, одинаков только
// промежуточный результат.
//
// Memo хранит этот промежуточный результат по (леджер, окно, валюта эквивалента) и тем же
// валидатором (seq леджера + справочников), что и кэш ответов: пока он тот же, данные те же.
// Запросы идут параллельно, поэтому хранится не готовое значение, а shared_future: второй
// запрос не считает заново, а ждёт первого (single-flight).
#include <cstddef>
#include <future>
#include <list>
#include <mutex>
#include <string>
#include <unordered_map>

#include "reports_repo.hpp"

namespace window_memo {

class Memo {
public:
    explicit Memo(std::size_t max_entries) : max_entries_(max_entries) {}

    bool enabled() const { return max_entries_ > 0; }

    // Результат по ключу, если запись есть и её валидатор совпал; иначе вызывает compute()
    // и запоминает. Исключение из compute() уходит и тому, кто считал, и тем, кто ждал, а запись
    // удаляется — следующий запрос посчитает заново.
    template <typename Compute>
    reports_repo::ReportResult get_or_compute(const std::string& key, const std::string& validator,
                                              Compute compute) {
        std::promise<reports_repo::ReportResult> promise;
        std::shared_future<reports_repo::ReportResult> future;
        bool owner = false;
        {
            std::lock_guard<std::mutex> lock(mutex_);
            auto it = map_.find(key);
            if (it != map_.end() && it->second.validator == validator) {
                future = it->second.future;
            } else {
                if (it != map_.end()) erase_locked(it);
                while (map_.size() >= max_entries_ && !lru_.empty()) {
                    erase_locked(map_.find(lru_.back()));
                }
                future = promise.get_future().share();
                lru_.push_front(key);
                map_[key] = Entry{validator, future, lru_.begin()};
                owner = true;
            }
        }
        if (!owner) return future.get();
        try {
            promise.set_value(compute());
        } catch (...) {
            promise.set_exception(std::current_exception());
            std::lock_guard<std::mutex> lock(mutex_);
            auto it = map_.find(key);
            // запись могла уже смениться чужой (другой валидатор) — её не трогаем
            if (it != map_.end() && it->second.future.valid() && it->second.validator == validator) erase_locked(it);
        }
        return future.get();
    }

    std::size_t entries() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return map_.size();
    }

private:
    struct Entry {
        std::string validator;
        std::shared_future<reports_repo::ReportResult> future;
        std::list<std::string>::iterator lru;
    };
    void erase_locked(std::unordered_map<std::string, Entry>::iterator it) {
        lru_.erase(it->second.lru);
        map_.erase(it);
    }

    std::size_t max_entries_;
    mutable std::mutex mutex_;
    std::unordered_map<std::string, Entry> map_;
    std::list<std::string> lru_;
};

} // namespace window_memo

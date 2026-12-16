#pragma once

// Кэш ответов GET /api/reports/* в памяти процесса (wallet-report#31).
//
// Данные отчёта меняются только при записи в леджер или в общие справочники, а любая запись
// выделяет seq в change_stream (леджера или reference). Поэтому запись кэша хранит
// «валидатор» — сцепку seq леджера и seq справочников на момент расчёта: пока он тот же,
// ответ тот же, явная инвалидация не нужна. Ограничен по сумме размеров тел (LRU), чтобы
// уложиться в память слабого хоста.
#include <cstddef>
#include <list>
#include <mutex>
#include <string>
#include <unordered_map>

namespace report_cache {

class Cache {
public:
    // max_bytes == 0 — кэш выключен.
    explicit Cache(std::size_t max_bytes) : max_bytes_(max_bytes) {}

    bool enabled() const { return max_bytes_ > 0; }

    // Ответ по ключу, если запись есть и её валидатор совпал. Запись с другим валидатором
    // устарела: удаляется.
    bool get(const std::string& key, const std::string& validator, std::string* body);

    // Тело больше четверти лимита не кэшируется (одна запись не должна вытеснять всё).
    void put(const std::string& key, const std::string& validator, std::string body);

    std::size_t bytes() const;
    std::size_t entries() const;

private:
    struct Entry {
        std::string validator;
        std::string body;
        std::list<std::string>::iterator lru; // позиция в lru_ (начало — самые свежие)
    };
    void erase_locked(std::unordered_map<std::string, Entry>::iterator it);

    std::size_t max_bytes_;
    mutable std::mutex mutex_;
    std::unordered_map<std::string, Entry> map_;
    std::list<std::string> lru_;
    std::size_t bytes_ = 0;
};

} // namespace report_cache

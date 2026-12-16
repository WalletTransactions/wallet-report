#include "report_cache.hpp"

namespace report_cache {

bool Cache::get(const std::string& key, const std::string& validator, std::string* body) {
    std::lock_guard<std::mutex> lock(mutex_);
    auto it = map_.find(key);
    if (it == map_.end()) return false;
    if (it->second.validator != validator) {
        erase_locked(it);
        return false;
    }
    lru_.splice(lru_.begin(), lru_, it->second.lru);
    *body = it->second.body;
    return true;
}

void Cache::put(const std::string& key, const std::string& validator, std::string body) {
    if (max_bytes_ == 0) return;
    const std::size_t cost = key.size() + validator.size() + body.size();
    if (cost > max_bytes_ / 4) return;
    std::lock_guard<std::mutex> lock(mutex_);
    auto it = map_.find(key);
    if (it != map_.end()) erase_locked(it);
    lru_.push_front(key);
    map_.emplace(key, Entry{validator, std::move(body), lru_.begin()});
    bytes_ += cost;
    while (bytes_ > max_bytes_ && !lru_.empty()) {
        auto victim = map_.find(lru_.back());
        erase_locked(victim);
    }
}

void Cache::erase_locked(std::unordered_map<std::string, Entry>::iterator it) {
    bytes_ -= it->first.size() + it->second.validator.size() + it->second.body.size();
    lru_.erase(it->second.lru);
    map_.erase(it);
}

std::size_t Cache::bytes() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return bytes_;
}

std::size_t Cache::entries() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return map_.size();
}

} // namespace report_cache

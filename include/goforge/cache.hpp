#pragma once

/**
 * @file cache.hpp
 * @brief Forge Cache — cooperative fiber-safe O(1) LRU + TTL in-memory cache with
 *        cache-aside `get_or_set()`, expiration purging, and hit-rate metrics.
 */

#include <atomic>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <list>
#include <optional>
#include <string>
#include <unordered_map>
#include <utility>

#include "goforge/json.hpp"
#include "gorun/gorun.hpp"

namespace goforge::cache {

struct CacheConfig {
    std::size_t max_entries{4096};
    std::chrono::milliseconds default_ttl{std::chrono::minutes(5)};
};

/**
 * @class MemoryCache
 * @brief Thread- and fiber-safe O(1) LRU cache with per-entry steady-clock TTL.
 */
template <typename Key, typename Value>
class MemoryCache {
    struct Entry {
        Key key;
        Value value;
        std::chrono::steady_clock::time_point expires_at;
        bool has_ttl{false};
    };

    using ListType = std::list<Entry>;
    using ListIter = typename ListType::iterator;

    CacheConfig cfg_;
    mutable gorun::Mutex mtx_;
    ListType lru_;
    std::unordered_map<Key, ListIter> index_;

    std::atomic<std::uint64_t> hits_{0};
    std::atomic<std::uint64_t> misses_{0};
    std::atomic<std::uint64_t> evictions_{0};

    static bool is_expired(const Entry& e, std::chrono::steady_clock::time_point now) noexcept {
        return e.has_ttl && now >= e.expires_at;
    }

public:
    explicit MemoryCache(CacheConfig cfg = {})
        : cfg_(std::move(cfg)) {
        if (cfg_.max_entries == 0) cfg_.max_entries = 1;
    }

    void put(const Key& key,
             Value value,
             std::optional<std::chrono::milliseconds> ttl = std::nullopt) {
        const auto effective_ttl = ttl.value_or(cfg_.default_ttl);
        const bool has_ttl = effective_ttl.count() > 0;
        const auto exp = has_ttl
            ? (std::chrono::steady_clock::now() + effective_ttl)
            : std::chrono::steady_clock::time_point{};

        std::lock_guard lk(mtx_);
        auto it = index_.find(key);
        if (it != index_.end()) {
            it->second->value = std::move(value);
            it->second->expires_at = exp;
            it->second->has_ttl = has_ttl;
            lru_.splice(lru_.begin(), lru_, it->second);
            return;
        }

        if (index_.size() >= cfg_.max_entries && !lru_.empty()) {
            auto& back = lru_.back();
            index_.erase(back.key);
            lru_.pop_back();
            evictions_.fetch_add(1, std::memory_order_relaxed);
        }

        lru_.push_front(Entry{key, std::move(value), exp, has_ttl});
        index_.emplace(key, lru_.begin());
    }

    [[nodiscard]] std::optional<Value> get(const Key& key) {
        const auto now = std::chrono::steady_clock::now();
        std::lock_guard lk(mtx_);
        auto it = index_.find(key);
        if (it == index_.end()) {
            misses_.fetch_add(1, std::memory_order_relaxed);
            return std::nullopt;
        }
        if (is_expired(*it->second, now)) {
            lru_.erase(it->second);
            index_.erase(it);
            misses_.fetch_add(1, std::memory_order_relaxed);
            return std::nullopt;
        }
        lru_.splice(lru_.begin(), lru_, it->second);
        hits_.fetch_add(1, std::memory_order_relaxed);
        return it->second->value;
    }

    /// Cache-aside helper: returns cached value on hit, otherwise computes via `loader()`, stores, and returns it.
    template <typename LoaderFn>
    Value get_or_set(const Key& key,
                     LoaderFn&& loader,
                     std::optional<std::chrono::milliseconds> ttl = std::nullopt) {
        if (auto found = get(key)) {
            return std::move(*found);
        }
        Value val = loader();
        put(key, val, ttl);
        return val;
    }

    bool erase(const Key& key) {
        std::lock_guard lk(mtx_);
        auto it = index_.find(key);
        if (it == index_.end()) return false;
        lru_.erase(it->second);
        index_.erase(it);
        return true;
    }

    void clear() {
        std::lock_guard lk(mtx_);
        index_.clear();
        lru_.clear();
    }

    std::size_t purge_expired() {
        const auto now = std::chrono::steady_clock::now();
        std::size_t removed = 0;
        std::lock_guard lk(mtx_);
        for (auto it = lru_.begin(); it != lru_.end(); ) {
            if (is_expired(*it, now)) {
                index_.erase(it->key);
                it = lru_.erase(it);
                ++removed;
            } else {
                ++it;
            }
        }
        return removed;
    }

    [[nodiscard]] std::size_t size() const {
        std::lock_guard lk(mtx_);
        return index_.size();
    }

    [[nodiscard]] std::uint64_t hits() const noexcept { return hits_.load(std::memory_order_relaxed); }
    [[nodiscard]] std::uint64_t misses() const noexcept { return misses_.load(std::memory_order_relaxed); }
    [[nodiscard]] std::uint64_t evictions() const noexcept { return evictions_.load(std::memory_order_relaxed); }

    [[nodiscard]] double hit_rate() const noexcept {
        const auto h = hits();
        const auto tot = h + misses();
        return tot == 0 ? 0.0 : (static_cast<double>(h) / static_cast<double>(tot));
    }
};

using JsonCache   = MemoryCache<std::string, Json>;
using StringCache = MemoryCache<std::string, std::string>;

} // namespace goforge::cache

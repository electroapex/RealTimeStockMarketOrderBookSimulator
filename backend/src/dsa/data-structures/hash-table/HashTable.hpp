/**
 * @file HashTable.hpp
 *
 * Backend DSA component.
 */

#pragma once

#include <cstddef>
#include <functional>
#include <list>
#include <optional>
#include <utility>
#include <vector>

namespace dsa {

/**
 * A hash table with separate chaining.
 *
 * Keys are hashed with `Hash` (default std::hash<K>) and compared with
 * `Equal` (default std::equal_to<K>). Capacity defaults to 64 and grows
 * is not implemented (fixed buckets) to keep the structure simple and
 * predictable for coursework.
 */
template <typename K, typename V, typename Hash = std::hash<K>, typename Equal = std::equal_to<K>>
class HashTable {
public:
    explicit HashTable(std::size_t capacity = 64) : buckets_(capacity == 0 ? 1 : capacity) {}

    /**
     * Insert or replace the value for `key`.
     */
    void set(const K& key, const V& value) {
        auto& bucket = buckets_[indexOf(key)];
        for (auto& node : bucket) {
            if (Equal{}(node.first, key)) {
                node.second = value;
                return;
            }
        }
        bucket.emplace_back(key, value);
        ++size_;
    }

    /**
     * Return the value for `key`, or std::nullopt if absent.
     */
    std::optional<V> get(const K& key) const {
        const auto& bucket = buckets_[indexOf(key)];
        for (const auto& node : bucket) {
            if (Equal{}(node.first, key)) {
                return node.second;
            }
        }
        return std::nullopt;
    }

    /**
     * Whether `key` is present.
     */
    bool has(const K& key) const { return get(key).has_value(); }

    /**
     * Remove `key`. Returns true if it existed.
     */
    bool erase(const K& key) {
        auto& bucket = buckets_[indexOf(key)];
        for (auto it = bucket.begin(); it != bucket.end(); ++it) {
            if (Equal{}(it->first, key)) {
                bucket.erase(it);
                --size_;
                return true;
            }
        }
        return false;
    }

    /**
     * Remove all entries.
     */
    void clear() {
        for (auto& bucket : buckets_) {
            bucket.clear();
        }
        size_ = 0;
    }

    /**
     * Number of stored entries.
     */
    std::size_t length() const { return size_; }

    /**
     * Whether the table is empty.
     */
    bool empty() const { return size_ == 0; }

    /**
     * All keys.
     */
    std::vector<K> keys() const {
        std::vector<K> result;
        result.reserve(size_);
        for (const auto& bucket : buckets_) {
            for (const auto& node : bucket) {
                result.push_back(node.first);
            }
        }
        return result;
    }

    /**
     * All values.
     */
    std::vector<V> values() const {
        std::vector<V> result;
        result.reserve(size_);
        for (const auto& bucket : buckets_) {
            for (const auto& node : bucket) {
                result.push_back(node.second);
            }
        }
        return result;
    }

    /**
     * All (key, value) pairs.
     */
    std::vector<std::pair<K, V>> entries() const {
        std::vector<std::pair<K, V>> result;
        result.reserve(size_);
        for (const auto& bucket : buckets_) {
            for (const auto& node : bucket) {
                result.emplace_back(node.first, node.second);
            }
        }
        return result;
    }

private:
    std::size_t indexOf(const K& key) const {
        return Hash{}(key) % buckets_.size();
    }

    std::vector<std::list<std::pair<K, V>>> buckets_;
    std::size_t size_ = 0;
};

}
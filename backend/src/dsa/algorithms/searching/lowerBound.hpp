/**
 * @file lowerBound.hpp
 *
 * Generic lower-bound search over a sorted std::vector.
 *
 * The existing `binarySearch` finds an exact match. Historical replay needs
 * the first element whose key is *not less* than a target, which is the
 * classic lower-bound problem. Keeping it separate preserves the existing
 * exact-match contract used by instrument lookup.
 */

#pragma once

#include <cstddef>
#include <vector>

namespace dsa {

/**
 * @brief Find the first index whose key is greater than or equal to `target`.
 *
 * Runs in O(log n). The vector must already be sorted ascending by the key
 * that `keyOf` returns; the result is unspecified for an unsorted vector.
 *
 * @tparam T          element type
 * @tparam KeyFn      callable `const T&` -> comparable key
 * @tparam Key        type of the key being searched for
 * @param items       vector sorted ascending by `keyOf(item)`
 * @param keyOf       extracts the sort key from an element
 * @param target      key to look for
 * @param comparisons optional counter incremented once per key comparison
 * @return index of the first element with key >= target, or `items.size()`
 *         when every element is smaller than the target
 */
template <typename T, typename KeyFn, typename Key>
long long lowerBound(const std::vector<T>& items, KeyFn keyOf, const Key& target,
                     std::size_t* comparisons = nullptr) {
    long long low = 0;
    long long high = static_cast<long long>(items.size());
    while (low < high) {
        const long long mid = low + (high - low) / 2;
        const auto key = keyOf(items[static_cast<std::size_t>(mid)]);
        if (comparisons != nullptr) ++(*comparisons);
        if (key < target) {
            low = mid + 1;
        } else {
            high = mid;
        }
    }
    return low;
}

/**
 * @brief Find the first index whose key is strictly greater than `target`.
 *
 * A companion to `lowerBound`, useful for half-open range queries. O(log n).
 */
template <typename T, typename KeyFn, typename Key>
long long upperBound(const std::vector<T>& items, KeyFn keyOf, const Key& target,
                     std::size_t* comparisons = nullptr) {
    long long low = 0;
    long long high = static_cast<long long>(items.size());
    while (low < high) {
        const long long mid = low + (high - low) / 2;
        const auto key = keyOf(items[static_cast<std::size_t>(mid)]);
        if (comparisons != nullptr) ++(*comparisons);
        if (key <= target) {
            low = mid + 1;
        } else {
            high = mid;
        }
    }
    return low;
}

}  // namespace dsa

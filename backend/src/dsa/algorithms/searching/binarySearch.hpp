/**
 * @file binarySearch.hpp
 *
 * Binary search over a sorted std::vector.
 */

#pragma once

#include <cstddef>
#include <vector>

namespace dsa {

/**
 * @brief Find an item in a vector sorted ascending by the key `keyOf` returns.
 *
 * Runs in O(log n). The vector must already be sorted by that key; on an
 * unsorted vector the result is unspecified.
 *
 * @tparam T      element type
 * @tparam KeyFn  callable `const T&` -> comparable key
 * @tparam Key    type of the key being searched for
 * @param items   vector sorted ascending by `keyOf(item)`
 * @param keyOf   extracts the sort key from an element
 * @param target  key to look for
 * @return index of a matching element, or -1 when there is none
 */
template <typename T, typename KeyFn, typename Key>
long long binarySearch(const std::vector<T>& items, KeyFn keyOf, const Key& target) {
    long long low = 0;
    long long high = static_cast<long long>(items.size()) - 1;
    while (low <= high) {
        long long mid = low + (high - low) / 2;
        const auto key = keyOf(items[static_cast<std::size_t>(mid)]);
        if (key == target) return mid;
        if (key < target) low = mid + 1;
        else high = mid - 1;
    }
    return -1;
}

}  // namespace dsa

/**
 * @file Heap.hpp
 *
 * Backend DSA component.
 */

#pragma once

#include <functional>
#include <stdexcept>
#include <vector>

namespace dsa {

/**
 * A binary heap (priority queue) with an injectable comparator.
 *
 * By default the comparator makes the smallest element the root
 * (min-heap). Provide a custom comparator to obtain a max-heap or
 * any other ordering. Storage is a flat vector; sift-up/sift-down
 * keep the heap property in O(log n) per insert/remove.
 */
template <typename T>
class Heap {
public:
    using Comparator = std::function<bool(const T&, const T&)>;

    /**
     * Construct an empty heap. `comparator(a,b)` returns true when a has higher priority than b.
     */
    explicit Heap(Comparator comparator = [](const T& a, const T& b) { return a < b; })
        : comparator_(std::move(comparator)) {}

    /**
     * Insert an element and restore the heap property. O(log n).
     */
    void insert(const T& value) {
        data_.push_back(value);
        siftUp(data_.size() - 1);
    }

    /**
     * Remove and return the root (highest priority) element. O(log n). Throws if empty.
     */
    T remove() {
        if (data_.empty()) {
            throw std::out_of_range("Heap is empty");
        }
        T root = data_.front();
        data_.front() = data_.back();
        data_.pop_back();
        if (!data_.empty()) {
            siftDown(0);
        }
        return root;
    }

    /**
     * Return the root element without removing it. O(1). Throws if empty.
     */
    const T& peek() const {
        if (data_.empty()) {
            throw std::out_of_range("Heap is empty");
        }
        return data_.front();
    }

    /**
     * Number of elements currently stored.
     */
    std::size_t size() const { return data_.size(); }

    /**
     * Whether the heap contains no elements.
     */
    bool empty() const { return data_.empty(); }

    /**
     * Remove all elements.
     */
    void clear() { data_.clear(); }

    /**
     * Return a copy of the underlying storage (heap order, not sorted).
     */
    std::vector<T> toArray() const { return data_; }

    /**
     * Return elements sorted by priority (highest first) without mutating this heap. O(n log n).
     */
    std::vector<T> sorted() const {
        std::vector<T> copy = data_;
        std::vector<T> result;
        result.reserve(copy.size());
 /**
  * Re-heapify a temporary heap to avoid mutating *this.
  */
        Heap<T> temp(comparator_);
        for (const T& v : copy) {
            temp.insert(v);
        }
        while (!temp.empty()) {
            result.push_back(temp.remove());
        }
        return result;
    }

private:
    void siftUp(std::size_t index) {
        while (index > 0) {
            std::size_t parent = (index - 1) / 2;
            if (comparator_(data_[index], data_[parent])) {
                std::swap(data_[index], data_[parent]);
                index = parent;
            } else {
                break;
            }
        }
    }

    void siftDown(std::size_t index) {
        std::size_t size = data_.size();
        while (true) {
            std::size_t left = 2 * index + 1;
            std::size_t right = 2 * index + 2;
            std::size_t best = index;
            if (left < size && comparator_(data_[left], data_[best])) {
                best = left;
            }
            if (right < size && comparator_(data_[right], data_[best])) {
                best = right;
            }
            if (best != index) {
                std::swap(data_[index], data_[best]);
                index = best;
            } else {
                break;
            }
        }
    }

    std::vector<T> data_;
    Comparator comparator_;
};

}
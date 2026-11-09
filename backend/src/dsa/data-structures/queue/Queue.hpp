/**
 * @file Queue.hpp
 *
 * Backend DSA component.
 */

#pragma once

#include <cstddef>
#include <stdexcept>
#include <vector>

namespace dsa {

/**
 * A FIFO queue with amortized O(1) dequeue.
 *
 * Uses a head index into a vector plus periodic compaction so that
 * dequeue does not shift elements every time.
 */
template <typename T>
class Queue {
public:
    Queue() = default;

    /**
     * Add an element to the back. Amortized O(1).
     */
    void enqueue(const T& value) {
        data_.push_back(value);
    }

    /**
     * Remove and return the front element. Amortized O(1). Throws if empty.
     */
    T dequeue() {
        if (isEmpty()) {
            throw std::out_of_range("Queue is empty");
        }
        T value = data_[head_];
        ++head_;
 /**
  * Compact when the wasted prefix is large.
  */
        if (head_ > data_.size() / 2) {
            std::vector<T> compacted(data_.begin() + static_cast<std::ptrdiff_t>(head_), data_.end());
            data_.swap(compacted);
            head_ = 0;
        }
        return value;
    }

    /**
     * Return the front element without removing it.
     */
    const T& peek() const {
        if (isEmpty()) {
            throw std::out_of_range("Queue is empty");
        }
        return data_[head_];
    }

    /**
     * Whether the queue contains no elements.
     */
    bool isEmpty() const { return head_ >= data_.size(); }

    /**
     * Number of elements.
     */
    std::size_t size() const { return data_.size() - head_; }

    /**
     * Remove all elements.
     */
    void clear() {
        data_.clear();
        head_ = 0;
    }

    /**
     * Return elements in FIFO order.
     */
    std::vector<T> toArray() const {
        return std::vector<T>(data_.begin() + static_cast<std::ptrdiff_t>(head_), data_.end());
    }

private:
    std::vector<T> data_;
    std::size_t head_ = 0;
};

}
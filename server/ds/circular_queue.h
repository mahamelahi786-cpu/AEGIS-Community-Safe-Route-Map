#pragma once
#include <cstddef>
#include <vector>

// Fixed-size FIFO queue. Slots are reused, so memory never grows.
// head_ == tail_ is true for both empty and full, so we keep count_.
template <typename T>
class CircularQueue {
public:
    explicit CircularQueue(size_t capacity)
        : data_(capacity), cap_(capacity), head_(0), tail_(0), count_(0) {}

    bool empty() const { return count_ == 0; }
    bool full() const { return count_ == cap_; }
    size_t size() const { return count_; }

    // Add at the back. Returns false if the queue is full.
    bool enqueue(const T& item) {
        if (full()) return false;
        data_[tail_] = item;
        tail_ = (tail_ + 1) % cap_;
        count_++;
        return true;
    }

    // Remove from the front. Returns false if the queue is empty.
    bool dequeue(T& out) {
        if (empty()) return false;
        out = data_[head_];
        head_ = (head_ + 1) % cap_;
        count_--;
        return true;
    }

private:
    std::vector<T> data_;
    size_t cap_;
    size_t head_;
    size_t tail_;
    size_t count_;
};

#pragma once
#include <condition_variable>
#include <mutex>
#include "server/ds/circular_queue.h"

// Thread-safe wrapper: connection threads push, the worker thread pops.
// The mutex is only held while touching the queue, never while a job runs.
template <typename T>
class BlockingQueue {
public:
    explicit BlockingQueue(size_t capacity) : q_(capacity), closed_(false) {}

    // Returns false if the queue is full or closed.
    bool push(const T& item) {
        {
            std::lock_guard<std::mutex> lock(m_);
            if (closed_ || q_.full()) return false;
            q_.enqueue(item);
        }
        cv_.notify_one();
        return true;
    }

    // Waits while the queue is empty. Returns false once closed and empty.
    bool pop(T& out) {
        std::unique_lock<std::mutex> lock(m_);
        cv_.wait(lock, [&] { return !q_.empty() || closed_; });
        if (q_.empty()) return false;
        q_.dequeue(out);
        return true;
    }

    // Wake all waiting threads (used when the server shuts down).
    void close() {
        {
            std::lock_guard<std::mutex> lock(m_);
            closed_ = true;
        }
        cv_.notify_all();
    }

    size_t size() {
        std::lock_guard<std::mutex> lock(m_);
        return q_.size();
    }

private:
    CircularQueue<T> q_;
    std::mutex m_;
    std::condition_variable cv_;
    bool closed_;
};

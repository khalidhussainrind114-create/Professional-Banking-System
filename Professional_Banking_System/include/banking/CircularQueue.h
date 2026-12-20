// CircularQueue.h
// Our own queue (first in, first out) made with a vector. The end of the vector connects back
// to the start, so freed space is reused. It is used for the service desk tickets.
#pragma once
#include <vector>
#include <stdexcept>
#include <utility>
namespace banking {
// Custom circular queue, amortized O(1) push, O(1) pop/front.
template <typename T> class CircularQueue {
    std::vector<T> buffer_;
    std::size_t head_ = 0, count_ = 0;
    // When the queue is full, make the vector twice as big and copy the items in order.
    void grow() {
        std::vector<T> next(buffer_.empty() ? 4 : buffer_.size() * 2);
        for (std::size_t i = 0; i < count_; ++i)
            next[i] = std::move(buffer_[(head_ + i) % buffer_.size()]);
        buffer_ = std::move(next);
        head_ = 0;
    }

  public:
    // Tells if the queue has no items.
    bool empty() const {
        return count_ == 0;
    }
    std::size_t size() const {
        return count_;
    }
    // Adds an item at the back. It grows first if there is no space.
    void push(T value) {
        if (count_ == buffer_.size())
            grow();
        buffer_[(head_ + count_) % buffer_.size()] = std::move(value);
        ++count_;
    }
    // Removes and returns the item at the front. It throws out_of_range if the queue is empty.
    T pop() {
        if (empty())
            throw std::out_of_range("queue empty");
        T out = std::move(buffer_[head_]);
        head_ = (head_ + 1) % buffer_.size();
        --count_;
        return out;
    }
    // Looks at the front item without removing it.
    const T& front() const {
        if (empty())
            throw std::out_of_range("queue empty");
        return buffer_[head_];
    }
};
} // namespace banking

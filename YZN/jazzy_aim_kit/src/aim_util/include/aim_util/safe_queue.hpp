#ifndef AIM_UTIL__THREAD_SAFE_QUEUE_HPP_
#define AIM_UTIL__THREAD_SAFE_QUEUE_HPP_

#include <condition_variable>
#include <functional>
#include <iostream>
#include <mutex>
#include <optional>
#include <queue>
#include <stdexcept>
#include <cstddef>
#include <utility>

namespace aim_util
{
template <typename T, bool PopWhenFull = false>
class ThreadSafeQueue
{
public:
  ThreadSafeQueue(
    size_t max_size, std::function<void(void)> full_handler = [] {})
  : max_size_(max_size), full_handler_(std::move(full_handler))
  {
    if (max_size_ == 0) {
      throw std::invalid_argument("ThreadSafeQueue max_size must be greater than zero");
    }
  }

  bool try_pop(T & value)
  {
    std::unique_lock<std::mutex> lock(mutex_);

    if (queue_.empty()) {
      return false;
    }

    value = std::move(queue_.front());
    queue_.pop();
    return true;
  }

  std::optional<T> try_pop()
  {
    std::unique_lock<std::mutex> lock(mutex_);

    if (queue_.empty()) {
      return std::nullopt;
    }

    T value = std::move(queue_.front());
    queue_.pop();
    return std::make_optional(std::move(value));
  }

  bool try_pop_if_more_than(size_t n, T & value)
  {
    std::unique_lock<std::mutex> lock(mutex_);

    if (queue_.size() <= n) {
      return false;
    }

    value = std::move(queue_.front());
    queue_.pop();
    return true;
  }

  bool more_than(size_t n) const
  {
    std::lock_guard<std::mutex> lock(mutex_);
    return queue_.size() > n;
  }

  // The full handler runs after releasing mutex_. If multiple producers hit a
  // full queue concurrently, the handler may also be invoked concurrently.
  template<typename U>
  void push(U && value)
  {
    bool queue_full = false;
    {
      std::lock_guard<std::mutex> lock(mutex_);
      if (queue_.size() >= max_size_) {
        if constexpr (PopWhenFull) {
          queue_.pop();
        } else {
          queue_full = true;
        }
      }

      if (!queue_full) {
        queue_.push(std::forward<U>(value));
      }
    }

    // User callbacks must not run while holding the queue mutex: they may
    // legitimately inspect or modify this queue.
    if (queue_full) {
      if (full_handler_) {
        full_handler_();
      }
      return;
    }
    not_empty_condition_.notify_one();
  }

  void pop(T & value)
  {
    std::unique_lock<std::mutex> lock(mutex_);

    not_empty_condition_.wait(lock, [this] { return !queue_.empty(); });

    if (queue_.empty()) {
      std::cerr << "Error: Attempt to pop from an empty queue." << std::endl;
      return;
    }

    value = std::move(queue_.front());
    queue_.pop();
  }

  T pop()
  {
    std::unique_lock<std::mutex> lock(mutex_);

    not_empty_condition_.wait(lock, [this] { return !queue_.empty(); });

    T value = std::move(queue_.front());
    queue_.pop();
    return value;
  }

  T pop_if_more_than(size_t n)
  {
    std::unique_lock<std::mutex> lock(mutex_);

    not_empty_condition_.wait(lock, [this, n] { return queue_.size() > n; });

    T value = std::move(queue_.front());
    queue_.pop();
    return value;
  }

  T front()
  {
    std::unique_lock<std::mutex> lock(mutex_);

    not_empty_condition_.wait(lock, [this] { return !queue_.empty(); });

    return queue_.front();
  }

  void back(T & value)
  {
    std::unique_lock<std::mutex> lock(mutex_);

    if (queue_.empty()) {
      std::cerr << "Error: Attempt to access the back of an empty queue." << std::endl;
      return;
    }

    value = queue_.back();
  }

  bool empty() const
  {
    std::lock_guard<std::mutex> lock(mutex_);
    return queue_.empty();
  }

  size_t size() const
  {
    std::lock_guard<std::mutex> lock(mutex_);
    return queue_.size();
  }

  size_t capacity() const noexcept { return max_size_; }

  // Swap under the lock, but destroy queued objects after releasing it.
  // This avoids running user-defined destructors while holding mutex_.
  void clear()
  {
    std::queue<T> discarded;
    {
      std::lock_guard<std::mutex> lock(mutex_);
      queue_.swap(discarded);
    }
  }

private:
  std::queue<T> queue_;
  size_t max_size_;
  mutable std::mutex mutex_;
  std::condition_variable not_empty_condition_;
  std::function<void(void)> full_handler_;
};
}  // namespace aim_util

#endif  // AIM_UTIL__THREAD_SAFE_QUEUE_HPP_

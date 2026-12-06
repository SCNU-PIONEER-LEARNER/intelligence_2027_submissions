#include "aim_util/safe_queue.hpp"
#include "aim_util/lock_queue.hpp"

#include <gtest/gtest.h>

#include <atomic>
#include <memory>
#include <stdexcept>
#include <future>
#include <thread>

TEST(ThreadSafeQueue, TryPopReturnsFalseWhenEmpty)
{
  aim_util::ThreadSafeQueue<int> queue(2);

  int value = 0;
  EXPECT_FALSE(queue.try_pop(value));
  EXPECT_FALSE(queue.try_pop().has_value());
  EXPECT_TRUE(queue.empty());
}

TEST(ThreadSafeQueue, CallsFullHandlerAndDropsNewValueWhenFull)
{
  std::atomic<int> full_count{0};
  aim_util::ThreadSafeQueue<int> queue(2, [&full_count] { full_count++; });

  queue.push(1);
  queue.push(2);
  queue.push(3);

  EXPECT_EQ(full_count.load(), 1);
  EXPECT_EQ(queue.pop(), 1);
  EXPECT_EQ(queue.pop(), 2);
  EXPECT_TRUE(queue.empty());
}

TEST(ThreadSafeQueue, PopWhenFullDropsOldestValue)
{
  aim_util::ThreadSafeQueue<int, true> queue(2);

  queue.push(1);
  queue.push(2);
  queue.push(3);

  EXPECT_EQ(queue.pop(), 2);
  EXPECT_EQ(queue.pop(), 3);
  EXPECT_TRUE(queue.empty());
}

TEST(ThreadSafeQueue, TryPopIfMoreThanRequiresEnoughBufferedItems)
{
  aim_util::ThreadSafeQueue<int> queue(3);

  queue.push(1);
  queue.push(2);

  int value = 0;
  EXPECT_FALSE(queue.try_pop_if_more_than(2, value));
  EXPECT_TRUE(queue.try_pop_if_more_than(1, value));
  EXPECT_EQ(value, 1);
  EXPECT_EQ(queue.pop(), 2);
}


TEST(ThreadSafeQueue, FullHandlerRunsOutsideQueueLock)
{
  aim_util::ThreadSafeQueue<int> * queue_ptr = nullptr;
  bool callback_observed_non_empty_queue = false;
  aim_util::ThreadSafeQueue<int> queue(1, [&] {
    // This would deadlock if the callback were invoked while push held mutex_.
    callback_observed_non_empty_queue = !queue_ptr->empty();
  });
  queue_ptr = &queue;

  queue.push(1);
  queue.push(2);

  EXPECT_TRUE(callback_observed_non_empty_queue);
  EXPECT_EQ(queue.pop(), 1);
}

TEST(ThreadSafeQueue, SupportsMoveOnlyValues)
{
  aim_util::ThreadSafeQueue<std::unique_ptr<int>> queue(1);
  queue.push(std::make_unique<int>(42));

  auto value = queue.try_pop();
  ASSERT_TRUE(value.has_value());
  ASSERT_NE(*value, nullptr);
  EXPECT_EQ(**value, 42);
}

TEST(ThreadSafeQueue, RejectsZeroCapacity)
{
  EXPECT_THROW((aim_util::ThreadSafeQueue<int>(0)), std::invalid_argument);
}


TEST(ThreadSafeQueue, ReportsSizeCapacityAndClears)
{
  aim_util::ThreadSafeQueue<int> queue(3);
  EXPECT_EQ(queue.capacity(), 3U);
  EXPECT_EQ(queue.size(), 0U);
  queue.push(1);
  queue.push(2);
  EXPECT_EQ(queue.size(), 2U);
  queue.clear();
  EXPECT_TRUE(queue.empty());
}

TEST(LockedQueue, CloseWakesBlockedConsumerAndRejectsPush)
{
  aim_util::LockedQueue<int, aim_util::WhetherBlock::BLOCKING> queue;
  std::promise<void> started;
  auto started_future = started.get_future();
  std::optional<int> result;

  std::thread consumer([&] {
    started.set_value();
    result = queue.pop(std::stop_token{});
  });

  started_future.wait();
  queue.close();
  consumer.join();

  EXPECT_FALSE(result.has_value());
  EXPECT_TRUE(queue.closed());
  EXPECT_THROW(queue.push(1), std::logic_error);
}

TEST(LockedQueue, NonBlockingQueueSupportsMoveOnlyValues)
{
  aim_util::LockedQueue<std::unique_ptr<int>, aim_util::WhetherBlock::NON_BLOCKING> queue;
  queue.push(std::make_unique<int>(42));
  auto value = queue.pop();
  ASSERT_TRUE(value.has_value());
  EXPECT_EQ(**value, 42);
}

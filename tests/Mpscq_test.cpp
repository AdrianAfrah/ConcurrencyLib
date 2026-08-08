#include "v1.h"
#include "gtest/gtest.h"
#include <array>
#include <atomic>
#include <cstddef>
#include <thread>

/// =================================================================
/// This test will be based on integers, for simplicity (pow of 2)
/// =================================================================

template <typename T, size_t N = 16> class MpscqTest : public ::testing::Test {
public:
  using queue = v1::MpscQueue<T, N>;
  queue Mqueue{};
};

using IntegerMpscqTest = MpscqTest<int, 16>;

/// For the stress test to see how it works under higher work loads
using IntegerMpscqStressTest = MpscqTest<int, 32768>;

TEST_F(IntegerMpscqTest, Construction) {
  EXPECT_EQ(Mqueue.size(), 16);
  EXPECT_TRUE(Mqueue.empty());
  EXPECT_FALSE(Mqueue.full());
}

TEST_F(IntegerMpscqTest, PushOne) {
  EXPECT_TRUE(Mqueue.push(1));
  EXPECT_FALSE(Mqueue.empty());
}

TEST_F(IntegerMpscqTest, PopOne) {
  int value{};
  EXPECT_TRUE(Mqueue.empty());
  EXPECT_FALSE(Mqueue.full());
  EXPECT_TRUE(Mqueue.push(1));
  EXPECT_FALSE(Mqueue.empty());
  EXPECT_FALSE(Mqueue.full());
  EXPECT_TRUE(Mqueue.pop(value));
  EXPECT_EQ(value, 1);
  EXPECT_TRUE(Mqueue.empty());
  EXPECT_FALSE(Mqueue.full());
}

TEST_F(IntegerMpscqTest, PopOnEmpty) {
  int value{};
  EXPECT_TRUE(Mqueue.empty());
  EXPECT_FALSE(Mqueue.pop(value)) << "Cannot pop on empty queue";
}

TEST_F(IntegerMpscqTest, PushPop) {
  int value{};
  EXPECT_TRUE(Mqueue.push(1));
  EXPECT_TRUE(Mqueue.push(2));
  EXPECT_TRUE(Mqueue.push(3));
  EXPECT_TRUE(Mqueue.push(5));
  EXPECT_TRUE(Mqueue.push(4));
  EXPECT_FALSE(Mqueue.empty());
  EXPECT_FALSE(Mqueue.full());
  EXPECT_TRUE(Mqueue.pop(value));
  EXPECT_EQ(value, 1);
  EXPECT_TRUE(Mqueue.pop(value));
  EXPECT_EQ(value, 2);
  EXPECT_FALSE(Mqueue.empty());
  EXPECT_FALSE(Mqueue.full());
}

TEST_F(IntegerMpscqTest, PushUntilCapacity) {
  for (auto i{0u}; i < Mqueue.size() - 1; ++i) {
    EXPECT_TRUE(Mqueue.push(i)) << "Cannot push more elements";
  }

  EXPECT_TRUE(Mqueue.full());
  EXPECT_FALSE(Mqueue.empty());
  EXPECT_FALSE(Mqueue.push(16)) << "Queue is full, cannot push more";
}

TEST_F(IntegerMpscqTest, PushFullThenPop) {
  size_t i{};
  int value{};
  while (Mqueue.push(i++)) {
  };
  EXPECT_TRUE(Mqueue.full());
  EXPECT_FALSE(Mqueue.empty());
  EXPECT_TRUE(Mqueue.pop(value));
  EXPECT_EQ(value, 0);
}

/// test wrap around, make sure they come out correctly
TEST_F(IntegerMpscqTest, WrapAround) {
  int value{};
  size_t i{};

  const size_t half = Mqueue.size() / 2;

  /// The queue should be full with vales 0 through 16
  while (Mqueue.push(i)) {
    ++i;
  };
  EXPECT_TRUE(Mqueue.full());

  /// Here We pop half, so index 0 through 7 should be empty
  for (auto i{0u}; i < half; ++i) {
    Mqueue.pop(value);
  }
  EXPECT_FALSE(Mqueue.empty());
  EXPECT_FALSE(Mqueue.full());

  /// Push until full, should force the wrap around
  while (Mqueue.push(i)) {
    ++i;
  };

  /// Here we pop and make sure the sequence is correct
  std::array<int, 16> sequence{8,  9,  10, 11, 12, 13, 14, 15,
                               16, 17, 18, 19, 20, 21, 22, 23};

  size_t sequence_tracker{};
  while (Mqueue.pop(value)) {
    EXPECT_EQ(sequence[sequence_tracker++], value);
  }

  EXPECT_TRUE(Mqueue.empty());
  EXPECT_FALSE(Mqueue.full());
}

/// Test in fifo order
TEST_F(IntegerMpscqTest, FifoOrder) {
  size_t i{};
  int value{};
  while (Mqueue.push(i)) {
    ++i;
  }

  std::array<int, 16> sequence{0, 1, 2,  3,  4,  5,  6,  7,
                               8, 9, 10, 11, 12, 13, 14, 15};

  size_t sequence_tracker{};
  while (Mqueue.pop(value)) {
    EXPECT_EQ(value, sequence[sequence_tracker++]);
  }
}

/// Test in single producer single consumer manner
TEST_F(IntegerMpscqTest, SpscTest) {

  constexpr size_t maxValue{30000};
  int value{};

  std::atomic<bool> isRunning{true};

  /// producer thread
  std::thread producer{};
  producer = std::thread([&] {
    size_t toPush{};
    while (toPush < maxValue) {

      if (Mqueue.push(toPush)) {
        toPush++;
      } else {
        std::this_thread::yield();
      }
    };

    isRunning.store(false, std::memory_order_release);
  });

  /// consumer thread
  std::thread consumer{};
  consumer = std::thread([&] {
    size_t toBeExpected{};
    while (isRunning.load(std::memory_order_acquire)) {

      if (Mqueue.pop(value)) {
        EXPECT_EQ(value, toBeExpected);
        toBeExpected++;
      } else {
        std::this_thread::yield();
      }
    }
  });

  if (producer.joinable()) {
    producer.join();
  }

  if (consumer.joinable()) {
    consumer.join();
  }
}

/// Test in multiple producer single consumer manner
TEST_F(IntegerMpscqTest, MpscTest) {
  constexpr size_t maxVal{16};
  int value{};
  std::vector<int> container{};
  std::atomic<bool> isRunning{true};
  std::atomic<int> valueToPush{};

  container.reserve(maxVal);

  /// producer thread
  std::vector<std::thread> producers{};
  producers.reserve(5);

  for (auto i{0u}; i < 5; ++i) {

    producers.emplace_back(std::thread([&] {
      while (valueToPush.load(std::memory_order_acquire) < maxVal) {

        if (Mqueue.push(valueToPush.load(std::memory_order_acquire))) {
          valueToPush.fetch_add(1, std::memory_order_release);
        } else {
          std::this_thread::yield();
        }
      }

      isRunning.store(false, std::memory_order_release);
    }));
  }

  /// consumer thread
  std::thread consumer{};
  consumer = std::thread([&] {
    while (isRunning.load(std::memory_order_acquire) && !Mqueue.empty()) {
      if (Mqueue.pop(value)) {
        container.push_back(value);
      } else {
        std::this_thread::yield();
      }
    }

    isRunning.store(false, std::memory_order_release);
  });

  if (consumer.joinable()) {
    consumer.join();
  }

  for (auto &producer : producers) {

    if (producer.joinable()) {
      producer.join();
    }
  }

  /// Check to make sure container has values from 0 - 15
  std::sort(container.begin(), container.end());

  for (auto i{0u}; i < container.size() - 1; ++i) {
    EXPECT_EQ(container[i], i)
        << "Not EQ; i was: " << i << "container[i] was: " << container[i];
  }
}

TEST_F(IntegerMpscqStressTest, StressTest) {

  constexpr size_t maxVal{32768};
  int value{};
  std::vector<int> container{};
  std::atomic<int> activeProducers{5}; /// terminate when this is 0
  std::atomic<int> valueToPush{};

  container.reserve(maxVal);

  /// producer thread
  std::vector<std::thread> producers{};
  producers.reserve(5);

  for (auto i{0u}; i < 5; ++i) {

    producers.emplace_back(std::thread([&] {
      while (true) {
        int pushValue = valueToPush.fetch_add(1, std::memory_order_release);

        if (pushValue >= maxVal) {
          break;
        }

        while (!Mqueue.push(pushValue)) {
          std::this_thread::yield();
        }
      }

      activeProducers.fetch_sub(1, std::memory_order_release);
    }));
  }

  /// consumer thread
  std::thread consumer{};
  consumer = std::thread([&] {
    while (activeProducers.load(std::memory_order_acquire) > 0 ||
           !Mqueue.empty()) {
      if (Mqueue.pop(value)) {
        container.push_back(value);
      } else {
        std::this_thread::yield();
      }
    }
  });

  if (consumer.joinable()) {
    consumer.join();
  }

  for (auto &producer : producers) {

    if (producer.joinable()) {
      producer.join();
    }
  }

  /// Check to make sure container has values from 0 - 15
  std::sort(container.begin(), container.end());

  for (auto i{1u}; i < container.size() - 1; ++i) {
    EXPECT_EQ(container[i], i)
        << "Not EQ; i was: " << i << "container[i] was: " << container[i];
  }
}

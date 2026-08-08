#include "v3.h"
#include "gtest/gtest.h"
#include <array>
#include <atomic>
#include <cstddef>
#include <thread>

/// =================================================================
/// This test will be based on integers, for simplicity (pow of 2)
/// =================================================================

/// We'll start by using 1 thread, just to make debugging easier along the way
template <typename T, size_t N = 16, size_t thread_count = 1>
class MpscTestV3 : public ::testing::Test {
public:
  using queue = v3::MpscQueue<T, N, thread_count>;
  queue Mqueue{};
};

template <typename T, size_t N = 16, size_t thread_count = 3>
class MpscTestMultipleProducersV3 : public ::testing::Test {
public:
  using queue = v3::MpscQueue<T, N, thread_count>;
  queue Mqueue{};
};

using IntegerMpscqTestV3 = MpscTestV3<int>;
using IntegerMpscq_M_TestV3 = MpscTestMultipleProducersV3<int>;

/// TODO: Add a stress-test at the end (make sure it's more then one thread)

TEST_F(IntegerMpscqTestV3, Construction) {
  auto token = Mqueue.registerBlock();
  EXPECT_EQ(Mqueue.size(), 16);
  EXPECT_TRUE(Mqueue.empty(token));
  EXPECT_FALSE(Mqueue.full(token));
}

TEST_F(IntegerMpscqTestV3, Empty) {
  auto token = Mqueue.registerBlock();
  EXPECT_TRUE(Mqueue.empty(token));
}

TEST_F(IntegerMpscq_M_TestV3, EmptyMultipleProducers) {
  std::thread producer_one{};
  std::thread producer_two{};
  std::thread producer_three{};

  EXPECT_EQ(Mqueue.size(), 16);

  /// Will have indexes 0 to 4 (5 slots)
  producer_one = std::thread([&] {
    auto token = Mqueue.registerBlock();
    EXPECT_TRUE(Mqueue.empty(token));
    EXPECT_EQ(Mqueue.block_size(token), 5);
  });

  /// Will have indexes 5 to 9 (5 slots again)
  producer_two = std::thread([&] {
    auto token = Mqueue.registerBlock();
    EXPECT_TRUE(Mqueue.empty(token));
    EXPECT_EQ(Mqueue.block_size(token), 5);
  });

  /// Will have indexes 10 to 15 (6 slots, remainders are picked up here)
  producer_three = std::thread([&] {
    auto token = Mqueue.registerBlock();
    EXPECT_TRUE(Mqueue.empty(token));
    EXPECT_EQ(Mqueue.block_size(token), 6);
  });

  if (producer_one.joinable()) {
    producer_one.join();
  }

  if (producer_two.joinable()) {
    producer_two.join();
  }

  if (producer_three.joinable()) {
    producer_three.join();
  }
}

TEST_F(IntegerMpscqTestV3, Full) {
  auto token = Mqueue.registerBlock();
  EXPECT_TRUE(Mqueue.empty(token));

  for (auto i{0uz}; i < 16; ++i) {
    Mqueue.enqueue(i, token);
  }

  EXPECT_TRUE(Mqueue.full(token));
}

TEST_F(IntegerMpscq_M_TestV3, FullMultipleProdcer) {
  std::thread producer_one{};
  std::thread producer_two{};
  std::thread producer_three{};

  producer_one = std::thread([&] {
    auto token = Mqueue.registerBlock();

    EXPECT_TRUE(Mqueue.empty(token));

    for (auto i{0uz}; i < 5; ++i) {
      Mqueue.enqueue(i, token);
    }
    EXPECT_TRUE(Mqueue.full(token));
  });

  producer_two = std::thread([&] {
    auto token = Mqueue.registerBlock();

    EXPECT_TRUE(Mqueue.empty(token));

    for (auto i{0uz}; i < 5; ++i) {
      Mqueue.enqueue(i, token);
    }
    EXPECT_TRUE(Mqueue.full(token));
  });

  producer_three = std::thread([&] {
    auto token = Mqueue.registerBlock();

    EXPECT_TRUE(Mqueue.empty(token));

    for (auto i{0uz}; i < 6; ++i) {
      Mqueue.enqueue(i, token);
    }
    EXPECT_TRUE(Mqueue.full(token));
  });

  if (producer_one.joinable()) {
    producer_one.join();
  }

  if (producer_two.joinable()) {
    producer_two.join();
  }

  if (producer_three.joinable()) {
    producer_three.join();
  }
}

/// Non-full scenario

#include "v1.h"
#include "gtest/gtest.h"
#include <thread>

/// =================================================================
/// This test will be based on integers, for simplicity (pow of 2)
/// =================================================================

template <typename T, size_t N = 16> class MpscqTest : public ::testing::Test {
public:
  using queue = v1::MpscQueue<T, N>;
  queue Mqueue{N};
};

using IntegerMpscqTest = MpscqTest<int, 16>;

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
/// test in fifo order
/// test in single producer single consumer manner
/// test in multiple producer single consumer manner

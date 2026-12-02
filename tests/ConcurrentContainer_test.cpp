#include "ConcurrentContainer.h"
#include "gtest/gtest.h"
#include <array>
#include <cstddef>
#include <cstdint>
#include <list>
#include <oneapi/tbb/concurrent_vector.h>
#include <set>
#include <tbb/concurrent_vector.h>
#include <thread>
#include <vector>

/// =================================================================
/// This test will be based on integers, for simplicity (pow of 2)
/// =================================================================

/// We'll start by using 1 thread, just to make debugging easier along the way
template <typename T, size_t N = 16, size_t thread_count = 1>
class MpscTestUtils : public ::testing::Test {
public:
  using queue = Utils::ConcurrentContainer<T, N, thread_count>;
  queue Mqueue{};
};

/// =================================================================
/// This test queue will be based on the real use case, where it's
/// mandatory for N and thread_count to be power of two's
/// =================================================================

template <typename T, size_t N = 16, size_t thread_count = 4>
class MpscTestMultipleProducersUtils : public ::testing::Test {
public:
  using queue = Utils::ConcurrentContainer<T, N, thread_count>;
  queue Mqueue{};
};

using IntegerMpscqTestUtils = MpscTestUtils<int>;
using IntegerMpscq_M_TestUtils = MpscTestMultipleProducersUtils<int>;

TEST_F(IntegerMpscqTestUtils, Construction) {
  auto token = Mqueue.registerBlock();
  EXPECT_EQ(Mqueue.size(), 16);
  EXPECT_TRUE(Mqueue.is_empty(token));
  EXPECT_FALSE(Mqueue.is_full(token));
}

TEST_F(IntegerMpscqTestUtils, is_empty) {
  auto token = Mqueue.registerBlock();
  EXPECT_TRUE(Mqueue.is_empty(token));
}

TEST_F(IntegerMpscq_M_TestUtils, is_emptyMultipleProducers) {
  std::thread producer_one{};
  std::thread producer_two{};
  std::thread producer_three{};

  EXPECT_EQ(Mqueue.size(), 16);

  producer_one = std::thread([&] {
    auto token = Mqueue.registerBlock();
    EXPECT_TRUE(Mqueue.is_empty(token));
  });

  producer_two = std::thread([&] {
    auto token = Mqueue.registerBlock();
    EXPECT_TRUE(Mqueue.is_empty(token));
  });

  producer_three = std::thread([&] {
    auto token = Mqueue.registerBlock();
    EXPECT_TRUE(Mqueue.is_empty(token));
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

TEST_F(IntegerMpscqTestUtils, is_full) {
  auto token = Mqueue.registerBlock();
  EXPECT_TRUE(Mqueue.is_empty(token));

  for (auto i{0uz}; i < 15; ++i) {
    EXPECT_TRUE(Mqueue.try_enqueue(i, token));
  }

  EXPECT_TRUE(Mqueue.is_full(token));
}

TEST_F(IntegerMpscq_M_TestUtils, is_fullMultipleProducer) {
  std::thread producer_one{};
  std::thread producer_two{};
  std::thread producer_three{};

  producer_one = std::thread([&] {
    auto token = Mqueue.registerBlock();

    EXPECT_TRUE(Mqueue.is_empty(token));

    for (auto i{0uz}; i < Mqueue.block_size(token) - 1;) {
      EXPECT_TRUE(Mqueue.try_enqueue(++i, token));
    }
    bool result = (Mqueue.is_full(token));
  });

  producer_two = std::thread([&] {
    auto token = Mqueue.registerBlock();

    EXPECT_TRUE(Mqueue.is_empty(token));

    for (auto i{0uz}; i < Mqueue.block_size(token) - 1;) {
      EXPECT_TRUE(Mqueue.try_enqueue(++i, token));
    }
    bool result = Mqueue.is_full(token);
  });

  producer_three = std::thread([&] {
    auto token = Mqueue.registerBlock();

    EXPECT_TRUE(Mqueue.is_empty(token));

    for (auto i{0uz}; i < Mqueue.block_size(token) - 1;) {
      bool result = Mqueue.try_enqueue(++i, token);
    }
    EXPECT_TRUE(Mqueue.is_full(token));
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

/// Non-is_full scenario
TEST_F(IntegerMpscqTestUtils, Non_is_full_queue) {
  auto token = Mqueue.registerBlock();

  EXPECT_TRUE(Mqueue.is_empty(token));
  for (auto i{0uz}; i < 10; ++i) {
    Mqueue.try_enqueue(i, token);
  }

  EXPECT_FALSE(Mqueue.is_empty(token));
  EXPECT_FALSE(Mqueue.is_full(token));
}

/// Look at the internal split, does it look the way we want it to??
TEST_F(IntegerMpscq_M_TestUtils, Non_is_full_Multiproducers_queue) {
  std::thread producer_one{};
  std::thread producer_two{};

  producer_one = std::thread([&] {
    auto token = Mqueue.registerBlock();

    EXPECT_TRUE(Mqueue.is_empty(token));
    EXPECT_FALSE(Mqueue.is_full(token));

    for (auto i{0uz}; i < 3;) {
      EXPECT_TRUE(Mqueue.try_enqueue(++i, token));
    }

    EXPECT_TRUE(Mqueue.is_full(token));
  });

  producer_two = std::thread([&] {
    auto token = Mqueue.registerBlock();

    EXPECT_TRUE(Mqueue.is_empty(token));
    EXPECT_FALSE(Mqueue.is_full(token));

    for (auto i{0uz}; i < 3;) {
      EXPECT_TRUE(Mqueue.try_enqueue(++i, token));
    }

    EXPECT_TRUE(Mqueue.is_full(token));
  });

  if (producer_one.joinable()) {
    producer_one.join();
  }

  if (producer_two.joinable()) {
    producer_two.join();
  }
}

/// try_dequeue
TEST_F(IntegerMpscqTestUtils, PopOperation) {
  auto token = Mqueue.registerBlock();

  EXPECT_TRUE(Mqueue.is_empty(token));
  EXPECT_FALSE(Mqueue.is_full(token));

  for (auto i{0uz}; i < 15;) {
    EXPECT_TRUE(Mqueue.try_enqueue(++i, token));
  }

  EXPECT_TRUE(Mqueue.is_full(token));

  int num{};
  EXPECT_TRUE(Mqueue.try_dequeue(num, token));

  EXPECT_EQ(1, num);

  std::array<int, 14> temp_buffer{};
  int temp_num{};

  for (auto i{0uz}; i < 14; ++i) {
    EXPECT_TRUE(Mqueue.try_dequeue(temp_num, token));
    temp_buffer[i] = temp_num;
  }

  int expected_num{1};
  for (auto i{0uz}; i < temp_buffer.size(); ++i) {
    EXPECT_EQ(temp_buffer[i], ++expected_num);
  }

  EXPECT_TRUE(Mqueue.is_empty(token));
}

/// MultipleProdcer try_dequeue
TEST_F(IntegerMpscq_M_TestUtils, MultipleProdcerPopOperation) {
  std::thread producer_one{};
  std::thread producer_two{};

  producer_one = std::thread([&] {
    auto token = Mqueue.registerBlock();
    EXPECT_TRUE(Mqueue.is_empty(token));

    for (auto i{0uz}; i < 3;) {
      EXPECT_TRUE(Mqueue.try_enqueue(++i, token));
    }

    EXPECT_TRUE(Mqueue.is_full(token));
    int num{};

    EXPECT_TRUE(Mqueue.try_dequeue(num, token));
    EXPECT_EQ(1, num);

    /// To reset the state
    EXPECT_TRUE(Mqueue.try_enqueue(1, token));

    std::array<int, 3> buffer{};
    int temp_num{};

    for (auto i{0uz}; i < Mqueue.block_size(token) - 1; ++i) {
      EXPECT_TRUE(Mqueue.try_dequeue(temp_num, token));
      buffer[i] = temp_num;
    }

    /// Sort so the checkup loop works
    std::sort(buffer.begin(), buffer.end());

    int expected_num{1};
    for (auto i{0uz}; i < Mqueue.block_size(token) - 1; ++i) {
      EXPECT_EQ(buffer[i], expected_num++);
    }

    EXPECT_TRUE(Mqueue.is_empty(token));
  });

  producer_two = std::thread([&] {
    auto token = Mqueue.registerBlock();
    EXPECT_TRUE(Mqueue.is_empty(token));

    for (auto i{0uz}; i < 3;) {
      EXPECT_TRUE(Mqueue.try_enqueue(++i, token));
    }

    EXPECT_TRUE(Mqueue.is_full(token));
    int num{};

    EXPECT_TRUE(Mqueue.try_dequeue(num, token));
    EXPECT_EQ(1, num);

    /// To reset the state
    EXPECT_TRUE(Mqueue.try_enqueue(1, token));

    std::array<int, 3> buffer{};
    int temp_num{};

    for (auto i{0uz}; i < Mqueue.block_size(token) - 1; ++i) {
      EXPECT_TRUE(Mqueue.try_dequeue(temp_num, token));
      buffer[i] = temp_num;
    }

    /// Sort so the checkup loop works
    std::sort(buffer.begin(), buffer.end());

    int expected_num{1};
    for (auto i{0uz}; i < Mqueue.block_size(token) - 1; ++i) {
      EXPECT_EQ(buffer[i], expected_num++);
    }

    EXPECT_TRUE(Mqueue.is_empty(token));
  });

  if (producer_one.joinable()) {
    producer_one.join();
  }

  if (producer_two.joinable()) {
    producer_two.join();
  }
}

/// try_enqueue
TEST_F(IntegerMpscqTestUtils, PushOperation) {
  auto token = Mqueue.registerBlock();

  EXPECT_TRUE(Mqueue.is_empty(token));
  EXPECT_FALSE(Mqueue.is_full(token));

  for (auto i{0uz}; i < Mqueue.block_size(token) - 1;) {
    EXPECT_TRUE(Mqueue.try_enqueue(++i, token));
  }

  EXPECT_TRUE(Mqueue.is_full(token));
}

/// MultipleProdcer try_enqueue
TEST_F(IntegerMpscq_M_TestUtils, MultipleProdcerPushOperation) {
  std::thread producer_one{};
  std::thread producer_two{};

  producer_one = std::thread([&] {
    auto token = Mqueue.registerBlock();

    EXPECT_TRUE(Mqueue.is_empty(token));

    for (auto i{0uz}; i < Mqueue.block_size(token) - 1;) {
      EXPECT_TRUE(Mqueue.try_enqueue(++i, token));
    }

    EXPECT_TRUE(Mqueue.is_full(token));

    int temp{};
    EXPECT_TRUE(Mqueue.try_dequeue(temp, token));
    EXPECT_EQ(temp, 1);
  });

  producer_two = std::thread([&] {
    auto token = Mqueue.registerBlock();

    EXPECT_TRUE(Mqueue.is_empty(token));

    for (auto i{0uz}; i < Mqueue.block_size(token) - 1;) {
      EXPECT_TRUE(Mqueue.try_enqueue(++i, token));
    }

    EXPECT_TRUE(Mqueue.is_full(token));

    int temp{};
    EXPECT_TRUE(Mqueue.try_dequeue(temp, token));
    EXPECT_EQ(temp, 1);
  });

  if (producer_one.joinable()) {
    producer_one.join();
  }

  if (producer_two.joinable()) {
    producer_two.join();
  }
}

TEST_F(IntegerMpscqTestUtils, PushThenPop) {
  auto token = Mqueue.registerBlock();

  for (auto i{0uz}; i < Mqueue.block_size(token) - 1;) {
    EXPECT_TRUE(Mqueue.try_enqueue(++i, token));
  }

  EXPECT_TRUE(Mqueue.is_full(token));

  int exepcted{0};
  int temp{};

  for (auto i{0uz}; i < Mqueue.block_size(token) - 1; ++i) {
    EXPECT_TRUE(Mqueue.try_dequeue(temp, token));
    EXPECT_EQ(temp, ++exepcted);
  }

  EXPECT_TRUE(Mqueue.is_empty(token));
  EXPECT_FALSE(Mqueue.is_full(token));
}

TEST_F(IntegerMpscq_M_TestUtils, MultipleProdPushThenPop) {
  std::thread producer_one{};
  std::thread producer_two{};

  producer_one = std::thread([&] {
    auto token = Mqueue.registerBlock();

    for (auto i{0uz}; i < Mqueue.block_size(token) - 1;) {
      EXPECT_TRUE(Mqueue.try_enqueue(++i, token));
    }

    EXPECT_TRUE(Mqueue.is_full(token));

    int exepcted{0};
    int temp{};

    for (auto i{0uz}; i < Mqueue.block_size(token) - 1; ++i) {
      EXPECT_TRUE(Mqueue.try_dequeue(temp, token));
      EXPECT_EQ(temp, ++exepcted);
    }

    EXPECT_TRUE(Mqueue.is_empty(token));
    EXPECT_FALSE(Mqueue.is_full(token));
  });

  producer_two = std::thread([&] {
    auto token = Mqueue.registerBlock();

    for (auto i{0uz}; i < Mqueue.block_size(token) - 1;) {
      EXPECT_TRUE(Mqueue.try_enqueue(++i, token));
    }

    EXPECT_TRUE(Mqueue.is_full(token));

    int exepcted{0};
    int temp{};

    for (auto i{0uz}; i < Mqueue.block_size(token) - 1; ++i) {
      EXPECT_TRUE(Mqueue.try_dequeue(temp, token));
      EXPECT_EQ(temp, ++exepcted);
    }

    EXPECT_TRUE(Mqueue.is_empty(token));
    EXPECT_FALSE(Mqueue.is_full(token));
  });

  if (producer_one.joinable()) {
    producer_one.join();
  }

  if (producer_two.joinable()) {
    producer_two.join();
  }
}

TEST_F(IntegerMpscqTestUtils, PopThenPush) {
  auto token = Mqueue.registerBlock();

  EXPECT_TRUE(Mqueue.is_empty(token));
  EXPECT_FALSE(Mqueue.is_full(token));

  int temp{};
  EXPECT_FALSE(Mqueue.try_dequeue(temp, token));

  for (auto i{0uz}; i < Mqueue.block_size(token) - 1;) {
    EXPECT_TRUE(Mqueue.try_enqueue(++i, token));
  }

  EXPECT_TRUE(Mqueue.is_full(token));
  int exepcted{};

  EXPECT_TRUE(Mqueue.try_dequeue(exepcted, token));
  EXPECT_EQ(exepcted, 1);
}

TEST_F(IntegerMpscq_M_TestUtils, MultipleProducerPopThenPush) {
  std::thread producer_one{};
  std::thread producer_two{};

  producer_one = std::thread([&] {
    auto token = Mqueue.registerBlock();

    EXPECT_TRUE(Mqueue.is_empty(token));
    EXPECT_FALSE(Mqueue.is_full(token));

    int temp{};
    EXPECT_FALSE(Mqueue.try_dequeue(temp, token));

    for (auto i{0uz}; i < Mqueue.block_size(token) - 1;) {
      EXPECT_TRUE(Mqueue.try_enqueue(++i, token));
    }

    EXPECT_TRUE(Mqueue.is_full(token));
    int exepcted{};

    EXPECT_TRUE(Mqueue.try_dequeue(exepcted, token));
    EXPECT_EQ(exepcted, 1);
  });

  producer_two = std::thread([&] {
    auto token = Mqueue.registerBlock();

    EXPECT_TRUE(Mqueue.is_empty(token));
    EXPECT_FALSE(Mqueue.is_full(token));

    int temp{};
    EXPECT_FALSE(Mqueue.try_dequeue(temp, token));

    for (auto i{0uz}; i < Mqueue.block_size(token) - 1;) {
      EXPECT_TRUE(Mqueue.try_enqueue(++i, token));
    }

    EXPECT_TRUE(Mqueue.is_full(token));
    int exepcted{};

    EXPECT_TRUE(Mqueue.try_dequeue(exepcted, token));
    EXPECT_EQ(exepcted, 1);
  });

  if (producer_one.joinable()) {
    producer_one.join();
  }

  if (producer_two.joinable()) {
    producer_two.join();
  }
}

TEST_F(IntegerMpscqTestUtils, PopOnis_empty) {
  auto token = Mqueue.registerBlock();
  EXPECT_TRUE(Mqueue.is_empty(token));
  EXPECT_FALSE(Mqueue.is_full(token));

  int temp{};
  EXPECT_FALSE(Mqueue.try_dequeue(temp, token));
}

TEST_F(IntegerMpscq_M_TestUtils, MultipleProducerPopOnis_empty) {
  std::thread producer_one{};
  std::thread producer_two{};

  producer_one = std::thread([&] {
    auto token = Mqueue.registerBlock();
    EXPECT_TRUE(Mqueue.is_empty(token));
    EXPECT_FALSE(Mqueue.is_full(token));

    int temp{};
    EXPECT_FALSE(Mqueue.try_dequeue(temp, token));
  });

  producer_two = std::thread([&] {
    auto token = Mqueue.registerBlock();
    EXPECT_TRUE(Mqueue.is_empty(token));
    EXPECT_FALSE(Mqueue.is_full(token));

    int temp{};
    EXPECT_FALSE(Mqueue.try_dequeue(temp, token));
  });

  if (producer_one.joinable()) {
    producer_one.join();
  }

  if (producer_two.joinable()) {
    producer_two.join();
  }
}

TEST_F(IntegerMpscqTestUtils, PushOnis_full) {
  auto token = Mqueue.registerBlock();
  EXPECT_TRUE(Mqueue.is_empty(token));
  EXPECT_FALSE(Mqueue.is_full(token));

  for (auto i{0uz}; i < Mqueue.block_size(token) - 1;) {
    EXPECT_TRUE(Mqueue.try_enqueue(++i, token));
  }

  EXPECT_TRUE(Mqueue.is_full(token));

  int temp{23};
  EXPECT_FALSE(Mqueue.try_enqueue(temp, token));
}

TEST_F(IntegerMpscq_M_TestUtils, MulitpleProducerPushOnis_full) {
  std::thread producer_one{};
  std::thread producer_two{};

  producer_one = std::thread([&] {
    auto token = Mqueue.registerBlock();
    EXPECT_TRUE(Mqueue.is_empty(token));
    EXPECT_FALSE(Mqueue.is_full(token));

    for (auto i{0uz}; i < Mqueue.block_size(token) - 1;) {
      EXPECT_TRUE(Mqueue.try_enqueue(++i, token));
    }

    EXPECT_TRUE(Mqueue.is_full(token));

    int temp{23};
    EXPECT_FALSE(Mqueue.try_enqueue(temp, token));
  });

  producer_two = std::thread([&] {
    auto token = Mqueue.registerBlock();
    EXPECT_TRUE(Mqueue.is_empty(token));
    EXPECT_FALSE(Mqueue.is_full(token));

    for (auto i{0uz}; i < Mqueue.block_size(token) - 1;) {
      EXPECT_TRUE(Mqueue.try_enqueue(++i, token));
    }

    EXPECT_TRUE(Mqueue.is_full(token));

    int temp{23};
    EXPECT_FALSE(Mqueue.try_enqueue(temp, token));
  });

  if (producer_one.joinable()) {
    producer_one.join();
  }

  if (producer_two.joinable()) {
    producer_two.join();
  }
}

TEST_F(IntegerMpscqTestUtils, WrapAround) {
  auto token = Mqueue.registerBlock();

  EXPECT_TRUE(Mqueue.is_empty(token));
  EXPECT_FALSE(Mqueue.is_full(token));

  for (auto i{0uz}; i < Mqueue.block_size(token) - 1;) {
    EXPECT_TRUE(Mqueue.try_enqueue(++i, token));
  }

  EXPECT_TRUE(Mqueue.is_full(token));

  int temp{};
  for (auto i{0uz}; i < (Mqueue.block_size(token) - 1) / 2;) {
    EXPECT_TRUE(Mqueue.try_dequeue(temp, token));
    EXPECT_EQ(temp, ++i);
  }

  EXPECT_FALSE(Mqueue.is_full(token));

  int first = 1;
  int second = 2;

  EXPECT_TRUE(Mqueue.try_enqueue(first, token));
  EXPECT_TRUE(Mqueue.try_enqueue(second, token));

  EXPECT_EQ((Mqueue[15, token]), first);
  EXPECT_EQ((Mqueue[0, token]), second);
}

TEST_F(IntegerMpscq_M_TestUtils, MultipleProducerWrapAround) {
  std::thread producer_one{};
  std::thread producer_two{};

  producer_one = std::thread([&] {
    auto token = Mqueue.registerBlock();
    EXPECT_TRUE(Mqueue.is_empty(token));

    for (auto i{0uz}; i < Mqueue.block_size(token) - 1;) {
      EXPECT_TRUE(Mqueue.try_enqueue(++i, token));
    }

    EXPECT_TRUE(Mqueue.is_full(token));

    int temp{};
    for (auto i{0uz}; i < (Mqueue.block_size(token)) / 2;) {
      EXPECT_TRUE(Mqueue.try_dequeue(temp, token));
      EXPECT_EQ(temp, ++i);
    }

    EXPECT_FALSE(Mqueue.is_full(token));

    int first = 1;
    int second = 2;

    EXPECT_TRUE(Mqueue.try_enqueue(first, token));
    EXPECT_TRUE(Mqueue.try_enqueue(second, token));
  });

  producer_two = std::thread([&] {
    auto token = Mqueue.registerBlock();
    EXPECT_TRUE(Mqueue.is_empty(token));

    for (auto i{0uz}; i < Mqueue.block_size(token) - 1;) {
      EXPECT_TRUE(Mqueue.try_enqueue(++i, token));
    }

    EXPECT_TRUE(Mqueue.is_full(token));

    int temp{};
    for (auto i{0uz}; i < (Mqueue.block_size(token)) / 2;) {
      EXPECT_TRUE(Mqueue.try_dequeue(temp, token));
      EXPECT_EQ(temp, ++i);
    }

    EXPECT_FALSE(Mqueue.is_full(token));

    int first = 1;
    int second = 2;

    EXPECT_TRUE(Mqueue.try_enqueue(first, token));
    EXPECT_TRUE(Mqueue.try_enqueue(second, token));
  });

  if (producer_one.joinable()) {
    producer_one.join();
  }

  if (producer_two.joinable()) {
    producer_two.join();
  }
}

/// Proof that the datastructure can be used a classic SPSCQ
TEST_F(IntegerMpscqTestUtils, SPSCQ_TEST) {
  std::thread producer{};
  std::thread consumer{};

  constexpr int amount = 500;

  producer = std::thread([&] {
    auto token = Mqueue.registerBlock();
    EXPECT_TRUE(Mqueue.is_empty(token));

    int i{};
    while (i < amount) {
      if (Mqueue.try_enqueue(i, token)) {
        i++;
      } else {
        std::this_thread::yield();
      }
    }
  });

  consumer = std::thread([&] {
    auto token = Mqueue.registerBlock();
    int expected_num{};

    int temp{};

    while (expected_num < amount) {
      if (Mqueue.try_dequeue(temp, token)) {
        EXPECT_EQ(temp, expected_num);
        expected_num++;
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

/// Proof that the datastructure can be used as intended
/// This test will demonstrate that the queue works with multiple producers and
/// a consumer, this specific test will use a simplifed version of RR (Round
/// Robin). The choice of policy is left to the user, as it would be considered
/// bad practice/design to "hard-code" a policy, as there isn't one that's
/// universally superior to the rest.

/// Note that for this test it's more about the core scheduling mecahnims rahter
/// then implmenting real time intervalls, not relevant for the test

using Type = Utils::ProducerToken<Utils::RingBuffer<int, 16>>;

/// FIXME: For some reason with pow of 2 it has infinit loop
TEST_F(IntegerMpscq_M_TestUtils, MPSCQ_TEST) {
  std::thread producer_one{};
  std::thread producer_two{};
  std::thread consumer{};

  /// Token for the two producers, and accesible for consumer
  auto token_for_p_one = Mqueue.registerBlock();
  auto token_for_p_two = Mqueue.registerBlock();

  constexpr uint8_t quantum_time = 3; /// ticks

  std::vector<int> container{};

  producer_one = std::thread([&] {
    EXPECT_TRUE(Mqueue.is_empty(token_for_p_one));
    uint8_t used{};

    for (auto i{0uz}; i < Mqueue.block_size(token_for_p_one);) {

      if (quantum_time > used) {
        if (Mqueue.try_enqueue(i, token_for_p_one)) {
          i++;
          used++;
        }
      } else {
        used = 0;
        std::this_thread::yield();
      }
    }
  });

  producer_two = std::thread([&] {
    EXPECT_TRUE(Mqueue.is_empty(token_for_p_two));
    uint8_t used{};

    for (auto i{0uz}; i < Mqueue.block_size(token_for_p_two);) {

      if (quantum_time > used) {
        if (Mqueue.try_enqueue(i, token_for_p_two)) {
          i++;
          used++;
        }
      } else {
        used = 0;
        std::this_thread::yield();
      }
    }
  });

  consumer = std::thread([&] {
    std::list<Type> tokens{token_for_p_one, token_for_p_two};
    uint8_t used{};
    uint8_t total{};
    int temp{};

    while (total < 8) {

      if (used < quantum_time) {
        if (Mqueue.try_dequeue(temp, tokens.front())) {
          container.push_back(temp);
          used++;
          total++;
        } else { /// poped so it's is_empty for now
          used = 0;
          /// swtich so next is first
          Type switch_token = tokens.front();
          tokens.pop_front();
          tokens.push_back(switch_token);
        }
      } else {
        used = 0;
        Type switch_token = tokens.front();
        tokens.pop_front();
        tokens.push_back(switch_token);
      }
    }

    EXPECT_EQ(total, 8);
  });

  if (producer_one.joinable()) {
    producer_one.join();
  }

  if (producer_two.joinable()) {
    producer_two.join();
  }

  if (consumer.joinable()) {
    consumer.join();
  }

  /// set to only have 0,1,2,3 here to make sure it's correct
  std::set<int> unique_values(container.begin(), container.end());

  int expected_num{};
  for (auto values : unique_values) {
    EXPECT_EQ(values, expected_num++);
  }
}

/// The bulk try_dequeue/try_enqueue test....
TEST_F(IntegerMpscqTestUtils, Try_batch_enqueue_test) {
  auto token = Mqueue.registerBlock();
  EXPECT_TRUE(Mqueue.is_empty(token));

  EXPECT_TRUE(Mqueue.try_batch_enqueue(token, 1, 2, 3));
  EXPECT_FALSE(Mqueue.is_full(token));
  EXPECT_FALSE(Mqueue.is_empty(token));

  EXPECT_TRUE(Mqueue.try_batch_enqueue(token, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13,
                                       14, 15));

  EXPECT_TRUE(Mqueue.is_full(token));
}

TEST_F(IntegerMpscq_M_TestUtils, Try_batch_enqueue_test_M) {
  std::thread producer_one{};
  std::thread producer_two{};

  producer_one = std::thread([&] {
    auto token = Mqueue.registerBlock();
    EXPECT_TRUE(Mqueue.is_empty(token));
    EXPECT_FALSE(Mqueue.is_full(token));

    EXPECT_TRUE(Mqueue.try_batch_enqueue(token, 1, 2, 3));
    EXPECT_TRUE(Mqueue.is_full(token));
  });

  producer_two = std::thread([&] {
    auto token = Mqueue.registerBlock();
    EXPECT_TRUE(Mqueue.is_empty(token));
    EXPECT_FALSE(Mqueue.is_full(token));

    EXPECT_TRUE(Mqueue.try_batch_enqueue(token, 1, 2, 3));
    EXPECT_TRUE(Mqueue.is_full(token));
  });

  if (producer_one.joinable()) {
    producer_one.join();
  }

  if (producer_two.joinable()) {
    producer_two.join();
  }
}

TEST_F(IntegerMpscqTestUtils, Try_batch_dequeue_test) {
  auto token = Mqueue.registerBlock();
  EXPECT_TRUE(Mqueue.is_empty(token));

  EXPECT_TRUE(Mqueue.try_batch_enqueue(token, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11,
                                       12, 13, 14, 15));
  EXPECT_TRUE(Mqueue.is_full(token));

  int num_one{};
  int num_two{};
  int num_three{};
  int num_four{};
  int num_five{};

  EXPECT_TRUE(Mqueue.try_batch_dequeue(token, num_one, num_two, num_three,
                                       num_four, num_five));

  EXPECT_EQ(num_one, 1);
  EXPECT_EQ(num_two, 2);
  EXPECT_EQ(num_three, 3);
  EXPECT_EQ(num_four, 4);
  EXPECT_EQ(num_five, 5);
}

TEST_F(IntegerMpscq_M_TestUtils, Try_batch_dequeue_test_M) {
  std::thread producer_one{};
  std::thread producer_two{};
  std::thread producer_three{};
  std::thread producer_four{};

  producer_one = std::thread([&] {
    auto token = Mqueue.registerBlock();
    EXPECT_TRUE(Mqueue.is_empty(token));

    EXPECT_TRUE(Mqueue.try_batch_enqueue(token, 1, 2, 3));
    EXPECT_TRUE(Mqueue.is_full(token));

    int one{};
    int two{};
    int three{};

    EXPECT_TRUE(Mqueue.try_batch_dequeue(token, one, two, three));
    EXPECT_EQ(one, 1);
    EXPECT_EQ(two, 2);
    EXPECT_EQ(three, 3);

    EXPECT_TRUE(Mqueue.is_empty(token));
  });

  producer_two = std::thread([&] {
    auto token = Mqueue.registerBlock();
    EXPECT_TRUE(Mqueue.is_empty(token));

    EXPECT_TRUE(Mqueue.try_batch_enqueue(token, 1, 2, 3));
    EXPECT_TRUE(Mqueue.is_full(token));

    int one{};
    int two{};
    int three{};

    EXPECT_TRUE(Mqueue.try_batch_dequeue(token, one, two, three));
    EXPECT_EQ(one, 1);
    EXPECT_EQ(two, 2);
    EXPECT_EQ(three, 3);

    EXPECT_TRUE(Mqueue.is_empty(token));
  });

  producer_three = std::thread([&] {
    auto token = Mqueue.registerBlock();
    EXPECT_TRUE(Mqueue.is_empty(token));

    EXPECT_TRUE(Mqueue.try_batch_enqueue(token, 1, 2, 3));
    EXPECT_TRUE(Mqueue.is_full(token));

    int one{};
    int two{};
    int three{};

    EXPECT_TRUE(Mqueue.try_batch_dequeue(token, one, two, three));
    EXPECT_EQ(one, 1);
    EXPECT_EQ(two, 2);
    EXPECT_EQ(three, 3);

    EXPECT_TRUE(Mqueue.is_empty(token));
  });

  producer_four = std::thread([&] {
    auto token = Mqueue.registerBlock();
    EXPECT_TRUE(Mqueue.is_empty(token));

    EXPECT_TRUE(Mqueue.try_batch_enqueue(token, 1, 2, 3));
    EXPECT_TRUE(Mqueue.is_full(token));

    int one{};
    int two{};
    int three{};

    EXPECT_TRUE(Mqueue.try_batch_dequeue(token, one, two, three));
    EXPECT_EQ(one, 1);
    EXPECT_EQ(two, 2);
    EXPECT_EQ(three, 3);

    EXPECT_TRUE(Mqueue.is_empty(token));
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

  if (producer_four.joinable()) {
    producer_four.join();
  }
}

/// C - style construction
TEST(Construction, C_Style_Construction) {
  int array[] = {1, 2, 3, 4, 5, 6};
  Utils::ConcurrentContainer<int, 16> Queue{array};

  auto token = Queue.registerBlock();

  EXPECT_EQ(Queue.size(), 16);

  size_t queue_counter{};

  for (auto i{0uz}; i < 6; ++i) {
    EXPECT_EQ(array[queue_counter], (Queue[queue_counter, token]));
    queue_counter++;
  }
}

/// Push from another container funtionality
TEST_F(IntegerMpscqTestUtils, Enqueue_from_other_container) {
  auto token = Mqueue.registerBlock();
  EXPECT_TRUE(Mqueue.is_empty(token));

  std::vector<int> container = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12};
  Mqueue.enqueue_from_container(container, token);

  for (auto i{0uz}; i < container.size(); ++i) {
    EXPECT_EQ(container[i], (Mqueue[i, token]));
  }

  EXPECT_FALSE(Mqueue.is_full(token));
  EXPECT_TRUE(Mqueue.try_batch_enqueue(token, 13, 14, 15));
  EXPECT_TRUE(Mqueue.is_full(token));
}

/// Push from another container funtionality
TEST_F(IntegerMpscq_M_TestUtils, Enqueue_from_other_container_M) {
  std::thread producer_one{};
  std::thread producer_two{};
  std::thread producer_three{};

  producer_one = std::thread([&] {
    auto token = Mqueue.registerBlock();
    EXPECT_TRUE(Mqueue.is_empty(token));

    std::vector<int> container = {1, 2, 3};

    Mqueue.enqueue_from_container(container, token);

    for (auto i{0uz}; i < 3; ++i) {
      EXPECT_EQ(container[i], (Mqueue[i, token]));
    }

    EXPECT_TRUE(Mqueue.is_full(token));
  });

  producer_two = std::thread([&] {
    auto token = Mqueue.registerBlock();
    EXPECT_TRUE(Mqueue.is_empty(token));

    std::vector<int> container = {1, 2, 3};

    Mqueue.enqueue_from_container(container, token);

    for (auto i{0uz}; i < 3; ++i) {
      EXPECT_EQ(container[i], (Mqueue[i, token]));
    }

    EXPECT_TRUE(Mqueue.is_full(token));
  });

  producer_three = std::thread([&] {
    auto token = Mqueue.registerBlock();
    EXPECT_TRUE(Mqueue.is_empty(token));

    std::vector<int> container = {1, 2, 3};

    Mqueue.enqueue_from_container(container, token);

    for (auto i{0uz}; i < 3; ++i) {
      EXPECT_EQ(container[i], (Mqueue[i, token]));
    }

    EXPECT_TRUE(Mqueue.is_full(token));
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

TEST_F(IntegerMpscq_M_TestUtils, Begin_and_end_test) {
  auto token_one = Mqueue.registerBlock();
  auto token_two = Mqueue.registerBlock();

  EXPECT_TRUE(Mqueue.try_batch_enqueue(token_one, 3, 1, 4));
  EXPECT_TRUE(Mqueue.try_batch_enqueue(token_two, 5, 4, 1));

  EXPECT_TRUE(Mqueue.is_full(token_one));
  EXPECT_TRUE(Mqueue.is_full(token_two));

  std::sort(Mqueue.begin(token_one), Mqueue.end(token_one));
  std::sort(Mqueue.begin(token_two), Mqueue.end(token_two));

  int one = 1;
  int three = 3;
  int four = 4;
  int five = 5;

  EXPECT_EQ((Mqueue[0, token_one]), 0);
  EXPECT_EQ((Mqueue[1, token_one]), one);
  EXPECT_EQ((Mqueue[2, token_one]), three);
  EXPECT_EQ((Mqueue[3, token_one]), four);

  EXPECT_EQ((Mqueue[0, token_two]), 0);
  EXPECT_EQ((Mqueue[1, token_two]), one);
  EXPECT_EQ((Mqueue[2, token_two]), four);
  EXPECT_EQ((Mqueue[3, token_two]), five);
}

/// Test the reverse iterators
TEST_F(IntegerMpscq_M_TestUtils, rBegin_and_rend_test) {
  std::thread producer_one{};
  std::thread producer_two{};

  producer_one = std::thread([&] {
    auto token = Mqueue.registerBlock();
    EXPECT_TRUE(Mqueue.is_empty(token));

    for (auto i{0uz}; i < Mqueue.block_size(token) - 1; ++i) {
      EXPECT_TRUE(Mqueue.try_enqueue(i, token));
    }

    EXPECT_EQ((Mqueue[0, token]), 0);
    EXPECT_EQ((Mqueue[1, token]), 1);
    EXPECT_EQ((Mqueue[2, token]), 2);

    /// +1 to make sure it's withing bounds
    EXPECT_EQ(*(Mqueue.rbegin(token) + 1), 2);
  });

  producer_two = std::thread([&] {
    auto token = Mqueue.registerBlock();
    EXPECT_TRUE(Mqueue.is_empty(token));

    for (auto i{0uz}; i < Mqueue.block_size(token) - 1; ++i) {
      EXPECT_TRUE(Mqueue.try_enqueue(i, token));
    }

    EXPECT_EQ((Mqueue[0, token]), 0);
    EXPECT_EQ((Mqueue[1, token]), 1);
    EXPECT_EQ((Mqueue[2, token]), 2);

    EXPECT_EQ(*(Mqueue.rbegin(token) + 1), 2);
  });

  if (producer_one.joinable()) {
    producer_one.join();
  }

  if (producer_two.joinable()) {
    producer_two.join();
  }
}

TEST_F(IntegerMpscqTestUtils, Swap_Test) {
  Utils::ConcurrentContainer<int, 16, 1> other_queue{};
  auto other_token = other_queue.registerBlock();
  auto token = Mqueue.registerBlock();

  /// 0 to 14
  for (auto i{0uz}; i < 15; ++i) {
    EXPECT_TRUE(other_queue.try_enqueue(i, other_token));
  }

  /// 1 to 15
  for (auto i{1}; i < 16; ++i) {
    EXPECT_TRUE(Mqueue.try_enqueue(i, token));
  }

  swap(Mqueue, other_queue);

  /// other_queue should be 1 to 15 and Mqueue 0 to 15
  for (auto i{0uz}; i < 15; ++i) {
    EXPECT_EQ((Mqueue[i, token]), i);
  }

  int expected_num{0};
  for (auto i{0uz}; i < 15; ++i) {
    EXPECT_EQ((other_queue[i, other_token]), ++expected_num);
  }
}

/// stress-test
/// NOTE: Once again we're taking a round robin approach where we try to be
/// "fair"
TEST_F(IntegerMpscq_M_TestUtils, Stress_test_Mpscq) {
  tbb::concurrent_vector<int> c_vector{};
  std::thread producer_one{};
  std::thread producer_two{};
  std::thread producer_three{};
  std::thread producer_four{};

  std::thread consumer{};

  auto token_one = Mqueue.registerBlock();
  auto token_two = Mqueue.registerBlock();
  auto token_three = Mqueue.registerBlock();
  auto token_four = Mqueue.registerBlock();

  constexpr uint8_t quantum_time = 3;

  producer_one = std::thread([&] {
    EXPECT_TRUE(Mqueue.is_empty(token_one));

    for (auto i{0uz}; i < 100;) {
      if (Mqueue.try_enqueue(i, token_one)) {
        ++i;
      } else {
        std::this_thread::yield();
      }
    }
  });

  producer_two = std::thread([&] {
    EXPECT_TRUE(Mqueue.is_empty(token_two));

    for (auto i{0uz}; i < 100;) {
      if (Mqueue.try_enqueue(i, token_two)) {
        ++i;
      } else {
        std::this_thread::yield();
      }
    }
  });

  producer_three = std::thread([&] {
    EXPECT_TRUE(Mqueue.is_empty(token_three));

    for (auto i{0uz}; i < 100;) {
      if (Mqueue.try_enqueue(i, token_three)) {
        ++i;
      } else {
        std::this_thread::yield();
      }
    }
  });

  producer_four = std::thread([&] {
    EXPECT_TRUE(Mqueue.is_empty(token_four));

    for (auto i{0uz}; i < 100;) {
      if (Mqueue.try_enqueue(i, token_four)) {
        ++i;
      } else {
        std::this_thread::yield();
      }
    }
  });

  /// This is by no means "optimal" use of a vector, the point is to show
  /// correctness of the concurrent queue
  consumer = std::thread([&] {
    EXPECT_TRUE(c_vector.empty());
    std::list<Type> tokens{token_one, token_two, token_three, token_four};
    uint8_t used{};

    uint16_t total{};
    int temp{};

    /// TODO: Fix this, it hangs
    while (total < 400) {

      if (used < quantum_time) {
        if (Mqueue.try_dequeue(temp, tokens.front())) {
          c_vector.push_back(temp);
          used++;
          total++;
        } else { /// poped so it's is_empty for now
          used = 0;
          /// swtich so next is first
          Type switch_token = tokens.front();
          tokens.pop_front();
          tokens.push_back(switch_token);
        }
      } else {
        used = 0;
        Type switch_token = tokens.front();
        tokens.pop_front();
        tokens.push_back(switch_token);
      }
    }

    EXPECT_EQ(total, 400);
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

  if (producer_four.joinable()) {
    producer_four.join();
  }

  if (consumer.joinable()) {
    consumer.join();
  }

  /// Since the threads are pushing 100 each and there are four of them, the end
  /// result should be 400 in the concurrent_vector
  EXPECT_EQ(c_vector.size(), 400);

  /// put into set, now it should be 0 to 99 (100 integers)
  std::set<int> unique_values{};
  for (auto ele : c_vector) {
    unique_values.emplace(ele);
  }

  EXPECT_EQ(unique_values.size(), 100);
  /// loop through and make sure it's the case (0 to 99)

  int values{};
  for (auto i{unique_values.begin()}; i != unique_values.end(); ++i) {
    EXPECT_EQ(*i, values++);
  }
}

/// Calling registertoken on the same subqueue twice
TEST_F(IntegerMpscqTestUtils, Calling_registertoken_more_then_once) {
  auto token_one = Mqueue.registerBlock();
  auto token_two = Mqueue.registerBlock();

  EXPECT_TRUE(Mqueue.try_enqueue(1, token_one));
  EXPECT_TRUE(Mqueue.try_enqueue(2, token_two));

  EXPECT_EQ((Mqueue[0, token_one]), 1);
  EXPECT_EQ((Mqueue[1, token_two]), 2);
  EXPECT_EQ((Mqueue[0, token_two]), 1);
  EXPECT_EQ((Mqueue[1, token_one]), 2);

  EXPECT_EQ((Mqueue[2, token_one]), 0);
  EXPECT_EQ((Mqueue[2, token_two]), 0);

  EXPECT_EQ(token_one.queue, token_two.queue);
  EXPECT_EQ(token_one.slot, token_two.slot);
}

/// Makes sure that the concept is working and not being ignored
/// TODO: Make sure that the other contianer is also a power of two
TEST(Shadowing_test, TemplateShadowing_Issue) {
  auto queue =
      Utils::ConcurrentContainer<int, 8, 1, Utils::RingBuffer<int, 3>>{};
}

/// =================================================================
/// This part will test strings, which are not as trivial as ints
/// =================================================================

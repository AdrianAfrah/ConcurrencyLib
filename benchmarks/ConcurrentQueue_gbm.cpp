#include "ConcurrentContainer.h"
#include "benchmark/benchmark.h"
#include "concurrentqueue.h"
#include <atomic>
#include <cmath>
#include <folly/ProducerConsumerQueue.h>
#include <memory>
#include <sys/stat.h>
#include <thread>
#include <utility>

///=========================================================================
/// None of the tests will be in the form of a multi-producer-mulit-consumer
/// since the efficeny/performance will instead shift the focus to the
/// chosen algorithm (i.e round-robin, prioritizing a specefic thread etc).
/// So for all benchmarks the testing will be with a spsc approach.
///=========================================================================

/// Will be tested in a spscq manner, hence only utilizing one thread
template <typename ConcurrentQueue = Utils::ConcurrentContainer<int, 2048>>
class Queue : public benchmark::Fixture {
public:
  using Token = decltype(std::declval<ConcurrentQueue>().registerBlock());

  std::unique_ptr<ConcurrentQueue> queue{};
  std::optional<Token> token{};

  /// setup
  void SetUp(const benchmark::State &state) {
    if (state.thread_index() == 0) {
      is_running.store(true, std::memory_order_release);
      queue = std::make_unique<ConcurrentQueue>();

      token.emplace(queue->registerBlock());

      consumer = std::thread([&] {
        int value{};
        while (is_running.load(std::memory_order_acquire) == true) {
          if (!(*queue).try_dequeue(value, token.value())) {
            std::this_thread::yield();
          }
        }
      });
    }
  }

  /// teardown
  void TearDown(const benchmark::State &state) {
    if (state.thread_index() == 0) {
      is_running.store(false, std::memory_order_release);

      if (consumer.joinable()) {
        consumer.join();
      }
    }
  }

private:
  inline static std::thread consumer{};
  inline static std::atomic<bool> is_running{};
};

/// one for folly
template <typename T, size_t N,
          typename FollyConcurrentQueue = folly::ProducerConsumerQueue<T>>
class FollySpscQueue : public benchmark::Fixture {

public:
  inline static FollyConcurrentQueue folly_queue{N};

  void SetUp(const benchmark::State &state) {
    if (state.thread_index() == 0) {
      is_running.store(true, std::memory_order_release);

      consumer = std::thread([&] {
        T temp{};
        while (is_running.load(std::memory_order_acquire) == true) {
          if (!folly_queue.read(temp)) {
            std::this_thread::yield();
          }
        }
      });
    }
  }

  void TearDown(const benchmark::State &state) {
    if (state.thread_index() == 0) {
      is_running.store(false, std::memory_order_release);

      if (consumer.joinable()) {
        consumer.join();
      }
    }
  }

private:
  inline static std::atomic<bool> is_running{};
  inline static std::thread consumer{};
};

/// one for daking and moody camle (since they are the same we should be able to
/// make one for both, setup and teardown class that is)
/// default to moodycamel
/// Used in SPSC manner
template <typename T, typename ConcurrentQueue = moodycamel::ConcurrentQueue<T>>
class ConcurrentQueueImpl : public benchmark::Fixture {
public:
  inline static ConcurrentQueue concurrent_queue{};

  void SetUp(const benchmark::State &state) {
    if (state.thread_index() == 0) {
      is_running.store(true, std::memory_order_release);

      consumer = std::thread([&] {
        T temp{};
        while (is_running.load(std::memory_order_acquire) == true) {
          if (!concurrent_queue.try_dequeue(temp)) {
            std::this_thread::yield();
          }
        }
      });
    }
  }

  void TearDown(const benchmark::State &state) {
    if (state.thread_index() == 0) {
      is_running.store(false, std::memory_order_release);

      if (consumer.joinable()) {
        consumer.join();
      }
    }
  }

private:
  inline static std::atomic<bool> is_running{};
  inline static std::thread consumer{};
};

///=========================================================================
/// This benchmark will be using a power of two. The use
/// case will be with integers. The comparisons will be against establised
/// implementations such as moody camel and also daKing's. Note that this
/// wont be entirely fair, since we are doing a spscq test. So a additional
/// comparions against follys (facebook) will also be used in the benchmark.
///=========================================================================

using Queue_2kb = Queue<>;
using Folly_Queue_2kb = FollySpscQueue<int, 2048>;

/// Does NOT need to be fixed sized, allocats more space during runtime
using Moody_Queue = ConcurrentQueueImpl<int>;

BENCHMARK_DEFINE_F(Queue_2kb, Queue_2kb_BM)(benchmark::State &state) {
  int i{};
  for (auto _ : state) {
    if (!queue->try_enqueue(i++, token.value())) {
      std::this_thread::yield();
    }
  }
}
BENCHMARK_REGISTER_F(Queue_2kb, Queue_2kb_BM)->Threads(1);

/// Folly's implementation
BENCHMARK_DEFINE_F(Folly_Queue_2kb,
                   Folly_Queue_2kb_BM)(benchmark::State &state) {
  int i{};
  for (auto _ : state) {
    if (!folly_queue.write(i++)) {
      std::this_thread::yield();
    }
  }
}

BENCHMARK_REGISTER_F(Folly_Queue_2kb, Folly_Queue_2kb_BM)->Threads(1);

/// MoodyCamle's implementation
BENCHMARK_DEFINE_F(Moody_Queue, Moody_Queue_BM)(benchmark::State &state) {
  int i{};
  for (auto _ : state) {
    if (!concurrent_queue.try_enqueue(i++)) {
      std::this_thread::yield();
    }
  }
}

BENCHMARK_REGISTER_F(Moody_Queue, Moody_Queue_BM)->Threads(1);
BENCHMARK_MAIN();

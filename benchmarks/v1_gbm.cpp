#include "benchmark/benchmark.h"
#include "concurrentqueue.h"
#include "include/daking/MPSC_queue.hpp"
#include "v1.h"
#include "v2.h"
#include <atomic>
#include <memory>
#include <thread>

template <typename Queue> class QueueBm : public benchmark::Fixture {
private:
  inline static std::atomic<bool> running{true};
  inline static std::thread consumer{};

public:
  inline static std::unique_ptr<Queue> queue{};

  void SetUp(const benchmark::State &state) {
    if (state.thread_index() == 0) {
      queue = std::make_unique<Queue>();
      running.store(true, std::memory_order_relaxed);

      consumer = std::thread([] {
        int value{};
        while (running.load(std::memory_order_relaxed)) {
          (*queue).pop(value);
        }
      });
    }
  }

  void TearDown(const benchmark::State &state) {
    if (state.thread_index() == 0) {
      running.store(false, std::memory_order_relaxed);

      if (consumer.joinable()) {
        consumer.join();
      }
    }
  }
};

template <typename Queue> class CamelQueueBm : public benchmark::Fixture {
private:
  inline static std::atomic<bool> running{true};
  inline static std::thread consumer{};

public:
  inline static std::unique_ptr<Queue> queue{};

  void SetUp(const benchmark::State &state) {
    if (state.thread_index() == 0) {
      queue = std::make_unique<Queue>(32768);
      running.store(true, std::memory_order_relaxed);

      consumer = std::thread([] {
        int value{};
        while (running.load(std::memory_order_relaxed)) {
          (*queue).try_dequeue(value);
        }
      });
    }
  }

  void TearDown(const benchmark::State &state) {
    if (state.thread_index() == 0) {
      running.store(false, std::memory_order_relaxed);

      if (consumer.joinable()) {
        consumer.join();
      }
    }
  }
};
/// ============================================================================
/// The benchmarks will evaluate different variants using input sizes that are
/// powers of two
/// ============================================================================

using QueueINT32768 = QueueBm<v1::MpscQueue<int, 32768>>;
BENCHMARK_DEFINE_F(QueueINT32768, Queue32768BM)(benchmark::State &state) {
  int i{};
  for (auto _ : state) {
    (*queue).push(i++);
  }
}
BENCHMARK_REGISTER_F(QueueINT32768, Queue32768BM)->ThreadRange(4, 16);

using QueueINT131072 = QueueBm<v1::MpscQueue<int, 131072>>;
BENCHMARK_DEFINE_F(QueueINT131072, Queue131072BM)(benchmark::State &state) {
  int i{};
  for (auto _ : state) {
    (*queue).push(i++);
  }
}
BENCHMARK_REGISTER_F(QueueINT131072, Queue131072BM)->ThreadRange(4, 16);

/// Version 2
using QueueINT131072V2 = QueueBm<v2::MpscQueue<int, 131072>>;
BENCHMARK_DEFINE_F(QueueINT131072V2,
                   Queue131072BM_VERSION2)(benchmark::State &state) {
  int i{};
  for (auto _ : state) {
    (*queue).push(i++);
  }
}
BENCHMARK_REGISTER_F(QueueINT131072V2, Queue131072BM_VERSION2)
    ->ThreadRange(4, 16);
/// ============================================================================
/// Tests against other established implementations, some of these wont be
/// "fair". Since they are specifically meant for the MPSC patter. Which those
/// are commented to inform you. We will from now on use 2^15 on the tests
/// ============================================================================

/// MoodyCamles concurrent queue implementation, it's a MPMC.
/// For no enqueu allocates, will look at docs to see how we pre-allcate
using MoodyCamelQueue32768 = CamelQueueBm<moodycamel::ConcurrentQueue<int>>;
BENCHMARK_DEFINE_F(MoodyCamelQueue32768,
                   MoodyCamelQueue32768BM)(benchmark::State &state) {
  int i{};
  for (auto _ : state) {
    (*queue).try_enqueue(i++);
  }
}
BENCHMARK_REGISTER_F(MoodyCamelQueue32768, MoodyCamelQueue32768BM)
    ->ThreadRange(4, 16);

using MoodyCamelQueue131072 = CamelQueueBm<moodycamel::ConcurrentQueue<int>>;
BENCHMARK_DEFINE_F(MoodyCamelQueue131072,
                   MoodyCamelQueue131072BM)(benchmark::State &state) {
  int i{};
  for (auto _ : state) {
    (*queue).try_enqueue(i++);
  }
}
BENCHMARK_REGISTER_F(MoodyCamelQueue131072, MoodyCamelQueue131072BM)
    ->ThreadRange(4, 16);

/// Dakings concurrent queue, this test is more fair, since it also a MPSC
/// But note that this (dakings) implementation is unbounded
using DakingsQueue = CamelQueueBm<daking::MPSC_queue<int>>;
// BENCHMARK_DEFINE_F(DakingsQueue, DakingsQueue32768BM)(benchmark::State
// &state) {
//   int i{};
//   for (auto _ : state) {
//     (*queue).enqueue(i);
//   }
// }
// BENCHMARK_REGISTER_F(DakingsQueue, DakingsQueue32768BM)->ThreadRange(4, 16);
//
BENCHMARK_MAIN();

#include "Mpscq.h"
#include "folly/ProducerConsumerQueue.h"
#include <atomic>
#include <benchmark/benchmark.h>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <hdr/hdr_histogram.h>
#include <optional>
#include <thread>
#include <vector>
#include <x86intrin.h>
/// TODO: Wrap this in so that it works for x86
/// TODO: Pin threads so that "noise" in the background is not included and so
/// that each benchmark is identical (almost)

#if defined(__linux__) && defined(__x86_64__)
  #include <pthread.h>
  #include <sched.h>

void pinned_thread(int cpuid) {
  cpu_set_t cpu_t{};
  CPU_ZERO(&cpu_t);
  CPU_SET(cpuid, &cpu_t);

  pthread_setaffinity_np(pthread_self(), sizeof(cpu_set_t), &cpu_t);
}

#elif defined(_WIN32) && defined(__x86_64__)
  #include <Windows.h>

void pinned_thread(int cpuid) {}

#else
  #error "Unsuported OS or/and architecture"
#endif

struct hdr_histogram *histogram{};

/// Latency of rdtsc was approximatly 40 cycles on this machine (base case)
/// I'll take up to 10 milli seconds of latency into consideration
template <typename T, size_t N> class FollyQueue : public ::benchmark::Fixture {

public:
  inline static folly::ProducerConsumerQueue<T> folly_queue{N};

  void SetUp(const ::benchmark::State &state) {
    if (state.thread_index() == 0) {
      is_running.store(true, std::memory_order_release);
      hdr_init(40, 25000000, 3, &histogram);

      consumer = std::thread([&] {
        pinned_thread(1);
        T temp{};

        while (is_running.load(std::memory_order_acquire) == true) {
          if (!folly_queue.read(temp)) {
            std::this_thread::yield();
          }
        }
      });
    }
  }

  void TearDown(const ::benchmark::State &state) {
    if (state.thread_index() == 0) {
      is_running.store(false, std::memory_order_release);
      hdr_close(histogram);

      if (consumer.joinable()) {
        consumer.join();
      }
    }
  }

private:
  inline static std::atomic<bool> is_running{};
  inline static std::thread consumer{};
};

template <typename T, size_t N> class MpscqQueue : public ::benchmark::Fixture {
public:
  inline static Utils::MpscQueue<T, N> mpsc_queue{};
  using Token =
      decltype(std::declval<Utils::MpscQueue<T, N>>().registerBlock());

  std::optional<Token> token{};

  void SetUp(const ::benchmark::State &state) {
    if (state.thread_index() == 0) {
      is_running.store(true, std::memory_order_release);
      hdr_init(40, 25000000, 3, &histogram);

      token.emplace(mpsc_queue.registerBlock());

      consumer = std::thread([&] {
        pinned_thread(1);

        while (is_running.load(std::memory_order_acquire) == true) {
          T temp{};
          if (!mpsc_queue.try_dequeue(temp, token.value())) {
            std::this_thread::yield();
          }
        }
      });
    }
  }

  void TearDown(const ::benchmark::State &state) {
    if (state.thread_index() == 0) {
      is_running.store(false, std::memory_order_release);
      hdr_close(histogram);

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
/// Will be tested with the size of 2kb on each queue. We are only to
/// measure the enqueuing operation. The measuremnts will be in clock cycles
/// and NOT seconds. This specific machine is: Intel(R) Core(TM) i5-7200U CPU
/// @ 2.50GHz x86_64 system. The test if in a spsc-manner, so only two threads
/// are used, which are also pinned.
///=========================================================================

using MPSCQ = MpscqQueue<int, 1 << 11>;
using FOLLY = FollyQueue<int, 1 << 11>;

bool CSV_FILE(const char *file_path, struct hdr_histogram *histogram) {
  FILE *file = fopen(file_path, "w");
  if (file) {
    hdr_percentiles_print(histogram, file, 5, 1.0, CSV);
    fclose(file);

    return true;
  }

  return false;
}

BENCHMARK_DEFINE_F(MPSCQ, MPSCQ_BM)(::benchmark::State &state) {
  pinned_thread(2);

  int i{};
  uint32_t aux{};

  uint64_t start{};
  uint64_t end{};

  for (auto _ : state) {
    _mm_lfence();
    start = __rdtsc();
    _mm_lfence();

    /// ONLY mesuring this part:
    bool result = mpsc_queue.try_enqueue(i++, token.value());

    end = __rdtscp(&aux);
    _mm_lfence();

    if (!result) {
      std::this_thread::yield();
    }

    hdr_record_value(histogram, (end - start));
  }

  //   if (CSV_FILE("MPSCQ_BM_HDR", histogram))
  //     EXIT_FAILURE;
}

BENCHMARK_DEFINE_F(FOLLY, FOLLY_BM)(::benchmark::State &state) {
  pinned_thread(2);

  int i{};
  uint32_t aux{};

  uint64_t start{};
  uint64_t end{};

  for (auto _ : state) {
    _mm_lfence();
    start = __rdtsc();
    _mm_lfence();

    bool result = folly_queue.write(i++);

    end = __rdtscp(&aux);
    _mm_lfence();

    if (!result) {
      std::this_thread::yield();
    }

    hdr_record_value(histogram, (end - start));
  }

  // if (CSV_FILE("FOLLY_BM_HDR", histogram))
  //   EXIT_FAILURE;
}

BENCHMARK_REGISTER_F(MPSCQ, MPSCQ_BM)->Threads(1);
BENCHMARK_REGISTER_F(FOLLY, FOLLY_BM)->Threads(1);

BENCHMARK_MAIN();

#include "benchmark/benchmark.h"
#include "v1.h"
#include <atomic>
#include <vector>

/// place holder for now
int main() { return 0; }

template <typename Queue> class QueueBm : public benchmark::Fixture {
  inline static Queue queue{};
  inline static std::atomic<bool> running{true};

  void SetUp(const benchmark::State &state) {
    if (state.thread_index() == 0) {
    }
  }

  void TearDown(const benchmark::State &state) {}
};

template <typename QueueBm> static void BM_MP_SC(benchmark::State &state) {
  const auto num_threads = state.threads();
}

/// Test diffrent pow of 2 sizes
/// Test agains other implementations

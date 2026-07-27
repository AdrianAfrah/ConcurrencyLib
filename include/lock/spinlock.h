#pragma once
#include <atomic>
#include <cstdint>
#include <immintrin.h>

/// This implementation if wihtout the simulated jitter for the backoff,
/// Instead of traditional spin-lock where we follow a Test-And-Store pattern,
/// this implementation does a Test-Test-And-Store.

#ifdef _WIN32
    // Windows: Sleep() resolution is in milliseconds. With timeBeginPeriod(1)
    // set process-wide, Sleep(1) is ~1 ms; without it, Sleep() is stuck at
    // the ~15.6 ms scheduler quantum. Short wait is a thread yield.
    static inline void spin_wait_short_sleep() { ::SwitchToThread(); }
    static inline void spin_wait_long_sleep()  { ::Sleep(1); }
#else
    static const struct timespec spin_wait_short = { 0, 1 };
    static const struct timespec spin_wait_long  = { 0, 10000001 };
    static inline void spin_wait_short_sleep() { nanosleep(&spin_wait_short, nullptr); }
    static inline void spin_wait_long_sleep()  { nanosleep(&spin_wait_long,  nullptr); }
#endif

namespace LOCK{

class SpinLock {
public:
    void lock() {
        for (int spin_count = 0;
             lock_.load(std::memory_order_relaxed) || lock_.exchange(1, std::memory_order_acquire);
             ++spin_count)
        {
            if (!(lock_.load(std::memory_order_relaxed) || lock_.exchange(1, std::memory_order_acquire))) return;
            if (!(lock_.load(std::memory_order_relaxed) || lock_.exchange(1, std::memory_order_acquire))) return;
            if (!(lock_.load(std::memory_order_relaxed) || lock_.exchange(1, std::memory_order_acquire))) return;
            if (!(lock_.load(std::memory_order_relaxed) || lock_.exchange(1, std::memory_order_acquire))) return;
            if (!(lock_.load(std::memory_order_relaxed) || lock_.exchange(1, std::memory_order_acquire))) return;
            if (!(lock_.load(std::memory_order_relaxed) || lock_.exchange(1, std::memory_order_acquire))) return;
            if (!(lock_.load(std::memory_order_relaxed) || lock_.exchange(1, std::memory_order_acquire))) return;
            if (spin_count < 8) {
                spin_wait_short_sleep();
            } else {
                spin_count = 0;
                spin_wait_long_sleep();
            }
        }
    }

    void unlock() {
        lock_.store(0, std::memory_order_release);
    }

    bool try_lock() {
        for (int spin_count = 0;
             lock_.load(std::memory_order_relaxed) || lock_.exchange(1, std::memory_order_acquire);
             ++spin_count)
        {
            if (!(lock_.load(std::memory_order_relaxed) || lock_.exchange(1, std::memory_order_acquire))) return true;
            if (!(lock_.load(std::memory_order_relaxed) || lock_.exchange(1, std::memory_order_acquire))) return true;
            if (!(lock_.load(std::memory_order_relaxed) || lock_.exchange(1, std::memory_order_acquire))) return true;
            if (!(lock_.load(std::memory_order_relaxed) || lock_.exchange(1, std::memory_order_acquire))) return true;
            if (!(lock_.load(std::memory_order_relaxed) || lock_.exchange(1, std::memory_order_acquire))) return true;
            if (!(lock_.load(std::memory_order_relaxed) || lock_.exchange(1, std::memory_order_acquire))) return true;
            if (!(lock_.load(std::memory_order_relaxed) || lock_.exchange(1, std::memory_order_acquire))) return true;
            if (spin_count < 8) {
                spin_wait_short_sleep();
            } else {
                return false;
            }
        }
        return true;
    }

    bool locked() const {
        return lock_.load(std::memory_order_relaxed) == 1;
    }
  private:
    std::atomic<int> lock_{};
};

/// RAII wrapper here
}

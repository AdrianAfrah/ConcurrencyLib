#ifndef V2_H
#define V2_H


#if defined(__AVX2__)
#define SIMD 64
#elif defined(__AVX__)
#define SIMD 32
#elif defined(__SSE__)
#define SIMD 16
#else 
#error "Unsupported instruction set"
#endif
/// pre-process the alignemtn size, destructive....


#include "lock/spinlock.h"
#include <atomic>
#include <cassert>
#include <cstddef>


/// #include <mutex>
///  every implemenation will be a power of two
///  This is the First-version, it just to prove correctness of the design I
///  have in mind, the final version should have much more functionality for
///  ease of use

namespace v2 {
template <typename T, size_t N> class MpscQueue {
  static_assert((N & (N - 1)) == 0);

public:
  using value_type = T;
  /// Wont do the rest now (stl compatibility)

private:
  /// The queue/container
  alignas(SIMD) T container[N];

  /// Size of the queue/container
  size_t ContainerSize{N};

  /// Lock for the head-pointer
  struct alignas(256) tail_lock {
    mutable LOCK::SpinLock lock{};
    std::atomic<size_t> i{};
  };

  tail_lock tail{};

  /// to avoid loading and invalidating (caches) when not needed
  size_t cachedTailPointer{};

  // To traverse head
  alignas(64)std::atomic<size_t> head{};

public:
  /// @name Constructors
  /// @{
  MpscQueue() = default;
  /// from c-style array

  /// RAII (move,copy)

  /// @}
  /// @name Producer API

  /// Both the push operations (r and lvalue) in the final version
  bool push(const T &ele) {
    tail.lock.lock();

    size_t tailIdx = tail.i.load(std::memory_order_acquire);

    if (((tailIdx + 1) & (ContainerSize - 1)) ==
        head.load(std::memory_order_acquire)) {
      tail.lock.unlock();
      return false;
    }

    container[tailIdx] = ele;
    tailIdx = (tailIdx + 1) & (ContainerSize - 1);

    tail.i.store(tailIdx, std::memory_order_release);

    tail.lock.unlock();

    return true;
  }

  /// @}
  /// @name Consumer API

  /// pop operation, it will only need to get the lock when the cached variable
  /// indicates its empty
  /// Make lock free
  bool pop(T &ele) {
    const auto readIdx = head.load(std::memory_order_acquire);

    if (readIdx == cachedTailPointer) {
        cachedTailPointer = tail.i.load(std::memory_order_acquire);
      if (readIdx == cachedTailPointer) {
        return false; /// means it empty
      }
    }

    ele = container[readIdx];
    const auto nextReadIdx = (readIdx + 1) & (ContainerSize - 1);

    head.store(nextReadIdx, std::memory_order_release);

    return true;
  }

  /// @}
  /// @name Simple Operations

  /// end, begin and such should be here
  bool empty() const {
    std::lock_guard<std::mutex> lock(tail.lock);
    return tail.i == head.load(std::memory_order_acquire);
  }

  /// Bitwise to find out if the container is full
  /// Will try to optimize later to avoid the lock when possible
  bool full() const {
    const auto readIdx = head.load(std::memory_order_acquire);
    std::lock_guard<std::mutex> lock(tail.lock);

    return ((tail.i + 1) & (ContainerSize - 1)) == readIdx;
  }

  size_t size() const noexcept { return ContainerSize; }

  /// @}
};
} // namespace v2

#endif // V2_H

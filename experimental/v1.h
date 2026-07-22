#ifndef V1_H
#define V1_H
#include <atomic>
#include <cassert>
#include <cstddef>
#include <mutex>
#include <optional>
/// every implemenation will be a power of two
/// This is the First-version, it just to prove correctness of the design I have
/// in mind, the final version should have much more functionality for ease of
/// use

namespace v1 {
template <typename T, size_t N> class MpscQueue {
  static_assert((N & (N - 1)) == 0);

public:
  using value_type = T;
  /// Wont do the rest now (stl compatibility)

private:
  /// The queue/container
  T container[N];

  /// Size of the queue/container
  size_t ContainerSize{};

  /// Lock for the head-pointer
  /// Next test will be with SpinLock
  struct tail_lock {
    mutable std::mutex lock{};
    size_t i{};
  };

  tail_lock tail{};

  /// to avoid loading and invalidating (caches) when not needed
  size_t cachedTailPointer{};

  // To traverse head
  std::atomic<size_t> head{};

public:
  /// @name Constructors
  /// @{
  explicit MpscQueue(size_t size) : ContainerSize(size) {}

  /// from c-style array

  /// RAII (move,copy)

  /// @}
  /// @name Producer API

  /// Both the push operations (r and lvalue) in the final version
  bool push(const T &ele) {
    std::lock_guard<std::mutex> lock(tail.lock);

    if (((tail.i + 1) & (ContainerSize - 1)) ==
        head.load(std::memory_order_acquire)) {
      return false;
    }

    container[tail.i] = std::move(ele);
    tail.i = (tail.i + 1) & (ContainerSize - 1);

    return true;
  }

  /// @}
  /// @name Consumer API

  /// pop operation, it will only need to get the lock when the cached variable
  /// indicates its empty
  bool pop(T &ele) {
    const auto readIdx = head.load(std::memory_order_relaxed);

    if (readIdx == cachedTailPointer) {
      std::lock_guard<std::mutex> lock(tail.lock);
      cachedTailPointer = tail.i;

      if (readIdx == cachedTailPointer) {
        return false; /// means it empty
      }
    }

    ele = std::move(container[readIdx]);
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
} // namespace v1

#endif // V1_H

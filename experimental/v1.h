#pragma once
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

  size_t ContainerSize{};

  /// Lock for the head-pointer
  /// Next test will be with SpinLock
  std::mutex Lock{};

  /// To traverse tail
  std::atomic<size_t> tail{};
  size_t cachedTailPointer{};

  // To traverse head
  std::atomic<size_t> head{};
  size_t cachedHeadPointer{};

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
    const auto writeIdx = tail.load(std::memory_order_relaxed);
    const auto nextWriteIdx = (writeIdx + 1) & (size() + 1);

    if (cachedHeadPointer == nextWriteIdx) {
      cachedTailPointer = head.load(std::memory_order_acquire);

      if (cachedHeadPointer == nextWriteIdx) {
        return false;
      }
    }

    container[writeIdx] = std::move(ele);
    tail.store(nextWriteIdx, std::memory_order_release);

    return false;
  }

  /// @}
  /// @name Consumer API

  /// pop operation
  std::optional<T &> pop() {
    /// get lock
    /// reverse of what push does
    /// update and return
  }

  /// @}
  /// @name Simple Operations

  /// end, begin and such should be here
  bool empty() const { /// can the cached indexes be used?
    return tail.load(std::memory_order_acquire) ==
           head.load(std::memory_order_acquire);
  }

  /// Bitwise to find out if the container is full
  bool full() const { /// can be used with cached
    return ((tail.load(std::memory_order_acquire) + 1) & (ContainerSize - 1)) ==
           (head.load(std::memory_order_acquire));
  }

  size_t size() const noexcept { return ContainerSize; }

  /// @}
};
} // namespace v1

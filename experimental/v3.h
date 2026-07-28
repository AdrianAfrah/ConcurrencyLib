/// This time something else will be tested. Instead of having a shared queue we
/// opt for something diffrente to minimize contention for the producers. The
/// idea is To allow for producers to have they're own block/queue. When they
/// are ready for consumtion the consumer will be notified.

/// I will make this compatible with c++20 and maybe even above that?
/// With pre-processor
/// Doxy documentation
#include <atomic> /// Needs C++11
#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector> /// just temporary

/// To be fullunctional allocation should also be a option (template), but it
/// can de defulated if nothing is provided
namespace v3 {

template <typename T, size_t N, size_t thread_count> class MpscQueue;

class Bitmap {
private:
  std::atomic<uint64_t> bits{}; /// gives us up to 64 threads to handle

public:
  Bitmap() = default;
  /// Remove move and copy, adjust based on queues needs
  ~Bitmap() = default;

  void set(size_t ID);
  void clear(size_t ID);
  bool empty(size_t ID);
  bool full(size_t ID);
  uint64_t load(size_t ID);
};

struct /*alignas(64)*/ ConsumerState {
  size_t readIdx{}; /// Only ever one consumer, so this is safe
};

struct /*alignas(64)*/ ProducerState {
  size_t local_write{};            /// Most writes goes here
  std::atomic<size_t> write_idx{}; /// Which allows for fewer here
};

/// Metadata for the blocks (token), the ID will allow for O(1) lookup in the
/// array and it will also be used to identify which bit to set/clear in the
/// bitmap. It basically represents it's location
struct ProducerSlot {
  size_t begin{};
  size_t end{};
  size_t ID{};

  ConsumerState consumer{};
  ProducerState producer{};
};

/// Represents the actual "block", and it's non-owning
template <typename Queue> class ProducerToken {
private:
  Queue *queue{};
  ProducerSlot *slot{};

public:
  /// constructor and destrucor
  ProducerToken() = delete;

  ProducerToken(Queue &queue, ProducerSlot &slot)
      : queue(&queue), slot(&slot) {}

  ~ProducerToken() = default;
};

/// TODO: Implement this later
class Allocator {};

/// TODO: Implement, indexing and wrap-around
template <typename T, size_t N> class RingBuffer {};

template <typename T, size_t N, size_t thread_count> class MpscQueue {
  /// static assert pow of two
  /// same for alignment
  /// Assert thread count under 64?
public:
  using value_type = T;
  /// more
private:
  size_t capacity{};

  alignas(64) T container[N];

  const size_t thread_amount{};

  /// Small vector here to minimize Allocation overhead
  std::vector<ProducerSlot> slots{};

  /// ringbuffer and allocater
public:
  MpscQueue() : capacity(N), thread_amount(thread_count) {}

  MpscQueue(MpscQueue &&other) = delete;
  MpscQueue &operator=(MpscQueue other) = delete;
  MpscQueue(const MpscQueue &other) = delete;
  MpscQueue &operator=(const MpscQueue &other) = delete;

  /// TODO: Implement destrucor properly
  ~MpscQueue() = default;

  /// enqueue
  /// dequeue
  /// batch enqueue/dequeuee
  /// try_enqueue/dequeue
};
} // namespace v3

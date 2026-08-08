/// This time something else will be tested. Instead of having a shared queue we
/// opt for something diffrente to minimize contention for the producers. The
/// idea is To allow for producers to have they're own block/queue. When they
/// are ready for consumtion the consumer will be notified.

/// I will make this compatible with c++20 and maybe even above that?
/// With pre-processor
/// Doxy documentation
/// To be fullunctional allocation should also be a option (template), but it
/// can de defulated if nothing is provided
/// ifdef the destructive hardware size...
#include <array>
#include <atomic> /// Needs C++11
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <mutex>

/// TODO: Show visually how the structure works
namespace v3 {

template <typename T, size_t N /* Allocator */> class RingBuffer;
template <typename T, size_t N, size_t thread_count = 1,
          typename Container = RingBuffer<T, N>>
class MpscQueue;

class Bitmap {
private:
  std::atomic<uint64_t> bits{}; /// gives us up to 64 threads to handle

public:
  Bitmap() = default;
  Bitmap(Bitmap &other) = delete;
  Bitmap &operator=(Bitmap &other) = delete;
  Bitmap(const Bitmap &other) = delete;
  Bitmap &operator=(const Bitmap &other) = delete;
  ~Bitmap() = default;

  void set(size_t ID) {
    assert(ID < 64 && ID >= 0);
    bits.fetch_or((1ULL << ID), std::memory_order_acq_rel);
  }

  void clear(size_t ID) {
    assert(ID < 64 && ID >= 0);
    bits.fetch_and(~(1ULL << ID), std::memory_order_acq_rel);
  }

  /// BSR instruction??
  bool empty(size_t ID);

  bool full(size_t ID);

  uint64_t load(size_t ID);
};

struct /*alignas(64)*/ ConsumerState {
  size_t local_read{};
  std::atomic<size_t> read_idx{};
};

struct /*alignas(64)*/ ProducerState {
  size_t local_write{};            /// Most writes goes here
  std::atomic<size_t> write_idx{}; /// Which allows for fewer here
};

/// Metadata for the blocks (token), the ID will allow for O(1) lookup in the
/// array and it will also be used to identify which bit to set/clear in the
/// bitmap. It basically represents it's location. This struct is non-movable
/// nor copyable.
struct ProducerSlot { /// test SoA later
  size_t begin{};
  size_t end{};
  size_t ID{};
  bool inUse{};

  ConsumerState consumer{};
  ProducerState producer{};
};

/// Represents the actual "block", and it's non-owning
/// Ensures that the token only "executes" on the given part of the queue,
/// this is to ensure that no producer is workin on the same part as another
template <typename Queue> class ProducerToken {
public:
  Queue *queue{};
  ProducerSlot *slot{};

public:
  /// Default will set them to nullptr, and if used will lead to UB
  ProducerToken() = delete;

  ProducerToken(Queue &queue, ProducerSlot &slot)
      : queue(&queue), slot(&slot) {}

  /// Call queue->UnRegister
  ~ProducerToken() = default;
};

/// TODO: Implement this later
class Allocator {};

/// STL compatible?
/// The actual storage that holds the data, it handles the writning and reading.
/// The wrap-around which is based on a power of two is also the RingBuffers
/// responsibility
template <typename T, size_t N /* Allocator */> class RingBuffer {
  static_assert((N & (N - 1)) == 0);

private:
  alignas(64) std::array<T, N> container;

public:
  RingBuffer() = default;

  /// Also move and copy, if the queue should be able to do that

  /// TODO: Implement this correctly
  ~RingBuffer() = default;

  /// TODO: A rvalue "version"
  bool write(size_t index, const T &elememt) {
    assert(index < N);
    assert(index >= 0);
    container[index] = elememt; /// move
    return true;
  }

  T &read(size_t index) {
    assert(index < N);
    assert(index >= 0);
    return container[index];
  }

  constexpr size_t size() const noexcept { return N; }

  /// Much more needed....
  T &operator[](size_t index) { return container[index]; }
  const T &operator[](size_t index) const { return container[index]; }
};

/// concept to make sure Container has certain traits and functions
template <typename T, size_t N, size_t thread_count, typename Container>
class MpscQueue {
  static_assert(thread_count <= 64 && thread_count >= 0);

  using Token = ProducerToken<Container>;

public:
  using value_type = T;
  /// more, these will not be thread safe by any means
private:
  size_t capacity{};

  const size_t thread_amount{};

  std::mutex registration_lock{};

  std::array<ProducerSlot, thread_count> slots{};

  /// Bitmap, To keep track of whats active and not
  Bitmap map{};

  /// ringbuffer
  Container container{};

  /// allocater, to allocate T if need be

  /// un-reg
  void UnRegister(size_t id) {
    assert(id >= 0 && id <= thread_count);
    slots[id].inUse = false;
    map.clear(id);
  }

public:
  MpscQueue() : capacity(N), thread_amount(thread_count) {

    /// TODO: I need to ensure that every sub-queue is also a power of two,
    /// beacuse if not it wont work
    auto slice = N / thread_amount;
    for (auto i{0uz}; i < thread_amount; ++i) {
      auto start = i * slice;

      slots[i].begin = start;
      slots[i].end = (i == thread_amount - 1) ? N : (start + slice);
      slots[i].ID = i;
      slots[i].consumer.local_read = start;
      slots[i].consumer.read_idx.store(start, std::memory_order_relaxed);
      slots[i].producer.local_write = start;
      slots[i].producer.write_idx.store(start, std::memory_order_relaxed);
    }
  }

  MpscQueue(MpscQueue &&other) = delete;
  MpscQueue &operator=(MpscQueue other) = delete;
  MpscQueue(const MpscQueue &other) = delete;
  MpscQueue &operator=(const MpscQueue &other) = delete;

  /// TODO: Implement destrucor properly
  ~MpscQueue() = default;

  /// will later have enqueue(T&& ele);
  /// enqueue, the wrap around should be based on the sub-queue
  bool enqueue(const T &ele, Token &token) {
    auto write = token.slot->producer.write_idx.load(std::memory_order_relaxed);
    /// auto next_write = (write + 1) & ((token.slot->end - token.slot->begin) -
    /// 1); Will use module just to check for correctness
    auto size = token.slot->end - token.slot->begin;
    auto next_write =
        token.slot->begin + ((write - token.slot->begin + 1) % size);

    if (next_write == token.slot->consumer.local_read) {
      token.slot->consumer.local_read =
          token.slot->consumer.read_idx.load(std::memory_order_acquire);

      if (next_write == token.slot->consumer.local_read) {
        return false; /// full sub-queue
      }
    }

    container.write(write, ele);
    token.slot->producer.write_idx.store(next_write, std::memory_order_release);

    return true;
  }

  /// dequeue
  /// use ringbuffer function
  bool dequeue(T &ele, Token &token) {
    auto read = token.slot->consumer.read_idx.load(std::memory_order_relaxed);

    if (read == token.slot->producer.local_write) {
      token.slot->producer.local_write = token.slot->producer.write_idx.load();

      if (read == token.slot->producer.local_write) {
        return false; /// empty sub-queue
      }
    }

    /// auto next_read = (read + 1) & ((token.slot->end - token.slot->begin) -
    /// 1);
    auto size = token.slot->end - token.slot->begin;
    auto next_read =
        token.slot->begin + ((read - token.slot->begin + 1) % size);

    ele = container[read]; /// ideally a move

    token.slot->consumer.read_idx.store(next_read, std::memory_order_release);

    return true;
  }

  /// batch enqueue/dequeuee

  /// register, Needs to be thread-safe since multiple threads might call it
  /// during initilization. Lock can be made lock-free if it's a bottlneck
  Token registerBlock() {
    std::lock_guard<std::mutex> lock(registration_lock);
    size_t index{};

    for (auto i{0uz}; i < slots.size(); ++i) {
      if (slots[i].inUse == false) {
        slots[i].inUse = true;
        index = i;

        break;
      }
    }

    return Token(this->container, slots[index]);
  }

  /// Use atmoics to check these two
  /// For now we just load both (head and tail), can be optimized later
  bool full(const Token &token) {
    auto write = token.slot->producer.write_idx.load(std::memory_order_acquire);
    auto read = token.slot->consumer.read_idx.load(std::memory_order_acquire);

    /// auto next_write = (write + 1) & ((token.slot->end - token.slot->begin) -
    /// 1);
    auto size = token.slot->end - token.slot->begin;
    auto next_write =
        token.slot->begin + ((write - token.slot->begin + 1) % size);

    return next_write == read;
  }

  bool empty(const Token &token) {
    return token.slot->consumer.read_idx.load(std::memory_order_acquire) ==
           token.slot->producer.write_idx.load(std::memory_order_acquire);
  }

  constexpr size_t size() const noexcept { return container.size(); }

  constexpr size_t block_size(Token &token) const {
    auto begin = token.slot->begin;
    auto end = token.slot->end;
    return end - begin;
  }
};
} // namespace v3

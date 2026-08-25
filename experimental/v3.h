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
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <mutex>
#include <span>
#include <type_traits>

/// TODO: Show visually how the structure works
namespace v3 {

template <typename T, size_t N> class RingBuffer;

template <typename T, size_t N, size_t thread_count = 1,
          typename Container = RingBuffer<T, N>>
class MpscQueue;

class Bitmap {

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

private:
  std::atomic<uint64_t> bits{}; /// gives us up to 64 threads to handle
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

/// STL compatible?
/// The actual storage that holds the data, it handles the writning and reading.
/// The wrap-around which is based on a power of two is also the RingBuffers
/// responsibility
template <typename T, size_t N> class RingBuffer {
  static_assert((N & (N - 1)) == 0);

public:
  using value_type = T;
  using reference = T &;
  using pointer = T *;

  RingBuffer() = default;

  /// Also move and copy, if the queue should be able to do that
  /// Doing move/copy whilst pushing and poping is UB

  /// TODO: Implement this correctly
  ~RingBuffer() = default;

  template <typename U> bool write(size_t index, U &&elememt) {
    return do_write(index, elememt);
  }

  T &read(size_t index) { return do_read(index); }

  constexpr size_t size() const noexcept { return container.size(); }

  void copy_elements(std::span<const T> other_container) {
    assert(other_container.size() <= N);
    for (auto i{0uz}; i < other_container.size(); ++i) {
      container[i] = other_container[i];
    }
  }

  /// Much more needed....
  reference operator[](size_t index) { return container[index]; }
  reference operator[](size_t index) const { return container[index]; }

private:
  template <typename U> bool do_write(size_t index, U &&elememt) {
    assert(index < N);
    assert(index >= 0);
    container[index] = std::forward<T>(elememt);
    return true;
  }

  T &do_read(size_t index) {
    assert(index < N);
    assert(index >= 0);
    return container[index];
  }

  /// FIXME: Do not hard code aligment, same for others
  alignas(64) std::array<T, N> container;
};

/// TODO: Concept to make sure Container has certain traits and functions
/// TODO: Make function names clearer about what they do
/// TODO: add const to every function that takes in Token
template <typename T, size_t N, size_t thread_count, typename Container>
class MpscQueue {
  static_assert(thread_count <= 64 && thread_count >= 0);
  static_assert((thread_count & (thread_count - 1)) == 0);
  static_assert((N & (N - 1)) == 0);

  using Token = ProducerToken<Container>;

public:
  using value_type = T;
  using pointer = T *;
  using iterator = pointer;
  using const_iterator = const iterator;
  using refrence = T &;
  /// reverse iterators??

  MpscQueue() { Initialization(); }

  /// TODO:
  ///  c-style construction, add requiers that makes M neeed to be smaller then
  ///  blocksize
  template <size_t M>
    requires(M < N / thread_count)
  MpscQueue(const T (&array)[M]) {
    Initialization();
    container.copy_elements(array);
  }

  MpscQueue(MpscQueue &&other) = delete;
  MpscQueue &operator=(MpscQueue other) = delete;
  MpscQueue(const MpscQueue &other) = delete;
  MpscQueue &operator=(const MpscQueue &other) = delete;

  /// TODO: Implement destrucor properly, first the ringbuffer. Do i need to
  /// call it here? surley not??
  ~MpscQueue() = default;

  /// TODO: push from other container
  ///  UB-land if other is bigger then sub-queue
  void enqueue_from_container(std::span<const T> other_container,
                              Token &token) {
    assert(other_container.size() < N / thread_amount);
    for (auto elememt : other_container) {
      enqueue(elememt, token);
    }
  }

  template <typename U> void enqueue(U &&item, Token &token) {
    assert(!full(token));
    try_enqueue_impl(token, std::forward<U>(item));
  }

  template <typename U> bool try_enqueue(U &&item, Token &token) {
    return try_enqueue_impl(token, std::forward<U>(item));
  }

  template <typename U> void dequeue(U &item, Token &token) {
    assert(!empty(token));
    try_dequeue_impl(token, item);
  }

  template <typename U> bool try_dequeue(U &item, Token &token) {
    return try_dequeue_impl(token, item);
  }

  /// batch enqueue
  /// try version has runtime checks, non-try has assertion and clear commented
  /// expectation
  template <typename... U> void batch_enqueue(Token &token, U &&...items) {
    assert(sizeof...(U) <= block_size(token) - space_taken(token) - 1);
    (try_enqueue_impl(token, std::forward<U>(items)), ...);
  }

  template <typename... U> bool try_batch_enqueue(Token &token, U &&...items) {
    if (sizeof...(U) <= block_size(token) - space_taken(token) - 1) {
      return (try_enqueue_impl(token, std::forward<U>(items)), ...);
    }

    return false;
  }

  template <typename... U> void batch_dequeue(Token &token, U &...items) {
    assert(sizeof...(U) <= space_taken(token));
    (try_dequeue_impl(token, items), ...);
  }

  template <typename... U> bool try_batch_dequeue(Token &token, U &...items) {
    if (sizeof...(U) <= space_taken(token)) {
      (try_dequeue_impl(token, items), ...);

      return true;
    }

    return false;
  }

  /// TODO: Optimize this, i.e use the locals
  bool full(const Token &token) {
    auto write = token.slot->producer.write_idx.load(std::memory_order_acquire);
    auto read = token.slot->consumer.read_idx.load(std::memory_order_acquire);

    auto size = token.slot->end - token.slot->begin;

    auto next_write =
        token.slot->begin + ((write - token.slot->begin + 1) & (size - 1));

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

  /// register, Needs to be thread-safe since multiple threads might call it
  /// during Initialization. Lock can be made lock-free if it's a bottlneck
  [[nodiscard]] Token registerBlock() {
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

  refrence operator[](size_t index, Token &token) noexcept {
    auto size = token.slot->end - token.slot->begin;
    assert(index < size);
    return container[token.slot->begin + index];
  }

  refrence operator[](size_t index, Token &token) const noexcept {
    auto size = token.slot->end - token.slot->begin;
    assert(index < size);
    return container[token.slot->begin + index];
  }

  /// begin and end, using the Ringbuffers end and begin
  /// reverse??

private:
  template <typename U>
    requires std::is_convertible_v<U, T>
  bool try_enqueue_impl(Token &token, U &&item) {
    auto write = token.slot->producer.write_idx.load(std::memory_order_relaxed);
    auto size = token.slot->end - token.slot->begin;
    auto next_write =
        token.slot->begin + ((write - token.slot->begin + 1) & (size - 1));

    if (next_write == token.slot->consumer.local_read) {
      token.slot->consumer.local_read =
          token.slot->consumer.read_idx.load(std::memory_order_acquire);

      if (next_write == token.slot->consumer.local_read) {
        return false; /// full sub-queue
      }
    }

    container.write(write, std::forward<U>(item));
    token.slot->producer.write_idx.store(next_write, std::memory_order_release);

    return true;
  }

  template <typename U>
    requires std::is_convertible_v<U, T> &&
             (!std::is_const_v<std::remove_reference<U>>)
  bool try_dequeue_impl(Token &token, U &item) {
    auto read = token.slot->consumer.read_idx.load(std::memory_order_relaxed);

    if (read == token.slot->producer.local_write) {
      token.slot->producer.local_write = token.slot->producer.write_idx.load();

      if (read == token.slot->producer.local_write) {
        return false; /// empty sub-queue
      }
    }

    auto size = token.slot->end - token.slot->begin;
    auto next_read =
        token.slot->begin + ((read - token.slot->begin + 1) & (size - 1));

    item = container.read(read);
    token.slot->consumer.read_idx.store(next_read, std::memory_order_release);

    return true;
  }

  /// tell's how much space is beign taken up in said sub-queue
  /// Current solution is linear one O(N)
  size_t space_taken(Token &token) {
    size_t producer{
        token.slot->producer.write_idx.load(std::memory_order_acquire)};
    size_t consumer{
        token.slot->consumer.read_idx.load(std::memory_order_acquire)};

    size_t count{};

    auto size = token.slot->end - token.slot->begin;

    while (consumer != producer) {
      consumer =
          token.slot->begin + ((consumer - token.slot->begin + 1) & (size - 1));

      count++;
    }

    return count;
  }

  /// un-reg, do I need it????
  /// hint: doesnt look like it
  void UnRegister(size_t id) {
    assert(id >= 0 && id <= thread_count);
    slots[id].inUse = false;
    map.clear(id);
  }

  /// Needed for the constructors, and for those to come as the code developes
  void Initialization() {
    auto slice = N / thread_amount;
    for (auto i{0uz}; i < thread_amount; ++i) {
      auto start = i * slice;

      slots[i].begin = start;
      slots[i].end = start + slice;
      slots[i].ID = i;
      slots[i].consumer.local_read = start;
      slots[i].consumer.read_idx.store(start, std::memory_order_relaxed);
      slots[i].producer.local_write = start;
      slots[i].producer.write_idx.store(start, std::memory_order_relaxed);
    }
  }

  const size_t thread_amount{thread_count};

  std::mutex registration_lock{};

  std::array<ProducerSlot, thread_count> slots{};

  /// Bitmap, To keep track of whats active and not
  Bitmap map{};

  /// ringbuffer
  Container container{};
};
} // namespace v3

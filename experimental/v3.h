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
#include <algorithm>
#include <array>
#include <atomic> /// Needs C++11
#include <cassert>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <immintrin.h>
#include <iterator>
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

  friend void swap(Bitmap &lhs, Bitmap &rhs) noexcept {
    auto lhs_map = lhs.bits.load(std::memory_order_acquire);
    auto rhs_map = rhs.bits.load(std::memory_order_acquire);
    lhs.bits.store(rhs_map, std::memory_order_release);
    rhs.bits.store(lhs_map, std::memory_order_release);
  }

private:
  std::atomic<uint64_t> bits{}; /// gives us up to 64 threads to handle
};

struct /*alignas(64)*/ ConsumerState {
  size_t local_read{};
  std::atomic<size_t> read_idx{};

  friend void swap(ConsumerState &lhs, ConsumerState &rhs) noexcept {
    using std::swap;
    swap(lhs.local_read, rhs.local_read);

    auto temp = lhs.read_idx.load(std::memory_order_acquire);
    lhs.read_idx.store(rhs.read_idx.load(std::memory_order_acquire),
                       std::memory_order_release);
    rhs.read_idx.store(temp, std::memory_order_release);
  }
};

struct /*alignas(64)*/ ProducerState {
  size_t local_write{};            /// Most writes goes here
  std::atomic<size_t> write_idx{}; /// Which allows for fewer here

  friend void swap(ProducerState &lhs, ProducerState &rhs) noexcept {
    using std::swap;
    swap(lhs.local_write, rhs.local_write);

    auto temp = lhs.write_idx.load(std::memory_order_acquire);
    lhs.write_idx.store(rhs.write_idx.load(std::memory_order_acquire),
                        std::memory_order_release);
    rhs.write_idx.store(temp, std::memory_order_release);
  }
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

  friend void swap(ProducerSlot &lhs, ProducerSlot &rhs) noexcept {
    using std::swap;
    swap(lhs.begin, rhs.begin);
    swap(lhs.end, rhs.end);
    swap(lhs.ID, rhs.ID);
    swap(lhs.inUse, rhs.inUse);
    swap(lhs.consumer, rhs.consumer);
    swap(lhs.producer, rhs.producer);
  }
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

public:
  using value_type = T;
  using reference = T &;
  using pointer = T *;
  using Iterator = pointer;
  using const_iterator = const pointer;
  using reverse_iterator = std::reverse_iterator<Iterator>;
  using const_reverse_iterator = std::reverse_iterator<const Iterator>;

  RingBuffer() = default;
  RingBuffer(RingBuffer &&other) = delete;
  RingBuffer &operator=(RingBuffer &&other) = delete;
  RingBuffer(const RingBuffer &other) = delete;
  RingBuffer &operator=(const RingBuffer &other) = delete;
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

  friend void swap(RingBuffer &lhs, RingBuffer &rhs) noexcept {
    using std::swap;
    swap(lhs.container, rhs.container);
  }

  reference operator[](size_t index) { return container[index]; }
  reference operator[](size_t index) const { return container[index]; }

  Iterator begin() { return container.begin(); }
  Iterator end() { return container.end(); }

  const_iterator cbegin() const { return container.cbegin(); }
  const_iterator cend() const { return container.cend(); }

  reverse_iterator rbegin() { return container.rbegin(); }
  reverse_iterator rend() { return container.rend(); }

  const_reverse_iterator crbegin() { return container.crbegin; }
  const_reverse_iterator crend() { return container.crend(); }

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

/// We dont want to support move operations since it can easily lead to UB, does
/// more damage then good
template <typename T>
concept ValidContainer =
    !std::copyable<T> && requires(T container, T element, T type,
                                  std::size_t index, std::span<const T> other) {
      container.copy_elements(other);
      container.size();
      container.end();
      container.begin();
      container.cend();
      container.cbegin();
      container.rbegin();
      container.rend();
      container.crbegin();
      container.crend();
      container.read(index);
      container.write(index, element);
      { container[index] } -> std::same_as<typename T::reference>;
    };

template <typename T, size_t N, size_t thread_count, typename ValidContainer>
class MpscQueue {
  static_assert(thread_count <= 64 && thread_count > 0);
  static_assert((thread_count & (thread_count - 1)) == 0);
  static_assert((N & (N - 1)) == 0);

  using Token = ProducerToken<ValidContainer>;

public:
  using value_type = T;
  using pointer = T *;
  using refrence = T &;
  using Iterator = pointer;
  using const_Iterator = const Iterator;
  using reverse_iterator = std::reverse_iterator<Iterator>;
  using const_reverse_iterator = std::reverse_iterator<const Iterator>;

  MpscQueue() { Initialization(); }

  template <size_t M>
    requires(M < N / thread_count)
  MpscQueue(const T (&array)[M]) {
    Initialization();
    container.copy_elements(array);
  }

  MpscQueue(MpscQueue &&other) = delete;
  MpscQueue &operator=(MpscQueue &&other) = delete;
  MpscQueue(const MpscQueue &other) = delete;
  MpscQueue &operator=(const MpscQueue &other) = delete;

  ~MpscQueue() = default;

  void enqueue_from_container(std::span<const T> other_container,
                              const Token &token) {
    assert(other_container.size() < N / thread_amount);
    for (auto elememt : other_container) {
      enqueue(elememt, token);
    }
  }

  template <typename U> void enqueue(U &&item, const Token &token) {
    assert(!is_full(token));
    try_enqueue_impl(token, std::forward<U>(item));
  }

  template <typename U> bool try_enqueue(U &&item, const Token &token) {
    return try_enqueue_impl(token, std::forward<U>(item));
  }

  template <typename U> void dequeue(U &item, const Token &token) {
    assert(!is_empty(token));
    try_dequeue_impl(token, item);
  }

  template <typename U> bool try_dequeue(U &item, const Token &token) {
    return try_dequeue_impl(token, item);
  }

  /// batch enqueue
  /// try version has runtime checks, non-try has assertion and clear commented
  /// expectation
  template <typename... U>
  void batch_enqueue(const Token &token, U &&...items) {
    assert(sizeof...(U) <= block_size(token) - space_taken(token) - 1);
    (try_enqueue_impl(token, std::forward<U>(items)), ...);
  }

  template <typename... U>
  bool try_batch_enqueue(const Token &token, U &&...items) {
    if (sizeof...(U) <= block_size(token) - space_taken(token) - 1) {
      return (try_enqueue_impl(token, std::forward<U>(items)), ...);
    }

    return false;
  }

  template <typename... U> void batch_dequeue(const Token &token, U &...items) {
    assert(sizeof...(U) <= space_taken(token));
    (try_dequeue_impl(token, items), ...);
  }

  template <typename... U>
  bool try_batch_dequeue(const Token &token, U &...items) {
    if (sizeof...(U) <= space_taken(token)) {
      (try_dequeue_impl(token, items), ...);

      return true;
    }

    return false;
  }

  /// TODO: Optimize this, i.e use the locals
  bool is_full(const Token &token) {
    auto write = token.slot->producer.write_idx.load(std::memory_order_acquire);
    auto read = token.slot->consumer.read_idx.load(std::memory_order_acquire);

    auto size = token.slot->end - token.slot->begin;

    auto next_write =
        token.slot->begin + ((write - token.slot->begin + 1) & (size - 1));

    return next_write == read;
  }

  bool is_empty(const Token &token) {
    return token.slot->consumer.read_idx.load(std::memory_order_acquire) ==
           token.slot->producer.write_idx.load(std::memory_order_acquire);
  }

  constexpr size_t size() const noexcept { return container.size(); }

  constexpr size_t block_size(const Token &token) const {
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

  /// NOTE: Same amount of thread count
  /// Has to have the same size, type and thread amount, thats implied by the
  /// MpscQueue (lhs, rhs) as arguments
  friend void swap(MpscQueue &lhs, MpscQueue &rhs) noexcept {
    using std::swap;
    swap(lhs.container, rhs.container);
    swap(lhs.map, rhs.map);
    swap(lhs.slots, rhs.slots);
  }

  refrence operator[](size_t index, const Token &token) noexcept {
    auto size = token.slot->end - token.slot->begin;
    assert(index < size);
    return container[token.slot->begin + index];
  }

  refrence operator[](size_t index, const Token &token) const noexcept {
    auto size = token.slot->end - token.slot->begin;
    assert(index < size);
    return container[token.slot->begin + index];
  }

  /// NOTE: Have to be very carefull when using these
  Iterator begin(const Token &token) {
    return container.begin() + token.slot->begin;
  }

  Iterator end(const Token &token) {
    return container.begin() + token.slot->end;
  }

  const_Iterator cbegin(const Token &token) const { return begin(token); }
  const_Iterator cend(const Token &token) const { return end(token); }

  reverse_iterator rbegin(const Token &token) {
    return reverse_iterator(end(token));
  }
  reverse_iterator rend(const Token &token) {
    return reverse_iterator(begin(token));
  }

  const_reverse_iterator crbegin(const Token &token) const {
    return const_reverse_iterator(cend(token));
  }
  const_reverse_iterator crend(const Token &token) const {
    return const_reverse_iterator(cbegin(token));
  }

private:
  template <typename U>
    requires std::is_convertible_v<U, T>
  bool try_enqueue_impl(const Token &token, U &&item) {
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
  bool try_dequeue_impl(const Token &token, U &item) {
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
  size_t space_taken(const Token &token) {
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
  ValidContainer container{};
};
} // namespace v3

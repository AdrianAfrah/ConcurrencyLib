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
#include <new>
#include <span>
#include <type_traits>

#if defined(__clang__)
  #define INLINE __attribute__((always_inline))
#elif defined(__GNUC__)
  #define INLINE __attribute__((always_inline))
#elif defined(_MSC_VER)
  #define INLINE __forceinline
#endif

#ifdef __cpp_lib_hardware_interference_size
using std::hardware_destructive_interference_size;
#else
constexpr std::size_t hardhardware_destructive_interference_size = 64;
#endif

namespace Utils {

template <typename T, size_t N> class RingBuffer;

template <typename T, size_t N, size_t thread_count = 1,
          typename Container = RingBuffer<T, N>>
class ConcurrentContainer;

class Bitmap {

public:
  ///@name Constructor
  ///@{

  /// Default constructor for the Bitmap
  Bitmap() = default;

  ///@}

  /// Non copyable to remove the issue of duplication

  ///@name Copy and Move operations
  ///@{
  Bitmap(Bitmap &other) = delete;

  Bitmap &operator=(Bitmap &other) = delete;

  Bitmap(const Bitmap &other) = delete;

  Bitmap &operator=(const Bitmap &other) = delete;
  ///@}

  ///@name Destructor
  ///@{
  /// Set to default
  ~Bitmap() = default;
  ///@}

  ///@name Member functions
  ///@{

  /// Flips the bit to signal the "spot" as taken using bit shift operation. The
  /// ID cannot be more/equal to 64 and it cannot be less than 0.
  void set(size_t ID) {
    assert(ID < 64 && ID >= 0);
    bits.fetch_or((1ULL << ID), std::memory_order_acq_rel);
  }

  /// Clears the "spot" the bit was flipped on, same goes here. ID cannot be
  /// more/equal to 64 and cannot be less than 0.
  void clear(size_t ID) {
    assert(ID < 64 && ID >= 0);
    bits.fetch_and(~(1ULL << ID), std::memory_order_acq_rel);
  }

  /// Allows for the Concurrent queue to be moved, not intened to be used as a
  /// function for Bitmap. But it is to provide the option for the concurrent
  /// queue to be moved around.
  friend void swap(Bitmap &lhs, Bitmap &rhs) noexcept {
    auto lhs_map = lhs.bits.load(std::memory_order_acquire);
    auto rhs_map = rhs.bits.load(std::memory_order_acquire);
    lhs.bits.store(rhs_map, std::memory_order_release);
    rhs.bits.store(lhs_map, std::memory_order_release);
  }
  ///@}

private:
  std::atomic<uint64_t> bits{}; /// gives us up to 64 threads to handle
};

struct alignas(hardware_destructive_interference_size) ConsumerState {
  size_t local_read{};
  alignas(
      hardware_destructive_interference_size) std::atomic<size_t> read_idx{};

  friend void swap(ConsumerState &lhs, ConsumerState &rhs) noexcept {
    using std::swap;
    swap(lhs.local_read, rhs.local_read);

    auto temp = lhs.read_idx.load(std::memory_order_acquire);
    lhs.read_idx.store(rhs.read_idx.load(std::memory_order_acquire),
                       std::memory_order_release);
    rhs.read_idx.store(temp, std::memory_order_release);
  }
};

struct alignas(hardware_destructive_interference_size) ProducerState {
  size_t local_write{}; /// Most writes goes here
  alignas(hardware_destructive_interference_size)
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
struct alignas(hardware_destructive_interference_size) ProducerSlot {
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

  ~ProducerToken() = default;
};

/// The actual storage that holds the data, it handles the writning and
/// reading. The wrap-around which is based on a power of two is also the
/// RingBuffers responsibility
template <typename T, size_t N> class RingBuffer {

public:
  using value_type = T;
  using reference = T &;
  using pointer = T *;
  using Iterator = pointer;
  using const_iterator = const pointer;
  using reverse_iterator = std::reverse_iterator<Iterator>;
  using const_reverse_iterator = std::reverse_iterator<const Iterator>;

  ///@name Constructor
  ///@{

  /// Constructor set to default
  RingBuffer() = default;
  ///@}

  ///@name Copy and Move operations
  /// Copying and moving are disabled to preserve the ring buffer's invariants.
  ///@{
  RingBuffer(RingBuffer &&other) = delete;

  RingBuffer &operator=(RingBuffer &&other) = delete;

  RingBuffer(const RingBuffer &other) = delete;

  RingBuffer &operator=(const RingBuffer &other) = delete;
  ///@}
  ///@name Destructor
  ///@{

  /// Destructor set to default
  ~RingBuffer() = default;
  ///@}
  ///@name Main member functions

  /// Write operation where index needs to be less than size (N) and more than
  /// or equal to zero. The value category is preserved as the underlying
  /// function utilizes perfect forwarding.
  template <typename U> bool write(size_t index, U &&elememt) {
    return do_write(index, elememt);
  }

  /// Read operation where index has to be less than size (N) and more than or
  /// equal to zero.
  T &read(size_t index) { return do_read(index); }

  /// Size function that returns the size of the container.
  constexpr size_t size() const noexcept { return container.size(); }

  /// Can take in any other container type and copy over the elemnts to this
  /// RingBuffer. The size of the "other container" has to be less than or equal
  /// to the size of the RingBuffer.
  void copy_elements(std::span<const T> other_container) {
    assert(other_container.size() <= N);
    for (auto i{0uz}; i < other_container.size(); ++i) {
      container[i] = other_container[i];
    }
  }

  /// Function that allows for the buffer (the data inside) to be transfered,
  /// even though move operations are deleted.
  friend void swap(RingBuffer &lhs, RingBuffer &rhs) noexcept {
    using std::swap;
    swap(lhs.container, rhs.container);
  }
  ///@}

  ///@name Element access and iterators
  ///@{

  /// Indexing operator.
  reference operator[](size_t index) { return container[index]; }

  /// Const version of Indexing operator.
  reference operator[](size_t index) const { return container[index]; }

  /// Begin function, returns the start iterator of the container.
  Iterator begin() { return container.begin(); }

  /// End function, returns the end of the container, one past the end.
  Iterator end() { return container.end(); }

  /// Const version of begin() function.
  const_iterator cbegin() const { return container.cbegin(); }

  /// Const version of cend() function.
  const_iterator cend() const { return container.cend(); }

  /// Returns the end of the container.
  reverse_iterator rbegin() { return container.rbegin(); }

  /// Returns the begining of the container.
  reverse_iterator rend() { return container.rend(); }

  /// (Const) Returns the end of the container
  const_reverse_iterator crbegin() { return container.crbegin; }

  /// (Const) Returns the beginnig of the container
  const_reverse_iterator crend() { return container.crend(); }
  ///@}
private:
  /// The underlying function for the public write API.
  template <typename U> bool do_write(size_t index, U &&elememt) {
    assert(index < N);
    assert(index >= 0);
    container[index] = std::forward<T>(elememt);
    return true;
  }

  /// The underlying function for the public read API.
  T &do_read(size_t index) {
    assert(index < N);
    assert(index >= 0);
    return container[index];
  }

  /// Underlying container
  std::array<T, N> container;
};

/// We dont want to support move operations since it can easily lead to UB,
/// does more damage then good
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
class ConcurrentContainer {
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

  ///@name Constructors
  ///@{

  /// Default Constructor that initializes the container so that each section is
  /// correclty divided for usage.
  ConcurrentContainer() { Initialization(); }

  /// C-style constructor that allows for the queue to be initialized as a
  /// regular C-style array. The size of the array cannot be be more than the
  /// Container size divided by the thread amount.
  template <size_t M>
    requires(M < N / thread_count)
  ConcurrentContainer(const T (&array)[M]) {
    Initialization();
    container.copy_elements(array);
  }
  ///@}
  ///@name Copy and Move operations
  /// All move and copy operations have been deleted, these can easily lead to
  /// unwanted results. Hence the reason for them being deleted.
  ///@}

  ConcurrentContainer(ConcurrentContainer &&other) = delete;

  ConcurrentContainer &operator=(ConcurrentContainer &&other) = delete;

  ConcurrentContainer(const ConcurrentContainer &other) = delete;

  ConcurrentContainer &operator=(const ConcurrentContainer &other) = delete;
  ///@}
  ///@name Destructor
  ///@}

  /// Defaulted destructor.
  ~ConcurrentContainer() = default;
  ///@}
  ///@name Core Operations
  ///@{

  /// Enqueue operation that can take in any other container and "transfer" the
  /// elements over. The other container has to be less than the size of the
  /// Concurrent queue (i.e N) divided by the thread amount. And the Concurrent
  /// cannot be full.
  void enqueue_from_container(std::span<const T> other_container,
                              const Token &token) {
    assert(other_container.size() < N / thread_amount);
    for (auto elememt : other_container) {
      enqueue(elememt, token);
    }
  }

  /// Enqueue operation that needs item and token to know what to enqueue and
  /// where to enqueue it. Concurrent cannot be full when this function is
  /// called.
  template <typename U> INLINE void enqueue(U &&item, const Token &token) {
    assert(!is_full(token));
    try_enqueue_impl(token, std::forward<U>(item));
  }

  /// Try Enqueue operation that needs item and token to know what to enqueue
  /// and where to enqueue it. Preservs the value category of argument through
  /// perfect forwarding. Returns true if enqueue was a succes and false when it
  /// fails.
  template <typename U> INLINE bool try_enqueue(U &&item, const Token &token) {
    return try_enqueue_impl(token, std::forward<U>(item));
  }

  /// Dequeue operation that needs item to know what to put the data into and
  /// token to know from where this data should come from. The Concurrent Queue
  /// cannot be empty.
  template <typename U> INLINE void dequeue(U &item, const Token &token) {
    assert(!is_empty(token));
    try_dequeue_impl(token, item);
  }

  /// Dequeue operation that needs item to know what to put the data into and
  /// token to know from where this data should come from. Returns true when
  /// dequeue succeds and false if it fails.
  template <typename U> INLINE bool try_dequeue(U &item, const Token &token) {
    return try_dequeue_impl(token, item);
  }

  /// Batch enqueue, takes in any amount of arguments. But the amount of
  /// arguments cannot be more then the sub-queue it's enqueueing into.
  template <typename... U>
  INLINE void batch_enqueue(const Token &token, U &&...items) {
    assert(sizeof...(U) <= block_size(token) - space_taken(token) - 1);
    (try_enqueue_impl(token, std::forward<U>(items)), ...);
  }

  /// Batch enqueue, takes in any amount of arguments. But the amount of
  /// arguments cannot be more then the sub-queue it's enqueueing into.
  /// Returns true when batch_enqueue was a succes and false if it was a
  /// failure.
  template <typename... U>
  INLINE bool try_batch_enqueue(const Token &token, U &&...items) {
    if (sizeof...(U) <= block_size(token) - space_taken(token) - 1) {
      return (try_enqueue_impl(token, std::forward<U>(items)), ...);
    }

    return false;
  }

  /// Batch dequeue, takes in any amount of arguments to dequeue data into and a
  /// token to know from where to dequeue. Cannot dequeue more elemnts then
  /// there is data inside the container.
  template <typename... U>
  INLINE void batch_dequeue(const Token &token, U &...items) {
    assert(sizeof...(U) <= space_taken(token));
    (try_dequeue_impl(token, items), ...);
  }

  /// Batch dequeue, takes in any amount of arguments to dequeue data into and a
  /// token to know from where to dequeue. Cannot dequeue more elemnts then
  /// there is data inside the container.
  /// Returns true on succesful batch dequeue operation and false when it fails.
  template <typename... U>
  INLINE bool try_batch_dequeue(const Token &token, U &...items) {
    if (sizeof...(U) <= space_taken(token)) {
      (try_dequeue_impl(token, items), ...);

      return true;
    }

    return false;
  }
  ///@}
  /// @name Member functions
  /// @{

  /// Utlilzes token to determine if said sub-queue of token is full or not.
  /// Returns true when it's full and false when it's not. Important remember
  /// that the last spot is not used intentionally.
  bool is_full(const Token &token) {
    auto write = token.slot->producer.write_idx.load(std::memory_order_acquire);
    auto read = token.slot->consumer.read_idx.load(std::memory_order_acquire);

    auto size = token.slot->end - token.slot->begin;

    auto next_write =
        token.slot->begin + ((write - token.slot->begin + 1) & (size - 1));

    return next_write == read;
  }

  /// Checks if sub-queue is empty or not through the token, returns true if
  /// empty and false if not empty.
  bool is_empty(const Token &token) {
    return token.slot->consumer.read_idx.load(std::memory_order_acquire) ==
           token.slot->producer.write_idx.load(std::memory_order_acquire);
  }

  /// Returns the size of the entire container.
  constexpr size_t size() const noexcept { return container.size(); }

  /// Returns the size of the sub-queue found through the token.
  constexpr size_t block_size(const Token &token) const {
    auto begin = token.slot->begin;
    auto end = token.slot->end;
    return end - begin;
  }

  /// Register, needs to be thread-safe since multiple threads might call it.
  /// Returns heavy error if the return value is not used, since there is no
  /// point to not use the returned token, it's essential for the Queue.
  /// You can call registerBlock mulitple times for the same sub-queue, the
  /// underlying pointers (slot and queue) will point to the same addresses. But
  /// then the user is responsible for correctness, the tokens themselvs ensure
  /// no type of thead safety.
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

  /// Has to be a exact match for making the swap possible.
  /// Has to have the same size, type and thread amount, thats implied by the
  /// ConcurrentContainer (lhs, rhs) as arguments
  friend void swap(ConcurrentContainer &lhs,
                   ConcurrentContainer &rhs) noexcept {
    using std::swap;
    swap(lhs.container, rhs.container);
    swap(lhs.map, rhs.map);
    swap(lhs.slots, rhs.slots);
  }

  ///@}
  ///@name Element access and iterators
  ///@{

  /// Index operator for queue, needs token to know which sub-queue it's in.
  /// index cannot be more or equal to the size of the Queue.
  refrence operator[](size_t index, const Token &token) noexcept {
    auto size = token.slot->end - token.slot->begin;
    assert(index < size);
    return container[token.slot->begin + index];
  }

  /// (Const) Index operator for queue, needs token to know which sub-queue it's
  /// in. index cannot be more or equal to the size of the Queue.
  refrence operator[](size_t index, const Token &token) const noexcept {
    auto size = token.slot->end - token.slot->begin;
    assert(index < size);
    return container[token.slot->begin + index];
  }

  /// Returns begin iterator for sub-queue.
  Iterator begin(const Token &token) {
    return container.begin() + token.slot->begin;
  }

  /// Returns end iterator for sub-queue.
  Iterator end(const Token &token) {
    return container.begin() + token.slot->end;
  }

  /// (Const) Returns begin iterator for sub-queue.
  const_Iterator cbegin(const Token &token) const { return begin(token); }

  /// (Const) Returns end iterator for sub-queue.
  const_Iterator cend(const Token &token) const { return end(token); }

  /// Returns end iterator for sub-queue.
  reverse_iterator rbegin(const Token &token) {
    return reverse_iterator(end(token));
  }

  /// Returns begin iterator for sub-queue.
  reverse_iterator rend(const Token &token) {
    return reverse_iterator(begin(token));
  }

  /// (Const) Returns end iterator for sub-queue.
  const_reverse_iterator crbegin(const Token &token) const {
    return const_reverse_iterator(cend(token));
  }

  /// (Const) Returns begin iterator for sub-queue.
  const_reverse_iterator crend(const Token &token) const {
    return const_reverse_iterator(cbegin(token));
  }
  ///@}

private:
  /// Underlying implementation for public enqueue API's, even for batch
  /// operation. Standard algorithm for checking where to write the data, but
  /// within the sub-queue of the token.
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

  /// Underlying implementation for public dequeue API's, even for batch
  /// operation.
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

  /// The thread amount that's user given or one by default
  const size_t thread_amount{thread_count};

  /// Lock used for Registering threads
  std::mutex registration_lock{};

  /// Slot array
  std::array<ProducerSlot, thread_count> slots{};

  /// Bitmap, To keep track of whats active and not
  Bitmap map{};

  /// Ringbuffer
  ValidContainer container{};
};
} // namespace Utils

# Overview
A high performant, cross platform concurrency library. It's a statically configurable providing specialized queue infrastructure, designed for low-latency workloads.

The data-structure can be thought of as a Organized container for data needed to be processed. The idea of the design was to give freedom to the user (you). Even the choice on which algorithm to use when the data-structure is used as a Mpmc-queue (any type of multi-producer/consumer) has been left in the hands of the user. 

The implementation is meant to be effective but yet remain flexible. 

# Features 
So the main feature was the fact of how flexible but yet ease of use this design provided, and of course the performance. This freedom gives users the opportunity to for example prioritize a specific part of the sub-queue (If implemented as a Mpscq). 

But it does not stop there, you could also implement it as a Mpmcq, and then also there have some threads (parts of the queue) that's prioritized. These we're just a few examples of what could be done, there are many more use cases for this data-structure. 

The data-structure also allows for index accessing (which should be done carefully), and it's implemented so that you don't need to think about where the token is placed to access the correct index. Just treat the index accessing as you would with any other array, just be aware of the fact that the very last slot in said token is not used. 

And the reason for that is the fact that the queue is implemented using a power of two, this is to gain performance (not using modulo). 

# Usage 
You might wonder, well how do I go about using this magical structure? It's very, very simple. I'll lay it out in a fool proof 2 step process then some code examples below. 

STEP'S
  1. Decide the size (must be power of two!!) and also the amount of threads (which then divides the container by that amount).
  2. Create a token to access said block, the token must be used to pop, push, get the size and almost any other function.

# Good to know
The data structure is templated and requiers AT LEAST two arguments, those are the type (T) and the size (N). The thread_count is defaulted to 1 and the underlying container is defaulted to the pre-implemented RingBuffer. 

So if you want you could play around with these but the size has to be a power of two, thread count cannot be more than 64 and container has to have some functionality implemented to pass as a "Valid Container".

# Code Examples
```cpp
#include "Mpscq.h"

int main(){
  Utils::MpscQueue<int, 16> Queue{};
  auto token = Queue.registerBlock();

  for (int i{}; i < 10; ++i) {
    Queue.try_enqueue(i, token);
  }

  int temp{};
  for(int i{}; i < 10; ++i){
    Queue.try_dequeue(temp, token);
  }

  return 0;
}
```

Now to the interesting part of trying index-access. For that we need two things, the first is the index we want to "get into" (as with any other data-structure such as array,vector etc). The second thing is the token, which tell's us which sub-queue to work in. The following code shown down below should help with getting the gist of it. 

```cpp
#include "Mpscq.h"

int main(){
  Utils::MpscQueue<int, 16> Queue{};
  auto token = Queue.registerBlock();

  /// look at test file for inspo

  return 0;
}
```

# Perfomance and optimization 

Here are the meassuremnts taken from the Concurrent_queue_gbm.cpp benchmark BEFORE any initial optimization. So this result is based soley on the design chosen from start. Before going any deeper it's worth mentioning that cpus are not pinned in this benchmark (but they are in Latency_gbm.cpp) and also that the comparison to Moody-camel is not really fair since it's only a MpscQueue. But none the less here are the results: 


Running ./build/benchmarks/benchmark_exe
Run on (4 X 3100 MHz CPU s)
CPU Caches:
  L1 Data 32 KiB (x2)
  L1 Instruction 32 KiB (x2)
  L2 Unified 256 KiB (x2)
  L3 Unified 3072 KiB (x1)
Load Average: 0.45, 0.44, 0.38
***WARNING*** CPU scaling is enabled, the benchmark real time measurements may be noisy and will incur extra overhead.
---------------------------------------------------------------------------------------
Benchmark                                             Time             CPU   Iterations
---------------------------------------------------------------------------------------
Queue_2kb/Queue_2kb_BM/threads:1                   6.81 ns         6.81 ns    100971995
Folly_Queue_2kb/Folly_Queue_2kb_BM/threads:1       2.64 ns         2.63 ns    263364526
Moody_Queue/Moody_Queue_BM/threads:1               37.2 ns         37.2 ns     18700810

We can see that's it still far off from folly's implementation, before going any further a (pre-optimized) flame-graph will be given here down below. 

The first one is only for cycles: 

<img width="1200" height="534" alt="Screenshot 2026-11-16 at 19-05-38" src="https://github.com/user-attachments/assets/068ef778-5015-4bc7-83c4-29da3a0fbaf6" />


This one is for the cache-misses:

<img width="1200" height="534" alt="Screenshot 2026-11-16 at 19-27-41" src="https://github.com/user-attachments/assets/2a801ce8-f5bf-44a7-8d98-ecc5081c8668" />


When going a little further we see that the enqueue was a bottleneck, it made up for one fifth of the time.

<img width="1200" height="534" alt="Screenshot 2026-11-16 at 19-22-46" src="https://github.com/user-attachments/assets/b1e12dd2-1150-4ec6-998f-509cd52d7c4c" />


With perf annotate the following was discovered, writing into the queue was the bottleneck, more specifically in the Ring-Buffer which is the container: 

 → call    benchmark::State::StartKeepRunning()                                                                                                                            ▒
        │    if (BENCHMARK_BUILTIN_EXPECT(cached_ != 0, true)) return true;                                                                                                            ▒
        │      test    %rbx,%rbx                                                                                                                                                       ▒
        │    ↑ je      1e                                                                                                                                                              ▒
        │      mov     %rbx,%r13                                                                                                                                                       ▒
        │    auto size = token.slot->end - token.slot->begin;                                                                                                                          ▒
        │    auto next_write =                                                                                                                                                         ▒
        │    token.slot->begin + ((write - token.slot->begin + 1) & (size - 1));                                                                                                       ▒
        │                                                                                                                                                                              ◆
        │    if (next_write == token.slot->consumer.local_read) {                                                                                                                      ▒
        │    token.slot->consumer.local_read =                                                                                                                                         ▒
        │      mov     $0x1,%ebp                                                                                                                                                       ▒
        │    ↓ jmp     64                                                                                                                                                              ▒
        │      xchg    %ax,%ax                                                                                                                                                         ▒
        │    assert(index >= 0);                                                                                                                                                       ▒
  65.51 │50:   mov     %r9d,0x108(%r8,%rsi,4)                                                                                                                                          ▒
        │    = __m & __memory_order_mask;      


Here is perf c2c used to find deeper cache related issues.




# Prerequisits
- CMAKE 3.20
- C++23

# Installation 
- CMAKE
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DCMAKE_EXPORT_COMPILE_COMMANDS=On -DBUILD_TESTS=On -DBUILD_BENCHMARKS=On
cmake --build build

If you only want the queue and nothing else, then:
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DCMAKE_COMPILE_COMMAND_JSON=On 
will suffice

You can also use FetchContent if you want

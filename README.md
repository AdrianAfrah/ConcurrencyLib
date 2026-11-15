# Overview
A high performant, cross platform multiple-producer-single-consumer queue. This is what the MAIN use case is, but the use case for the data-structure can be much more than just a simple Mpsc-queue. The design of the structure makes it possible to use the data-structure as a single producer queue as well. 

The data-structure can be thought of as a Organized container for data needed to be processed. The idea of the design was to give freedom to the user (you). Even the choice on which algorithm to use when the data-structure is used as a Mpsc-queue has been left in the hands of the user.

The implementation is meant to be effective but yet remain flexible. 

# Features 
So the main feature was the fact of how flexible but yet ease of use this design provided, and of course the performance. This freedom gives users the opportunity to for example prioritize a specific part of the queue (If implemented as a Mpscq). 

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

We can see that's it still far off from follys implementation, before goign any furhter a (pre-optimized) flame-graph will be given here down below. 

The first one is only for cycles: 


This one is for the cache-misses:


Here is the benchmark using perf c2c to find any cache related problems, since they are common. 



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

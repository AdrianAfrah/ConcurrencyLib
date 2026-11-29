# Overview
A high performant, concurrency library. It's statically configurable providing specialized queue infrastructure, designed for low-latency workloads.

The data-structure can be thought of as a Organized container for data needed to be processed. The idea of the design was to give freedom to the user (you). Even the choice on which algorithm to use when the data-structure is used as a Mpmc-queue (any type of multi-producer/consumer) has been left in the hands of the user. 

The implementation is meant to be effective but yet remain flexible. 

Supported platforms (Working on windows...)
- Linux
- Unix

Supported compilers 
- GCC 
- Clang 

# Features 
So the main feature was the fact of how flexible but yet ease of use this design provided, and of course the performance. This freedom gives users the opportunity to for example prioritize a specific part of the sub-queue (If implemented as a Mpscq). 

But it does not stop there, you could also implement it as a Mpmcq, and then also there have some threads (parts of the queue) that's prioritized. These we're just a few examples of what could be done, there are many more use cases for this data-structure. 

The data-structure also allows for index accessing (which should be done carefully), and it's implemented so that you don't need to think about where the token is placed to access the correct index. Just treat the index accessing as you would with any other array, just be aware of the fact that the very last slot in said token is not used. 

And the reason for that is the fact that the queue is implemented using a power of two, this is to gain performance (not using modulo). 

The tokens do not guarantee thread safety, they are just a tool for threads to "know" which part of the sub-queue they are supposed to work in. 
When using multi-producer/consumer you (the user) is responsible for safety.

# Usage 

STEP'S
  1. Decide the size (must be power of two!!) and also the amount of threads (which then divides the container by that amount).
  2. Create a token to access said block, the token must be used to pop, push, get the size and almost any other function.

# Good to know
The data structure is templated and requiers AT LEAST two arguments, those are the type (T) and the size (N). The thread_count is defaulted to 1 and the underlying container is defaulted to the pre-implemented RingBuffer. 

So if you want you could play around with these but the size has to be a power of two, thread count cannot be more than 64 and container has to have some functionality implemented to pass as a "Valid Container".

# Code Examples
```cpp
#include "ConcurrentContainer.h"

int main(){
  Utils::ConcurrentContainer<int, 16> Queue{};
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
#include "ConcurrentContainer.h"

int main(){
  Utils::ConcurrentContainer<int, 16> Queue{};
  auto token = Queue.registerBlock();

  int val = Queue[0, token];

  return 0;
}
```

# Performance

Google benchmark results are compared to folly (facebook) and MoodyCamel. For further information go to the docs folder, a much more detailed explanation is given there. 


# Prerequisits
- CMAKE 3.20
- C++23

# Installation 
Tracy is purely optional (so is the benchmark and test), you can add the flag and turn it on. 

- CMAKE

cmake -S . -B build -DCMAKE_BUILD_TYPE=RelWithDebInfo -DCMAKE_EXPORT_COMPILE_COMMANDS=On -DBUILD_TESTS=On -DBUILD_BENCHMARKS=On -DTRACY_ENABLE=On

cmake --build build

If you only want the queue and nothing else, then:

cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DCMAKE_COMPILE_COMMAND_JSON=On 

# Performance and Optimizations 

Here are the measurements taken from the Concurrent_queue_gbm.cpp benchmark BEFORE any initial optimization. So this result is based solely on the design chosen from start. Before going any deeper it's worth mentioning that cpus are not pinned in this benchmark (but they are in Latency_gbm.cpp) and also that the comparison to Moody-camel is not really fair since it's only a MpscQueue. But none the less here are the results: 

<pre>
Running ./build/benchmarks/benchmark_exe
Run on (4 X 3100 MHz CPU s)
CPU Caches:
  L1 Data 32 KiB (x2)
  L1 Instruction 32 KiB (x2)
  L2 Unified 256 KiB (x2)
  L3 Unified 3072 KiB (x1)
Load Average: 0.45, 0.44, 0.38
WARNING CPU scaling is enabled, the benchmark real time measurements may be noisy and will incur extra overhead.
---------------------------------------------------------------------------------------
Benchmark                                             Time             CPU   Iterations
---------------------------------------------------------------------------------------
Queue_2kb/Queue_2kb_BM/threads:1                   6.81 ns         6.81 ns    100971995
Folly_Queue_2kb/Folly_Queue_2kb_BM/threads:1       2.64 ns         2.63 ns    263364526
Moody_Queue/Moody_Queue_BM/threads:1               37.2 ns         37.2 ns     18700810
</pre>

We can see that's it still far off from folly's implementation, before going any further a (pre-optimized) flame-graph will be given here down below. 

The first one is only for cycles: 

<img width="1200" height="534" alt="Screenshot 2026-11-16 at 19-05-38" src="https://github.com/user-attachments/assets/068ef778-5015-4bc7-83c4-29da3a0fbaf6" />




This one is for the cache-misses:

<img width="1200" height="534" alt="Screenshot 2026-11-16 at 19-27-41" src="https://github.com/user-attachments/assets/2a801ce8-f5bf-44a7-8d98-ecc5081c8668" />




When going a little further we see that the enqueue was a bottleneck. 

<img width="1200" height="534" alt="Screenshot 2026-11-16 at 19-22-46" src="https://github.com/user-attachments/assets/b1e12dd2-1150-4ec6-998f-509cd52d7c4c" />




With perf annotate the following was discovered, writing into the queue was the bottleneck, more specifically in the Ring-Buffer which is the underlying container: 

65.51 │50:   mov     %r9d,0x108(%r8,%rsi,4)                                                                                                                                       



If you want to see the perf c2c results refer to the Images folder and look for Initial_perfc2c_measurement and Initial_deepdive_into_cacheLine. These revealed a cache-coherence issue that was impacting performance. 

The first measurment revealed that a cache line had a hitm of 56.70%. After some investigation I found that it was the ProducerSlot object (meta data) that was causing contention. It was the ConsumerState and ProducerState that had members that resided within the same cacheline and caused contention. The fix was simply to just split them into there own seperate cache lines. Which resulted the following for the benchmark:

<pre>
Running ./build/benchmarks/benchmark_exe
Run on (4 X 3100 MHz CPU s)
CPU Caches:
  L1 Data 32 KiB (x2)
  L1 Instruction 32 KiB (x2)
  L2 Unified 256 KiB (x2)
  L3 Unified 3072 KiB (x1)
Load Average: 1.11, 1.01, 0.89
WARNING CPU scaling is enabled, the benchmark real time measurements may be noisy and will incur extra overhead.
---------------------------------------------------------------------------------------
Benchmark                                             Time             CPU   Iterations
---------------------------------------------------------------------------------------
Queue_2kb/Queue_2kb_BM/threads:1                   2.59 ns         2.59 ns    274466631
Folly_Queue_2kb/Folly_Queue_2kb_BM/threads:1       2.57 ns         2.57 ns    271623790
Moody_Queue/Moody_Queue_BM/threads:1               38.4 ns         38.4 ns     18169723
</pre>

Of course relying on google benchmarks results with unpinned threads are not to reliable, so below resides a google benchmark test with pinned threads an intrinsics that only measure the latency of the enqueue operation (look in Latency_gbm.cpp).

<pre>
Running ./build/benchmarks/Latency_exe
Run on (4 X 3100 MHz CPU s)
CPU Caches:
  L1 Data 32 KiB (x2)
  L1 Instruction 32 KiB (x2)
  L2 Unified 256 KiB (x2)
  L3 Unified 3072 KiB (x1)
Load Average: 0.35, 0.60, 0.76
WARNING CPU scaling is enabled, the benchmark real time measurements may be noisy and will incur extra overhead.
-------------------------------------------------------------------
Benchmark                         Time             CPU   Iterations
-------------------------------------------------------------------
CONCURRENTCONTAINER/CONCURRENTCONTAINER_BM/threads:1       47.5 ns         47.5 ns     13369597
FOLLY/FOLLY_BM/threads:1                                   49.3 ns         49.3 ns     11712519
</pre>

To see the histogram refer to the images folder and look for the hdr_comparison.png, which is results gathered from Latency_gbm.cpp. It's worth mentioning that the gathered data is clock-cycles. So to make it readable log scale has been used (on both the x and y-axis) since a cleaner graph is generated. 


add_executable(benchmark_exe ConcurrentQueue_gbm.cpp)

add_compile_options(
  -Wall
  -Wextra
  -Wconversion
  -O3
  -march=native
)

# Google Benchmark
include(FetchContent)

FetchContent_Declare(
    googlebenchmark
    URL https://github.com/google/benchmark/archive/refs/tags/v1.9.1.zip
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE
)

set(BENCHMARK_ENABLE_TESTING OFF CACHE BOOL "" FORCE)

FetchContent_MakeAvailable(googlebenchmark)

# moodycamel ConcurrentQueue
FetchContent_Declare(
    concurrentqueue
    URL https://github.com/cameron314/concurrentqueue/archive/refs/tags/v1.0.5.zip
)

# dakingffo ConcurrentQueue
FetchContent_Declare(
    mpsc_queue
    GIT_REPOSITORY https://github.com/dakingffo/MPSC_queue.git
)

# Disabled follys tests
set(BUILD_TESTS OFF)
set(BUILD_BENCHMARKS OFF)

#follys queue
FetchContent_Declare(
  folly
  GIT_REPOSITORY https://github.com/facebook/folly.git
  GIT_TAG main
)

FetchContent_MakeAvailable(mpsc_queue concurrentqueue folly)

FetchContent_GetProperties(mpsc_queue)
FetchContent_GetProperties(concurrentqueue)

target_include_directories(benchmark_exe PRIVATE
    ${mpsc_queue_SOURCE_DIR}
    ${concurrentqueue_SOURCE_DIR}
)

target_link_libraries(benchmark_exe PRIVATE
MPSC_exe
benchmark::benchmark
atomic
Folly::folly
)

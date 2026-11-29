cmake_minimum_required(VERSION 3.15)
project(MPSCQ CXX)

if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    add_compile_options(
        -Wall
        -Wextra
        -Wconversion
        -O3
        -march=native
        -ggdb
    )
endif()
#Add now flags for windows...

add_executable(benchmark_exe ConcurrentQueue_gbm.cpp)
add_executable(Latency_exe Latency_gbm.cpp)

include(FetchContent)

# HdrHistogram
FetchContent_Declare(
    hdrhistogram
    URL https://github.com/HdrHistogram/HdrHistogram_c/archive/refs/tags/0.11.8.zip
)
set(HDR_HISTOGRAM_BUILD_PROGRAMS OFF CACHE BOOL "" FORCE)
set(HDR_HISTOGRAM_BUILD_SHARED OFF CACHE BOOL "" FORCE)
set(HDR_LOG_REQUIRED "DISABLED" CACHE STRING "" FORCE)
FetchContent_MakeAvailable(hdrhistogram)

# Google Benchmark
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

# dakingffo MPSC_queue
FetchContent_Declare(
    mpsc_queue
    GIT_REPOSITORY https://github.com/dakingffo/MPSC_queue.git
)

set(BUILD_TESTS OFF)
set(BUILD_BENCHMARKS OFF)
FetchContent_Declare(
  folly
  URL https://github.com/meta/folly/archive/refs/tags/v2026.10.26.00.zip
)

option(TRACY_ENABLE "Enable profiling" OFF)

if(TRACY_ENABLE)

FetchContent_Declare(
  Tracy 
  URL https://github.com/wolfpld/tracy/archive/refs/tags/v0.15.0.zip
)

FetchContent_MakeAvailable(Tracy)
FetchContent_GetProperties(Tracy)

target_include_directories(Latency_exe PRIVATE
    ${Tracy_SOURCE_DIR}
)

target_link_libraries(Latency_exe PRIVATE
    Tracy::TracyClient
)
endif()

FetchContent_MakeAvailable(mpsc_queue concurrentqueue folly)

FetchContent_GetProperties(mpsc_queue)
FetchContent_GetProperties(concurrentqueue)
FetchContent_GetProperties(folly)

# --- Configure benchmark_exe ---
target_include_directories(benchmark_exe PRIVATE
    ${mpsc_queue_SOURCE_DIR}
    ${concurrentqueue_SOURCE_DIR}
)

target_link_libraries(benchmark_exe PRIVATE
    ConcurrentContainer_exe
    benchmark::benchmark
    atomic
    Folly::folly
)

# --- Configure Latency_exe ---
target_include_directories(Latency_exe PRIVATE
    ${mpsc_queue_SOURCE_DIR}
    ${concurrentqueue_SOURCE_DIR}
    ${hdrhistogram_SOURCE_DIR}/src
)

target_link_libraries(Latency_exe PRIVATE
    ConcurrentContainer_exe
    benchmark::benchmark
    atomic
    Folly::folly
    hdr_histogram_static
)

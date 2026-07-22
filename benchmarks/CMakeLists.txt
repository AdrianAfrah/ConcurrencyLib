add_executable(benchmark_exe v1_gbm.cpp)

# Google Benchmark
include(FetchContent)

FetchContent_Declare(
    googlebenchmark
    URL https://github.com/google/benchmark/archive/refs/tags/v1.9.1.zip
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE
)

set(BENCHMARK_ENABLE_TESTING OFF CACHE BOOL "" FORCE)

FetchContent_MakeAvailable(googlebenchmark)

target_link_libraries(benchmark_exe PRIVATE
experimental
benchmark::benchmark
)

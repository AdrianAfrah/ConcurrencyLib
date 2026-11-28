cmake_minimum_required(VERSION 3.20)

project(ConcurrentContainer LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

option(BUILD_TESTS "Build the tests" OFF)
option(BUILD_BENCHMARKS "Build the benchmarks" OFF)

# Building test if specified
if(BUILD_TESTS)
add_subdirectory(tests)
endif()

# Building benchmarks if specified
if(BUILD_BENCHMARKS)
add_subdirectory(benchmarks)
endif()

add_subdirectory(include)

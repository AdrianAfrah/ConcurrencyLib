cmake_minimum_required(VERSION 3.20)

project(MpscQueue LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# should only need to donwload test and bm if user wants to, only the main queue is always donwloaded
add_subdirectory(experimental)
add_subdirectory(tests)
add_subdirectory(benchmarks)
add_subdirectory(examples)
add_subdirectory(include)

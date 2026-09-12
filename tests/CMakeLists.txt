add_executable(test_exe Mpscq_test_v3.cpp)

# GoogleTest
include(FetchContent)
FetchContent_Declare(
        googletest
        URL https://github.com/google/googletest/archive/03597a01ee50ed33e9dfd640b249b4be3799d395.zip
        DOWNLOAD_EXTRACT_TIMESTAMP TRUE
)
set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(googletest)

find_package(TBB REQUIRED)

target_link_libraries(test_exe PRIVATE
experimental
GTest::gtest_main
TBB::tbb
)

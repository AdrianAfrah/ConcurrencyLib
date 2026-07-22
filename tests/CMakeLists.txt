# The cmake for the test folder
add_executable(test_exe initial_v1_test.cpp)

target_link_libraries(test_exe PRIVATE experimental)

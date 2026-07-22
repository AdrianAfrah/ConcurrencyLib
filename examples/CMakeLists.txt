# Cmake for the example
add_executable(example basic.cpp)
target_link_libraries(example PRIVATE experimental)

add_library(experimental INTERFACE)

target_include_directories(experimental INTERFACE ${CMAKE_CURRENT_SOURCE_DIR})

target_link_libraries(experimental INTERFACE
    MPSC_exe
)

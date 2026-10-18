add_library(MPSC_exe INTERFACE)

target_include_directories(MPSC_exe INTERFACE
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/mpscq>
    $<INSTALL_INTERFACE:include/mpscq>
)

target_compile_features(MPSC_exe INTERFACE cxx_std_23)

target_include_directories(MPSC_exe INTERFACE ${CMAKE_CURRENT_SOURCE_DIR})

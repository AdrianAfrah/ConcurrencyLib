add_library(ConcurrentContainer_exe INTERFACE)

target_include_directories(ConcurrentContainer_exe INTERFACE
  $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/ConcurrentContainer>
  $<INSTALL_INTERFACE:include/ConcurrentContainer>
)

target_compile_features(ConcurrentContainer_exe INTERFACE cxx_std_23)

target_include_directories(ConcurrentContainer_exe INTERFACE ${CMAKE_CURRENT_SOURCE_DIR})

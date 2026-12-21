# SPDX-License-Identifier: MPL-2.0
# Copyright (c) Foxie Products, LLC
cmake_minimum_required(VERSION 3.20)
project(FoxieCortex VERSION 0.1.0 LANGUAGES CXX)

add_library(cortex INTERFACE)
target_include_directories(cortex INTERFACE "${CMAKE_CURRENT_SOURCE_DIR}/include")
target_compile_features(cortex INTERFACE cxx_std_17)

if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
  include(CTest)
  if(BUILD_TESTING)
    add_executable(test_ordered_receive_window
      tests/test_ordered_receive_window/test_main.cpp)
    target_include_directories(test_ordered_receive_window PRIVATE tests/include)
    target_link_libraries(test_ordered_receive_window PRIVATE cortex)
    add_test(NAME ordered_receive_window COMMAND test_ordered_receive_window)

    add_executable(ordered_receive_window_example examples/ordered_receive_window/main.cpp)
    target_link_libraries(ordered_receive_window_example PRIVATE cortex)
    add_test(NAME ordered_receive_window_example COMMAND ordered_receive_window_example)
  endif()
endif()

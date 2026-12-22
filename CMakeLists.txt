# SPDX-License-Identifier: MPL-2.0
# Copyright (c) Foxie Products, LLC
cmake_minimum_required(VERSION 3.20)
project(FoxieCortex VERSION 0.1.0 LANGUAGES CXX)

add_library(cortex INTERFACE)
target_include_directories(cortex INTERFACE "${CMAKE_CURRENT_SOURCE_DIR}/include")
target_compile_features(cortex INTERFACE cxx_std_17)

add_library(cortex_wire STATIC EXCLUDE_FROM_ALL src/connection_session_codec.cpp)
target_include_directories(cortex_wire PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/include")
target_link_libraries(cortex_wire PUBLIC cortex)

# The embedded services are opt-in. Consumers supply ArduinoJson themselves.
set(CORTEX_ARDUINOJSON_DIR "" CACHE PATH "ArduinoJson 6.21.5 source root")
if(CORTEX_ARDUINOJSON_DIR)
  file(STRINGS "${CORTEX_ARDUINOJSON_DIR}/src/ArduinoJson/version.hpp" json_version
       REGEX "^#define ARDUINOJSON_VERSION ")
  if(NOT json_version STREQUAL "#define ARDUINOJSON_VERSION \"6.21.5\"")
    message(FATAL_ERROR "Cortex embedded services require ArduinoJson 6.21.5")
  endif()
  find_package(Threads REQUIRED)
  file(GLOB embedded_sources CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/src/*.cpp")
  list(REMOVE_ITEM embedded_sources "${CMAKE_CURRENT_SOURCE_DIR}/src/connection_session_codec.cpp")
  add_library(cortex_embedded STATIC ${embedded_sources})
  target_include_directories(cortex_embedded SYSTEM PUBLIC "${CORTEX_ARDUINOJSON_DIR}/src")
  target_link_libraries(cortex_embedded PUBLIC cortex Threads::Threads)
endif()

if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
  include(CTest)
  if(BUILD_TESTING)
    # An Arduino consumer of portable components need not have an ESP SDK.
    add_executable(test_portable_consumer tests/portable_consumer/main.cpp src/heap_stats.cpp)
    target_compile_definitions(test_portable_consumer PRIVATE ARDUINO=10819)
    target_link_libraries(test_portable_consumer PRIVATE cortex_wire)
    add_test(NAME portable_consumer COMMAND test_portable_consumer)

    add_executable(test_ordered_receive_window
      tests/test_ordered_receive_window/test_main.cpp)
    target_link_libraries(test_ordered_receive_window PRIVATE cortex)
    add_test(NAME ordered_receive_window COMMAND test_ordered_receive_window)
    set_tests_properties(ordered_receive_window PROPERTIES
      WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}")

    add_executable(ordered_receive_window_example examples/ordered_receive_window/main.cpp)
    target_link_libraries(ordered_receive_window_example PRIVATE cortex)
    add_test(NAME ordered_receive_window_example COMMAND ordered_receive_window_example)

    add_executable(test_connection_session_codec
      tests/test_connection_session_codec/main.cpp)
    target_link_libraries(test_connection_session_codec PRIVATE cortex_wire)
    add_test(NAME connection_session_codec COMMAND test_connection_session_codec)
    set_tests_properties(connection_session_codec PROPERTIES
      WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}")

    add_executable(test_state_sync tests/test_state_sync/main.cpp)
    target_link_libraries(test_state_sync PRIVATE cortex_wire)
    add_test(NAME state_sync COMMAND test_state_sync)

    add_executable(test_object_transfer tests/object_transfer/main.cpp)
    target_link_libraries(test_object_transfer PRIVATE cortex_wire)
    add_test(NAME object_transfer COMMAND test_object_transfer)

    add_executable(object_transfer_receiver examples/object_transfer/receiver.cpp)
    target_link_libraries(object_transfer_receiver PRIVATE cortex_wire)

    add_executable(test_object_framing tests/object_framing/main.cpp)
    target_link_libraries(test_object_framing PRIVATE cortex)
    add_test(NAME object_framing COMMAND test_object_framing)

    add_executable(test_owner_pairing tests/owner_pairing/main.cpp)
    target_link_libraries(test_owner_pairing PRIVATE cortex)
    add_test(NAME owner_pairing COMMAND test_owner_pairing)

    add_executable(owner_pairing_example examples/owner_pairing/main.cpp)
    target_link_libraries(owner_pairing_example PRIVATE cortex)
    add_test(NAME owner_pairing_example COMMAND owner_pairing_example)

    add_executable(test_connection_epoch tests/connection_epoch/main.cpp)
    target_link_libraries(test_connection_epoch PRIVATE cortex)
    add_test(NAME connection_epoch COMMAND test_connection_epoch)

    add_executable(test_pairing_wire tests/pairing_wire/main.cpp)
    target_link_libraries(test_pairing_wire PRIVATE cortex)
    add_test(NAME pairing_wire COMMAND test_pairing_wire)

    add_executable(test_diagnostics tests/diagnostics/main.cpp)
    target_link_libraries(test_diagnostics PRIVATE cortex)
    add_test(NAME diagnostics COMMAND test_diagnostics)

    add_executable(test_support_transfer tests/support_transfer/main.cpp)
    target_link_libraries(test_support_transfer PRIVATE cortex)
    add_test(NAME support_transfer COMMAND test_support_transfer)

    add_executable(diagnostics_example examples/diagnostics/main.cpp)
    target_link_libraries(diagnostics_example PRIVATE cortex)
    add_test(NAME diagnostics_example COMMAND diagnostics_example)

    add_executable(test_ota_transaction tests/ota_transaction/main.cpp)
    target_link_libraries(test_ota_transaction PRIVATE cortex)
    add_test(NAME ota_transaction COMMAND test_ota_transaction)

    add_executable(ota_transaction_receiver examples/ota_transaction/receiver.cpp)
    target_link_libraries(ota_transaction_receiver PRIVATE cortex)

    add_executable(state_sync_example examples/state_sync/main.cpp)
    target_link_libraries(state_sync_example PRIVATE cortex_wire)
    add_test(NAME state_sync_example COMMAND state_sync_example)

    add_executable(test_retained_state tests/retained_state/main.cpp)
    target_link_libraries(test_retained_state PRIVATE cortex_wire)
    add_test(NAME retained_state COMMAND test_retained_state)

    add_executable(test_settings tests/settings/main.cpp)
    target_link_libraries(test_settings PRIVATE cortex)
    add_test(NAME settings COMMAND test_settings)

    add_executable(test_storage_transaction tests/storage_transaction/main.cpp)
    target_link_libraries(test_storage_transaction PRIVATE cortex)
    add_test(NAME storage_transaction COMMAND test_storage_transaction)

    add_executable(storage_transaction_example examples/storage_transaction/main.cpp)
    target_link_libraries(storage_transaction_example PRIVATE cortex)
    add_test(NAME storage_transaction_example COMMAND storage_transaction_example)

    add_executable(test_file_access tests/file_access/main.cpp)
    target_link_libraries(test_file_access PRIVATE cortex_wire)
    add_test(NAME file_access COMMAND test_file_access)

    add_executable(cortex_dimmer examples/dimmer/device.cpp)
    target_link_libraries(cortex_dimmer PRIVATE cortex_wire)

    if(TARGET cortex_embedded)
      file(GLOB suites CONFIGURE_DEPENDS "tests/test_*/test_main.cpp")
      foreach(source IN LISTS suites)
        get_filename_component(directory "${source}" DIRECTORY)
        get_filename_component(suite "${directory}" NAME)
        if(NOT TARGET ${suite})
          add_executable(${suite} "${source}")
          target_link_libraries(${suite} PRIVATE cortex_embedded)
          file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/scratch/${suite}/build")
          add_test(NAME ${suite} COMMAND ${suite})
          set_tests_properties(${suite} PROPERTIES
            WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/scratch/${suite}")
        endif()
      endforeach()
      add_subdirectory(examples/firmware)
      add_executable(test_virtual_hardware tests/virtual_hardware/main.cpp)
      target_link_libraries(test_virtual_hardware PRIVATE cortex_embedded)
      add_test(NAME virtual_hardware COMMAND test_virtual_hardware)
      add_executable(virtual_lamp examples/virtual_hardware/device.cpp)
      target_link_libraries(virtual_lamp PRIVATE cortex_embedded)
    endif()

    find_program(DART_EXECUTABLE dart)
    if(DART_EXECUTABLE)
      if(TARGET virtual_lamp)
        add_test(NAME virtual_hardware_journey
          COMMAND "${DART_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/examples/virtual_hardware/journey.dart"
                  "$<TARGET_FILE:virtual_lamp>")
        set_tests_properties(virtual_hardware_journey PROPERTIES TIMEOUT 30)
      endif()
      add_test(NAME dimmer_journey
        COMMAND "${DART_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/examples/dimmer/companion.dart"
                "$<TARGET_FILE:cortex_dimmer>")
      set_tests_properties(dimmer_journey PROPERTIES TIMEOUT 20)
      add_test(NAME connection_session_codec_dart
        COMMAND "${DART_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/dart/test/connection_session_codec_test.dart")
      add_test(NAME connection_session_sender_dart
        COMMAND "${DART_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/dart/test/connection_session_test.dart")
      add_test(NAME revisioned_state_sync_dart
        COMMAND "${DART_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/dart/test/settings_sync_test.dart")
      add_test(NAME state_sync_companion
        COMMAND "${DART_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/examples/state_sync/companion.dart"
                "$<TARGET_FILE:state_sync_example>")
      add_test(NAME ota_upload_dart
        COMMAND "${DART_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/dart/test/ota_upload_test.dart")
      add_test(NAME ota_transaction_example
        COMMAND "${DART_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/examples/ota_transaction/companion.dart"
                "$<TARGET_FILE:ota_transaction_receiver>")
      set_tests_properties(ota_transaction_example PROPERTIES TIMEOUT 20)
      add_test(NAME object_framing_dart
        COMMAND "${DART_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/dart/test/object_framing_test.dart")
      add_test(NAME object_transfer_companion
        COMMAND "${DART_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/examples/object_transfer/companion.dart"
                "$<TARGET_FILE:object_transfer_receiver>")
      set_tests_properties(object_transfer_companion PROPERTIES TIMEOUT 20)
      add_test(NAME bluetooth_dart
        COMMAND "${DART_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/dart/test/bluetooth_test.dart")
      add_test(NAME diagnostics_dart
        COMMAND "${DART_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/dart/test/diagnostics_test.dart"
                "$<TARGET_FILE:diagnostics_example>")
      set_tests_properties(diagnostics_dart PROPERTIES TIMEOUT 20)
      add_test(NAME storage_dart
        COMMAND "${DART_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/dart/test/storage_test.dart")
    endif()
  endif()
endif()

# SPDX-License-Identifier: MPL-2.0
# Copyright (c) Foxie Products, LLC
if(NOT TARGET cortex_embedded)
  message(FATAL_ERROR "examples/firmware requires the cortex_embedded target")
endif()

function(add_firmware_example name)
  add_executable(example_${name} ${name}.cpp)
  target_link_libraries(example_${name} PRIVATE cortex_embedded)
  set(scratch "${CMAKE_CURRENT_BINARY_DIR}/scratch/${name}")
  file(MAKE_DIRECTORY "${scratch}")
  add_test(NAME firmware_${name} COMMAND example_${name})
  set_tests_properties(firmware_${name} PROPERTIES WORKING_DIRECTORY "${scratch}")
endfunction()

add_firmware_example(button_debounce)
add_firmware_example(deadline_timers)
add_firmware_example(fixed_storage)
add_firmware_example(console_logger)
add_firmware_example(settings_persistence)
add_firmware_example(telemetry_frame)

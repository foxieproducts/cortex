<!-- SPDX-License-Identifier: MPL-2.0 -->
<!-- Copyright (c) Foxie Products, LLC -->
# Host firmware examples

These small programs use the same Cortex services as firmware and check their
own results before exiting. They run as native host programs, so button and
timer time is deterministic and settings persistence uses only a temporary
file in the CTest build tree.

- `button_debounce.cpp` advances captured button edges across a manual debounce
  window and checks press and release events.
- `deadline_timers.cpp` checks one-shot timers, cancellation, capacity, and
  millisecond wraparound with the manual clock.
- `fixed_storage.cpp` demonstrates bounded strings, vectors, and byte rings,
  including their full-capacity behavior.
- `console_logger.cpp` routes a registered console command and logger output
  through an in-memory transport.
- `settings_persistence.cpp` saves a setting, constructs a fresh store, reloads
  the file, and removes the primary and staging files.
- `telemetry_frame.cpp` checks CRC vectors, RGB frame hashing, and manual-clock
  performance telemetry.

Configure Cortex with `CORTEX_ARDUINOJSON_DIR` set to a local ArduinoJson
6.21.5 source tree. The parent Cortex CMake project adds this directory after
creating `cortex_embedded`; each example is then available through CTest.

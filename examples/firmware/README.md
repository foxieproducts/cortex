<!-- SPDX-License-Identifier: MPL-2.0 -->
<!-- Copyright (c) Foxie Products, LLC -->
# Exercise firmware services on a host

These six programs run the same service code you can call from firmware. They use a manual clock where timing matters and a scratch directory for each test. You can try them without a board.

From the Cortex root, point CMake at a local ArduinoJson 6.21.5 checkout containing `src/ArduinoJson/version.hpp`. Use CMake 3.20 or later, a C++17 compiler and a host with thread support.

```sh
cmake -S . -B build-services -DBUILD_TESTING=ON -DCORTEX_ARDUINOJSON_DIR=/path/to/ArduinoJson-6.21.5
cmake --build build-services
ctest --test-dir build-services -R '^firmware_' --output-on-failure
```

| Open this example | What to look for |
| --- | --- |
| [Button debounce](button_debounce.cpp) | Advance time across a bounce and check which press and release events survive. |
| [Deadline timers](deadline_timers.cpp) | Cancel a timer, fill the available slots and cross millisecond rollover. |
| [Fixed storage](fixed_storage.cpp) | Handle a full string, vector or byte ring without growing the buffer. |
| [Console and logger](console_logger.cpp) | Route commands and log output through an in-memory transport. |
| [Settings persistence](settings_persistence.cpp) | Save, reopen a fresh store and compare the value read from disk. |
| [Frame telemetry](telemetry_frame.cpp) | Check CRC vectors, hash RGB frames and measure loop timing. |

To practice reconnects and delivery failures, try the [device and Dart companion](../../README.md). To put the console and settings store into a board loop, see the [split firmware example](../split_app/README.md).

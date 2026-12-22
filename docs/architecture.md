# Choosing components and porting to a board

Start with one operation your device must support. For a dimmer, the app asks for 75%, the device validates the request and drives its output, and the app reads the new brightness. Saving 75% for the next boot may take longer. Give the command result, reported state and durable save separate meanings in your product contract.

## Choose a dependency boundary

| Component | What you get | What you supply |
| --- | --- | --- |
| `cortex` | C++17 include path and compile features. Individual headers provide bounded containers, receive windows, settings descriptors and transaction state machines. | Storage lifetimes, memory budgets and callbacks required by the headers you select |
| `cortex_wire` | Compiled [v4 packet codec](../src/connection_session_codec.cpp) plus `cortex` | A transport that delivers complete packets, a session endpoint, topics and command meanings |
| `cortex_embedded` | Optional host build of the additional services in `src/` | ArduinoJson 6.21.5, threads and a host filesystem |
| [Board services](../examples/split_app/README.md) | Clock, stream console, logging and settings storage for the initial ESP32-S3 integration | Board configuration, pins, partitions, permissions and an update loop |
| [Dart library](companion.md) | Session sender, state assembly, transfer and recovery helpers | Platform transport, peer selection, schema, user interaction and persistence policy |

The first two CMake targets need no ESP SDK. Include individual headers to control dependencies. The [umbrella header](../include/fxc/core.hpp) also brings in optional services. The host build exercises their logic. It does not configure an MCU toolchain.

## Port the smallest useful slice

1. Compile [the codec](../src/connection_session_codec.cpp) with `include/` on the include path and C++17 enabled. Start with the [shared packet vectors](../protocol/connection_session_v4.csv). Keep the same byte order and packet bounds on both sides.
2. Adapt your link to deliver one complete packet at a time. A byte stream needs its own packet boundaries. Choose a packet maximum that both endpoints can actually send and receive. Define who owns the buffers until each write completes.
3. Supply a wrapping monotonic millisecond clock for timer users. The [reference clock](../src/millis.cpp) uses host or Arduino facilities. If your port defines `uint32_t fxc::Millis()` itself, leave that source out and provide any test hooks you use. The [portable consumer](../tests/portable_consumer/main.cpp) exercises rollover without board headers.
4. Add peripheral and storage drivers as needed. The supplied Arduino logger uses FreeRTOS, crash reporting reads ESP reset and heap information, and the settings backend uses ESP partition APIs and LittleFS. Select sources individually on another board. Keep the [storage transaction](../include/fxc/storage.hpp) and supply backend operations with equivalent error and durability guarantees. Heap metrics are optional.
5. Verify bounds, callback lifetimes, disconnects, full storage and power loss on your target. ESP32-S3 is currently the only supported physical target. Passing host tests alone does not qualify a new board.

Keep your command table, authorization rules, settings schema, boot acceptance checks and UI in product files. Dependencies should point from those files into Cortex. This lets two products share a transport while choosing different hardware, policies and interfaces.

## Test without a board

Configure the [optional host services](../examples/firmware/README.md) with Dart on your path, then run `ctest --test-dir build-services -R virtual_hardware --output-on-failure`.

Use [virtual hardware](../include/fxc/virtual_hardware.hpp) to advance time, change inputs and capture outputs. The [lamp example](../examples/virtual_hardware/) connects a native process to a Dart test. Replace the lamp’s inputs and outputs with your own adapters and exercise the same decision code you run on the device.

Start with a known clock and an empty queue. Inject an input edge, advance to just before and just after its deadline, and compare captured output. Repeat with a lost reply and a reconnect. Check the final state and the number of physical actions requested. A duplicated toggle can leave the app and device in agreement while still operating the actuator twice.

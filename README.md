# Foxie Cortex

Foxie Cortex is a set of C++17 firmware components, a Dart wire codec
and a minimal Flutter application. Start with one header or add services
as needed. The framework is private during development. Pin the exact
Git commit of each build. The development version is 0.1.0.

## Build and try it

From the repository root, with CMake and a C++17 compiler installed, run

```sh
cmake -S . -B build -DBUILD_TESTING=ON
cmake --build build
ctest --test-dir build --output-on-failure
./build/ordered_receive_window_example
```

The [window example](examples/ordered_receive_window/main.cpp) shows
out-of-order delivery, changed retries and confirmation. With Dart 3.6+
on PATH at configuration time, CTest also checks both implementations
against the [shared v4 vectors](protocol/connection_session_v4.csv)
and runs the [dimmer companion](examples/dimmer/companion.dart).

```sh
dart examples/dimmer/companion.dart ./build/cortex_dimmer
```

The [State synchronization guide](docs/state-sync.md) documents the generic v4 sender, fixed fragment publisher, revision assembler and a second-product example that exchanges actual C++ packet bytes with Dart.

The [Bluetooth guide](docs/bluetooth.md) covers durable owner-pairing state, checked peer inventory, receipt release, and the connection-epoch subscription projection without embedding a BLE SDK or product policy.

The [storage guide](docs/storage.md) describes the injected settings save transaction, filesystem adapters, rollback behavior, and bounded file access helpers.

The [diagnostics guide](docs/diagnostics.md) covers bounded console input,
typed action history, support snapshots, retained crash evidence and the
permission-injected support transfer.

The [simulated device](examples/dimmer/device.cpp) owns a brightness
descriptor, ordered commands and a small host file. Its companion discovers
the device, reads the allowed range, changes brightness, loses a reply and
retries. It also tests backpressure, a failed save, a reconnect and a process
restart. Discovery and link events are local commands over standard input.
Packets use the actual v4 codec. Physical pairing, real radio timing and
power-loss durability require separate validation.

### Embedded services

Supply an ArduinoJson 6.21.5 source checkout for the complete host suite.
CMake makes no network requests. Build output and test files stay in the
selected build directory.

```sh
cmake -S . -B build-full -DBUILD_TESTING=ON -DCORTEX_ARDUINOJSON_DIR=/path/to/ArduinoJson
cmake --build build-full
ctest --test-dir build-full --output-on-failure
```

Try the [six runnable firmware examples](examples/firmware/README.md)
individually with `ctest --test-dir build-full -R firmware_ -V`. They
cover input, timers, bounded storage, console and logging, persistent
settings, telemetry and frame checks. See the [firmware guide](docs/firmware.md) and
[split Arduino example](examples/split_app/src/main.cpp) for input, time,
diagnostics, console and storage. The [Flutter app](app/lib/main.dart)
starts on a single “hello world!” screen. From `app/`, run `flutter pub get`
and `flutter run -d chrome`. It starts no device services. The command-line
dimmer companion above is a separate opt-in example.

## Using Cortex in another project

For an existing CMake project, use `add_subdirectory(path/to/cortex)` and
`target_link_libraries(your_target PRIVATE cortex)`. To integrate directly, add `include/` to the target's include directories.
Link `cortex_wire` for packet encoding and decoding or `cortex_embedded`
for the optional host services. On ESP-IDF add the required sources to
your component and include `include/` privately. No additional task, timer or startup routine is required.

```cpp
#include <fxc/ordered_receive_window.hpp>

using Receiver = fxc::OrderedReceiveWindow<4, 20>;
Receiver receiver;

bool open_stream(uint32_t fresh_token) {
    return receiver.Start(fresh_token);
}
```

Choose the two template arguments from the maximum outstanding commands
and maximum complete packet length in bytes. Measure `sizeof(Receiver)`
on the target. Use a smaller negotiated capacity at `Start` to limit
outstanding work without reallocating storage.

## Delivery contract

- Give the window one owner. Generate a fresh nonzero stream token for
  each session, including across reboots. The window cannot detect reuse
  of every older token.
- Validate framing and session ownership first. Pass the entire semantic
  packet to `Ingress`, including the opcode. Identical retries are distinct
  from a changed command that reused a sequence number.
- Call `BeginNext` to acquire work in order. Use `ReadApplying` to inspect
  pending work without dispatching it again. Finish with `Complete` and
  retain the result until the peer acknowledges it.
- Report progress and outcomes to the peer. Call `ConfirmThrough` only for
  confirmed terminal commands. A radio write or a transport acknowledgement
  alone cannot free those slots. Retire a disconnected session and release
  borrowed payload views before resetting the window.

This is an in-memory delivery guarantee within one stream. Durable effects
across power loss need a separate product-level recovery strategy.

## License

Original framework code is copyright Foxie Products, LLC and licensed
under [MPL-2.0](LICENSE). See [provenance](PROVENANCE.md) and the
[commercial integration guide](docs/commercial-integration.md) for the
source and notice requirements that apply when distributing a product.

## Virtual hardware testing

With the full host build and Dart installed, run
`ctest --test-dir build-full -R virtual_hardware -V`. This exercises
time bounds, nested clocks, pin limits and history, then drives a second
product's real debouncer from Dart. See the [virtual lamp](examples/virtual_hardware/)
and the [session contract](docs/architecture.md#decision-4--virtual-hardware-executes-the-products-code).

## Portable OTA transfer

Cortex also provides a header-only, backend-injected OTA transaction and a
standalone Dart sender. See [docs/ota.md](docs/ota.md) for the API boundaries,
resume and CRC rules, and the paired host receiver example. It sends actual
Dart image bytes through the C++ transaction without requiring hardware or a
product SDK.

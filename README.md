# Foxie Cortex

Cortex helps you build embedded firmware and a companion app that agree on device state, even when packets arrive out of order, the link drops, or a save fails. It pairs C++17 firmware components with a Dart library you can use in Flutter.

You define what a setting means, who may change it, and when it is safe to report success. Cortex provides packet codecs, ordered delivery, revision tracking, bounded transfers, storage transactions, pairing state machines, and update recovery.

**Hardware support** — ESP32-S3 is the first supported board family. The wire protocol and portable C++ components run without an Espressif SDK. The supplied board services use Arduino-ESP32, FreeRTOS and LittleFS. See [choosing components and porting to a board](docs/architecture.md) before selecting sources for another target.

## Try a device and app on your computer

Use CMake 3.20 or later, a C++17 compiler, and Dart 3.6 or later in the 3.x series. Put `dart` on your path before configuring CMake so it can register the companion tests. From the repository root with a single-configuration generator, run

```sh
cmake -S . -B build -DBUILD_TESTING=ON
cmake --build build
dart examples/dimmer/companion.dart ./build/cortex_dimmer
ctest --test-dir build --output-on-failure
```

The [Dart companion](examples/dimmer/companion.dart) starts a [simulated dimmer](examples/dimmer/device.cpp). Watch what happens when the second command arrives first, a reply goes missing, and a save fails. The device should restart at 100% brightness, revision 3. The example uses a local process and a subset of the wire protocol. It needs no radio, board, Flutter installation or Arduino libraries.

For a multi-configuration generator, select a configuration for the build and CTest and use the executable in that configuration’s directory. You can also let `ctest -R dimmer_journey` launch the pair from the build directory.

## Build your product

| What you want to do | Start here |
| --- | --- |
| Choose firmware components, schedule work and set memory limits | [Firmware](docs/firmware.md) · [Host examples](examples/firmware/README.md) · [ESP32-S3 example](examples/split_app/README.md) |
| Connect an app and submit a command | [Dart and Flutter](docs/companion.md) · [Bluetooth and ownership](docs/bluetooth.md) |
| Keep settings consistent and recover interrupted transfers | [Commands, state and objects](docs/state-sync.md) · [Storage and recovery](docs/storage.md) |
| Update a device and verify what booted | [Firmware updates](docs/ota.md) |
| Collect diagnostics with consent | [Diagnostics and support](docs/diagnostics.md) |
| Reproduce input, timing and link failures on a host | [Virtual hardware](docs/architecture.md#test-without-a-board) |

## Distribute a product

Cortex uses the [Mozilla Public License 2.0](LICENSE). Review [commercial integration and source delivery](docs/commercial-integration.md) and [source provenance](PROVENANCE.md) when choosing a revision to ship.

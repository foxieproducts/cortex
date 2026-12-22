# Architecture and migration decisions

## Dependencies

Product code owns the meaning of a command. It composes optional services
and platform implementations. A service may use portable utilities and its
own narrow transport or storage contract. The portable code must build on
its own, without product headers or an SDK.

| Layer | Initial boundary | What stays outside |
| --- | --- | --- |
| Portable C++ | Borrowed byte views and bounded ordered delivery | Threads, timers, BLE, filesystem and product opcodes |
| Transport adapters | Validate the envelope and supply complete packets and receipts | Domain decisions and device policy |
| Optional services | Settings metadata, validation, persistence and revision synchronization | Particular keys, screens, storage layout and migration decisions |
| Companion | Peer codecs, recovery and state assembly | Navigation, identity, branding and custom workflows |
| Simulation | Scripted events, repeatable clocks and dropped packets | Physical product geometry and real peripherals |

The portable headers, session codec, embedded services, generic Dart
connection sender, revision assembler and host simulation are implemented.
Radio ownership and product-specific recovery policy remain with the
consumer. The starter app has no automatic device behavior.

## Decision 1 — retain the proven receive state machine

Out-of-order arrival and confirmed delivery are different events. Reusing
a slot immediately after applying a command loses the information needed to
answer a retry. The receiver retains the payload and terminal disposition
until confirmation. A bounded bitmap supports up to 64 slots. The static
capacity controls memory and the negotiated capacity controls backpressure.
This decision keeps storage and scheduling visible to embedded callers.

## Adding a platform

Start with the existing C++17 headers and run the same command traces
on host and target. Serialize calls at the adapter boundary. Supply the
platform's packet validation, connection lifecycle and token generation
outside the window. Exercise loss, reordering, duplicate mutation, stale
tokens, delayed completion and sequence exhaustion. Compare object size,
image size, stack and latency before adding a callback, task or allocation.
An adapter for a browser or simulator should deliver the same bytes to
the real receiver and use explicit events for time and disconnection.

## Decision 2 — share the envelope and keep payloads local

C++ and Dart read one corpus of 53 valid and invalid packets. The envelope
owns the version, size, control layout, token and sequence rules. The
receiver checks negotiated limits and the product decides whether the
operation makes sense. A borrowed packet must be retained or copied before
its input is reused. The dimmer uses the same envelope with its own
brightness command, category ID and four-byte state.

## Decision 3 — keep services selectable

`fxc` is the public namespace. The portable headers and wire codec have no
ArduinoJson requirement. The embedded services retain their existing
compile-time separation of host and Arduino code. Consumers supply their
own callbacks, platform dependencies, schemas and commands. Storage
recovery and confirmation are explicit owner decisions. A product can
use the descriptors without compiling the store or console.

## Platform dependencies

| Component | Portable entry point | Adapter and limits |
| --- | --- | --- |
| Time and inputs | `MillisProvider`, manual time, debounce callbacks | `src/millis.cpp` selects Arduino ticks or a steady host clock. Host overrides serialize through a recursive mutex. GPIO sampling and loop deadlines belong to the product. |
| Commands and logs | Memory console transport, bounded callbacks and line buffer | The stream adapter needs Arduino. The ESP32 logger uses FreeRTOS synchronization and optional RTC storage. Host logging uses a mutex. Choose the output sink, privileges and queue budget in the consumer. |
| Persistence | [Storage transaction](storage.md) with caller-supplied operations | The store uses ArduinoJson 6.21.5. The ESP32 adapter uses partition reads, VFS and LittleFS. Host file tests exercise transaction order only. A different filesystem must define its own rename, flush and recovery behavior. |
| Transport | Byte codec, windows, grants, receipts and link epochs | The product owns discovery, radio callbacks, pairing prompts, native keys and disconnect. There is no implicit BLE or Wi-Fi startup. |
| Updates and faults | Image reader, transaction backend, progress events and retained record | Partition choice, bootloader checks, panic capture, reset reason and RAM region validation require a target adapter. |
| Companion and simulation | Pure Dart session, assembler and update sender, C++ virtual session | `storage_io.dart` and `virtual_hardware.dart` import `dart:io`. Browser clients supply their own byte stream, storage and session lifecycle. |

Select the narrow header or Dart library first. Including `fxc/core.hpp`
pulls in the console and settings declarations and therefore ArduinoJson.
The ESP32 service sources use the Arduino framework even in an ESP-IDF
component build. A bare ESP-IDF consumer can select the portable subset
and supply its own adapters. Keep hardware timing and control loops outside
the console, file writer, update and simulation callbacks.

## Remaining platform work

- Measure image size, stack, heap, latency and recovery under load on
  ESP32-S3. Exercise power interruption and filesystem exhaustion separately.
- Test a real radio adapter and browser transport against the same traces.
- Exercise the generic Dart sender with alternative transports. Keep
  firmware update policy, credentials and device-specific activation outside
  the portable codec.

## Decision 4 — virtual hardware executes the product's code

The [host session](../include/fxc/virtual_hardware.hpp) owns virtual time,
input and output banks, a frame counter and a bounded chronological
history. A product supplies the frame type, the fitted channels and its
own step callback. Advancing by zero still calls the firmware once.
Reversed absolute time and overflowing deltas reject the step before
sampling input. A callback failure leaves time at the accepted instant.
Nested scopes restore the enclosing manual clock. Leaving the outermost
scope restores the previous provider and retains the last manual timestamp
for firmware workers that use it between steps. The host provider lock
serializes sessions in one process.

Time and frame capture are separate. A step can run input and timers
without publishing an output frame. Call `BeginFrame` before assigning
sequence fields and `Record` only after all consumers see a coherent
frame. History capacity zero disables storage. A full buffer overwrites
its oldest frame. Allocate history on the host only, size it for the
product and clear product state when resetting the session.

The [virtual lamp](../examples/virtual_hardware/device.cpp) connects an
input bank to the production debounce code. Its [Dart journey](../examples/virtual_hardware/journey.dart)
injects contact bounce, takes selected snapshots, checks history and
opens a second isolated device. Each local child exchanges newline-delimited
JSON objects with integer `id` and boolean `ok` responses. The host owns
the request IDs, process lifetime, shutdown timeouts and working directory.
The notification pipe can deliberately deliver a stale callback after
cancellation. It does not synthesize application replies.

A browser adapter can drive the C++ session directly without spawning a
child process. The Dart process helper requires a native host. Product
ABIs, endpoint names, physical geometry and interpretation of outputs
stay with the adapter.

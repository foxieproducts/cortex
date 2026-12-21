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

The portable headers, session codec, embedded services, Dart peer and
host simulation are implemented. Radio ownership, connection negotiation
and recovery policy remain with the consumer. The starter app has no
automatic device behavior.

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

## Remaining platform work

- Measure image size, stack, heap, latency and recovery under load on
  ESP32-S3. Exercise power interruption and filesystem exhaustion separately.
- Test a real radio adapter and browser transport against the same traces.
- Move common sender recovery and revision assembly only once tests cover
  alternative transports. Keep firmware update policy, credentials and
  device-specific activation outside the portable codec.

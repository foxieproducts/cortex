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

Only the portable window and byte views are implemented in this first step.
The other rows describe boundaries to test as subsystems move.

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

## Next steps

1. Freeze interoperable sender and receiver traces. Keep protocol versions,
   capability negotiation and transport credits distinct from the window.
2. Extract settings descriptors and constraints independently of radio and
   storage. Add a recoverable host store and fault-injected save tests before
   integrating a platform filesystem.
3. Extend the independent example with a discoverable simulated device, a
   persistent setting, state revisions, diagnostics and a small companion.
   Check reconnect behavior and external edits with the same fixtures.
4. Qualify the embedded adapter on ESP32-S3 with ESP-IDF. Measure application
   latency and resource ceilings under load. Require separate verification
   for update recovery, power transitions and other platform-critical paths.

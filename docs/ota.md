# Portable OTA transaction

`fxc::OtaTransaction<Offer, SlotBytes, MaxChunkBytes, TimeoutMs>` is a
header-only policy state machine for receiving one firmware image. It owns
receive position, session epoch, running IEEE CRC-32, strict End validation,
resume acceptance and inactivity timeout. The application supplies the
backend through `OtaTransactionOps<Offer>` callbacks and chooses its slot,
chunk and timeout bounds in the template arguments. There is no BLE, ESP-IDF,
partition, JSON or product dependency.

A small second consumer is in `examples/ota_transaction/`. CTest starts its
mock C++ receiver and a dependency-free Dart uploader. The Dart sender passes
real byte arrays to the receiver, receives byte-count progress, and submits
its whole-image CRC on End. The receiver accepts only the strict size/CRC claim
and reports completion after the mock backend flush and finalize callbacks.
This example is a host protocol demonstration. It does not flash hardware.

The transaction rejects data before calling the backend when its epoch is
stale, its chunk is empty, larger than either configured bound, or would exceed
the declared image. Those rejections do not update CRC, byte count or activity
time. Resume policy is injected as `Offer::ValidFor(size)` and a `resume`
callback. The transaction also enforces `0 < offset < size`. The
backend validates the offer and returns its uncomplemented prefix CRC state.
If resume is not accepted, the transaction asks the backend for a fresh begin.

Strict End requires the original declared size and exactly eight hexadecimal
CRC digits. The transaction distinguishes validation from backend finalization:
`ValidateEnd` checks claims without side effects, and `End` flushes and then
calls `end(context, false)`. A successful End means the backend finalized the
write operation. It does not prove that a rebooted product installed or booted
the image. A product must perform its own post-reboot verification before
reporting installation success.

`dart/lib/ota_upload.dart` provides an injected sender. Its consumer supplies
live receipt and disconnect streams, shared-control and Object writers, durable
`beforeEnd` storage, image reader, and product-specific resume offer. A result
of `OtaTransferFinalized` means the peer acknowledged End. A lost or ambiguous
End yields `OtaTransferPendingVerification`, not installation success.
Products should use `readOtaEvidence` only with a fresh channel and their own
proof predicate. `OtaRetryBudget` is scoped to one action and replenishes only
when a strictly newer resume prefix has been accepted and confirmed.

Use `onDiagnosticSnapshot` for bounded local transfer observations. The
[diagnostics schema](../dart/lib/ota_update_diagnostics.dart) excludes
device identifiers, file names and digests. Observer failures cannot change
the transfer result. Only the product can decide whether the new image booted.

With the [native file adapter](../dart/lib/storage_io.dart), persist the
first intent with `createIntent`. To admit a successor, serialize writers
and call `replaceIntent` with a callback that rereads the expected primary
after flushing the stage. Throw on a mismatch. The primary and the staged
evidence then survive for product recovery. Never release an intent based
only on a transport receipt or a local timer.

Run the C++ and Dart examples and tests with the standalone CMake project:

```sh
cmake -S . -B build -DCORTEX_ARDUINOJSON_DIR=/path/to/ArduinoJson-6.21.5
cmake --build build
ctest --test-dir build --output-on-failure
```

ArduinoJson is only needed when configuring the optional embedded service
tests. It is not used by the OTA transaction or paired example. Dart tests are
registered when a Dart executable is found by CMake.

To run only the paired host example without the optional embedded service
dependency, compile its receiver directly and pass it to Dart:

```sh
c++ -std=c++17 -Iinclude examples/ota_transaction/receiver.cpp -o /tmp/cortex-ota-receiver
dart examples/ota_transaction/companion.dart /tmp/cortex-ota-receiver
```

# Update firmware and verify the reboot

An app can lose its connection after the device accepts the final bytes and before it replies. Design the update flow so a restart at that point leads to verification of the installed image.

## Try the transfer without hardware

After the [host build](../README.md) with Dart available, run

```sh
ctest --test-dir build -R ota --output-on-failure
```

The [Dart uploader example](../examples/ota_transaction/companion.dart) sends image bytes to a [C++ receiver](../examples/ota_transaction/receiver.cpp). The receiver checks progress, size and CRC and finalizes a mock backend. No flash partition or bootloader is involved.

## Receive the image on the device

Use [`fxc::OtaTransaction<Offer, SlotBytes, MaxChunkBytes, TimeoutMs>`](../include/fxc/ota_transaction.hpp). Set the slot, chunk and inactivity limits from your target. Implement `OtaTransactionOps<Offer>` for the destination. Your product controls ownership, hardware compatibility, image authenticity, boot selection and rollback.

- **Begin or resume.** Validate the offered image and stored prefix. A resume offset must be greater than zero and smaller than the image size. Supply the uncomplemented running CRC state for that prefix. If resume is refused, the transaction requests a fresh begin.
- **Write.** Reject stale epochs, empty or oversized chunks and writes past the declared size. These rejections leave the progress counter, CRC and activity time unchanged.
- **End.** Supply the original size and exactly eight hexadecimal CRC digits. `ValidateEnd` checks the claims without writing. `End` flushes and calls `end(context, false)`. CRC-32 checks transfer integrity. Use your product’s signature and boot policy to authorize the image.

## Track the update in the app

Provide [the sender](../dart/lib/ota_upload.dart) with an image reader, control and object writers, live receipts and disconnect events. Configure the firmware-data opcode and timeout on the [session](state-sync.md). Keep one `OtaRetryBudget` per action. It replenishes only after confirmation of a strictly newer accepted resume prefix.

Persist the intended device and image in `beforeEnd`. With the [native adapter](../dart/lib/storage_io.dart), call `createIntent` for the initial record. Serialize successor writes with `replaceIntent` and reread the expected primary in its callback after the stage is flushed. Throw on mismatch so the primary and staged evidence remain available for recovery.

| Result | What the UI can say | Next action |
| --- | --- | --- |
| `OtaTransferFinalized` | Device acknowledged the transfer | Reconnect and verify the running image. |
| `OtaTransferPendingVerification` | Final acknowledgement is uncertain | Retain the intent and query the device before retrying. |
| Fresh evidence satisfies your product’s acceptance checks | Update installed | Clear the matching intent and show success. |

Call `readOtaEvidence` on a fresh channel to the intended device. Verify its identity, running image and required boot health. Keep the record if the channel closes or the evidence is inconclusive. A timer alone cannot confirm installation.

Use `onDiagnosticSnapshot` for [bounded progress diagnostics](../dart/lib/ota_update_diagnostics.dart). The schema omits file names, device identifiers and digests. Observer failures do not change the transfer outcome.

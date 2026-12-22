# Collect diagnostics and crash reports

Start with the smallest report that can answer a support question. For a failed save, collect health counters first. Request action history if you need to reconstruct the sequence. Ask for crash evidence only when the user opts in and the current connection has permission.

## Budget the device buffers

The [snapshot encoders](../include/fxc/support_snapshot.hpp) write into caller-owned storage. Treat a zero-length result as a failed encode.

| Encoder | Space required | Inputs |
| --- | --- | --- |
| `EncodePublic` | 106 bytes | Public health fields |
| `EncodeHistory` | 80 bytes plus 20 bytes per action, up to 20 actions | Counters and bounded history |
| `EncodeIncident` | 136 bytes, plus 44 bytes for optional crash evidence | Two progress records of exactly 54 bytes each, plus an authorized crash callback |

Record actions in [SupportActionHistory](../include/fxc/support_history.hpp) with a monotonic clock. Keep the sequence from `Begin` and use it for `SetKind` and `Finish`. A late result for an evicted action cannot change its replacement. Choose a capacity for the events you need to retain.

The target supplies the panic hook and retained memory. [Crash records](../include/fxc/crash_record.hpp) use `Publish` to commit evidence. `Consume` checks panic status, ELF identity and checksum, copies only valid evidence and clears the retained magic even on failure. Keep the validated copy for later collection according to your retention policy.

## Send a report safely

Use [SupportTransfer](../include/fxc/support_transfer.hpp) to hold one reply. Check the connection epoch, access policy and transport credit before each fragment. Cancel the pending reply with `Reset` when access ends. Reset preserves the outgoing revision and leaves the backing bytes in memory. Clear sensitive storage separately if your policy requires it.

For console input, [ConsoleInputBuffer](../include/fxc/console_input_buffer.hpp) defaults to 256 bytes. Ordinary `Enqueue` accepts what fits. For commands split across packets, use `BeginStagedRecord`, `AppendStaged` and `CommitStagedRecord`. Call `DiscardStagedRecord` on failure so a partial command never reaches the reader.

## Collect and filter in the app

Finish each [SupportCollector](../dart/lib/support_collection.dart) scope in `finally`. Wait for any late native operation to drain before beginning another collection. Keep `privateAllowed` and `isActive` current while `SupportReader` collects private data. Validate the evidence and request opt-in before exposing it.

Use [TraceCodec and ConsoleLineDecoder](../dart/lib/diagnostics.dart) to bound trace fields and decode console lines. Define which fields your product may store, show and export. Review raw log messages separately before sharing them.

After the [host build](../README.md), run `ctest --test-dir build -R "diagnostics|support_transfer" --output-on-failure`. With Dart available, the [companion test](../dart/test/diagnostics_test.dart) decodes actual bytes from the [C++ example](../examples/diagnostics/main.cpp).

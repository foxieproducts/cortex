# Settings storage transaction

`include/fxc/storage.hpp` provides `fxc::RunStorageTransaction(plan, ops)` for
fixed-path settings persistence. The caller owns path derivation, serialized
bytes and filesystem primitives. Cortex owns the transaction order: write a
candidate, optionally verify its byte count and identity, retry a failed
verification once, preserve an existing pending document, rotate the current
primary to backup, promote the candidate, restore backup if promotion fails,
and clean up the old pending file after success.

Before invoking any operation, the transaction rejects empty paths and aliases.
Primary, pending and backup must be distinct. The candidate cannot alias primary
or backup. When preserving pending data, the candidate also must differ from the
pending path; otherwise the ordinary candidate may be the pending path. Invalid
plans have no filesystem side effects.

`RunStorageTransaction` accepts a statically typed `Ops` object. Its
`WriteCandidate` method performs one complete platform write and returns the
byte count, identity and failure classification. `VerifyCandidate` performs
platform readback. Other methods supply filesystem existence, remove, rename,
backup cleanup, rollback, missing-path confirmation and staging-path
observation. The internal `SettingsSaveTransactionOps` adapter keeps LittleFS
and host access scopes, low-level streaming, and platform failure
classification. The host adapter attempts backup removal before rotation and
backup restoration after failed promotion; the LittleFS adapter first probes
those paths. The adapters preserve that platform difference without type
erasure.

The settings adapter in `src/settings_store_save.cpp` keeps the established
JSON format and save counters, then maps transaction failures into the existing
`SettingsStoreError` categories. A recovered `.tmp` remains the
loader's authority while a new save is staged to `.retry`; a reset replacement
first atomically replaces `.tmp`. Failed writes and promotions retain their
existing cleanup and rollback behavior. Mount policy stays in the storage I/O
layer: save never formats after an ordinary mount failure, and explicit reset
reformat remains a separate authorized operation. `file_access::MountIfSafe`
classifies a failed mount with a full-volume erased-partition probe and only
permits initialization when the caller has authorized it and the partition is
confirmed erased. File operations do not
imply format authorization.

`include/fxc/file_access.hpp` supplies checked range and complete-chunk helpers
for platform adapters. The consumer retains ownership of mount policy, file
handles and durable media semantics. `dart/lib/storage.dart` provides a serial
`StorageQueue`, `recoverValue` and `saveValue`; `dart/lib/storage_io.dart`
provides staged replacement, first-valid reads, confirmed-missing checks,
removal and bounded reads for Dart consumers.

Build the product-neutral mock example directly with the C++17 compiler:

```sh
c++ -std=c++17 -Iinclude examples/storage_transaction/main.cpp -o /tmp/cortex-storage-example
/tmp/cortex-storage-example
```

The test in `tests/storage_transaction/` injects verification, promotion,
rollback and invalid-path outcomes without touching a real filesystem. The
example uses an in-memory backend and does not claim power-loss durability.

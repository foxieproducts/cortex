# Save settings and recover interrupted writes

Give one writer ownership of each settings file. A successful change in memory can reach the app before it reaches flash. If the UI promises that a value will survive a reboot, wait for the writer’s completion result.

## Decide what to load

Use [SettingsStore](../include/fxc/settings_store.hpp) when your device uses the supplied JSON backend. Set the file path, migration and validation callbacks before loading. Check `GetLastError()` and `IsLoadRepairPending()` even when `Load()` succeeds. See [firmware memory limits](firmware.md#size-the-settings-store) before accepting larger documents.

| Observation | Safe next step |
| --- | --- |
| Primary is valid | Use its settings after migration and validation. |
| A pending file or backup supplied the recovered value | Keep the recovered file until a new save has succeeded. |
| A file is empty, malformed or unreadable | Check recovery candidates and the reported error before deciding whether to initialize. |
| Storage is unavailable | Report degraded operation and preserve existing data. A read failure cannot establish that the store is empty. |

On the ESP32-S3 backend, a normal mount failure does not authorize formatting. [MountIfSafe](../include/fxc/file_access.hpp) allows first-use initialization only with authorization and evidence that the entire partition is erased. A failed probe or a non-erased byte blocks initialization. Explicit reset and reformat require a separate product decision.

## Commit a new value

The [settings writer](../src/settings_store_save.cpp) uses [RunStorageTransaction](../include/fxc/storage.hpp). For another backend, implement the operations shown in the [in-memory example](../examples/storage_transaction/main.cpp).

1. Choose distinct primary, pending and backup paths. An ordinary candidate can use the pending path. If `.tmp` holds recovered settings, stage the new write in `.retry`. Invalid path combinations fail before any filesystem operation.
2. Write the complete candidate. When verification is enabled, read it back and compare the expected length and identity. A failed verification gets one retry.
3. Rotate the primary to `.bak` and promote the candidate. If promotion fails, attempt to restore the backup. Preserve the recovery source until promotion succeeds.
4. Surface the actual outcome. With an asynchronous sink, `SaveNow()` can report that the writer accepted a request while the durable write is still pending.

The backend determines what flush, rename, readback and removal guarantee on your media. Test a reboot at every transition, including a failed rollback. [Checked file operations](../include/fxc/file_access.hpp) help guard offsets and short reads.

## Keep app files recoverable

Use [StorageQueue](../dart/lib/storage.dart) to serialize updates to one logical value. Supply your format and validation rules to `recoverValue` and `saveValue`. The [native file adapter](../dart/lib/storage_io.dart) supports bounded reads, first-valid recovery and staged replacement. Confirm that a file is missing before treating deletion as complete. Preserve the distinction between absence and an access error.

For a pending firmware update, [record the intended image](ota.md) before sending End. On restart, reconcile the record with the connected device before clearing it.

After the [host build](../README.md), run `ctest --test-dir build -R "storage|file_access" --output-on-failure`. The transaction tests inject invalid paths, verification errors, promotion failures and rollback failures. They cannot establish physical power-loss behavior.

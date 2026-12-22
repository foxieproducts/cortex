# Source provenance

The Cortex `span` and ordered receive window headers, test support helper, and
ordered window test are derived from Foxie Products, LLC's Litch source at
[commit `4ca5c4374f2a31fc0c806de1e303c532e3722b39`](https://github.com/foxieproducts/litch/tree/4ca5c4374f2a31fc0c806de1e303c532e3722b39). The two public headers originated in Foxie Products' initial release
commit `ff032704f91c556eec155443072f345906764d44` and are covered by the Litch
`LICENSE` (MPL-2.0), `THIRD_PARTY_NOTICES.md`, and repository copyright scope.

The review covered these source paths.

- `lib/foxie_embedded/include/foxie_embedded/span.hpp`
- `lib/foxie_embedded/include/foxie_embedded/ordered_receive_window.hpp`
- `lib/foxie_embedded/include/foxie_embedded/test_support/test_assert.hpp`
- `lib/foxie_embedded/tests/test_ordered_receive_window/test_main.cpp`

The Cortex headers preserve the original fixed-capacity implementation and
public behavior. Namespace and include paths were changed from `fxe` and the
Litch directory layout to `fxc` and Cortex's public include layout. The copied
test support helper was similarly namespace-adjusted. No third-party code or
product-specific dependencies were introduced. These files retain Foxie
Products, LLC copyright and SPDX MPL-2.0 notices. The original files and any
Cortex modifications remain subject to the [MPL-2.0](LICENSE).

The simulated dimmer and CMake integration are original Cortex software under MPL-2.0. No third-party library, device SDK or product asset is bundled.


## Connection session wire v4

The Cortex wire codec and its Dart peer derive from the following Foxie source
files at Litch commit `be83d16bbe61141f70254d0100ecf7e0f23cda39`. Source history
shows the C++ codec, Dart codec, byte-order helpers, and shared wire-vector
fixture were introduced in Foxie Products' initial release commit
`ff032704f91c556eec155443072f345906764d44`. The files are original Foxie
software under the Litch `LICENSE` (MPL-2.0) and the original-software notice
in `THIRD_PARTY_NOTICES.md`.

Reviewed source paths:

- `include/modules/connection_session_codec.hpp`
- `src/connection_session_codec.cpp`
- `lib/foxie_embedded/include/foxie_embedded/byte_order.hpp`
- `app/lib/src/services/connection_session_codec.dart`
- `test/test_connection_session_codec/test_main.cpp`
- `test/fixtures/connection_session_v4.csv`

The C++ port preserves the codec behavior and wire limits while changing the
namespace and public include paths to `fxc`; byte-order helpers were copied
whole with only the namespace changed. The Dart codec keeps its public names
and protocol behavior. Both independent test suites read the same unchanged
53-row fixture. MPL-2.0 SPDX and Foxie Products, LLC copyright notices are
attached to the derived source and tests. No third-party code, Flutter runtime,
package dependencies, device SDK, or product-specific logic is added to the
standalone Dart package.

## Settings metadata

The descriptor, type and flags derive from
`lib/foxie_embedded/include/foxie_embedded/setting_descriptor.hpp` at the
same Litch commit `be83d16bbe61141f70254d0100ecf7e0f23cda39`. The range,
boolean, text and enumeration checks adapt the corresponding preparation
logic in `src/settings_registry.cpp`. The reviewed code originates in
`ff032704f91c556eec155443072f345906764d44` under the same Foxie Products,
LLC MPL-2.0 grant. The consumer supplies byte-sized category IDs. Product keys, JSON
conversion, device name policy and storage implementations stay in Litch.
The standalone constraint tests and Dart dimmer companion are original
Foxie Products, LLC software under MPL-2.0.

## Embedded services, tests and split firmware example

The remaining C++ sources in `include/fxc/` and `src/`, their embedded
test suites and the code in `examples/split_app/src/` come from
`lib/foxie_embedded/{include,src,tests,examples/split_app/src}` at
[Litch be83d16](https://github.com/foxieproducts/litch/tree/be83d16bbe61141f70254d0100ecf7e0f23cda39/lib/foxie_embedded).
Review of that tree and its history (initial Foxie release, Will Fox's
0b3f427, e24be5c and 68cefce changes) found original software within the
express library scope of the Litch MPL-2.0 grant. No third-party source,
board assets or separately licensed prose were imported. The port changes
names, includes, test data and platform configuration. It lets consumers
supply storage warnings and keeps product-specific recovery tests outside
Cortex. Existing wire, span and window code has one implementation.

ArduinoJson 6.21.5, the Arduino platform, ESP-IDF, FreeRTOS and LittleFS
are external dependencies of the services or adapters that use them.
Consumers provide these separately and must retain their applicable
licenses and notices. The new host firmware examples and Flutter starter
are original Foxie Products, LLC software under MPL-2.0. Flutter and the
Dart SDK remain external dependencies.

## Virtual hardware

The deterministic clock, time bounds, sampled pins, output capture and
bounded chronological history in `include/fxc/virtual_hardware.hpp` adapt
Foxie Products' VirtualLitch implementation at Litch commit
`b1c6e406c9e9c09f39c879f9452700644685159b`. Reviewed sources include
`src/virtual_litch_session.cpp`, its internal header, frame capture and
production adapter. The process and notification helpers in
`dart/lib/virtual_hardware.dart` derive from `app/test/virtual_litch/native_process.dart`
and the notification pipe in `sdk_ble.dart` at the same revision. Review
of the Foxie source history and the Litch MPL-2.0 grant found no copied
SDK implementation. The platform plugin, board model, games, product ABI
and individual scripts remain outside Cortex. The lamp and its tests are
original Foxie Products, LLC software under MPL-2.0.

## Connection and revisioned State synchronization

`dart/lib/connection_session.dart` derives from Litch's generic v4 peer at
`app/lib/src/services/connection_session.dart`, pinned to commit
`b95bf204738c551713fc7bb778d3b2d93443905f`. It retains the sender,
negotiation, repair and backpressure flow while replacing product topic,
capacity and firmware-data policy with constructor inputs. Product OTA imports
and feature-specific booleans are not part of Cortex. The generic revisioned
assembler in `dart/lib/settings_sync.dart` is adapted from
`app/lib/src/models/settings_state_wire_codec.dart` at that same pin; schema
layout and decoding stay in callbacks supplied by the consumer.

`include/fxc/state_sync.hpp` adapts the State identity and fragment publication
logic in `src/firmware_home_state.cpp` at the same Litch pin. It preserves the
CRC identity convention, zero-to-one mapping, short final fragment and ordered
callback behavior. Empty input is explicitly mapped to identity one because
the shared CRC routine returns its seed for an empty range. A CRC of
`UINT32_MAX` maps to `LAST_SEQUENCE`, which the v4 codec accepts as the final
usable identity. `include/fxc/retained_state.hpp` and its focused test derive
from `src/connection_session.cpp` and
`include/modules/connection_session.hpp` at the same pin; they preserve
fixed-capacity retained complete packets and leave authorization and query
schema to the consumer.

These sources are Foxie Products, LLC software covered by the Litch
`LICENSE` (MPL-2.0) and `THIRD_PARTY_NOTICES.md`. The standalone C++ and Dart
tests and the second-product example are original Foxie Products, LLC code
under MPL-2.0. No product schema, OTA implementation, SDK or third-party
implementation is included.

## OTA transaction and sender

`include/fxc/ota_transaction.hpp` is the allocation-free transaction state
machine adapted from Foxie Products' Litch source at commit
`352f64b5c6e488b1a505aa9492a2efec00eb62c4`. Reviewed paths are
`include/modules/ble_ota_transaction.hpp` and the transaction methods in
`src/ble_ota_transaction.cpp`. Their Foxie MPL-2.0 history includes the
initial release (`ff032704f91c556eec155443072f345906764d44`) and the OTA work
in `e24be5cd1040bd753fa0b88621804ee970076615`. The port preserves the result
names/order, request and callback fields, method behavior, exact eight-digit
CRC parsing, resume fallback, receive validation and wrap-safe inactivity
check. Product slot size, chunk bound, timeout and resume-offer policy are
injected. Product JSON ingress, BLE queues, partition choices and image proof
remain outside Cortex. The generic resume contract checks a nonzero offset
below the declared image size before consulting the consumer offer.

The portable Dart uploader in `dart/lib/ota_upload.dart` derives from
`app/lib/src/services/ota/litch_firmware_uploader.dart` at the same Litch
pin. `dart/lib/ota_framing.dart` adapts control and status framing from
`app/lib/src/services/connection_ota_codec.dart` and
`app/lib/src/services/connection_ota_status_codec.dart`. `OtaRetryBudget` also adapts retry-budget behavior from
`app/lib/src/screens/firmware_screen.dart`. `readOtaEvidence` adapts bounded
fresh-channel polling from `app/lib/src/services/ota/ota_post_reboot_verifier.dart`.
The source review used Foxie MPL-2.0 history `ff032704` and `e24be5c`. The
consumer supplies channel events, transport writers, durable pre-End intent,
image storage and product proof. Product owner admission, boot identity,
partition selection, UI and post-reboot success policy stay in Litch.

The focused C++ transaction checks in `tests/ota_transaction/`, standalone
Dart uploader checks in `dart/test/ota_upload_test.dart`, and the mock
receiver and Dart companion under `examples/ota_transaction/` are original
Foxie Products, LLC software under
MPL-2.0. The paired host example exercises interruption cleanup and a fresh
retry with actual bytes and CRC. It never writes hardware. No third-party
implementation or SDK is bundled.

## Object transfer lanes

`include/fxc/object_transfer.hpp` extracts the fixed-capacity forward Object
receiver and reverse Object sender from Litch's
`include/modules/connection_session.hpp` and `src/connection_session.cpp`,
pinned to `05e75df90c5cc692302c095fe903dac299f33c90`. The BLE adapter's
notification path in `src/ble_service_connection_session.cpp` was also reviewed
to confirm that output is only accepted after transport notification succeeds;
the generic sender keeps that transport acceptance callback outside the lane.
The receiver owns full packet bytes and an ingress ordinal while owner callbacks
are pending. Product grants, opcode authorization, timer values, cross-lane
selection and BLE policy remain injected by the consumer. Existing packet
acceptance, duplicate, credit, hole repair and retry behavior is preserved.

`include/fxc/object_framing.hpp` derives from Litch's
`src/ble_service_connection_session.cpp`. `dart/lib/object_framing.dart`
adapts `app/lib/src/services/connection_game_history_codec.dart`,
`app/lib/src/services/connection_litchcraft_codec.dart`, and Cortex's earlier
`dart/lib/ota_framing.dart` envelope logic. The Dart whole-message batching and
cumulative progress helper also derives from
`app/lib/src/services/connection_litchcraft_frame_store.dart`.
`dart/lib/object_recovery.dart` derives from the separate receipt race helper
in `app/lib/src/services/litchcraft_frame_store_protocol.dart`. The Object
framing C++ and Dart tests and host paired example are Foxie Products, LLC
software under the Litch MPL-2.0 grant. No SDK, product schema, product policy,
or third-party implementation is included.

## Bluetooth ownership and connection epochs

`include/fxc/owner_pairing.hpp` and its included template implementation adapt
the durable pairing, unpair, orphan cleanup and additional-peer journal state
machine from Litch's `include/modules/board_owner_pairing_controller.hpp`,
`src/board_owner_pairing_controller.cpp`, `src/board_owner_pairing_add.cpp`
and `src/board_owner_pairing_persistence.cpp` at commit
`53b3a64f02dbc0dd9bab089e65aebbdf5153754b`. `Profile` supplies the protocol
and persistence types, peer inventory and physical-input bounds. Native
security, persistence I/O and product-specific authorization remain in the
consumer adapter. The source history includes Foxie Products' initial release
(`ff032704f91c556eec155443072f345906764d44`) and owner custody changes
(`0b3f427`). The Litch `LICENSE` and `THIRD_PARTY_NOTICES.md` identify this
code as original Foxie Products, LLC software under MPL-2.0; no NimBLE,
ArduinoJson, product policy or third-party implementation is included.

`include/fxc/connection_epoch.hpp` adapts the two atomic connection epochs and
CCCD subscription projection in `src/ble_settings.cpp` and
`src/ble_settings_read_write.cpp` at the same pin. It keeps the activation
race test hook at the projection window and injects the product's tracked
control cleanup at the original point after epoch activation. The class has no
BLE SDK or product callbacks beyond those explicit hook seams.

The standalone owner-pairing profile, state-machine tests, connection-epoch
tests and second-consumer example are original Foxie Products, LLC software
under MPL-2.0. The separately maintained `include/fxc/pairing_wire.hpp` and
`tests/pairing_wire/main.cpp` derive from Litch's
`include/modules/owner_pairing_session_wire.hpp` at the same commit. The
portable Dart helpers `dart/lib/bluetooth_recovery.dart`,
`dart/lib/bluetooth_link.dart` and `dart/lib/owner_pairing.dart` derive from
Litch's `app/lib/src/services/bluetooth_pairing_recovery.dart`,
`app/lib/src/services/litch_ble_service.dart`,
`app/lib/src/models/owner_pairing_session.dart` and
`app/lib/src/services/owner_pairing_session.dart` at that pin. Their test is
`dart/test/bluetooth_test.dart`.

## Portable diagnostics and support snapshots

The headers `include/fxc/crash_record.hpp`,
`include/fxc/support_history.hpp`, `include/fxc/support_snapshot.hpp` and
`include/fxc/console_input_buffer.hpp` adapt Foxie Products, LLC sources from
Litch commit `d1c1952925f34cd822db590b6c0edc201551b25a`. Reviewed C++ sources:

- `include/runtime/crash_record_internal.hpp`
- `src/crash_record.cpp` (retained-record consumption)
- `include/trace/support_action_history.hpp`
- `include/modules/support_snapshot.hpp` and `src/support_snapshot.cpp`
- `include/modules/ble_console_input_buffer.hpp`

The crash-record port contains the portable evidence layout, checksum,
commit/validation and encoding operations. Target panic parsing and address
checks remain in Litch. The history and snapshot APIs inject product types and
progress/crash access callbacks; they do not include product records, storage,
permissions or board code. The console buffer preserves fixed-capacity
transactional input behavior. The original files are Foxie Products software
under the Litch MPL-2.0 grant; no third-party source or SDK code is included.

The independent host test and example are `tests/diagnostics/main.cpp` and
`examples/diagnostics/main.cpp`. The example's `--wire` output is consumed by
`dart/test/diagnostics_test.dart`, which exercises the actual C++ encoded
public, history and incident bytes. The portable Dart helpers
`dart/lib/diagnostics.dart`, `dart/lib/support_collection.dart` and
`dart/lib/support_snapshot.dart` derive from these paths at the same Litch pin:

- `app/lib/src/services/setting_read_diagnostics.dart`
- `app/lib/src/services/litch_ble_service.dart`
- `app/lib/src/models/support_action.dart`
- `app/lib/src/models/support_diagnostics.dart`
- `app/lib/src/services/support_collection_scope.dart`
- `app/lib/src/models/support_board_collection.dart`
- `app/lib/src/models/support_snapshot.dart`
- `app/lib/src/models/board_health_status.dart`
- `app/lib/src/services/app_trace_recorder.dart`

`include/fxc/support_transfer.hpp` and `tests/support_transfer/main.cpp`
derive from `include/modules/ble_service.hpp` and the support-object handling
in `src/ble_service_connection_session.cpp` (`HandleConnectionSupportObject`
and `UpdateConnectionSupportOutput`) at the same pin. The consumer injects
its access/epoch predicate and transport credit. No product opcode policy,
storage implementation or transport SDK is embedded in the helper. All listed
source and test files retain Foxie Products, LLC copyright and SPDX MPL-2.0
notices.


## Storage transactions and checked file access

`include/fxc/storage.hpp` and the transaction policy in
`src/settings_store_save.cpp` adapt Foxie Products' settings save policy from
Litch commit `b7ec21228afc222905b54d3718de6caf1462c146`. Reviewed source paths
are `lib/cortex/src/settings_store_save.cpp` and
`lib/cortex/src/settings_store_io.cpp` in the private Cortex snapshot at
`dc4700145b4e43e7247cc66c3b9b1fb2ca0af7f2`, plus the product storage adapters
`src/current_game_log_storage.cpp`, `src/game_history_journal_storage.cpp` and
`src/litchcraft_artwork_storage.cpp` at the Litch pin. The shared transaction
preserves candidate verification, retry, pending-file retention, backup
promotion and rollback. Low-level stream operations and mount authorization
remain platform responsibilities. Save never formats after an ordinary mount
failure; explicit reset formatting remains separate.

`include/fxc/file_access.hpp` and `tests/file_access/main.cpp` provide checked
range and complete-chunk helpers adapted from the same pinned Litch storage
helpers. Related Dart sources are `dart/lib/storage.dart`,
`dart/lib/storage_io.dart` and `dart/test/storage_test.dart`; reviewed Foxie
MPL-2.0 sources include `app/lib/src/services/game_library_store.dart`,
`game_history_sync_state_store.dart`, `current_game_receive_store.dart`,
`litchcraft_artwork_store.dart`, `local_player_profile_store.dart`,
`game_library_index.dart`, `litchcraft_artwork_file_backend.dart`,
`app/lib/src/services/app_trace_recorder.dart` and
`app/lib/src/services/ota/pending_ota_target_store.dart`. The Dart helpers
provide serialized queueing, recovery, staged replacement, first-valid reads,
confirmed-missing checks, removal and bounded reads. Product serialization,
format policy and durable file semantics stay with consumers.

The storage transaction tests and in-memory example are original Foxie Products,
LLC software under MPL-2.0. All derived files retain Foxie copyright and
SPDX MPL-2.0 notices. No third-party implementation, product schema or device
SDK is included.

## Companion update recovery

The Dart owner verification, diagnostic snapshots and staged successor
handling derive from Foxie Products, LLC original MPL-2.0 software at
Litch commit `1d91f628b51c051d704599d974e1feb419da717a`.
Reviewed sources under `app/lib/src/services/` are `owner_pairing_session.dart`,
`ota/litch_firmware_uploader.dart`, `ota/ota_update_diagnostics.dart` and
`ota/pending_ota_target_store.dart`. The reusable parts retain the original
license. Product device selection, update intent schema and final image
acceptance stay in the consuming app. No platform SDK code was imported.

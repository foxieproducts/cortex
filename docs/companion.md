# Connect a Dart or Flutter app

Use [cortex_wire](../dart/pubspec.yaml) for the protocol. You can run it in a command-line program or import it into your existing Flutter app. The separate [Flutter starter](../app/lib/main.dart) opens a single **hello world!** screen. It does no discovery, pairing or background work.

## Add the library

With `my_app/` and `cortex/` beside each other, add this entry to `my_app/pubspec.yaml` under your existing dependencies, then run `flutter pub get` or `dart pub get` in the app.

```yaml
dependencies:
  cortex_wire:
    path: ../cortex/dart
```

Use Dart 3.6 or later in the 3.x series for the library. The [starter](../app/pubspec.yaml) has its own Flutter and Dart requirements. To try its home screen, run `flutter pub get` and `flutter test` from `app/`. Use `flutter run -d chrome` with a configured Flutter web toolchain.

## Send one setting

Have your platform adapter turn notifications into complete packets and implement a write that completes when the transport accepts the bytes. Subscribe before activation. Generate a fresh positive nonce that fits in 63 bits for each session.

The following one-command example assumes your firmware implements the v4 handshake, uses topics 1–4, and accepts opcode 1 with a one-byte brightness percentage. These numbers are part of this example’s product contract. The [simulated dimmer](../examples/dimmer/companion.dart) uses a smaller protocol for teaching and cannot serve as this handshake endpoint.

```dart
import 'dart:async';
import 'dart:typed_data';

import 'package:cortex_wire/connection_session.dart';
import 'package:cortex_wire/connection_session_codec.dart';

Future<ConnectionSessionOutcome> setBrightness({
  required Stream<List<int>> packets,
  required ConnectionSessionSend write,
  required int nonce,
  required int percent,
  required void Function(ConnectionSessionPacket) onState,
  required Future<void> Function(CortexConnectionSession) verifyAccess,
}) async {
  RangeError.checkValueInInterval(percent, 0, 100, 'percent');
  final session = CortexConnectionSession(
    packets: packets,
    send: write,
    clientNonce: nonce,
    orderedTopic: 1,
    objectTopic: 2,
    stateTopic: 3,
    reverseObjectTopic: 4,
    stateCapacity: 8,
    reverseObjectCapacity: 8,
    packetMaximum: 20,
  );
  final states = session.states.listen(onState);
  try {
    await session.activate();
    await verifyAccess(session);
    return await session.sendOrdered(1, Uint8List.fromList([percent]));
  } finally {
    try {
      await states.cancel();
    } finally {
      await session.dispose();
    }
  }
}
```

Have `verifyAccess` throw if the selected device or current owner cannot be verified. Enforce permissions on the device as well. Inspect the outcome’s `disposition` and `reason`. Show a pending edit until the device reports the result. If the link drops before the result arrives, reconnect and read the authoritative state before retrying a command with side effects.

## Keep a session open

For a live screen, retain one session for the connection and reuse it across commands. Wire [BluetoothLink](../dart/lib/bluetooth_link.dart) to discovery and teardown as described in [Bluetooth and ownership](bluetooth.md). Keep the [state assembler](state-sync.md) alive across packets and clear it when retiring the connection. A view can stop listening without closing a session used by other views.

Keep file access behind your storage adapter. [Native file operations](../dart/lib/storage_io.dart) and [process-based tests](../dart/lib/virtual_hardware.dart) use `dart:io`. For a browser client, select a browser transport and storage implementation.

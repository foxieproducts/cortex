// SPDX-License-Identifier: MPL-2.0
// Copyright (c) Foxie Products, LLC
import 'dart:async';
import 'dart:io';
import 'dart:typed_data';

import '../../dart/lib/connection_session.dart';
import '../../dart/lib/connection_session_codec.dart';
import '../../dart/lib/settings_sync.dart';

const _clientNonce = 0x1122334455667788;
const _peerNonce = 0x8877665544332211;
const _orderedTopic = 0x123;
const _objectTopic = 0x234;
const _stateTopic = 0x345;
const _reverseObjectTopic = 0x456;
const _stateCapacity = 11;
const _reverseObjectCapacity = 17;

void _check(bool condition, String message) {
  if (!condition) throw StateError(message);
}

Uint8List _controlBody({
  required int code,
  required int token,
  int sequence = 0,
  required Uint8List body,
}) => ConnectionSessionCodec.encode(
  ConnectionSessionPacket(
    kind: ConnectionSessionKind.control,
    code: code,
    token: token,
    sequence: sequence,
    body: body,
  ),
);

Uint8List _opened({
  required int sequence,
  required int token,
  required int maximumBody,
  required int capacity,
  required int lane,
}) {
  final body = Uint8List(10);
  final data = ByteData.sublistView(body);
  data.setUint32(0, token, Endian.little);
  data.setUint16(4, maximumBody, Endian.little);
  body[6] = capacity;
  body[7] = lane;
  return _controlBody(
    code: ConnectionSessionControl.opened,
    token: 1,
    sequence: sequence,
    body: body,
  );
}

/// Executes the product-neutral sender test with a synchronous in-memory peer.
Future<void> runConnectionSenderChecks() async {
  final packets = StreamController<List<int>>(sync: true);
  final centralOpens = <ConnectionSessionPacket>[];
  final peerOpenReplies = <ConnectionSessionPacket>[];
  final orderedWrites = <Uint8List>[];
  final replayed = Completer<void>();

  Future<void> send(Uint8List bytes) async {
    final packet = ConnectionSessionCodec.decode(bytes);
    _check(packet != null, 'sender emits valid v4 packets');
    if (packet!.kind == ConnectionSessionKind.ordered) {
      orderedWrites.add(Uint8List.fromList(bytes));
      if (orderedWrites.length == 2 && !replayed.isCompleted) {
        replayed.complete();
      }
      return; // The peer drops the first Ordered packet at byte level.
    }
    if (packet.kind != ConnectionSessionKind.control) return;
    switch (packet.code) {
      case ConnectionSessionControl.hello:
        final welcome = Uint8List(10);
        final welcomeData = ByteData.sublistView(welcome);
        welcomeData.setUint64(0, _clientNonce, Endian.little);
        welcomeData.setUint16(
          8,
          ConnectionSessionCodec.maximumPacketBytes,
          Endian.little,
        );
        final identity = Uint8List(10);
        final identityData = ByteData.sublistView(identity);
        identityData.setUint64(0, _peerNonce, Endian.little);
        identityData.setUint16(
          8,
          CortexConnectionSession.orderedFeature |
              CortexConnectionSession.stateFeature |
              CortexConnectionSession.objectFeature |
              CortexConnectionSession.reverseObjectFeature |
              0x0060,
          Endian.little,
        );
        packets.add(
          _controlBody(
            code: ConnectionSessionControl.welcome,
            token: 1,
            body: welcome,
          ),
        );
        packets.add(
          _controlBody(
            code: ConnectionSessionControl.identity,
            token: 1,
            body: identity,
          ),
        );
        return;
      case ConnectionSessionControl.ready:
        packets.add(
          _controlBody(
            code: ConnectionSessionControl.activated,
            token: 1,
            body: Uint8List.fromList(packet.body),
          ),
        );
        final state = Uint8List(8);
        final stateData = ByteData.sublistView(state);
        stateData.setUint16(0, _stateTopic, Endian.little);
        state[2] = 1;
        state[3] = _stateCapacity;
        stateData.setUint16(
          4,
          CortexConnectionSession.stateMaximumBody,
          Endian.little,
        );
        packets.add(
          _controlBody(
            code: ConnectionSessionControl.open,
            token: 1,
            sequence: 1,
            body: state,
          ),
        );
        final reverse = Uint8List(8);
        final reverseData = ByteData.sublistView(reverse);
        reverseData.setUint16(0, _reverseObjectTopic, Endian.little);
        reverse[2] = 1;
        reverse[3] = _reverseObjectCapacity;
        reverseData.setUint16(
          4,
          ConnectionSessionCodec.maximumPacketBytes -
              ConnectionSessionCodec.headerBytes,
          Endian.little,
        );
        packets.add(
          _controlBody(
            code: ConnectionSessionControl.open,
            token: 1,
            sequence: 2,
            body: reverse,
          ),
        );
        return;
      case ConnectionSessionControl.open:
        centralOpens.add(packet);
        final lane = packet.body[2];
        packets.add(
          _opened(
            sequence: packet.sequence,
            token: lane == 0 ? 2 : 3,
            maximumBody: lane == 0 ? 10 : 502,
            capacity: lane == 0 ? packet.body[3] : 8,
            lane: lane,
          ),
        );
        return;
      case ConnectionSessionControl.query:
        if (packet.token == 2) {
          final progress = Uint8List(10);
          ByteData.sublistView(progress).setUint32(4, 8, Endian.little);
          packets.add(
            _controlBody(
              code: ConnectionSessionControl.progress,
              token: 2,
              body: progress,
            ),
          );
        }
        return;
      case ConnectionSessionControl.opened:
        peerOpenReplies.add(packet);
        return;
      default:
        return;
    }
  }

  final session = CortexConnectionSession(
    packets: packets.stream,
    send: send,
    clientNonce: _clientNonce,
    packetMaximum: ConnectionSessionCodec.maximumPacketBytes,
    orderedTopic: _orderedTopic,
    orderedCapacity: 8,
    objectTopic: _objectTopic,
    stateTopic: _stateTopic,
    reverseObjectTopic: _reverseObjectTopic,
    stateCapacity: _stateCapacity,
    reverseObjectCapacity: _reverseObjectCapacity,
    firmwareDataOpcode: 0x68,
    firmwareDataTimeout: const Duration(seconds: 8),
    recoveryProbeDelay: const Duration(milliseconds: 20),
    recoveryFailureTimeout: const Duration(seconds: 1),
    receivedHeadCompletionTimeout: const Duration(seconds: 1),
  );

  final unconfigured = CortexConnectionSession(
    packets: const Stream<List<int>>.empty(),
    send: (_) async {},
    clientNonce: _clientNonce + 1,
    objectTopic: _objectTopic,
    stateTopic: _stateTopic,
    reverseObjectTopic: _reverseObjectTopic,
    stateCapacity: _stateCapacity,
    reverseObjectCapacity: _reverseObjectCapacity,
  );
  var rejectedUnconfigured = false;
  try {
    unconfigured.sendObjectBatch([
      (opcode: 0x68, body: Uint8List(1)),
    ], firmwareData: true);
  } on ArgumentError {
    rejectedUnconfigured = true;
  }
  _check(rejectedUnconfigured, 'firmware-data lane must be configured');
  await unconfigured.dispose();

  await session.activate(timeout: const Duration(seconds: 2));
  _check(
    session.peerFeatures == 0x007b,
    'identity retains the full feature mask',
  );
  _check(
    session.connectionToken == 1 && session.streamToken == 2,
    'handshake opens the ordered stream',
  );
  _check(
    session.stateStreamToken != 0 && session.reverseObjectStreamToken != 0,
    'nondefault peer State and reverse Object streams opened',
  );
  _check(
    centralOpens.length == 2 &&
        ByteData.sublistView(
              centralOpens[0].body,
            ).getUint16(0, Endian.little) ==
            _orderedTopic &&
        ByteData.sublistView(
              centralOpens[1].body,
            ).getUint16(0, Endian.little) ==
            _objectTopic,
    'sender opens the configured nondefault Ordered and Object topics',
  );
  _check(
    peerOpenReplies.length == 2 &&
        ByteData.sublistView(
              peerOpenReplies[0].body,
            ).getUint32(0, Endian.little) ==
            0x80000001 &&
        ByteData.sublistView(
              peerOpenReplies[1].body,
            ).getUint32(0, Endian.little) ==
            0x80000002,
    'peer streams use independently allocated central tokens',
  );
  _check(
    session.reverseObjectStreamToken == 0x80000002,
    'a 502-byte reverse Object Open is accepted',
  );

  var rejectedWrongFirmwareOpcode = false;
  try {
    session.sendObjectBatch(
      [(opcode: 0x69, body: Uint8List(1))],
      priority: ConnectionSessionObjectPriority.bulk,
      firmwareData: true,
    );
  } on ArgumentError {
    rejectedWrongFirmwareOpcode = true;
  }
  _check(
    rejectedWrongFirmwareOpcode,
    'firmware-data mode only accepts its configured opcode',
  );

  final pending = session.sendOrdered(0x35, Uint8List.fromList([0x21, 0x22]));
  final observedPending = pending.then<void>((_) {}, onError: (_) {});
  await replayed.future.timeout(const Duration(seconds: 2));
  _check(
    orderedWrites.length == 2 &&
        orderedWrites[0].length == orderedWrites[1].length,
    'lost Ordered bytes are retransmitted',
  );
  for (var index = 0; index < orderedWrites[0].length; index += 1) {
    _check(
      orderedWrites[0][index] == orderedWrites[1][index],
      'retransmission is byte-identical at offset $index',
    );
  }
  await session.dispose();
  await observedPending;
  await packets.close();
  print('product-neutral v4 sender checks passed');
}

final class _Profile {
  const _Profile(this.revision, this.value, [this.extension]);
  final int revision;
  final int value;
  final int? extension;
}

final class _Fragment {
  const _Fragment(this.code, this.identity, this.bytes);
  final int code;
  final int identity;
  final Uint8List bytes;
}

Future<void> runPublishedStateChecks(String executable) async {
  final result = await Process.run(executable, const <String>[]);
  _check(result.exitCode == 0, 'C++ State publisher exits successfully');
  final fragments = <_Fragment>[];
  for (final line in (result.stdout as String).trim().split('\n')) {
    final fields = line.trim().split(RegExp(r'\s+'));
    _check(fields.length == 4, 'C++ publisher emits four fields per frame');
    final code = int.parse(fields[0]);
    final identity = int.parse(fields[1], radix: 16);
    final length = int.parse(fields[2]);
    final hex = fields[3];
    _check(
      identity > 0 && length * 2 == hex.length,
      'C++ frame identity and byte length agree',
    );
    final bytes = Uint8List.fromList([
      for (var index = 0; index < hex.length; index += 2)
        int.parse(hex.substring(index, index + 2), radix: 16),
    ]);
    fragments.add(_Fragment(code, identity, bytes));
  }
  final bases = <int, List<_Fragment>>{};
  final extensions = <int, _Fragment>{};
  for (final fragment in fragments) {
    if (fragment.code >= 70 && fragment.code <= 72) {
      bases.putIfAbsent(fragment.identity, () => <_Fragment>[]).add(fragment);
    } else if (fragment.code == 88) {
      extensions[fragment.identity] = fragment;
    } else {
      throw StateError('unexpected second-product State code ${fragment.code}');
    }
  }
  _check(
    bases.length == 2 && extensions.length == 2,
    'C++ sends two base states and two extensions',
  );
  final grouped = bases.values.toList();
  for (final frames in grouped) {
    frames.sort((a, b) => a.code.compareTo(b.code));
    _check(
      frames.length == 3 &&
          frames.map((f) => f.bytes.length).join(',') == '4,4,2',
      'C++ profile ends in a short two-byte tail',
    );
  }

  final assembler = RevisionedStateAssembler<_Profile>(
    fragmentCodes: const [70, 71, 72],
    fragmentLengths: const [4, 4, 2],
    decode: (bytes) {
      if (bytes.length != 10) return null;
      final data = ByteData.sublistView(bytes);
      return _Profile(
        data.getUint32(0, Endian.little),
        data.getUint32(4, Endian.little),
      );
    },
    revisionOf: (profile) => profile.revision,
    extensions: {
      88: (bytes) => bytes.length == 5
          ? _Profile(
              ByteData.sublistView(bytes).getUint32(0, Endian.little),
              0,
              bytes[4],
            )
          : null,
    },
    join: (base, ext) {
      final extension = ext[88];
      return extension == null
          ? null
          : _Profile(base.revision, base.value, extension.extension);
    },
  );

  final identities = bases.keys.toList();
  final beforeWrap = identities.firstWhere(
    (identity) =>
        ByteData.sublistView(
          Uint8List.fromList([
            ...bases[identity]!.expand((fragment) => fragment.bytes),
          ]),
        ).getUint32(0, Endian.little) ==
        0xfffffffe,
  );
  final afterWrap = identities.firstWhere(
    (identity) =>
        ByteData.sublistView(
          Uint8List.fromList([
            ...bases[identity]!.expand((fragment) => fragment.bytes),
          ]),
        ).getUint32(0, Endian.little) ==
        1,
  );
  final oldFrames = bases[beforeWrap]!
    ..sort((a, b) => a.code.compareTo(b.code));
  for (final frame in oldFrames.reversed) {
    assembler.accept(
      code: frame.code,
      revision: frame.identity,
      body: frame.bytes,
    );
  }
  _check(
    assembler.isIncomplete == false,
    'out-of-order fragments assemble without a mixed draft',
  );
  final oldBase = assembler.accept(
    code: 88,
    revision: extensions.values.firstWhere((f) => f.bytes[0] == 0xfe).identity,
    body: extensions.values.firstWhere((f) => f.bytes[0] == 0xfe).bytes,
  );
  _check(
    oldBase?.revision == 0xfffffffe && oldBase?.extension == 0x31,
    'matching extension joins the assembled old revision',
  );

  final newFrames = bases[afterWrap]!..sort((a, b) => a.code.compareTo(b.code));
  _Profile? fallback;
  for (final frame in newFrames.reversed) {
    fallback =
        assembler.accept(
          code: frame.code,
          revision: frame.identity,
          body: frame.bytes,
        ) ??
        fallback;
  }
  _check(
    fallback?.revision == 1 && fallback?.extension == null,
    'wrapped base revision is published while its old extension is stale',
  );
  final newExtension = extensions.values.firstWhere((f) => f.bytes[0] == 1);
  final joined = assembler.accept(
    code: 88,
    revision: newExtension.identity,
    body: newExtension.bytes,
  );
  _check(
    joined?.revision == 1 && joined?.extension == 0x42,
    'new same-revision extension joins after revision wrap',
  );

  assembler.clear();
  final newTail = newFrames.last;
  final oldHead = oldFrames.first;
  _check(
    assembler.accept(
          code: newTail.code,
          revision: newTail.identity,
          body: newTail.bytes,
        ) ==
        null,
    'draft accepts an out-of-order tail',
  );
  assembler.accept(
    code: oldHead.code,
    revision: oldHead.identity,
    body: oldHead.bytes,
  );
  _check(assembler.isIncomplete, 'a mixed identity cannot publish');
  _Profile? resetValue;
  for (final frame in newFrames) {
    resetValue =
        assembler.accept(
          code: frame.code,
          revision: frame.identity,
          body: frame.bytes,
        ) ??
        resetValue;
  }
  _check(
    resetValue?.revision == 1,
    'newer complete identity replaces mixed draft',
  );
  assembler.clear();
  _Profile? replayAfterReset;
  for (final frame in oldFrames) {
    replayAfterReset =
        assembler.accept(
          code: frame.code,
          revision: frame.identity,
          body: frame.bytes,
        ) ??
        replayAfterReset;
  }
  _check(
    replayAfterReset?.revision == 0xfffffffe,
    'clear resets identity and revision history',
  );
  print('second-product packet-byte State sync checks passed');
}

Future<void> main(List<String> args) async {
  if (args.length != 1) {
    throw ArgumentError('Usage: dart companion.dart <state_sync_example>');
  }
  await runConnectionSenderChecks();
  await runPublishedStateChecks(args.single);
}

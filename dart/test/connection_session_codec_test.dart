// SPDX-License-Identifier: MPL-2.0
// Copyright (c) Foxie Products, LLC
import 'dart:io';
import 'dart:typed_data';

import '../lib/connection_session_codec.dart';

int checks = 0;
int failures = 0;

void check(bool condition, String message) {
  checks++;
  if (!condition) {
    failures++;
    stderr.writeln('FAIL: $message');
  }
}

void throwsFormat(void Function() action, String message) {
  var threw = false;
  try {
    action();
  } on FormatException {
    threw = true;
  }
  check(threw, message);
}

Uint8List fromHex(String hex) => Uint8List.fromList([
      for (var i = 0; i < hex.length; i += 2)
        int.parse(hex.substring(i, i + 2), radix: 16),
    ]);

void sharedVectors() {
  final fixture = File.fromUri(Platform.script.resolve('../../protocol/connection_session_v4.csv'));
  final rows = fixture.readAsLinesSync().where((line) => line.isNotEmpty && !line.startsWith('#'));
  var count = 0;
  var sawOrderedMode = false;
  for (final row in rows) {
    final fields = row.split(',');
    final bytes = fromHex(fields[2]);
    final packet = ConnectionSessionCodec.decode(bytes, packetLimit: 20);
    check((packet != null) == (fields[1] == '1'), fields[0]);
    count++;
    if (packet == null) {
      continue;
    }
    if (fields[0] == 'identity_ordered_mode') {
      final featureFlags = ByteData.sublistView(packet.body).getUint16(8, Endian.little);
      check(packet.kind == ConnectionSessionKind.control &&
          packet.code == ConnectionSessionControl.identity &&
          (featureFlags & 0x0040) == 0x0040,
          'ordered mode identity vector remains recognized');
      sawOrderedMode = true;
    }
    final encoded = ConnectionSessionCodec.encode(packet);
    check(encoded.length == bytes.length, '${fields[0]} round-trip length');
    check(_sameBytes(encoded, bytes), '${fields[0]} byte-exact round trip');
    if (packet.kind == ConnectionSessionKind.control) {
      for (final length in {ConnectionSessionCodec.headerBytes - 1, bytes.length - 1}) {
        check(ConnectionSessionCodec.decode(Uint8List.sublistView(bytes, 0, length)) == null,
            '${fields[0]} truncation to $length');
      }
    }
  }
  check(count == 53, 'all 53 shared protocol vectors were read');
  check(sawOrderedMode, 'ordered-mode identity vector was read');
}

bool _sameBytes(List<int> left, List<int> right) {
  if (left.length != right.length) return false;
  for (var i = 0; i < left.length; i++) {
    if (left[i] != right[i]) return false;
  }
  return true;
}

void negotiatedLimitsAndBounds() {
  for (final lane in [0, 1]) {
    final maximumCapacity = lane == 0
        ? ConnectionSessionCodec.maximumOrderedCapacity
        : ConnectionSessionCodec.maximumReverseCapacity;
    final body = Uint8List.fromList([1, 0, lane, maximumCapacity, 10, 0, 40, 0]);
    final open = ConnectionSessionPacket(
      kind: ConnectionSessionKind.control,
      code: ConnectionSessionControl.open,
      token: 1,
      sequence: 1,
      body: body,
    );
    check(ConnectionSessionCodec.decode(ConnectionSessionCodec.encode(open)) != null,
        'maximum negotiated lane $lane fits');
    body[3] = maximumCapacity + 1;
    throwsFormat(() => ConnectionSessionCodec.encode(open),
        'lane $lane rejects capacity above wire maximum');
  }

  final body = Uint8List.fromList(List.generate(502, (index) => index & 255));
  final packet = ConnectionSessionPacket(
    kind: ConnectionSessionKind.object,
    code: 37,
    token: 12,
    sequence: 2,
    body: body,
  );
  final encoded = ConnectionSessionCodec.encode(packet);
  check(encoded.length == ConnectionSessionCodec.maximumPacketBytes,
      'maximum bulk packet is 512 bytes');
  check(ConnectionSessionCodec.decode(encoded, packetLimit: 244) == null,
      'peer negotiated payload limit caps bulk admission');
  check(ConnectionSessionCodec.decode(encoded, packetLimit: 512) != null,
      'same bulk packet fits the negotiated maximum');
  check(ConnectionSessionCodec.decode(Uint8List(513)) == null,
      'oversized packet is rejected');
  check(ConnectionSessionCodec.decode(encoded, packetLimit: 19) == null,
      'unsupported negotiated minimum is rejected');

  for (final token in [-1, 0, 0x100000000]) {
    throwsFormat(() => ConnectionSessionCodec.encode(ConnectionSessionPacket(
      kind: ConnectionSessionKind.object, code: 37, token: token, sequence: 2, body: body,
    )), 'invalid token $token is rejected');
  }
  for (final sequence in [-1, 0, 0xffffffff, 0x100000000]) {
    throwsFormat(() => ConnectionSessionCodec.encode(ConnectionSessionPacket(
      kind: ConnectionSessionKind.object, code: 37, token: 12, sequence: sequence, body: body,
    )), 'invalid sequence $sequence is rejected');
  }
}

void main() {
  sharedVectors();
  negotiatedLimitsAndBounds();
  stdout.writeln('[CONNECTION_SESSION_CODEC_DART] checks=$checks failures=$failures');
  if (failures != 0) exitCode = 1;
}

// SPDX-License-Identifier: MPL-2.0
// Copyright (c) Foxie Products, LLC

import 'dart:async';
import 'dart:convert';
import 'dart:io';
import 'dart:typed_data';

import '../../dart/lib/connection_session_codec.dart';

typedef Packet = ConnectionSessionPacket;
typedef Kind = ConnectionSessionKind;
typedef Control = ConnectionSessionControl;

void require(bool condition, String message) {
  if (!condition) throw StateError(message);
}

String encode(Packet packet) => ConnectionSessionCodec.encode(
  packet,
).map((v) => v.toRadixString(16).padLeft(2, '0')).join();

Packet decode(String hex) {
  final bytes = Uint8List.fromList([
    for (var i = 0; i < hex.length; i += 2)
      int.parse(hex.substring(i, i + 2), radix: 16),
  ]);
  return ConnectionSessionCodec.decode(bytes, packetLimit: 20) ??
      (throw FormatException('Invalid device packet', hex));
}

class Link {
  Link(this.process)
    : lines = StreamIterator(
        process.stdout.transform(utf8.decoder).transform(const LineSplitter()),
      );

  final Process process;
  final StreamIterator<String> lines;
  int token = 0;

  Future<String> exchange(String request) async {
    process.stdin.writeln(request);
    await process.stdin.flush();
    if (!await lines.moveNext().timeout(const Duration(seconds: 5))) {
      throw StateError('Device closed during $request');
    }
    return lines.current;
  }

  Future<List<Packet>> send(String request) async {
    final reply = await exchange(request);
    final packets = reply.split(' ').map(decode).toList();
    if (request == 'connect') token = packets.first.token;
    require(packets.every((p) => p.token == token), 'Wrong stream');
    require(
      packets.first.kind == Kind.control &&
          packets.first.code == Control.progress,
      'Missing stream progress',
    );
    require(
      packets.last.kind == Kind.state &&
          packets.last.code == 1 &&
          packets.last.body.length == 4,
      'Missing brightness state',
    );
    return packets;
  }

  String setLevel(int sequence, int value) => encode(
    Packet(
      kind: Kind.ordered,
      code: 1,
      token: token,
      sequence: sequence,
      body: Uint8List.fromList([value]),
    ),
  );

  String confirm(int sequence) => encode(
    Packet(
      kind: Kind.control,
      code: Control.confirm,
      token: token,
      sequence: sequence,
      body: Uint8List(0),
    ),
  );

  Future<void> close() async {
    await process.stdin.close();
    await lines.cancel();
    require(await process.exitCode == 0, 'Device exited abnormally');
  }
}

void outcome(List<Packet> reply, int seq, int reason) {
  final packet = reply.singleWhere(
    (p) =>
        p.kind == Kind.control &&
        p.code == Control.outcome &&
        p.sequence == seq,
  );
  require(
    packet.body[0] == (reason == 0 ? 0 : 1) &&
        ByteData.sublistView(packet.body).getUint16(1, Endian.little) == reason,
    'Unexpected outcome for command $seq',
  );
}

Future<void> main(List<String> args) async {
  if (args.length != 1) throw ArgumentError('Pass the dimmer executable path');
  final dir = await Directory.systemTemp.createTemp('cortex-dimmer-');
  final store = '${dir.path}/settings';
  Future<Link> start(int epoch) async {
    final child = await Process.start(args.single, [store, '$epoch']);
    child.stderr.listen(stderr.add);
    return Link(child);
  }

  try {
    final link = await start(1);
    late String first;
    try {
      require(
        await link.exchange('discover') == 'dimmer-v1 level',
        'Discovery',
      );
      final initial = (await link.send('connect')).last;
      final [min, max, defaultLevel, current] = initial.body;
      require(
        current == defaultLevel && initial.sequence == 1,
        'Initial state',
      );
      stdout.writeln('Brightness $min–$max%, default $defaultLevel%');
      first = link.setLevel(1, min);
      final second = link.setLevel(2, max);
      final gap = await link.send(second);
      require(
        gap.first.sequence == 0 &&
            gap.first.body[8] == 2 &&
            gap.last.body.last == current,
        'Gap did not hold command 2',
      );
      require(
        await link.exchange(link.setLevel(2, min)) == 'conflict',
        'Changed retry',
      );
      await link.exchange(
        first,
      ); // Lose both outcomes, then retry the missing command.
      final recovered = await link.send(first);
      outcome(recovered, 1, 0);
      outcome(recovered, 2, 0);
      require(
        recovered.last.sequence == 3 && recovered.last.body.last == max,
        'Lost reply caused reorder or double application',
      );
      final third = link.setLevel(3, max + 1);
      require(
        await link.exchange(third) == 'full',
        'Unconfirmed slots were reused',
      );
      require(
        await link.exchange(link.confirm(3)) == 'bad-receipt',
        'Premature confirmation',
      );
      await link.send(link.confirm(2));
      final rejected = await link.send(third);
      outcome(rejected, 3, 1);
      require(await link.exchange('fail-save') == 'armed', 'Fault injection');
      final failed = await link.send(link.setLevel(4, min));
      outcome(failed, 4, 2);
      require(
        failed.last.sequence == 3 && failed.last.body.last == max,
        'Failed save visible',
      );
      require(
        await link.exchange('disconnect') == 'disconnected',
        'Disconnect',
      );
      final restored = (await link.send('connect')).last;
      require(
        restored.body.last == max && restored.sequence == 3,
        'Reconnect state',
      );
      require(await link.exchange(first) == 'stale', 'Retired stream accepted');
      require(
        await link.exchange('status') == 'revision 3',
        'Diagnostic revision',
      );
      stdout.writeln(
        'Recovered dropped outcomes. Reconnected at $max%, revision 3.',
      );
    } finally {
      await link.close();
    }
    final rebooted = await start(2);
    try {
      final restored = (await rebooted.send('connect')).last;
      require(
        restored.sequence == 3 && restored.body.last == restored.body[1],
        'Last committed value did not survive restart',
      );
      require(
        await rebooted.exchange(first) == 'stale',
        'Pre-reboot token accepted',
      );
      stdout.writeln('Restart preserved the last committed value.');
    } finally {
      await rebooted.close();
    }
  } finally {
    await dir.delete(recursive: true);
  }
}

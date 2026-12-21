// SPDX-License-Identifier: MPL-2.0
// Copyright (c) Foxie Products, LLC

import 'dart:convert';
import 'dart:io';
import 'dart:typed_data';

import '../../dart/lib/connection_session_codec.dart';
import '../../dart/lib/object_framing.dart';

Future<void> main(List<String> args) async {
  if (args.length != 1) {
    throw ArgumentError('usage: companion.dart <receiver>');
  }
  final Uint8List source = Uint8List.fromList(
    utf8.encode('independent object payload'),
  );
  final List<Uint8List> fragments = ObjectFraming.encode(
    source,
    maximumBodyBytes: 10,
    maximumBytes: 100,
  );
  if (fragments.length != 4) {
    throw StateError('Expected four bounded Object fragments.');
  }

  final Process process = await Process.start(args.single, const <String>[]);
  final List<String> failures = <String>[];
  final List<int> accepted = <int>[];
  final ObjectAssembler assembler = ObjectAssembler(maximumBytes: 100);
  Uint8List? complete;
  int retryCount = 0;
  bool sawRetryAfterOne = false;
  for (final int sequence in <int>[1, 3, 2, 3, 4]) {
    final Uint8List packet = ConnectionSessionCodec.encode(
      ConnectionSessionPacket(
        kind: ConnectionSessionKind.object,
        code: 37,
        token: 77,
        sequence: sequence,
        body: fragments[sequence - 1],
      ),
    );
    process.stdin.writeln(
      packet.map((int byte) => byte.toRadixString(16).padLeft(2, '0')).join(),
    );
  }
  await process.stdin.close();
  final List<String> lines = await process.stdout
      .transform(utf8.decoder)
      .transform(const LineSplitter())
      .toList();
  final String stderr = await process.stderr.transform(utf8.decoder).join();
  final int exitCode = await process.exitCode;
  if (exitCode != 0 || stderr.isNotEmpty) {
    throw StateError('Native peer failed ($exitCode): $stderr');
  }

  for (final String line in lines) {
    final List<String> parts = line.split(' ');
    if (parts.first == 'RETRY') {
      if (parts.length != 2 || int.parse(parts[1]) != 3 ||
          accepted.join(',') != '1' || sawRetryAfterOne) {
        failures.add('unexpected retry response: $line');
      } else {
        sawRetryAfterOne = true;
      }
      retryCount++;
      continue;
    }
    if (parts.first != 'ACCEPT' || parts.length != 3) {
      failures.add('unexpected native response: $line');
      continue;
    }
    final int sequence = int.parse(parts[1]);
    if (sequence == 2 && !sawRetryAfterOne) {
      failures.add('sequence two was accepted before the missing-sequence retry');
    }
    accepted.add(sequence);
    final Uint8List body = Uint8List.fromList(<int>[
      for (int index = 0; index < parts[2].length; index += 2)
        int.parse(parts[2].substring(index, index + 2), radix: 16),
    ]);
    complete = assembler.accept(body) ?? complete;
  }
  if (accepted.join(',') != '1,2,3,4') {
    failures.add('receiver accepted $accepted');
  }
  if (retryCount != 1 || !sawRetryAfterOne) {
    failures.add('expected exactly one RETRY 3 between ACCEPT 1 and ACCEPT 2');
  }
  if (complete == null || utf8.decode(complete) != utf8.decode(source)) {
    failures.add('native packet bytes did not reconstruct the source message');
  }
  if (failures.isNotEmpty) throw StateError(failures.join('\n'));
  stdout.writeln('OBJECT_TRANSFER accepted=${accepted.length} reordered=1');
}

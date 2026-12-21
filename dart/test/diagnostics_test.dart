// SPDX-License-Identifier: MPL-2.0
// Copyright (c) Foxie Products, LLC

import 'dart:async';
import 'dart:convert';
import 'dart:io';
import 'dart:typed_data';

import '../lib/connection_session.dart';
import '../lib/connection_session_codec.dart';
import '../lib/diagnostics.dart';
import '../lib/object_framing.dart';
import '../lib/support_collection.dart';
import '../lib/support_snapshot.dart';

void check(bool ok, String context) {
  if (!ok) throw StateError(context);
}

void malformed(void Function() parse) {
  try {
    parse();
  } on FormatException {
    return;
  }
  throw StateError('Malformed evidence accepted');
}

void logging() {
  final decoder = ConsoleLineDecoder(maximumBytes: 5);
  final lines = <String>[];
  decoder.add([97, 0xc3], lines.add);
  check(decoder.startsWithAscii('a'), 'pending prefix');
  decoder.add([0xa9, 13], lines.add);
  decoder.add(utf8.encode('\nold\rnew\n123456\b!\nok\b!\n'), lines.add);
  decoder.add(utf8.encode('lost'), lines.add);
  decoder.clear();
  decoder.add(utf8.encode('12345\n \n'), lines.add);
  check(lines.join('|') == 'aé|new|o!|12345', 'split, overflow, clear and CR');
  var now = 10;
  final log = ActionHistory<int>(limit: 2, clock: () => now++);
  final first = log.begin((_, time) => time);
  final second = log.begin((_, time) => time);
  log.begin((_, time) => time);
  log.finish(first, (_) => true, (_, _) => throw StateError('evicted'));
  log.finish(second, (_) => true, (_, time) => time);
  log.finish(second, (_) => false, (_, _) => throw StateError('replay'));
  check(log.omitted == 1 && log.actions.join(',') == '13,12', 'bounded order');
  final codec = TraceCodec(
    schema: 1,
    maxRecordBytes: 180,
    forbiddenKeyParts: {'private'},
  );
  final time = DateTime.utc(2026);
  String event(int seq, Map<String, Object?> fields) => codec.encode(
    'device.ready',
    fields,
    timestamp: time,
    monotonicMs: 2,
    sequence: seq,
  )!;
  final firstLine = event(1, {
    'private_id': 'abc',
    'seq': 42,
    'note': 'untrusted words',
    'ok': true,
  });
  final fields = jsonDecode(firstLine) as Map;
  check(
    fields['seq'] == 1 &&
        !fields.containsKey('private_id') &&
        fields['note'] == 'redacted' &&
        fields['ok'] == true,
    'trace filter',
  );
  final lastLine = event(2, {'a': 'x' * 64, 'b': 'y' * 64});
  check(jsonDecode(lastLine)['fields_omitted'] == true, 'record budget');
  final window = TraceWindow(
    schema: 1,
    start: time,
    end: time,
    maximumBytes: utf8.encode(lastLine).length,
  );
  window.add([firstLine, '{', lastLine]);
  check(window.jsonLines() == lastLine, 'whole newest records and stable ties');
  final reads = SettingReadDiagnostics()
    ..started()
    ..directAttempted()
    ..fallbackEntered(retry: true)
    ..completed(
      SettingReadOutcome.recovered,
      const Duration(milliseconds: 0x100000000),
    );
  final result = reads.snapshot;
  check(
    result.saturated &&
        result.pending == 0 &&
        result.totalDurationMs == 0xffffffff &&
        result.recovered == 1,
    'saturation',
  );
}

final class Peer implements CortexConnectionSession {
  final receipts = StreamController<ConnectionSessionPacket>.broadcast(
    sync: true,
  );
  @override
  Stream<ConnectionSessionPacket> get objectReceipts => receipts.stream;
  @override
  bool get isActivated => true;
  int sent = 0;
  void Function()? afterResponse;
  @override
  Future<void> sendObjectBatch(
    List<ConnectionSessionObject> objects, {
    ConnectionSessionObjectPriority priority =
        ConnectionSessionObjectPriority.bulk,
    bool atomicMessage = false,
    bool firmwareData = false,
    Future<void>? cancellationFuture,
    List<int>? messageEnds,
    void Function(Map<String, Object?>)? onObservation,
    void Function(int, int)? onAdmissionProgress,
    ConnectionSessionObjectCompletion completion =
        ConnectionSessionObjectCompletion.admitted,
  }) async {
    sent++;
    final request = objects.single;
    final body = request.body;
    final id = ByteData.sublistView(body).getUint32(2, Endian.little);
    check(
      body.length == 6 && body[0] == 1 && body[1] == 1 && request.opcode == 9,
      'incident profile',
    );
    check(id >> 24 == 0xd1 && id & 0xffffff != 0, 'opt in');
    final bytes = Uint8List(136)..setAll(0, [1, 1]);
    for (final echo in [id - 1, id]) {
      ByteData.sublistView(bytes).setUint32(2, echo, Endian.little);
      for (final fragment in ObjectFraming.encode(
        bytes,
        maximumBodyBytes: 12,
        maximumBytes: 500,
      )) {
        receipts.add(
          ConnectionSessionPacket(
            kind: ConnectionSessionKind.object,
            code: 9,
            token: 1,
            sequence: 1,
            body: fragment,
          ),
        );
      }
    }
    afterResponse?.call();
  }

  @override
  dynamic noSuchMethod(Invocation invocation) => super.noSuchMethod(invocation);
}

Future<void> collection() async {
  final owner = SupportCollector();
  var current = true;
  SupportCollectionScope? start() => owner.begin(
    isCurrent: () => current,
    timeout: const Duration(seconds: 2),
  );
  final scope = start()!;
  check(start() == null, 'single flight');
  final peer = Peer();
  final reader = SupportReader(publicOpcode: 8, privateOpcode: 9);
  var allowed = false;
  Future<SupportQueryResult<SupportResponse>> read() => scope.read(
    () => reader.read(
      session: peer,
      section: SupportSection.incident,
      scope: scope,
      isActive: () => current,
      privateAllowed: () => allowed,
      includeCrash: true,
    ),
  );
  check(
    (await read()).outcome == SupportQueryOutcome.unavailable && peer.sent == 0,
    'private access refused before sending',
  );
  allowed = true;
  final result = (await read()).value!;
  check(
    result.request == 0xd1000001 &&
        incidentExtension(result.bytes, result.request, panicResetReason: 4) ==
            null,
    'correlate fragments',
  );
  peer.afterResponse = () => allowed = false;
  check(
    (await read()).value == null && !peer.receipts.hasListener,
    'revoked before native completion',
  );
  final pending = Completer<int>();
  final held = scope.native(() => pending.future);
  owner.stop(SupportQueryOutcome.timedOut);
  try {
    await held;
    throw StateError('Timed out native call returned a value');
  } on SupportCollectionStopped catch (e) {
    check(e.outcome == SupportQueryOutcome.timedOut, 'timeout');
  }
  check(
    (await read()).outcome == SupportQueryOutcome.notAttemptedDeadline,
    'one deadline',
  );
  owner.finish(scope);
  check(start() == null, 'busy until native settle');
  pending.completeError(StateError('late SDK error'));
  await scope.nativeDrained;
  final next = start()!;
  current = false;
  check(
    (await next.read(() async => 1)).outcome ==
        SupportQueryOutcome.sessionChanged,
    'retired connection',
  );
  owner.finish(next);
  await peer.receipts.close();
}

Uint8List unhex(String line) => Uint8List.fromList([
  for (var i = 0; i < line.length; i += 2)
    int.parse(line.substring(i, i + 2), radix: 16),
]);

void wire(String executable) {
  final process = Process.runSync(executable, ['--wire']);
  check(process.exitCode == 0, 'host capture failed');
  final packets = const LineSplitter()
      .convert(process.stdout as String)
      .map(unhex)
      .toList();
  check(packets.length == 3, 'three independent captures');
  final health = PublicHealthSnapshot.decode(packets[0], 7, lastStage: 255);
  check(health.request == 7, 'public correlation');
  malformed(() => PublicHealthSnapshot.decode(packets[0], 8, lastStage: 255));
  final history = SupportHistorySnapshot.decode(packets[1], 8, lastAction: 255);
  check(history.actions.isNotEmpty, 'typed actions');
  packets[1][96] = 0;
  malformed(
    () => SupportHistorySnapshot.decode(packets[1], 8, lastAction: 255),
  );
  final incident = packets[2];
  final ext = incidentExtension(incident, 0xd1000009, panicResetReason: 4)!;
  CrashEvidence decode() => CrashEvidence.decode(
    ext,
    executable: (_) => false,
    validPlatform: (core, _, _, _) => core == 0,
  );
  check(
    decode().has(64) && decode().elfId != '0000000000000000',
    'same-image evidence',
  );
  ext[8] = 3;
  malformed(decode);
  ByteData.sublistView(incident).setUint32(2, 0xd1000000, Endian.little);
  malformed(() => incidentExtension(incident, 0xd1000000, panicResetReason: 4));
}

Future<void> main(List<String> args) async {
  logging();
  await collection();
  if (args.isNotEmpty) wire(args.single);
}

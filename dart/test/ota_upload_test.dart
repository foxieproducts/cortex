// SPDX-License-Identifier: MPL-2.0
// Copyright (c) Foxie Products, LLC

import 'dart:async';
import 'dart:typed_data';

import '../lib/ota_framing.dart';
import '../lib/ota_update_diagnostics.dart';
import '../lib/ota_upload.dart';

void check(bool value, String reason) {
  if (!value) throw StateError(reason);
}

final class Reader implements OtaImageReader {
  Reader(this.offset);
  int offset;
  bool closed = false;
  static final image = '123456789'.codeUnits;
  @override
  Future<Uint8List> read(int count) async {
    final start = offset;
    offset += count;
    return Uint8List.fromList(image.sublist(start, offset));
  }

  @override
  Future<void> close() async => closed = true;
}

enum Mode {
  resume,
  restart,
  refused,
  wrongOffset,
  ahead,
  interrupt,
  noIntent,
  lostEnd,
  endError,
}

Future<void> exercise(Mode mode) async {
  final stream = StreamController<OtaReceipt>.broadcast(sync: true);
  final commands = <String>[];
  Reader? reader;
  var admitted = false;
  var sent = 0;
  var offset = -1;
  var finalCrc = '';
  final prefix = CortexFirmwareUploader.updateCrc32(
    0xffffffff,
    Reader.image.take(3).toList(),
  );
  final uploader = CortexFirmwareUploader(
    connectionToken: 7,
    events: stream.stream,
    maximumControlBytes: 128,
    options: const OtaUploadOptions(
      chunkBytes: 3,
      maximumWindowBytes: 6,
      receiveTimeout: Duration(milliseconds: 100),
    ),
    beforeEnd: () async {
      if (mode == Mode.noIntent) throw StateError('intent store failed');
      admitted = true;
    },
    sendControl: (payload) async {
      final command = payload['cmd'] as String;
      commands.add(command);
      if (command == 'ota_begin') {
        if (mode == Mode.refused) {
          stream.add(
            const OtaReceipt(
              OtaReceiptKind.error,
              detail: 'calibration',
              refusedWhileBusy: true,
            ),
          );
          return true;
        }
        final resumed = mode != Mode.restart;
        final rx = mode == Mode.wrongOffset
            ? 2
            : resumed
            ? 3
            : 0;
        stream.add(
          OtaReceipt(
            OtaReceiptKind.begin,
            rxBytes: rx,
            payload: resumed
                ? {'st': 'begin', 'rx': rx, 'resumed': 1}
                : {'b': 1},
          ),
        );
      } else if (command == 'ota_end') {
        finalCrc = payload['crc32'] as String;
        if (mode == Mode.lostEnd) throw TimeoutException('lost End');
        stream.add(
          OtaReceipt(
            mode == Mode.endError ? OtaReceiptKind.error : OtaReceiptKind.done,
          ),
        );
      }
      return true;
    },
    writeChunk: (bytes, {required reliable}) async {
      if (mode == Mode.interrupt && sent > 0)
        throw const OtaTransferInterrupted();
      sent += bytes.length;
      stream.add(
        OtaReceipt(
          OtaReceiptKind.progress,
          rxBytes: mode == Mode.ahead ? 9 : offset + sent,
        ),
      );
    },
  );
  final snapshots = <OtaUpdateDiagnostics>[];
  final result = await uploader.upload(
    totalBytes: 9,
    onDiagnosticSnapshot: (snapshot) {
      snapshots.add(snapshot);
      throw StateError('observer unavailable');
    },
    openImage: (start) async {
      offset = start;
      return reader = Reader(start);
    },
    prepareResume: () async =>
        OtaResumePrefix(offset: 3, crcState: prefix, offer: 'prefix'),
  );
  check(
    snapshots.first.stage == OtaDiagnosticStage.preparing &&
        snapshots.last.stage == OtaDiagnosticStage.finished,
    'diagnostic lifecycle',
  );
  if (mode == Mode.resume) {
    final last = OtaUpdateDiagnostics.fromJson(snapshots.last.toJson());
    check(
      last.outcome == OtaDiagnosticOutcome.finalized &&
          last.acceptedResumeBytes == 3 &&
          last.confirmedRxBytes == 9,
      'verified receipt and bounded diagnostics',
    );
  }
  check(!stream.hasListener, 'retired receipt listener');
  await stream.close();
  check(reader == null || reader!.closed, 'reader closed');
  if (mode == Mode.refused) {
    check(
      commands.join(',') == 'ota_begin' &&
          reader == null &&
          result is OtaTransferFailed &&
          result.retryableReadiness &&
          !result.retryableTransfer,
      'busy refusal cannot abort unrelated work',
    );
    return;
  }
  if (mode == Mode.resume ||
      mode == Mode.restart ||
      mode == Mode.lostEnd ||
      mode == Mode.endError) {
    check(
      admitted && commands.join(',') == 'ota_begin,ota_end',
      'End exactly once and no Abort',
    );
    check(
      offset == (mode == Mode.restart ? 0 : 3) && offset + sent == 9,
      'accepted position',
    );
    check(finalCrc == 'cbf43926', 'whole-image CRC');
    check(
      mode == Mode.resume || mode == Mode.restart
          ? result is OtaTransferFinalized
          : result is OtaTransferPendingVerification,
      'End classification',
    );
  } else {
    check(
      !admitted && commands.join(',') == 'ota_begin,ota_abort',
      'failure before End',
    );
    check(
      result is OtaTransferFailed &&
          result.retryableTransfer == (mode == Mode.interrupt),
      'retry classification',
    );
    if (mode == Mode.interrupt) {
      final failure = result as OtaTransferFailed;
      check(
        failure.confirmedRxBytes == 6 && failure.acceptedResumeBytes == 3,
        'confirmed prefix',
      );
    }
    if (mode == Mode.wrongOffset)
      check(reader == null && sent == 0, 'wrong acknowledgement never reads');
    if (mode == Mode.ahead)
      check(sent == 3, 'invented credit stops next chunk');
  }
}

Future<void> main() async {
  for (final mode in Mode.values) {
    await exercise(mode);
  }
  check(
    otaResumeOffset(31, 33, sectorBytes: 8) == 16,
    'one volatile sector excluded',
  );
  check(
    otaResumeOffset(100, 32, sectorBytes: 8) == 16,
    'offset remains below image length',
  );
  final budget = OtaRetryBudget(maximumFailures: 2);
  for (final offset in [0, 8, 8, 4, 16]) {
    budget.interrupted(acceptedResumeBytes: offset, confirmedRxBytes: 20);
    check(
      budget.exhausted == (offset == 4 || offset == 16),
      'only new verified offsets replenish retries',
    );
  }
  final assembler = OtaStatusAssembler(maximumStatusBytes: 9);
  final packets = OtaFraming.encodeControl(
    Uint8List.fromList(Reader.image),
    maximumBodyBytes: 6,
    maximumControlBytes: 9,
  );
  check(assembler.accept(packets.first) == null, 'partial status');
  packets.first[4] = 0;
  check(assembler.accept(packets[1]) == null, 'middle');
  check(
    String.fromCharCodes(assembler.accept(packets.last)!) == '123456789',
    'owned status',
  );
  for (final invalid in [
    [1, 3, 1, 0, 1, 2],
    [1, 2, 1],
    [1, 1, 10, 0, 1],
  ]) {
    try {
      assembler.accept(Uint8List.fromList(invalid));
      throw StateError('invalid status accepted');
    } on FormatException {
      /* expected */
    }
  }
  var reads = 0;
  final gate = Completer<int?>();
  try {
    await readOtaEvidence<int, int>(
      5,
      (_) {
        reads++;
        return gate.future;
      },
      (v) => v == 5,
      retryWhile: (v) => v == null,
      timeout: const Duration(milliseconds: 10),
      retryDelay: Duration.zero,
    );
    throw StateError('unresolved read must time out');
  } on TimeoutException {
    gate.complete(null);
    await Future<void>.delayed(Duration.zero);
    check(reads == 1, 'late read cannot spawn a retry');
  }
  var current = true;
  final stale = await readOtaEvidence<int, int>(
    5,
    (_) async {
      current = false;
      return 1;
    },
    (_) => current,
    retryWhile: (_) => false,
    timeout: const Duration(seconds: 1),
    retryDelay: Duration.zero,
  );
  check(stale == null, 'retired channel cannot establish success');
}

// SPDX-License-Identifier: MPL-2.0
// Copyright (c) Foxie Products, LLC
import 'dart:async';
import 'dart:convert';
import 'dart:io';
import 'dart:typed_data';

import '../../dart/lib/ota_upload.dart';

final class Reader implements OtaImageReader {
  Reader(this.bytes, this.offset);
  final Uint8List bytes;
  int offset;
  bool closed = false;

  @override
  Future<Uint8List> read(int count) async {
    final int end = (offset + count).clamp(0, bytes.length);
    final Uint8List chunk = Uint8List.fromList(bytes.sublist(offset, end));
    offset = end;
    return chunk;
  }

  @override
  Future<void> close() async => closed = true;
}

Future<OtaTransferResult> attempt(
  String executable,
  Uint8List image, {
  required bool interruptFirstChunk,
}) async {
  final Process process = await Process.start(executable, const []);
  final StreamController<OtaReceipt> receipts =
      StreamController<OtaReceipt>.broadcast(sync: true);
  final Completer<void> abortSeen = Completer<void>();
  final Completer<void> doneSeen = Completer<void>();
  Object? nativeFailure;
  bool intentRecorded = false;
  int chunksAccepted = 0;
  Reader? reader;
  process.stdout
      .transform(utf8.decoder)
      .transform(const LineSplitter())
      .listen(
        (line) {
          final List<String> parts = line.split(' ');
          switch (parts.first) {
            case 'BEGIN':
              receipts.add(
                OtaReceipt(
                  OtaReceiptKind.begin,
                  payload: {
                    'st': 'begin',
                    'rx': int.parse(parts[1]),
                    'proto': 2,
                    'chunk': int.parse(parts[2]),
                    'window': 8,
                    'burst': 2,
                  },
                  rxBytes: int.parse(parts[1]),
                ),
              );
            case 'PROGRESS':
              receipts.add(
                OtaReceipt(
                  OtaReceiptKind.progress,
                  rxBytes: int.parse(parts[1]),
                ),
              );
            case 'DONE':
              receipts.add(const OtaReceipt(OtaReceiptKind.done));
              if (!doneSeen.isCompleted) doneSeen.complete();
            case 'ABORTED':
              if (!abortSeen.isCompleted) abortSeen.complete();
            default:
              nativeFailure = StateError('Native receiver: $line');
              receipts.add(OtaReceipt(OtaReceiptKind.error, detail: line));
              if (!doneSeen.isCompleted) doneSeen.complete();
          }
        },
        onError: (Object error) {
          nativeFailure = error;
          if (!doneSeen.isCompleted) doneSeen.complete();
        },
      );
  process.stderr.transform(utf8.decoder).listen(stderr.write);
  final CortexFirmwareUploader uploader = CortexFirmwareUploader(
    connectionToken: interruptFirstChunk ? 1 : 2,
    maximumControlBytes: 191,
    events: receipts.stream,
    sendControl: (Map<String, Object> control) async {
      final String command = control['cmd'] as String;
      if (command == 'ota_begin') {
        process.stdin.writeln('B ${control['size']} ${control['chunk']}');
      } else if (command == 'ota_end') {
        if (!intentRecorded) {
          throw StateError('End was sent before the durable intent callback.');
        }
        process.stdin.writeln('E ${control['size']} ${control['crc32']}');
      } else if (command == 'ota_abort') {
        process.stdin.writeln('A');
      } else {
        return false;
      }
      await process.stdin.flush();
      return true;
    },
    writeChunk: (List<int> bytes, {required bool reliable}) async {
      if (interruptFirstChunk && chunksAccepted == 1) {
        throw const OtaTransferInterrupted();
      }
      final String hex = bytes
          .map((int value) => value.toRadixString(16).padLeft(2, '0'))
          .join();
      process.stdin.writeln('C $hex');
      await process.stdin.flush();
      ++chunksAccepted;
    },
    beforeEnd: () async {
      intentRecorded = true;
    },
    options: const OtaUploadOptions(
      chunkBytes: 8,
      maximumWindowBytes: 8,
      reliableBurst: 2,
    ),
  );
  OtaTransferResult? result;
  try {
    result = await uploader.upload(
      totalBytes: image.length,
      openImage: (int offset) async {
        return reader = Reader(image, offset);
      },
    );
    if (interruptFirstChunk) {
      if (result is! OtaTransferFailed ||
          !result.retryableTransfer ||
          result.confirmedRxBytes != 8) {
        throw StateError(
          'Interrupted attempt was not retryable: ${result.runtimeType}, ${result.message}, ${result is OtaTransferFailed ? result.retryableTransfer : false}, native=$nativeFailure',
        );
      }
      await abortSeen.future.timeout(const Duration(seconds: 2));
    } else {
      if (result is! OtaTransferFinalized) {
        throw StateError('Dart sender did not finalize: ${result.message}');
      }
      await doneSeen.future.timeout(const Duration(seconds: 2));
    }
  } finally {
    final bool readerClosed = reader?.closed ?? false;
    await process.stdin.close();
    final int exitCode = await process.exitCode.timeout(
      const Duration(seconds: 2),
      onTimeout: () {
        process.kill(ProcessSignal.sigkill);
        return -1;
      },
    );
    await receipts.close();
    if (!readerClosed) throw StateError('Uploader did not close its reader.');
    if (nativeFailure != null || exitCode != 0) {
      throw StateError('receiver failed: $nativeFailure ($exitCode)');
    }
  }
  return result;
}

Future<void> main(List<String> args) async {
  if (args.length != 1)
    throw ArgumentError('usage: dart companion.dart <receiver>');
  final Uint8List image = Uint8List.fromList('independent OTA peer'.codeUnits);
  final OtaTransferResult first = await attempt(
    args.single,
    image,
    interruptFirstChunk: true,
  );
  if (first is! OtaTransferFailed)
    throw StateError('Expected first attempt to interrupt.');
  final OtaTransferResult recovered = await attempt(
    args.single,
    image,
    interruptFirstChunk: false,
  );
  if (recovered is! OtaTransferFinalized)
    throw StateError('Fresh retry did not finalize.');
  stdout.writeln(
    'Interrupted attempt cleaned up; a fresh session uploaded ${image.length} real bytes and verified CRC.',
  );
}

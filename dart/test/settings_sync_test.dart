// SPDX-License-Identifier: MPL-2.0
// Copyright (c) Foxie Products, LLC
import 'dart:typed_data';

import '../lib/settings_sync.dart';

final class _Snapshot {
  const _Snapshot(this.revision, this.value, [this.extension]);
  final int revision;
  final int value;
  final int? extension;
}

void _check(bool condition, String message) {
  if (!condition) throw StateError(message);
}

Uint8List _baseBytes(int revision, int value) {
  final bytes = Uint8List(8);
  final data = ByteData.sublistView(bytes);
  data.setUint32(0, revision, Endian.little);
  data.setUint32(4, value, Endian.little);
  return bytes;
}

Uint8List _extensionBytes(int revision, int value) {
  final bytes = Uint8List(5);
  final data = ByteData.sublistView(bytes);
  data.setUint32(0, revision, Endian.little);
  bytes[4] = value;
  return bytes;
}

RevisionedStateAssembler<_Snapshot> _assembler() =>
    RevisionedStateAssembler<_Snapshot>(
      fragmentCodes: const [70, 71],
      fragmentLengths: const [4, 4],
      decode: (bytes) => bytes.length == 8
          ? _Snapshot(
              ByteData.sublistView(bytes).getUint32(0, Endian.little),
              ByteData.sublistView(bytes).getUint32(4, Endian.little),
            )
          : null,
      revisionOf: (value) => value.revision,
      extensions: {
        88: (bytes) => bytes.length == 5
            ? _Snapshot(
                ByteData.sublistView(bytes).getUint32(0, Endian.little),
                0,
                bytes[4],
              )
            : null,
      },
      join: (base, extensions) {
        final extension = extensions[88];
        return extension == null
            ? null
            : _Snapshot(base.revision, base.value, extension.extension);
      },
    );

void main() {
  _check(isNewerRevision32(1, 0xfffffffe), 'uint32 revision wraps forward');
  _check(!isNewerRevision32(0xfffffffe, 1), 'pre-wrap revision is stale');
  _check(!isNewerRevision32(4, 4), 'equal revisions are not newer');
  _check(!isNewerRevision32(0x80000001, 1), 'half-range is ambiguous');

  final assembler = _assembler();
  final original = _baseBytes(0xfffffffe, 1234);
  final first = Uint8List.fromList(original.sublist(0, 4));
  final second = Uint8List.fromList(original.sublist(4));
  _check(
    assembler.accept(code: 71, revision: 0x100, body: second) == null,
    'out-of-order tail remains incomplete',
  );
  second.fillRange(0, second.length, 0);
  _check(assembler.isIncomplete, 'partial base is reported incomplete');
  final initial = assembler.accept(code: 70, revision: 0x100, body: first);
  _check(
    initial?.revision == 0xfffffffe && initial?.value == 1234,
    'base fragments assemble with copied bytes',
  );
  first.fillRange(0, first.length, 0);
  final extension = assembler.accept(
    code: 88,
    revision: 0x900,
    body: _extensionBytes(0xfffffffe, 7),
  );
  _check(extension?.extension == 7, 'same-revision extension joins the base');

  final wrapped = _baseBytes(1, 4321);
  assembler.accept(
    code: 71,
    revision: 0x101,
    body: Uint8List.fromList(wrapped.sublist(4)),
  );
  final fallback = assembler.accept(
    code: 70,
    revision: 0x101,
    body: Uint8List.fromList(wrapped.sublist(0, 4)),
  );
  _check(
    fallback?.revision == 1 &&
        fallback?.value == 4321 &&
        fallback?.extension == null,
    'new base falls back while its extension is stale',
  );
  _check(
    assembler.isIncomplete,
    'stale extension marks joined state incomplete',
  );
  final wrappedExtension = assembler.accept(
    code: 88,
    revision: 0x901,
    body: _extensionBytes(1, 9),
  );
  _check(
    wrappedExtension?.revision == 1 && wrappedExtension?.extension == 9,
    'extension revision follows the base across uint32 wrap',
  );
  _check(
    assembler.accept(code: 88, revision: 0x901, body: _extensionBytes(1, 10)) ==
        null,
    'duplicate extension identity is ignored',
  );

  final next = _baseBytes(2, 99);
  _check(
    assembler.accept(
          code: 70,
          revision: 0x201,
          body: Uint8List.fromList(next.sublist(0, 4)),
        ) ==
        null,
    'new frame begins with its own identity',
  );
  _check(
    assembler.accept(
          code: 71,
          revision: 0x202,
          body: Uint8List.fromList(next.sublist(4)),
        ) ==
        null,
    'mixed identity tail cannot complete a frame',
  );
  _check(assembler.isIncomplete, 'mixed frames leave only a draft');
  final completed = assembler.accept(
    code: 70,
    revision: 0x202,
    body: Uint8List.fromList(next.sublist(0, 4)),
  );
  _check(
    completed?.revision == 2 && completed?.value == 99,
    'replacement frame completes without mixed bytes',
  );
  _check(
    assembler.accept(
          code: 70,
          revision: 0x202,
          body: Uint8List.fromList(next.sublist(0, 4)),
        ) ==
        null,
    'published base identity is replay-suppressed',
  );

  final stale = _baseBytes(0xfffffffe, 2);
  assembler.accept(
    code: 70,
    revision: 0x301,
    body: Uint8List.fromList(stale.sublist(0, 4)),
  );
  _check(
    assembler.accept(
          code: 71,
          revision: 0x301,
          body: Uint8List.fromList(stale.sublist(4)),
        ) ==
        null,
    'stale decoded revision is rejected',
  );
  _check(
    assembler.accept(code: 70, revision: 0x301, body: Uint8List(3)) == null,
    'malformed fragment length is rejected',
  );
  assembler.clear();
  _check(!assembler.isIncomplete, 'clear resets drafts and published state');
  _check(
    assembler.accept(
          code: 70,
          revision: 0x202,
          body: Uint8List.fromList(next.sublist(0, 4)),
        ) ==
        null,
    'reset permits a new snapshot with prior identity',
  );
  _check(
    assembler
            .accept(
              code: 71,
              revision: 0x202,
              body: Uint8List.fromList(next.sublist(4)),
            )
            ?.value ==
        99,
    'reset snapshot completes',
  );
  print('revisioned State sync checks passed');
}

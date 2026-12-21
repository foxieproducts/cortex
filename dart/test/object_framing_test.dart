// SPDX-License-Identifier: MPL-2.0
// Copyright (c) Foxie Products, LLC

import 'dart:async';
import 'dart:typed_data';

import '../lib/object_framing.dart';
import '../lib/object_recovery.dart';

void check(bool ok, String reason) {
  if (!ok) throw StateError(reason);
}

void invalid(void Function() fn) {
  try {
    fn();
    throw StateError('Accepted a malformed fragment');
  } on FormatException {
    return;
  }
}

Uint8List bytes(List<int> values) => Uint8List.fromList(values);

Future<void> main() async {
  final pieces = ObjectFraming.encode(
    bytes([10, 11, 12, 13, 14]),
    maximumBodyBytes: 5,
    maximumBytes: 5,
  );
  check(
    pieces.map((p) => p.join(',')).join('|') ==
        '1,1,5,0,10|1,0,11,12,13|1,2,14',
    'wire envelope',
  );
  final strict = ObjectAssembler(maximumBytes: 5);
  final latest = ObjectAssembler(maximumBytes: 5, replaceIncomplete: true);
  final single = bytes([1, 3, 1, 0, 7]);
  strict.accept(pieces.first);
  invalid(() => strict.accept(single));
  latest.accept(pieces.first);
  check(latest.accept(single)?.single == 7, 'new Begin replaces stale bytes');
  for (final bad in <List<int>>[
    [],
    [1],
    [1, 3, 1, 0],
    [0, 3, 1, 0, 1],
    [1, 7, 1, 0, 1],
    [1, 3, 0, 0, 1],
    [1, 3, 6, 0, 1],
    [1, 3, 1, 0, 1, 2],
    [1, 1, 1, 0, 1],
    [1, 3, 2, 0, 1],
    [1, 2, 1],
  ]) {
    invalid(() => strict.accept(bytes(bad)));
    check(strict.accept(single)?.single == 7, 'malformed input resets');
  }
  strict.accept(pieces.first);
  invalid(() => strict.accept(bytes([1, 2, 1])));
  invalid(() => strict.accept(pieces[1]));
  invalid(
    () => ObjectFraming.encode(
      Uint8List(1),
      maximumBodyBytes: 4,
      maximumBytes: 2,
    ),
  );
  invalid(
    () => ObjectFraming.encode(
      Uint8List(65536),
      maximumBodyBytes: 20,
      maximumBytes: 65536,
    ),
  );
  invalid(
    () => ObjectAssembler(maximumBytes: 512, minimumBytes: 8).accept(single),
  );
  final image = Uint8List.fromList(List<int>.generate(512, (i) => i & 255));
  for (final limit in [5, 10, 20, 234, 502, 516]) {
    final assembler = ObjectAssembler(maximumBytes: 512);
    final parts = ObjectFraming.encode(
      image,
      maximumBodyBytes: limit,
      maximumBytes: 512,
    );
    check(parts.first[2] == 0 && parts.first[3] == 2, 'little endian');
    Uint8List? complete;
    for (final p in parts) {
      check(complete == null && p.length <= limit, 'bounded fragment');
      complete = assembler.accept(p);
      p.fillRange(0, p.length, 0);
    }
    check(complete?.join(',') == image.join(','), 'assembly owns prefix bytes');
  }

  final batches = objectBatches<int>([
    [1, 2],
    [3],
    [4, 5, 6, 7],
    [8],
  ], maximumFragments: 3).toList();
  check(
    batches.length == 3 &&
        batches[0].messageEnds.join(',') == '2,3' &&
        batches[1].fragments.length == 4,
    'complete message boundaries',
  );
  final admitted = <int>[];
  for (final batch in batches) {
    final observe = batch.observe(admitted.add)!;
    for (var i = 1; i <= batch.fragments.length; i++) {
      observe(i, batch.fragments.length);
      observe(i, batch.fragments.length);
      observe(i - 1, batch.fragments.length);
    }
  }
  check(admitted.join(',') == '1,2,3,4', 'progress counts whole messages once');

  var queries = 0;
  Future<void> query() async {
    queries++;
  }

  Future<int> retry() async => 8;
  final write = Completer<void>();
  check(
    await recoverObjectReceipt(
          receipt: Future.value(7),
          submission: write.future,
          query: query,
          afterQuery: retry,
        ) ==
        7,
    'early receipt',
  );
  write.completeError(StateError('late submission failure'));
  final receipt = Completer<int>();
  final observing = recoverObjectReceipt(
    receipt: receipt.future,
    submission: Future<void>.value(),
    query: query,
    afterQuery: retry,
  );
  await Future<void>.delayed(Duration.zero);
  receipt.complete(9);
  check(
    await observing == 9 && queries == 0,
    'local completion is not admission',
  );
  check(
    await recoverObjectReceipt<int>(
              receipt: Future.error(TimeoutException('lost')),
              query: query,
              afterQuery: retry,
            ) ==
            8 &&
        queries == 1,
    'query once',
  );
  final late = Completer<int>();
  try {
    await recoverObjectReceipt(
      receipt: late.future,
      submission: Future<void>.error(StateError('offline')),
      query: query,
      afterQuery: retry,
    );
    throw ArgumentError('failed submission accepted');
  } on StateError catch (error) {
    check(
      error.message == 'offline' && queries == 1,
      'preserve terminal errors',
    );
  }
  late.completeError(TimeoutException('late receipt'));
  try {
    await recoverObjectReceipt<int>(
      receipt: Future.error(TimeoutException('lost')),
      query: query,
      afterQuery: () async => throw TimeoutException('still missing'),
    );
    throw StateError('retry succeeded unexpectedly');
  } on TimeoutException catch (error) {
    check(queries == 2 && error.message == 'still missing', 'bounded retry');
  }
}

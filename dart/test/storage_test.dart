// SPDX-License-Identifier: MPL-2.0
// Copyright (c) Foxie Products, LLC

import 'dart:async';
import 'dart:convert';
import 'dart:io';

import '../lib/storage.dart';
import '../lib/storage_io.dart';

void check(bool condition) {
  if (!condition) throw StateError('Storage assertion failed');
}

Future<void> fails<T extends Object>(Future<void> Function() action) async {
  try {
    await action();
  } on T {
    return;
  }
  throw StateError('Expected $T');
}

Future<void> main() async {
  final queue = StorageQueue();
  final gate = Completer<void>();
  final first = queue.run<void>(() async {
    await gate.future;
    throw const FormatException();
  });
  var advanced = false;
  final second = queue.run(() async {
    advanced = true;
    return 7;
  });
  await Future<void>.delayed(Duration.zero);
  check(!advanced);
  gate.complete();
  await fails<FormatException>(() => first);
  check(await second == 7 && advanced);
  final old = recoverValue(
    current: 'bad',
    previous: () => '3',
    decode: int.parse,
  );
  check(old.value == 3 && old.recovered && old.rejected);
  final absent = recoverValue(
    current: null,
    previous: () => null,
    decode: int.parse,
  );
  check(absent.value == null && !absent.recovered && !absent.rejected);
  final current = recoverValue(
    current: '4',
    previous: () => throw StateError('unused'),
    decode: int.parse,
  );
  check(current.value == 4 && !current.recovered);
  var writes = 0;
  await fails<StateError>(
    () => saveValue(
      encoded: '5',
      current: '4',
      validate: int.parse,
      writePrevious: (_) async => false,
      writeCurrent: (_) async {
        ++writes;
        return true;
      },
      backupError: 'backup',
      writeError: 'write',
    ),
  );
  check(writes == 0);

  final dir = await Directory.systemTemp.createTemp('cortex-storage-');
  try {
    final primary = File('${dir.path}/sample');
    final previous = File('${primary.path}.previous');
    final store = StagedFile(primary);
    Future<int> read(File file) async =>
        (await readJsonObject(file, 16))['n'] as int;
    Future<void> save(String text) =>
        store.replace(utf8.encode(text), validate: read, previous: previous);
    await save('{"n":1}');
    await save('{"n":2}');
    check(await read(previous) == 1 && await read(primary) == 2);
    await fails<FormatException>(() => save('{'));
    check(await read(primary) == 2 && !await store.temporary.exists());
    await primary.writeAsString('{');
    final recovered = await readFirstValid([primary, previous], read);
    check(recovered?.value == 1 && recovered?.source == previous);
    await save('{"n":3}');
    check(await read(previous) == 1);
    await fails<StateError>(
      () => store.replace(
        utf8.encode('{"n":4}'),
        validate: read,
        previous: previous,
        beforePublish: () async => throw StateError('interrupted'),
      ),
    );
    check(await read(primary) == 3 && !await store.temporary.exists());
    final backupScratch = StagedFile(previous).temporary;
    await Directory(backupScratch.path).create();
    await fails<FileSystemException>(() => save('{"n":5}'));
    check(await read(primary) == 3 && await read(previous) == 3);
    await Directory(backupScratch.path).delete();
    await fails<FormatException>(() => readBounded(primary, 6));
    check((await readBounded(primary, 7)).length == 7);
    await removeFile(primary);
    await removeFile(primary);
    check(await confirmedMissing(primary));
    await store.temporary.writeAsString('interrupted');
    await fails<FileSystemException>(() => store.createIntent([1]));
    check(await store.temporary.readAsString() == 'interrupted');
    await removeFile(store.temporary);
    await store.createIntent([7]);
    check((await primary.readAsBytes()).single == 7);
    await fails<FileSystemException>(() => store.createIntent([8]));
    check(
      (await primary.readAsBytes()).single == 7 &&
          (await store.temporary.readAsBytes()).single == 8,
    );
    await removeFile(store.temporary);
    await fails<StateError>(
      () => store.replaceIntent([
        9,
      ], verifyPrimary: () async => throw StateError('authority changed')),
    );
    check((await primary.readAsBytes()).single == 7);
    check((await store.temporary.readAsBytes()).single == 9);
    await removeFile(store.temporary);
    await store.replaceIntent(
      [10],
      verifyPrimary: () async {
        check((await primary.readAsBytes()).single == 7);
      },
    );
    check((await primary.readAsBytes()).single == 10);
    final link = Link(store.temporary.path);
    await link.create(previous.path);
    await fails<FileSystemException>(() => save('{"n":6}'));
    check(await read(previous) == 3);
    await link.delete();
    await link.create('${dir.path}/missing');
    check(!await confirmedMissing(store.temporary));
    await fails<FileSystemException>(() => removeFile(store.temporary));
  } finally {
    await dir.delete(recursive: true);
  }
}

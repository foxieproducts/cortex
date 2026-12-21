// SPDX-License-Identifier: MPL-2.0
// Copyright (c) Foxie Products, LLC

import '../../dart/lib/virtual_hardware.dart';

void check(bool value, String message) {
  if (!value) throw StateError(message);
}

Future<void> main(List<String> arguments) async {
  final lamp = await VirtualDeviceProcess.start(arguments.single);
  Future<Map<String, dynamic>> step(int at, bool down, {bool capture = true}) =>
      lamp.request({'op': 'step', 'at': at, 'down': down, 'capture': capture});
  try {
    await step(1, true);
    await step(6, false);
    await step(9, true, capture: false);
    final before = await step(28, true);
    check(before['light'] == false && before['sequence'] == 3, 'Bounce');
    final pressed = await step(29, true);
    check(pressed['light'] == true && pressed['sequence'] == 4, 'Press');
    try {
      await step(10, false);
      throw ArgumentError('Device accepted reversed time');
    } on StateError catch (error) {
      check(error.message.contains('invalid input'), 'Rejection reason');
    }
    final history = await Future.wait([
      for (final index in [0, 1])
        lamp.request({'op': 'history', 'index': index}),
    ]);
    check(
      history.first['at'] == 28 && history.last['at'] == 29,
      'History order',
    );
    check(lamp.pendingRequestCount == 0, 'Unsettled requests');
    final peer = await VirtualDeviceProcess.start(arguments.single);
    try {
      check(
        (await peer.request({'op': 'step', 'at': 0, 'down': false}))['light'] ==
            false,
        'State leaked between devices',
      );
    } finally {
      await peer.close();
    }
  } finally {
    await lamp.close();
  }

  var deliveries = 0;
  var cancelled = false;
  final pipe = VirtualNotificationPipe(() => cancelled = true);
  final subscription = pipe.listen((bytes) => deliveries += bytes.single);
  pipe.deliver([1]);
  await subscription.cancel();
  pipe.deliver([2]);
  check(cancelled && deliveries == 1, 'Ordinary delivery after cancellation');
  pipe.deliver([4], lateCallback: true);
  check(deliveries == 5, 'Explicit stale callback was lost');
  await pipe.close();
  print(
    'Virtual switch, indicator, history, isolation and late callback passed.',
  );
}

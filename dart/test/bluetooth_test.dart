// SPDX-License-Identifier: MPL-2.0
// Copyright (c) Foxie Products, LLC

import 'dart:async';
import 'dart:typed_data';

import '../lib/bluetooth_link.dart';
import '../lib/bluetooth_recovery.dart';
import '../lib/connection_session.dart';
import '../lib/connection_session_codec.dart';
import '../lib/owner_pairing.dart';

void check(bool ok, String message) {
  if (!ok) throw StateError(message);
}

Future<void> fails<T>(Future<T> Function() action) async {
  try {
    await action();
  } on StateError {
    return;
  }
  throw StateError('Expected a retired or refused operation');
}

final class NativeEvents implements BluetoothPairingRecoveryGateway {
  final keys = StreamController<BluetoothPairingKeyMissing>.broadcast(
    sync: true,
  );
  final failures = StreamController<BluetoothPairingBondFailed>.broadcast(
    sync: true,
  );
  @override
  Stream<BluetoothPairingKeyMissing> get keyMissing => keys.stream;
  @override
  Stream<BluetoothPairingBondFailed> get bondFailures => failures.stream;
  @override
  Future<void> watchDevice(String? deviceId, int generation) async {}
  @override
  dynamic noSuchMethod(Invocation invocation) => super.noSuchMethod(invocation);
}

final class Peer implements CortexConnectionSession {
  final updates = StreamController<ConnectionSessionPacket>.broadcast(
    sync: true,
  );
  @override
  Stream<ConnectionSessionPacket> get states => updates.stream;
  @override
  bool get isActivated => true;
  @override
  Future<ConnectionSessionOutcome> sendOrdered(
    int opcode,
    Uint8List body, {
    bool Function()? canIssue,
  }) async {
    check(opcode == 5 && body.join(',') == '1,3,1,0,1', 'selected profile');
    return const ConnectionSessionOutcome(
      sequence: 1,
      disposition: ConnectionSessionDisposition.applied,
      reason: 0,
      domainRevision: 0,
      domainDigest: 0,
    );
  }

  void emit(int code, int revision, List<int> body) {
    updates.add(
      ConnectionSessionPacket(
        kind: ConnectionSessionKind.state,
        code: code,
        token: 13,
        sequence: revision,
        body: Uint8List.fromList(body),
      ),
    );
  }

  @override
  dynamic noSuchMethod(Invocation invocation) => super.noSuchMethod(invocation);
}

Future<void> main() async {
  final link = BluetoothLink<Object>();
  final gate = Completer<Object?>();
  final retired = Object();
  Future<Object?> open(String id) =>
      link.open(id, activated: (_) => false, start: (_) => gate.future);
  final first = open('a');
  check(
    identical(first, open('a')) && await open('b') == null,
    'one opening per peer',
  );
  final issued = link.generation;
  check(
    !link.retain(issued, 'b', Object()),
    'a different peer cannot take over an opening link',
  );
  final held = Completer<void>();
  final started = Completer<void>();
  final writing = link.serializeWrite(() {
    started.complete();
    return held.future;
  });
  await started.future;
  var staleWrites = 0;
  final queued = link.serializeWrite(() async {
    staleWrites++;
  });
  final cancelled = fails(() => link.untilRetired(writing));
  link.retire();
  await cancelled;
  check(!link.retain(issued, 'a', retired), 'old generation denied');
  final live = Object();
  check(link.retain(link.generation, 'b', live), 'replacement installed');
  gate.complete(retired);
  check(
    await first == null && identical(link.session, live),
    'stale open ignored',
  );
  check(await open('a') == null, 'foreign peer cannot reuse this session');
  await link.serializeWrite(() async {});
  held.complete();
  await fails(() => queued);
  check(staleWrites == 0, 'retired queue skipped');
  final cleanup = Completer<void>();
  late Future<void> nested;
  final closing = link.disconnect(() {
    nested = link.disconnect(() => throw StateError('duplicate cleanup'));
    return cleanup.future;
  });
  check(identical(closing, nested), 'reentrant disconnect joins cleanup');
  cleanup.complete();
  await closing;
  check(link.disconnecting == null, 'cleanup released');

  final native = NativeEvents();
  var failed = 0;
  var missing = 0;
  final watch = BluetoothBondWatch(
    native,
    currentGeneration: () => link.generation,
    onFailure: (_) {
      failed++;
    },
    onMissing: (id, reason) {
      check(
        id == 'B' &&
            reason == BluetoothPairingRecoveryReason.savedEncryptionKeyMissing,
        'correct missing key classification',
      );
      missing++;
    },
  );
  await watch.watch('B', link.generation);
  native.failures.add(const BluetoothPairingBondFailed('a', 1));
  native.failures.add(const BluetoothPairingBondFailed('B', 0));
  native.failures.add(const BluetoothPairingBondFailed('b', 1));
  native.keys.add(
    const BluetoothPairingKeyMissing('b', 1, encryptionKeyMissing: true),
  );
  link.retire();
  native.failures.add(const BluetoothPairingBondFailed('b', 1));
  check(failed == 1 && missing == 1, 'only current native events');
  await watch.dispose();
  await native.keys.close();
  await native.failures.close();

  final peer = Peer();
  final profile = PairingProfile(
    orderedOpcode: 5,
    statusCode: 6,
    identityLowCode: 7,
    identityHighCode: 8,
    eitherEnd: 1,
  );
  CortexOwnerPairingSession<Peer, PairingStatus> pairing([
    String? expected,
    bool physical = false,
  ]) => CortexOwnerPairingSession<Peer, PairingStatus>(
    peer,
    profile: profile,
    adaptStatus: (value) => value,
    identityUnavailable: const FormatException(),
    readinessTimeout: const Duration(seconds: 1),
    nativeSecurityTimeout: const Duration(seconds: 2),
    expectedOwnerIdentity: expected,
    allowVerifiedOwnerPhysicalPairing: physical,
  );
  final claim = pairing();
  final low = List<int>.filled(8, 1);
  final high = List<int>.filled(8, 2);
  peer.emit(6, 1, [1, 1, 0, 4, 0, 0, 0, 0]);
  peer.emit(7, 1, low);
  peer.emit(8, 1, high);
  await claim.begin(phoneInitiated: true);
  check(
    !claim.ready && claim.takeNativeBondAttempt() == null,
    'ordered receipt cannot grant ownership',
  );
  peer.emit(6, 2, [1, 3, 0, 20, 2, 0, 0, 0]);
  check(claim.takeNativeBondAttempt() == null, 'wrong attempt');
  peer.emit(6, 3, [1, 3, 0, 20, 1, 0, 0, 0]);
  check(
    claim.takeNativeBondAttempt() == 1 && claim.takeNativeBondAttempt() == null,
    'one native attempt',
  );
  peer.emit(6, 4, [1, 5, 0, 7, 1, 0, 0, 0]);
  check(claim.ready, 'owner with proven identity');
  peer.emit(6, 5, [1, 7, 0, 4, 0, 0, 0, 0]);
  check(!claim.ready, 'immediate revocation');
  await claim.dispose();
  check(claim.durableIdentity == null, 'retirement hides identity');
  await fails(() => claim.begin());

  final saved = pairing('01010101010101010202020202020202');
  await fails(() => saved.begin());
  peer.emit(6, 6, [1, 5, 0, 7, 0, 0, 0, 0]);
  peer.emit(7, 6, low);
  peer.emit(8, 5, high);
  check(!saved.ready, 'mixed revisions cannot prove identity');
  peer.emit(8, 6, high);
  check(saved.ready, 'exact saved identity');
  peer.emit(6, 7, [1, 5, 0, 7, 0, 0, 0, 0]);
  peer.emit(7, 7, high);
  peer.emit(8, 7, high);
  check(!saved.ready, 'changed identity permanently revoked');
  await saved.dispose();
  final alias = pairing('01010101010101010202020202020202', true);
  peer.emit(6, 8, [1, 6, 8, 13, 0, 0, 0, 0]);
  peer.emit(7, 8, low);
  await fails(() => alias.begin());
  peer.emit(8, 8, high);
  await alias.begin(phoneInitiated: true);
  peer.emit(6, 9, [1, 3, 0, 21, 1, 0, 0, 0]);
  check(!alias.ready, 'physical consent is still pending');
  peer.emit(6, 10, [1, 5, 0, 7, 1, 0, 0, 0]);
  check(alias.ready, 'same identity and matching physical attempt');
  await alias.dispose();
  final wrong = pairing('01010101010101010202020202020202', true);
  peer.emit(6, 11, [1, 6, 8, 13, 0, 0, 0, 0]);
  peer.emit(7, 11, high);
  peer.emit(8, 11, high);
  await fails(() => wrong.begin());
  await wrong.dispose();
  await peer.updates.close();
}

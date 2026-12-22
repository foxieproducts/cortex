# Bluetooth ownership and connection epochs

## Durable owner pairing

`fxc::OwnerPairingController<Profile>` owns the pairing state machine while
the consumer supplies protocol and persistence types through `Profile`:

- `Reason`, `ProtocolState`, and `Record` preserve the consumer's typed states.
- `Persistence` supplies receipt-based `SaveOwnerRecord`,
  `SaveAddingJournal`, `GetOutcome`, and `Release` operations.
- `PeerSet` and `AddBaseline` provide checked inventory and the pre-add
  snapshot required to restore an owned peer set after a failed addition.
- `MaxPeers` bounds accepted complete inventories. `EitherEnd` is the
  wildcard value; every physical input is below it.

Boot only accepts ownership from an available complete inventory. Pairing and
unpairing require an explicit arm and physical confirmation. Effects carry
monotonic nonzero tokens; acknowledge only the exact pending token. Persistence
receipts remain owned until their outcomes are observed and released. If
release fails, use `RetryReceiptRelease`; the state machine will not reuse the
receipt. An unavailable inventory never means that no keys exist.

The controller does not read radio security, delete native bonds, write a
product record, or decide who may request pairing. The consumer performs each
effect, supplies the checked security/inventory result, persists records, and
applies consent and access rules. `examples/owner_pairing/` shows a small host
profile and simulated persistence backend.

## Dart connection and owner adapters

`BluetoothLink<S>` owns one logical connection generation, the retained session,
and serialized writes. The platform adapter chooses the peer, performs BLE
discovery and subscription, and carries out physical teardown. It should call
`retain(generation, peer, session)` as soon as a session exists, before waiting
for activation or owner verification. A partially activated session may already
have changed the peer, so retaining it lets a retry reconnect instead of
reusing uncertain state. `open` shares an in-flight activation for that peer;
`untilRetired` and `serializeWrite` stop work from an old generation, and
`retire` invalidates that generation synchronously before cleanup finishes.

`BluetoothBondWatch` adapts the platform recovery gateway. The gateway supplies
key-missing and bond-failure events, pairing repair/start operations, and
settings navigation. The watch filters events against both the watched device
and current connection generation so delayed OS events cannot affect a new
peer. Virtual or non-bonding transports can use
`UnavailableBluetoothPairingRecovery`.

`CortexOwnerPairingSession<S, T>` consumes ordered session packets and projects
the pairing status and coherent durable identity. The consumer supplies its
status type adapter, stream codes, physical-input wildcard, product exception,
and readiness/security timeouts. The adapter remains responsible for starting
the wire session, native bond/security operations, persistence, physical
consent, and product access decisions. It may authorize a saved owner only
after the session is activated, the durable identity fragments agree with the
current status revision, and the pairing status permits that owner. A phone
initiated bond attempt is taken once through `takeNativeBondAttempt` after
those checks. The helper does not select a peer, grant product access, or
replace platform bond recovery.

## Connection epochs

`fxc::ConnectionEpoch` tracks ingress and active connection generations and
projects a read/write subscription only for the current epoch. Advance and
activate with `AdvanceConnectionEpoch` and `ActivateConnectionEpoch`; reject
queued work unless `OwnsConnectionEpoch` is true. `OnReadWriteSubscribe`
records both the value and the ingress epoch, while `HasReadWriteSubscription`
reports the active projection.

Both reset and activation accept an optional tracked-request cleanup callback;
the callback runs immediately after the active epoch changes. Activation also
accepts a separate one-shot race hook between reading the subscription revision
and storing its projection. The retry loop re-reads if a subscription callback
raced that window. Product cleanup and test coordination remain caller-owned.

Build and run the standalone owner, epoch, and pairing wire tests with the
normal Cortex CMake and CTest commands in the [README](../README.md).

## Reconnect with physical consent

A saved-owner reconnect normally verifies only. If a user explicitly selects
a changed transport identifier, a product may opt into
`allowVerifiedOwnerPhysicalPairing` for that attempt. Require the expected
identity on the current link before beginning. The peer must still authorize
a physical add-peer flow and report readiness for the matching attempt.
A missing identity half, changed identity, refusal or retired link cannot
authorize access. Keep the choice of device and any saved-record update
in the product.

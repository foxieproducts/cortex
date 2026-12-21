# Portable diagnostics

Cortex provides small fixed-capacity pieces for support and diagnostic data.
The consumer owns product enums, records, permissions, storage and transport.

`fxc::ConsoleInputBuffer<Capacity>` is a bounded character ring. Ordinary
`Enqueue` writes what fits. `BeginStagedRecord`, `AppendStaged` and
`CommitStagedRecord` let a transport assemble a complete record without
exposing a partial command to the reader. `DiscardStagedRecord` abandons the
pending record. The default capacity is 256 bytes.

`fxc::SupportActionHistory<Action, Kind, Origin, Outcome, Limit,
DefaultOrigin>` keeps a bounded, ordered action history. The consumer defines
the types and supplies a monotonic millisecond clock. A sequence returned by
`Begin` can be updated with `SetKind` and settled once with `Finish`; stale or
evicted sequences cannot modify newer entries. The sixth template argument
sets the default origin without storing it in each history object.

`fxc::support_snapshot::EncodePublic` writes the stable 106-byte public
health capsule. `EncodeHistory` writes an 80-byte header followed by up to 20
20-byte action rows. Both return zero when the destination is too short.
`EncodeIncident` uses consumer-provided progress and crash callbacks. The
progress callback must write exactly 54 bytes for each of the two progress
records. The normal incident is 136 bytes; a valid, opted-in request may append
the 44-byte crash evidence record. The helper checks output size and progress
record widths before querying retained crash evidence.

`fxc::crash_record` supplies the fixed retained evidence layout and checksum
operations. `Publish` commits an evidence record, `Valid` checks panic state,
ELF identity and checksum, and `Consume` copies only valid evidence while
clearing the retained magic in all cases. The target owns panic hooks and
retained-memory placement.

`fxc::SupportTransfer<Capacity>` holds one bounded support reply and pumps one
fragment only when the consumer's epoch and access predicate allows it and the
transport has credit. The consumer supplies public/private opcodes and the
permission predicate. `Reset` discards the pending reply while preserving the
outgoing fragment revision; it does not wipe memory or control the request
identity.

The standalone Dart helpers separate collection lifetime, access policy and
decoding. Finish a `SupportCollector` scope in `finally`; when a native call
outlives the scope, wait for its late native drain before starting another
collection. `SupportReader` checks both `privateAllowed` and `isActive` while
collecting private incident data. Crash evidence requires explicit request
opt-in and still passes the platform validators before it is exposed. A
`TraceCodec` applies bounded record encoding and field filtering, while
`ConsoleLineDecoder` only turns incoming bytes into lines and prefixes; each
consumer remains responsible for its own storage and field policy.

The standalone diagnostics test exercises these pieces. The example uses an
independent dimmer-shaped consumer. With Dart 3.6+ available, CTest also passes
the example executable to the Dart test, which decodes the actual C++ public,
history and incident packet bytes:

```sh
cmake -S . -B build -DBUILD_TESTING=ON
cmake --build build
ctest --test-dir build -R '^(diagnostics|support_transfer|diagnostics_example|diagnostics_dart)$' --output-on-failure
```

See [PROVENANCE.md](../PROVENANCE.md) for source history and licensing.

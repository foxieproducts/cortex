# Connection and State synchronization

Cortex provides a product-neutral v4 sender and fragmented State helpers.
Consumers choose their topics, capacities, State schema, extension codes,
firmware-data opcode and timeout. Cortex contains no product opcode table or
State field layout.

## Dart connection sender

`CortexConnectionSession` in `dart/lib/connection_session.dart` owns v4
negotiation, ordered delivery and repair, Object admission/backpressure,
State reads, reverse Object sending and reverse Object reception. It sends
cumulative receipts for accepted reverse packets while retaining the repair
obligation until a complete object is available. A consumer supplies the packet stream,
send function, nonce, topics and capacities:

```dart
final session = CortexConnectionSession(
  packets: notifications,
  send: writePacket,
  clientNonce: nonce,
  orderedTopic: 0x123,
  objectTopic: 0x234,
  stateTopic: 0x345,
  reverseObjectTopic: 0x456,
  stateCapacity: 11,
  reverseObjectCapacity: 17,
);
```

If firmware-data Object submissions are needed, also pass the product's
`firmwareDataOpcode` and `firmwareDataTimeout`; marking a submission as
firmware data without both values is rejected. `peerFeatures` exposes the full
negotiated feature mask. Product adapters can extend the base class and define
their own names and policy. State bodies remain limited to 10 bytes per packet;
reverse Objects use the negotiated packet maximum.

## Fragmented State and revisions

`fxc::StateIdentity` calculates the nonzero State identity used by the v4
codec. `fxc::PublishStateFragments<FragmentBytes>` publishes a fixed byte array
in order, with a smaller final fragment when needed. The code callback maps
indices to product-defined byte codes, and the publish callback receives each
code, identity, byte pointer and length. It allocates no memory.

`fxc::RetainedState<Capacity, PacketBytes, Burst>` holds one latest complete
v4 State packet per code in fixed storage. Publish before a stream is bound,
then `Bind(token, capacity, maximumBody)` to retoken and queue the retained
values. `Publish` replaces a code's pending value, `Replay(predicate)` marks
matching retained values pending, `Select(allowed, priority)` chooses the next
eligible code, `Copy` writes the selected packet into caller storage, and
`Accept` retires it after transport acceptance. The consumer supplies the
allowed-code, priority and query predicates; they carry product authorization
and schema policy. `Unbind()` ends the negotiated stream while keeping the
latest packet bytes for a later bind. `Clear()` also deletes those values.
Keep calls serialized by the product's owner.

On Dart, `RevisionedStateAssembler<T>` accepts code, opaque transport identity
and copied bytes. The consumer supplies fragment codes and exact lengths,
decoders, an application revision accessor, extension decoders and a join
callback. It assembles out-of-order fragments, rejects mixed or malformed
assemblies, suppresses repeated identities and orders uint32 application
revisions with `isNewerRevision32`. `clear()` retires all draft and published
identity history for a new connection.

Run the standalone example and tests with:

```sh
cmake -S . -B build -DBUILD_TESTING=ON
cmake --build build
ctest --test-dir build --output-on-failure
```

When Dart is available during CMake configuration, CTest runs the sender test,
assembler test and `state_sync_companion`. The companion launches the C++
example and consumes its actual packet bytes in reverse fragment order,
including a short tail and a revision wrap. The same test independently drives
a simulated peer through a dropped ordered command and byte-identical retry.
See [the example source](../examples/state_sync/main.cpp) and
[companion](../examples/state_sync/companion.dart).

## Object transfer lanes

`fxc::ObjectReceiver<PacketBytes>` retains one complete pending forward packet
and one exact accepted-packet witness. Call `Receive` with the full v4 packet
and ingress ordinal, pass its owned `ObjectPacketView` to the product owner,
then call `Accept` or `Reject`. The owner may retain a credit on acceptance and
later release it with `ReturnCredit`. The receiver checks the negotiated token,
packet/body limits, next sequence and grant; the product still decides whether
the opcode is allowed and when an admitted object has completed its work.

`fxc::ObjectSender<Capacity, PacketBytes>` stores reverse Object packets in
fixed slots. The product passes its authorization predicate to `Publish`,
`Select`, `Copy`, `HasBulk` and `Query`. After a transport write succeeds, call
`AcceptOutput(nowMs)` to start recovery timing. If the transport refuses a
notification, keep the same selection for a byte-identical retry; call
`CancelSelection` only when another lane needs to preempt it. Feed validated
cumulative receipt fields to `ApplyProgress` and the owner's monotonic clock to
`Update`. Stream negotiation, cross-lane priority, authorization and timer
policy remain with the product adapter.

The standalone `object_transfer_companion` test sends real v4 packet bytes from
Dart to a host C++ receiver. It deliberately sends sequence 3 before sequence
2, observes the receiver's retry response, retransmits the missing packet and
uses C++ framing validation plus Dart `ObjectAssembler` to compare the
reconstructed payload. Run it with `ctest --test-dir build -R object_transfer`.
See [the receiver](../examples/object_transfer/receiver.cpp) and
[the Dart peer](../examples/object_transfer/companion.dart).

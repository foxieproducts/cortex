# Keep settings and transfers in sync

Choose the wire operation by the guarantee your app needs.

| Operation | Example | When to advance |
| --- | --- | --- |
| Ordered command | Set brightness to 75% | Check the command outcome. An acknowledgement of receipt can arrive before execution. |
| State | Display brightness and its revision | Apply a complete, validated revision. A newer value can replace a queued value for the same code. |
| Object | Transfer a preset or firmware image | Respect receiver credit, then check the product’s completion result after reassembly. |

## Agree on the wire contract

Match the topic IDs, opcodes, fragment codes, lengths and capacity limits on both sides. The [v4 codec](../include/fxc/connection_session_codec.hpp) uses a 10-byte header and a negotiated packet maximum of 20–512 bytes. The ordered capacity is at most 16, and the overall window limit is 64. Select smaller bounds when memory or link scheduling requires it. State bodies use up to 10 bytes per packet. Reverse objects use the negotiated packet maximum.

Start with the [Dart session example](companion.md). The sender negotiates the session, repairs missing ordered packets and tracks object admission. Check `peerFeatures` before enabling optional operations. For firmware data, configure both `firmwareDataOpcode` and `firmwareDataTimeout`. The firmware must validate authorization, keep commands ordered and return their outcomes. See the [receive window example](../examples/ordered_receive_window/main.cpp).

## Assemble one revision at a time

A fragment identity answers “do these bytes belong together?” A revision answers “is this value newer?” Never order snapshots by their CRC identity.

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

After the [host build](../README.md), run `ctest --test-dir build -R state_sync --output-on-failure` with Dart available at configure time. The [state companion](../examples/state_sync/companion.dart) launches the C++
example and consumes its actual packet bytes in reverse fragment order,
including a short tail and a revision wrap. The same test independently drives
a simulated peer through a dropped ordered command and byte-identical retry.
See the [firmware example](../examples/state_sync/main.cpp).

## Transfer an object with bounded memory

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

The `object_transfer_companion` test sends real v4 packet bytes from
Dart to a host C++ receiver. It deliberately sends sequence 3 before sequence
2, observes the receiver's retry response, retransmits the missing packet and
uses C++ framing validation plus Dart `ObjectAssembler` to compare the
reconstructed payload. Run it with `ctest --test-dir build -R object_transfer`.
See [the receiver](../examples/object_transfer/receiver.cpp) and
[the Dart peer](../examples/object_transfer/companion.dart).

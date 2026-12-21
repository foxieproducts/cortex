// SPDX-License-Identifier: MPL-2.0
// Copyright (c) Foxie Products, LLC

#include "fxc/object_transfer.hpp"

#include <array>
#include <cstdio>
#include <cstdlib>

namespace wire = fxc::connection_session_codec;

namespace fxc {
struct ObjectTransferTestPeer {
  template <typename Sender>
  static void SetNext(Sender &sender, uint32_t sequence) {
    sender.nextSequence_ = sequence;
    sender.grantThrough_ = wire::LAST_SEQUENCE;
    sender.confirmedThrough_ = sequence - 1U;
    sender.terminalThrough_ = sequence - 1U;
  }
  template <typename Receiver> static void SaturateGrant(Receiver &receiver) {
    receiver.grantThrough_ = wire::LAST_SEQUENCE;
  }
};
} // namespace fxc

namespace {
int failures = 0;
void Check(bool condition, const char *message) {
  if (condition) return;
  ++failures;
  std::printf("FAIL: %s\n", message);
}

template <size_t Capacity = wire::MAX_PACKET_BYTES>
std::array<uint8_t, Capacity> Packet(uint32_t token, uint32_t sequence,
                                     uint8_t code, uint8_t value,
                                     size_t &size) {
  std::array<uint8_t, Capacity> bytes{};
  const wire::PacketView packet{{wire::Kind::Object, code, token, sequence},
                                {&value, 1U}};
  Check(wire::Codec::Encode(packet, {bytes.data(), bytes.size()}, size) ==
            wire::Error::None,
        "test packet encodes");
  return bytes;
}

void ReceiverOwnsAndDeduplicatesPackets() {
  fxc::ObjectReceiver<20U> receiver;
  Check(receiver.Start(41U, 2U, 10U), "small receiver uses an in-range default packet limit");
  size_t size = 0U;
  auto first = Packet<20U>(41U, 1U, 7U, 0x31U, size);
  fxc::ObjectPacketView packet;
  Check(receiver.Receive({first.data(), size}, 900U, packet) ==
            fxc::ObjectTransferResult::Ok,
        "next Object is admitted");
  first[size - 1U] = 0x99U;
  Check(packet.body[0] == 0x31U && packet.ingressOrdinal == 900U,
        "pending callback view owns bytes and ordinal");
  Check(receiver.Receive({first.data(), size}, 901U, packet) ==
            fxc::ObjectTransferResult::Conflict,
        "changed pending replay conflicts");
  first[size - 1U] = 0x31U;
  Check(receiver.Receive({first.data(), size}, 901U, packet) ==
            fxc::ObjectTransferResult::NoCapacity,
        "exact pending replay does not re-admit work");
  Check(receiver.Accept(41U, 1U, true) == fxc::ObjectTransferResult::Ok,
        "owner can retain credit after accepting work");
  Check(receiver.Receive({first.data(), size}, 902U, packet) ==
            fxc::ObjectTransferResult::Ok,
        "accepted exact replay is acknowledged");
  first[size - 1U] = 0x32U;
  Check(receiver.Receive({first.data(), size}, 902U, packet) ==
            fxc::ObjectTransferResult::Conflict,
        "changed accepted replay conflicts");
  Check(receiver.HeldCredits() == 1U && receiver.ReturnCredit(99U) == false,
        "stale credit release is rejected");
  Check(receiver.ReturnCredit(41U) && receiver.HeldCredits() == 0U,
        "held credit is released exactly once");
  fxc::ObjectTransferTestPeer::SaturateGrant(receiver);
  Check(receiver.RequestReceipt(41U, 2U) == fxc::ObjectTransferResult::Ok &&
            receiver.TakeRequestedReceipt() == 2U,
        "receipt query is retained for adapter response");
  Check(receiver.RequestReceipt(41U, 0U) == fxc::ObjectTransferResult::Ok,
        "zero query requests current cumulative receipt");
  auto second = Packet<20U>(41U, 2U, 7U, 0x55U, size);
  Check(receiver.Receive({second.data(), size}, 903U, packet) ==
            fxc::ObjectTransferResult::Ok,
        "next packet can be admitted at saturated grant");
  Check(receiver.Accept(41U, 2U, true) == fxc::ObjectTransferResult::Ok &&
            receiver.GrantThrough() == wire::LAST_SEQUENCE,
        "saturated grant remains saturated after acceptance");
  Check(receiver.ReturnCredit(41U) &&
            receiver.GrantThrough() == wire::LAST_SEQUENCE,
        "held credit is released successfully without wrapping a saturated grant");
  Check(!receiver.ReturnCredit(41U), "credit release reports false without held credit");
}

void SenderPreservesRefusedOutputAndRepairsHoles() {
  fxc::ObjectSender<3U, 20U> sender;
  auto allowed = [](uint8_t code) { return code == 7U || code == 8U; };
  Check(sender.Start(51U, 3U, 10U, 10U, 80U), "sender starts with injected grants and timers");
  const uint8_t a = 0x41U, b = 0x42U, c = 0x43U;
  Check(sender.Publish(7U, 1U, &a, 1U, false, allowed), "publish sequence one");
  Check(sender.Publish(8U, 2U, &b, 1U, true, allowed), "publish sequence two");
  Check(sender.Publish(7U, 3U, &c, 1U, true, allowed), "publish sequence three");
  Check(!sender.Publish(9U, 4U, &a, 1U, false, allowed), "product predicate blocks unknown opcode");
  Check(sender.Select(allowed) && sender.SelectedSequence() == 1U,
        "oldest pending packet is selected");
  std::array<uint8_t, 20U> first{}, retry{};
  size_t firstSize = 0U, retrySize = 0U;
  Check(sender.Copy(first.data(), first.size(), firstSize, allowed), "selected bytes can be copied");
  Check(sender.Copy(retry.data(), retry.size(), retrySize, allowed) &&
            firstSize == retrySize && first == retry,
        "transport refusal leaves a byte-identical retry selected");
  sender.CancelSelection();
  Check(!sender.HasSelected() && sender.Select(allowed) && sender.SelectedSequence() == 1U,
        "preemption cancels selection without dropping pending bytes");
  Check(sender.AcceptOutput(100U), "accepted notify begins recovery timer");
  Check(sender.Select(allowed) && sender.SelectedSequence() == 2U &&
            sender.AcceptOutput(100U),
        "initial sequence two notification drains before retry checks");
  Check(sender.Select(allowed) && sender.SelectedSequence() == 3U &&
            sender.AcceptOutput(100U),
        "initial sequence three notification drains before retry checks");
  sender.Update(109U);
  Check(!sender.Select(allowed), "no retry before injected recovery interval");
  sender.Update(110U);
  Check(sender.Select(allowed) && sender.SelectedSequence() == 1U,
        "oldest retry becomes eligible at interval");
  Check(sender.ApplyProgress(1U, 1U, 3U, 0b010U, 111U) ==
            fxc::ObjectTransferResult::Ok,
        "delayed progress confirms a selected retry and identifies sequence two's hole");
  Check(!sender.HasSelected() && sender.ConfirmedThrough() == 1U,
        "progress retires selected bytes without a notify callback");
  Check(sender.Select(allowed) && sender.SelectedSequence() == 2U,
        "bitmap gap marks sequence two for repair without another timer update");
  Check(sender.ApplyProgress(3U, 2U, 3U, 0U, 113U) ==
            fxc::ObjectTransferResult::Ok,
        "delayed receipt can confirm selected hole repair");
  Check(!sender.HasSelected() && sender.ConfirmedThrough() == 2U,
        "cumulative progress retires selected hole repair");
  Check(sender.Query(99U, allowed) == fxc::ObjectTransferResult::Unexpected,
        "query for missing sequence is unexpected");
  Check(sender.Query(3U, allowed) == fxc::ObjectTransferResult::Ok,
        "query re-arms a matching permitted sequence");
  Check(sender.Select(allowed) && sender.SelectedSequence() == 3U,
        "queried sequence becomes eligible");
  Check(sender.ApplyProgress(4U, 1U, 3U, 0U, 114U) ==
            fxc::ObjectTransferResult::Conflict,
        "direct progress rejects terminal ahead of its grant");
  Check(sender.ApplyProgress(3U, 4U, 3U, 0U, 114U) ==
            fxc::ObjectTransferResult::Conflict,
        "direct progress rejects confirmation ahead of terminal");
  Check(sender.ApplyProgress(3U, 1U, wire::LAST_SEQUENCE + 1U, 0U, 114U) ==
            fxc::ObjectTransferResult::Conflict,
        "direct progress rejects grant beyond the final usable sequence");
  Check(sender.ApplyProgress(3U, 1U, 3U, 0b100U, 114U) ==
            fxc::ObjectTransferResult::Conflict,
        "direct progress rejects bitmap outside grant");

  fxc::ObjectSender<2U, 20U> final;
  Check(final.Start(61U, 2U, 10U, 1U, 8U), "saturated sender starts");
  fxc::ObjectTransferTestPeer::SetNext(final, wire::LAST_SEQUENCE);
  Check(final.Publish(7U, 3U, &a, 1U, false, allowed) &&
            final.LastPublishedSequence() == wire::LAST_SEQUENCE && !final.HasCredit(),
        "last usable sequence publishes without wrapping");
}
} // namespace

int main() {
  ReceiverOwnsAndDeduplicatesPackets();
  SenderPreservesRefusedOutputAndRepairsHoles();
  std::printf("[OBJECT_TRANSFER] failures=%d\n", failures);
  return failures == 0 ? 0 : 1;
}

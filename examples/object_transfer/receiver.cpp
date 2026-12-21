// SPDX-License-Identifier: MPL-2.0
// Copyright (c) Foxie Products, LLC

#include "fxc/object_transfer.hpp"
#include "fxc/object_framing.hpp"

#include <array>
#include <cstdio>
#include <iostream>
#include <string>

int main() {
  fxc::ObjectReceiver<> receiver;
  if (!receiver.Start(77U, 4U, 100U)) return 2;
  size_t expected = 0U;
  size_t written = 0U;
  std::string line;
  while (std::getline(std::cin, line)) {
    if (line.size() < 2U || line.size() > 1024U || (line.size() & 1U) != 0U) {
      std::cout << "BAD\n" << std::flush;
      continue;
    }
    std::array<uint8_t, fxc::connection_session_codec::MAX_PACKET_BYTES> bytes{};
    size_t count = line.size() / 2U;
    for (size_t index = 0U; index < count; ++index) {
      unsigned value = 0U;
      if (std::sscanf(line.c_str() + index * 2U, "%2x", &value) != 1) {
        count = 0U;
        break;
      }
      bytes[index] = static_cast<uint8_t>(value);
    }
    if (count == 0U) {
      std::cout << "BAD\n" << std::flush;
      continue;
    }
    fxc::ObjectPacketView packet;
    const auto result = receiver.Receive({bytes.data(), count}, count, packet);
    if (result == fxc::ObjectTransferResult::NoCapacity) {
      fxc::connection_session_codec::PacketView decoded;
      if (fxc::connection_session_codec::Codec::Decode({bytes.data(), count}, decoded) !=
          fxc::connection_session_codec::Error::None) {
        std::cout << "BAD\n" << std::flush;
      } else {
        std::cout << "RETRY " << decoded.header.sequence << "\n" << std::flush;
      }
      continue;
    }
    if (result != fxc::ObjectTransferResult::Ok || !receiver.HasPending()) {
      std::cout << "BAD\n" << std::flush;
      continue;
    }
    fxc::object_framing::Part part;
    if (!fxc::object_framing::Inspect(packet.body, expected, written, 1U, 100U,
                                      part)) {
      receiver.Reject(packet.token, packet.sequence);
      std::cout << "BAD\n" << std::flush;
      continue;
    }
    expected = part.expected;
    written = part.completed;
    std::cout << "ACCEPT " << packet.sequence << ' ';
    for (size_t index = 0U; index < packet.body.Size(); ++index) {
      std::printf("%02x", packet.body[index]);
    }
    std::cout << "\n" << std::flush;
    if (receiver.Accept(packet.token, packet.sequence) != fxc::ObjectTransferResult::Ok) {
      std::cout << "BAD\n" << std::flush;
    }
  }
  return 0;
}

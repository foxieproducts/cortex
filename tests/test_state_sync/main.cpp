// SPDX-License-Identifier: MPL-2.0
// Copyright (c) Foxie Products, LLC
#include "fxc/state_sync.hpp"

#include <array>
#include <cstddef>
#include <cstdint>

namespace {

bool Check(const bool condition) { return condition; }

} // namespace

int main() {
    if (!Check(fxc::StateIdentity(nullptr, 0U) == 1U)) return 1;
    const std::array<uint8_t, 4U> allOnes{0xffU, 0xffU, 0xffU, 0xffU};
    if (!Check(fxc::Crc32(allOnes.data(), allOnes.size()) == UINT32_MAX) ||
        !Check(fxc::StateIdentity(allOnes.data(), allOnes.size()) ==
               fxc::connection_session_codec::LAST_SEQUENCE)) return 2;

    const std::array<uint8_t, 10U> payload{
        0x21U, 0x00U, 0x08U, 0x00U, 0x13U, 0x01U, 0x02U, 0x03U, 0x04U, 0x05U};
    std::array<uint8_t, 3U> codes{};
    std::array<uint32_t, 3U> identities{};
    std::array<size_t, 3U> lengths{};
    std::array<std::array<uint8_t, 4U>, 3U> fragments{};
    size_t count = 0U;
    const uint32_t identity = fxc::PublishStateFragments<4U>(
        payload, [](const size_t index) { return static_cast<uint8_t>(70U + index); },
        [&](const uint8_t code, const uint32_t receivedIdentity,
            const uint8_t* const bytes, const size_t length) {
            if (count >= codes.size()) return;
            codes[count] = code;
            identities[count] = receivedIdentity;
            lengths[count] = length;
            for (size_t index = 0U; index < length; ++index) fragments[count][index] = bytes[index];
            ++count;
        });
    if (!Check(identity == fxc::StateIdentity(payload.data(), payload.size())) ||
        !Check(count == 3U) || !Check(codes[0] == 70U && codes[1] == 71U && codes[2] == 72U) ||
        !Check(identities[0] == identity && identities[1] == identity && identities[2] == identity) ||
        !Check(lengths[0] == 4U && lengths[1] == 4U && lengths[2] == 2U)) return 3;
    for (size_t index = 0U; index < payload.size(); ++index) {
        const size_t fragment = index / 4U;
        const size_t byte = index % 4U;
        if (!Check(fragments[fragment][byte] == payload[index])) return 4;
    }
    return 0;
}

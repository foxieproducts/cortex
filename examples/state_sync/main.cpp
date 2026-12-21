// SPDX-License-Identifier: MPL-2.0
// Copyright (c) Foxie Products, LLC
#include "fxc/state_sync.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>

namespace {

void PrintFrame(const uint8_t code, const uint32_t identity,
                const uint8_t* const bytes, const size_t size) {
    std::printf("%u %08x %zu ", static_cast<unsigned>(code),
                static_cast<unsigned>(identity), size);
    for (size_t index = 0U; index < size; ++index) {
        std::printf("%02x", static_cast<unsigned>(bytes[index]));
    }
    std::putchar('\n');
}

template <size_t N>
uint32_t PublishProfile(const std::array<uint8_t, N>& profile) {
    return fxc::PublishStateFragments<4U>(
        profile, [](const size_t index) { return static_cast<uint8_t>(70U + index); },
        [](const uint8_t code, const uint32_t identity,
           const uint8_t* const bytes, const size_t size) {
            PrintFrame(code, identity, bytes, size);
        });
}

void PublishExtension(const uint8_t code, const std::array<uint8_t, 5U>& extension) {
    PrintFrame(code, fxc::StateIdentity(extension.data(), extension.size()),
                   extension.data(), extension.size());
}

} // namespace

// A second product publishes its own sensor profile on State codes 70..72 and
// a same-revision extension on code 88. The Dart companion consumes these exact
// bytes, then deliberately delivers fragments out of order.
int main() {
    const std::array<uint8_t, 10U> beforeWrap{
        0xfeU, 0xffU, 0xffU, 0xffU, 0x34U, 0x12U, 0x00U, 0x00U, 0x05U, 0x00U};
    const std::array<uint8_t, 10U> afterWrap{
        0x01U, 0x00U, 0x00U, 0x00U, 0x78U, 0x56U, 0x00U, 0x00U, 0x09U, 0x00U};
    const std::array<uint8_t, 5U> oldExtension{
        0xfeU, 0xffU, 0xffU, 0xffU, 0x31U};
    const std::array<uint8_t, 5U> newExtension{
        0x01U, 0x00U, 0x00U, 0x00U, 0x42U};
    const uint32_t oldIdentity = PublishProfile(beforeWrap);
    const uint32_t newIdentity = PublishProfile(afterWrap);
    PublishExtension(88U, oldExtension);
    PublishExtension(88U, newExtension);
    return oldIdentity != newIdentity && oldIdentity != 0U && newIdentity != 0U
        ? 0 : 1;
}

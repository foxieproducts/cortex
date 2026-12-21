// SPDX-License-Identifier: MPL-2.0
// Copyright (c) Foxie Products, LLC

#include "fxc/object_framing.hpp"

#include <array>
#include <cstdlib>

using namespace fxc::object_framing;
static void Check(bool condition) {
    if (!condition)
        std::abort();
}

int main() {
    const uint8_t source[] = {10U, 11U, 12U, 13U, 14U};
    const uint8_t first[] = {1U, 1U, 5U, 0U, 10U};
    const uint8_t middle[] = {1U, 0U, 11U, 12U, 13U};
    const uint8_t last[] = {1U, 2U, 14U};
    uint8_t bytes[5]{};
    auto part = Encode(source, 0U, bytes);
    Check(part.size == 5U && !part.ends && part.payload == 1U && !std::memcmp(bytes, first, 5U));
    part = Encode(source, 1U, bytes);
    Check(part.size == 5U && !part.ends && part.payload == 3U && !std::memcmp(bytes, middle, 5U));
    part = Encode(source, 4U, bytes);
    Check(part.size == 3U && part.ends && part.payload == 1U && !std::memcmp(bytes, last, 3U));
    Check(Encode(source, 0U, {bytes, 4U}).size == 0U);
    Check(Encode(source, 5U, bytes).size == 0U);
    Check(Encode({source, 65536U}, 0U, bytes).size == 0U);
    uint8_t overlap[] = {0, 0, 0, 0, 10, 11, 12, 13, 14};
    Check(Encode({overlap + 4U, 5U}, 1U, {overlap, 5U}).size == 5U);
    Check(!std::memcmp(overlap, middle, 5U));

    Part view;
    Check(Inspect(first, 0U, 0U, 1U, 5U, view) && view.expected == 5U && view.completed == 1U);
    Check(!Inspect(first, 5U, 1U, 1U, 5U, view));
    Check(!Inspect(middle, 0U, 0U, 1U, 5U, view));
    Check(!Inspect(first, 0U, 0U, 1U, 4U, view));
    Check(!Inspect(first, 0U, 0U, 8U, 20U, view));
    Check(!Inspect(last, 5U, 1U, 1U, 5U, view));
    Check(!Inspect(middle, 5U, 2U, 1U, 5U, view));
    Check(!Inspect(middle, 5U, 4U, 1U, 5U, view));
    Check(Inspect(middle, 5U, 1U, 1U, 5U, view) && view.completed == 4U);
    const uint8_t single[] = {1, 3, 1, 0, 7};
    for (int attempt = 0; attempt < 2; ++attempt) {
        Check(Inspect(last, 5U, 4U, 1U, 5U, view) && view.ends && view.payload[0] == 14U);
        Check(Inspect(single, 0U, 0U, 1U, 5U, view) && view.begins && view.ends);
    }
    const uint8_t unknown[] = {1, 7, 1, 0, 7};
    Check(!Inspect(unknown, 0U, 0U, 1U, 5U, view));
    Check(!Inspect({single, 4U}, 0U, 0U, 1U, 5U, view));
    std::array<uint8_t, 512> full{};
    Check(Encode({full.data(), full.size()}, 0U, bytes).payload == 1U);
    Check(bytes[2] == 0U && bytes[3] == 2U);
}

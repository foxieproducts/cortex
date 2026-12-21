// SPDX-License-Identifier: MPL-2.0
// Copyright (c) Foxie Products, LLC
#include <cstdint>
#include <cstdio>
#include <string_view>

#include "fxc/fixed_byte_buffer.hpp"
#include "fxc/fixed_string.hpp"
#include "fxc/fixed_vector.hpp"

int main() {
    fxc::FixedString<8U> label;
    if (!label.Assign("sensor") || !label.PushBack('!') ||
        label.View() != "sensor!") return 1;
    if (label.Append("x") || label.Size() != label.Capacity() - 1U) return 2;

    fxc::FixedVector<uint8_t, 3U> samples;
    if (!samples.PushBack(4U) || !samples.PushBack(8U) ||
        !samples.PushBack(12U) || samples.PushBack(16U) || samples.Size() != 3U) return 3;
    uint8_t last = 0U;
    if (!samples.TryPopBack(last) || last != 12U || samples.Size() != 2U) return 4;

    fxc::FixedByteBuffer<4U> bytes;
    for (uint8_t value = 1U; value <= 4U; ++value) {
        if (!bytes.Push(value)) return 5;
    }
    if (!bytes.IsFull() || bytes.Push(5U)) return 6;
    uint8_t first = 0U;
    if (!bytes.TryPop(first) || first != 1U) return 7;
    if (!bytes.Push(5U) || bytes.Size() != 4U) return 8;

    std::printf("fixed storage: string='%.*s', vector=%zu, byte ring=%zu\n",
                static_cast<int>(label.Size()), label.CStr(), samples.Size(), bytes.Size());
    return 0;
}

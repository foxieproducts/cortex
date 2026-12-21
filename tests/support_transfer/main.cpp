// SPDX-License-Identifier: MPL-2.0
// Copyright (c) Foxie Products, LLC

#include "fxc/support_transfer.hpp"
#include <cstdlib>
#include <cstring>

namespace {
void Check(bool value) {
    if (!value) std::abort();
}
}

int main() {
    using Transfer = fxc::SupportTransfer<16>;
    using Admission = Transfer::Admission;
    Transfer tx(7, 9);
    uint8_t body[] = {1, 1, 0x23, 1, 0, 0};
    uint8_t scratch[8]{}, first[8]{};
    uint32_t epoch = 3U;
    bool owned = false;
    unsigned captures = 0, sent = 0;
    auto allowed = [&](uint32_t source, bool publicOnly) {
        return source == epoch && (publicOnly || owned);
    };
    auto capture = [&](bool publicOnly, uint8_t kind, uint32_t id, fxc::ByteSpan out) {
        Check(id == 0x123 && kind == (publicOnly ? 0 : 1));
        ++captures;
        for (size_t i = 0; i < out.Size(); ++i) out[i] = static_cast<uint8_t>(i);
        return out.Size();
    };
    auto request = [&](uint8_t opcode) {
        return tx.Capture(opcode, epoch, {body, sizeof body}, allowed, capture);
    };
    auto publish = [&](uint8_t code, uint32_t revision, fxc::ConstByteSpan bytes) {
        Check(revision == sent + 1 && code == (owned ? 9 : 7));
        Check(bytes.Size() <= sizeof scratch);
        if (sent == 0) Check(!std::memcmp(bytes.Data(), first, sizeof first));
        ++sent;
        return true;
    };
    Check(request(9) == Admission::Invalid && request(7) == Admission::Invalid);
    owned = true;
    Check(request(3) == Admission::Invalid && captures == 0);
    Check(request(9) == Admission::Accepted && request(9) == Admission::Busy);
    Check(captures == 1 && !tx.Pump(scratch, false, allowed, publish));
    Check(!tx.Pump(scratch, true, allowed, [&](uint8_t, uint32_t revision, fxc::ConstByteSpan bytes) {
        Check(revision == 1 && bytes.Size() == sizeof first);
        std::memcpy(first, bytes.Data(), sizeof first);
        return false;
    }));
    Check(tx.Pump(scratch, true, allowed, publish) && tx.Pending());
    owned = false;
    Check(!tx.Pump(scratch, false, allowed, publish) && !tx.Pending());
    body[1] = 0;
    Check(request(7) == Admission::Accepted);
    ++epoch;
    Check(!tx.Pump(scratch, true, allowed, publish) && !tx.Pending());
    Check(request(7) == Admission::Accepted);
    for (int i = 0; i < 3; ++i) Check(tx.Pump(scratch, true, allowed, publish));
    Check(!tx.Pending() && sent == 4 && captures == 3);
    body[2] = body[3] = 0;
    Check(request(7) == Admission::Invalid && captures == 3);
}

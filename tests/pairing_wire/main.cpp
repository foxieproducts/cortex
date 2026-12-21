// SPDX-License-Identifier: MPL-2.0
// Copyright (c) Foxie Products, LLC

#include "fxc/pairing_wire.hpp"
#include <cstdlib>
#include <cstring>

namespace {
enum class Reason : uint8_t { None, Timeout, BondDeleteFailed };
using Wire = fxc::PairingWire<Reason, 1U>;
void Check(bool ok) {
    if (!ok)
        std::abort();
}
} // namespace

int main() {
    uint8_t begin[] = {1, 3, 0x34, 0x12, 1};
    Wire::Command command;
    Check(Wire::DecodeCommand(begin, sizeof begin, command));
    Check(command.attempt == 0x1234 && command.action == Wire::Action::BeginPhoneSecurity);
    begin[4] = 2;
    Check(!Wire::DecodeCommand(begin, sizeof begin, command) && command.physicalEnd == 1U);
    uint8_t pending[] = {1, 2, 0, 4, 0x34, 0x12, 1, 0};
    Wire::Status status;
    Check(Wire::DecodeStatus(pending, sizeof pending, status));
    uint8_t result[8]{};
    Check(Wire::EncodeStatus(status, result, sizeof result));
    Check(std::memcmp(pending, result, sizeof result) == 0);
    pending[3] |= Wire::NativeBondAllowed;
    Check(!Wire::DecodeStatus(pending, sizeof pending, status));
    Check(status.flags == Wire::IdentityDurable);
    status.state = Wire::State::OwnerReady;
    status.physicalEnd = 0;
    Check(!Wire::EncodeStatus(status, result, sizeof result));
    status.flags |= Wire::ConnectionOwnerReady | Wire::OwnerRetained;
    Check(Wire::EncodeStatus(status, result, sizeof result));
    result[7] = 1;
    Check(!Wire::DecodeStatus(result, sizeof result, status));
}

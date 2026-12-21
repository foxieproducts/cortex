// SPDX-License-Identifier: MPL-2.0
// Copyright (c) Foxie Products, LLC
#include "fxc/retained_state.hpp"

int main() {
    using State = fxc::RetainedState<3, 20, 3>;
    static_assert(State::SlotBytes == 22);
    State state;
    uint8_t body[] = {1, 2};
    uint8_t packet[20]{};
    size_t size = 0;
    auto all = [](uint8_t) { return true; };
    auto high = [](uint8_t code) { return code != 9; };
    if (state.Publish(0, 1, body, 2) || state.Publish(7, 0, body, 2) ||
        state.Publish(7, 1, nullptr, 2) || state.Publish(7, 1, body, 11)) return 1;
    for (auto key : {7, 8, 9}) if (!state.Publish(key, 1, body, 2)) return 2;
    if (state.Publish(10, 1, body, 2) || state.Select(all, high) || state.Replay(all)) return 3;
    if (state.Bind(10, 2, 10) || state.Bind(10, 3, 1) || state.Token() ||
        state.Select(all, high)) return 4;
    if (!state.Bind(11, 3, 2) || state.Bind(12, 3, 2) || state.Bind(11, 2, 2) ||
        !state.Select(all, high) || state.SelectedCode() != 7) return 5;
    if (state.Copy(packet, 11, size, all) || size ||
        state.Copy(packet, 20, size, [](uint8_t) { return false; })) return 6;
    state.CancelSelection();
    body[0] = 42;
    if (!state.Publish(7, 2, body, 2) || state.Publish(7, UINT32_MAX, body, 2)) return 7;
    body[0] = 0;
    if (!state.Select(all, high) || !state.Copy(packet, 20, size, all) || size != 12 ||
        packet[10] != 42 || fxc::ReadU32LE(packet + 6) != 2 || fxc::ReadU32LE(packet + 2) != 11) return 8;
    state.Accept();
    if (!state.Bind(11, 3, 2) || !state.Replay(all) ||
        !state.Select(all, high) || state.SelectedCode() != 8) return 9;
    state.Accept();
    if (!state.Replay(all) || !state.Select(all, high) || state.SelectedCode() != 9) return 10;
    state.Accept();
    if (state.Select(all, high)) return 11;
    state.ResetBurst();
    if (!state.Select([](uint8_t code) { return code == 8; }, high) || state.SelectedCode() != 8) return 12;
    state.Unbind();
    if (state.SelectedCode() || !state.Bind(14, 3, 2) || !state.Select(all, high) ||
        !state.Copy(packet, 20, size, all) || fxc::ReadU32LE(packet + 2) != 14) return 13;
    state.Clear();
    if (!state.Bind(15, 1, 2) || state.Select(all, high) || !state.Publish(9, 1, nullptr, 0) ||
        !state.Select(all, high)) return 14;
    state.Accept();
    if (!state.Publish(9, 1, nullptr, 0) || state.Select(all, high) ||
        !state.Replay([](uint8_t key) { return key == 9; }) || !state.Select(all, high)) return 15;
    return 0;
}

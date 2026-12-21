// SPDX-License-Identifier: MPL-2.0
// Copyright (c) Foxie Products, LLC

#include <cstdio>

#include "fxc/ordered_receive_window.hpp"

// A simulated dimmer receives two brightness commands over a lossy link.
// Keep product validation and effects outside the receiver.
int main() {
    using Window = fxc::OrderedReceiveWindow<2, 2>;
    using Result = Window::Result;
    using Disposition = Window::Disposition;
    Window window;
    constexpr uint32_t stream = 42;
    constexpr uint8_t setBrightness = 1;
    const uint8_t first[]{setBrightness, 60};
    const uint8_t second[]{setBrightness, 125};
    const uint8_t third[]{setBrightness, 30};
    Window::Command command;
    uint8_t brightness = 0;
    if (!window.Start(stream)) return 1;

    // A retry must have exactly the same bytes as the original packet.
    if (window.Ingress(stream, 2, second) != Result::Ok ||
        window.Ingress(stream, 2, second) != Result::Duplicate ||
        window.Ingress(stream, 2, third) != Result::ChangedDuplicate ||
        window.BeginNext(stream, command) != Result::NotReady) return 2;
    std::puts("Command 2 buffered. Ignored its retry and rejected a conflicting copy.");

    if (window.Ingress(stream, 1, first) != Result::Ok) return 3;
    for (uint32_t sequence = 1; sequence <= 2; ++sequence) {
        if (window.BeginNext(stream, command) != Result::Ok ||
            command.sequence != sequence || command.payload.Size() != 2) return 4;
        Window::Outcome result;
        if (command.payload[0] == setBrightness && command.payload[1] <= 100) {
            brightness = command.payload[1];
        } else {
            result = {Disposition::Rejected, 1};
        }
        if (window.Complete(stream, sequence, result) != Result::Ok) return 5;
    }

    Window::Outcome retained;
    if (brightness != 60 || !window.ReadOutcome(stream, 2, retained) ||
        retained.disposition != Disposition::Rejected || retained.reason != 1) return 6;
    std::puts("Applied 60% and rejected 125%. Both outcomes await confirmation.");

    // Even completed commands occupy slots until the peer confirms receipt.
    if (window.Ingress(stream, 3, third) != Result::OutsideWindow ||
        window.ConfirmThrough(stream, 2) != Result::Ok ||
        window.Ingress(stream, 3, third) != Result::Ok) return 7;
    std::puts("Peer confirmed commands 1 and 2. Command 3 now fits.");
    return 0;
}

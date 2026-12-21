// SPDX-License-Identifier: MPL-2.0
// Copyright (c) Foxie Products, LLC

#include "app_buttons.hpp"

#include <Arduino.h>

namespace {
bool ReadPinPressed(const uint8_t pin, const bool pressedState) {
    const int v = digitalRead(pin);
    const bool high = (v != 0);
    return pressedState ? high : !high;
}
} // namespace

void ConfigurePrimaryButton(fxc::Button& button,
                            const uint8_t pin,
                            const bool pressedState,
                            fxc::FixedFunction<void(fxc::Button::Event), 32> onEvent) {
    pinMode(pin, INPUT_PULLUP);

    fxc::Button::Config cfg;
    cfg.debounceMs = 20;

    cfg.longHoldMs = 1500;
    cfg.canRepeat = false;

    cfg.onEvent = std::move(onEvent);
    button.SetConfig(cfg);

    button.SetDetectionFn([pin, pressedState]() {
        return ReadPinPressed(pin, pressedState);
    });

    // Seed debounce logic with initial state.
    button.SeedRawDown(ReadPinPressed(pin, pressedState));
}

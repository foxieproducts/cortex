// SPDX-License-Identifier: MPL-2.0
// Copyright (c) Foxie Products, LLC
#include <array>
#include <cstdint>
#include <cstdio>

#include "fxc/button.hpp"

int main() {
    using Button = fxc::Button;
    std::array<Button::Event, 2> events{};
    std::array<uint32_t, 2> eventTimes{};
    size_t eventCount = 0U;
    Button button;
    Button::Config config;
    config.canRepeat = false;
    config.debounceMs = 20U;
    config.onTimedEvent = [&](const Button::Event event, const uint32_t atMs) {
        if (eventCount < events.size()) {
            events[eventCount] = event;
            eventTimes[eventCount] = atMs;
            ++eventCount;
        }
    };
    button.SetConfig(config);

    button.FeedEdge(true, 100U);
    button.AdvanceOneAt(119U);
    if (button.IsPressed() || eventCount != 0U) return 1;
    button.AdvanceOneAt(120U);
    if (!button.IsPressed() || eventCount != 1U ||
        events[0] != Button::Event::Press || eventTimes[0] != 120U) return 2;

    button.FeedEdge(false, 200U);
    button.AdvanceOneAt(219U);
    if (!button.IsPressed() || eventCount != 1U) return 3;
    button.AdvanceOneAt(220U);
    if (button.IsPressed() || eventCount != 2U ||
        events[1] != Button::Event::Release || eventTimes[1] != 220U) return 4;

    std::puts("button debounce: press and release edges passed");
    return 0;
}

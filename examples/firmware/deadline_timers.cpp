// SPDX-License-Identifier: MPL-2.0
// Copyright (c) Foxie Products, LLC
#include <cstdint>
#include <cstdio>
#include <limits>

#include "fxc/deadline_timer.hpp"
#include "fxc/deadline_timer_manager.hpp"
#include "fxc/millis.hpp"

int main() {
    fxc::ScopedMillisProviderOverride clock(&fxc::ManualMillisProvider);
    fxc::ManualMillis::SetNowMs(0U);
    fxc::DeadlineTimer timer;
    uint32_t fired = 0U;
    timer.SetCallback([&]() { ++fired; });
    timer.Start(10U);
    fxc::ManualMillis::SetNowMs(9U);
    if (timer.Update() || fired != 0U) return 1;
    fxc::ManualMillis::SetNowMs(10U);
    if (!timer.Update() || timer.Update() || fired != 1U) return 2;

    fxc::DeadlineTimerManager<1U> manager;
    int managedFired = 0;
    const int cancelled = manager.Start(5U, [&]() { managedFired = -1; });
    if (cancelled != 0 || manager.Start(5U, [&]() {}) != -1) return 3;
    manager.Cancel(cancelled);
    const int id = manager.Start(5U, [&]() { ++managedFired; });
    if (id != 0) return 4;
    fxc::ManualMillis::SetNowMs(15U);
    manager.Update();
    manager.Update();
    if (managedFired != 1) return 5;

    fxc::ManualMillis::SetNowMs(std::numeric_limits<uint32_t>::max() - 3U);
    timer.Start(5U);
    fxc::ManualMillis::AdvanceMs(4U);
    if (timer.Update()) return 6;
    fxc::ManualMillis::AdvanceMs(1U);
    if (!timer.Update() || fired != 2U) return 7;

    std::puts("deadline timers: one-shot, cancel, capacity, wrap passed");
    return 0;
}

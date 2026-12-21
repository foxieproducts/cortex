// SPDX-License-Identifier: MPL-2.0
// Copyright (c) Foxie Products, LLC
#include "fxc/virtual_hardware.hpp"

using namespace fxc::simulation;
enum class Status { Ok, Reversed, Overflow, Stopped };

int main() {
    VirtualHardware<unsigned> first(2, 10), second;
    unsigned ticks = 0, out = 99;
    auto tick = [&]() {
        ++ticks;
        if (fxc::Millis() != first.NowMs()) return Status::Stopped;
        {
            ScopedTime nested(123);
            if (fxc::Millis() != 123) return Status::Stopped;
        }
        return fxc::Millis() == first.NowMs() ? Status::Ok : Status::Stopped;
    };
    if (first.StepUntil(9, Status::Reversed, tick) != Status::Reversed || ticks != 0) return 1;
    if (first.Advance(0, Status::Overflow, tick) != Status::Ok || ticks != 1) return 2;
    if (first.StepUntil(UINT32_MAX, Status::Reversed, tick) != Status::Ok ||
        first.Advance(1, Status::Overflow, tick) != Status::Overflow ||
        ticks != 2 || first.NowMs() != UINT32_MAX || second.NowMs() != 0) return 3;
    for (unsigned value : {1U, 2U, 3U}) {
        if (first.BeginFrame() != value) return 4;
        first.Record(value);
        second.Record(value);
    }
    if (second.ReadHistory(0, out) || out != 99 || first.HistoryCount() != 2 ||
        !first.ReadHistory(0, out) || out != 2 || !first.ReadHistory(1, out) || out != 3 ||
        first.ReadHistory(2, out) || out != 3) return 5;
    first.Reset(7);
    if (first.Sequence() || first.HistoryCount() || first.NowMs() != 7) return 6;
    SignalBank<unsigned, 3> pins(2);
    if (!pins.Write(1, 44) || pins.Write(2, 55) || !pins.Read(1, out) ||
        out != 44 || pins.Read(2, out) || out != 44) return 7;
    pins.Clear();
    if (!pins.Read(1, out) || out != 0) return 8;
    if (first.Advance(1, Status::Overflow, [] { return Status::Stopped; }) != Status::Stopped ||
        first.NowMs() != 8) return 9;
    // A worker can own the manual provider outside an individual step,
    // reading it to start a timed operation between two device callbacks.
    fxc::ScopedMillisProviderOverride worker(&fxc::ManualMillisProvider);
    fxc::ManualMillis::SetNowMs(40000);
    first.Reset();
    if (first.Advance(0, Status::Overflow, tick) != Status::Ok || fxc::Millis() != 0) return 10;
    const auto started = fxc::Millis();
    if (first.Advance(50, Status::Overflow, tick) != Status::Ok ||
        fxc::Millis() - started != 50) return 11;
    return 0;
}

// SPDX-License-Identifier: MPL-2.0
// Copyright (c) Foxie Products, LLC
#include <array>
#include <cstdint>
#include <cstdio>

#include "fxc/checksum.hpp"
#include "fxc/frame_hash.hpp"
#include "fxc/millis.hpp"
#include "fxc/performance_telemetry.hpp"
#include "fxc/rgb.hpp"

int main() {
    constexpr uint8_t crcVector[]{'1', '2', '3', '4', '5', '6', '7', '8', '9'};
    if (fxc::Crc16Ccitt(crcVector, sizeof(crcVector)) != 0x29B1U ||
        fxc::Crc32(crcVector, sizeof(crcVector)) != 0xCBF43926U) return 1;

    const std::array<fxc::Rgb, 3U> frame{{fxc::RGB_RED, fxc::RGB_GREEN, fxc::RGB_BLUE}};
    const uint64_t hash = fxc::HashRgbFrame(frame.data(), frame.size());
    if (hash == fxc::FNV1A64_OFFSET_BASIS ||
        hash != fxc::HashRgbFrame(frame.data(), frame.size())) return 2;

    fxc::ScopedMillisProviderOverride clock(&fxc::ManualMillisProvider);
    fxc::PerformanceTelemetry telemetry;
    fxc::ManualMillis::SetNowMs(100U);
    telemetry.OnLoop();
    fxc::ManualMillis::SetNowMs(120U);
    telemetry.OnLoop();
    telemetry.OnFrameDropped();
    telemetry.OnI2cErrors(2U);
    const auto stats = telemetry.GetSnapshot();
    if (stats.loopCount != 2U || stats.lastLoopDeltaMs != 20U ||
        stats.droppedFrames != 1U || stats.i2cErrors != 2U) return 3;

    std::printf("telemetry/frame: crc32=%08x rgb-hash=%016llx loop-ms=%u\n",
                static_cast<unsigned>(fxc::Crc32(crcVector, sizeof(crcVector))),
                static_cast<unsigned long long>(hash), static_cast<unsigned>(stats.lastLoopDeltaMs));
    return 0;
}

// SPDX-License-Identifier: MPL-2.0
// Copyright (c) Foxie Products, LLC

#include "fxc/connection_session_codec.hpp"
#include "fxc/heap_stats.hpp"
#include "fxc/logger.hpp"
#include "fxc/ota_transaction.hpp"
#include "fxc/performance_telemetry.hpp"
#include "fxc/setting_descriptor.hpp"
#include "fxc/state_sync.hpp"
#include "fxc/storage.hpp"

// The board supplies a wrapping millisecond clock. No SDK or host clock is linked.
uint32_t fxc::Millis() { return ManualMillis::NowMs(); }

int main() {
    fxc::ManualMillis::SetNowMs(UINT32_MAX - 1U);
    fxc::PerformanceTelemetry telemetry;
    telemetry.OnLoop();
    fxc::ManualMillis::AdvanceMs(5U);
    telemetry.OnLoop();
    const auto snapshot = telemetry.GetSnapshot();
    if (snapshot.lastLoopDeltaMs != 5U || snapshot.minFreeHeapBytes != 0U ||
        fxc::GetHeapStats().supported) return 1;

    namespace wire = fxc::connection_session_codec;
    wire::PacketView packet{};
    const uint8_t truncated[] = {wire::VERSION};
    return wire::Codec::Decode({truncated, sizeof(truncated)}, packet, 20U) ==
        wire::Error::None ? 2 : 0;
}

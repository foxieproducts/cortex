// SPDX-License-Identifier: MPL-2.0
// Copyright (c) Foxie Products, LLC

#include "fxc/connection_epoch.hpp"

#include <cstdio>

namespace {
int failures = 0;
void Check(bool passed, const char *message) {
  if (passed) return;
  ++failures;
  std::printf("FAIL: %s\n", message);
}

struct CallbackState {
  fxc::ConnectionEpoch *epoch = nullptr;
  uint32_t calls = 0U;
  bool observedActive = false;
};

void ReleaseTracked(void *context) {
  auto &state = *static_cast<CallbackState *>(context);
  ++state.calls;
  state.observedActive = state.epoch->OwnsConnectionEpoch(
      state.epoch->CurrentConnectionEpoch());
}

struct RaceState {
  fxc::ConnectionEpoch *epoch = nullptr;
  uint32_t calls = 0U;
};

void SubscribeDuringActivation(void *context) {
  auto &state = *static_cast<RaceState *>(context);
  ++state.calls;
  state.epoch->OnReadWriteSubscribe(0x01U);
}
} // namespace

int main() {
  fxc::ConnectionEpoch epoch;
  CallbackState release{&epoch};
  Check(epoch.CurrentConnectionEpoch() == 1U && epoch.OwnsConnectionEpoch(1U),
        "initial ingress and active epochs match");
  epoch.OnReadWriteSubscribe(0x02U);
  Check(epoch.HasReadWriteSubscription() && epoch.SubscriptionValue() == 0x02U,
        "current subscription projects immediately");

  epoch.ResetConnectionState(&ReleaseTracked, &release);
  const uint32_t next = epoch.CurrentConnectionEpoch();
  Check(next == 2U && epoch.OwnsConnectionEpoch(next) && release.calls == 1U &&
            release.observedActive,
        "reset advances active epoch before releasing tracked work");
  Check(!epoch.HasReadWriteSubscription() && epoch.SubscriptionValue() == 0U,
        "reset clears active subscription projection");

  const uint32_t stale = next;
  const uint32_t activation = epoch.AdvanceConnectionEpoch();
  Check(!epoch.OwnsConnectionEpoch(stale) && !epoch.ActivateConnectionEpoch(stale),
        "stale epoch cannot reactivate a previous connection");
  epoch.OnReadWriteSubscribe(0x03U);
  Check(!epoch.HasReadWriteSubscription(),
        "unactivated ingress subscription stays out of active projection");

  RaceState race{&epoch};
  Check(epoch.ActivateConnectionEpoch(activation, &ReleaseTracked, &release,
                                      &SubscribeDuringActivation, &race),
        "current epoch activates");
  Check(release.calls == 2U && release.observedActive && race.calls == 1U,
        "cleanup and race hook run once at their injected transition points");
  Check(epoch.HasReadWriteSubscription() && epoch.SubscriptionValue() == 0x01U,
        "revision retry keeps the subscription that raced activation");

  epoch.OnReadWriteSubscribe(0U);
  Check(!epoch.HasReadWriteSubscription(), "zero CCCD value disables subscription");
  epoch.ResetConnectionState();
  Check(!epoch.OwnsConnectionEpoch(activation) &&
            epoch.SubscriptionValue() == 0U,
        "reset retires prior connection and clears CCCD projection");
  std::printf("[CONNECTION_EPOCH] failures=%d\n", failures);
  return failures == 0 ? 0 : 1;
}

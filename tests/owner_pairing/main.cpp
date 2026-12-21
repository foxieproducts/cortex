// SPDX-License-Identifier: MPL-2.0
// Copyright (c) Foxie Products, LLC

#include "fxc/owner_pairing.hpp"
#include "../../examples/owner_pairing/profile.hpp"

#include <cstdio>

using Profile = ExamplePairingProfile;
using Controller = fxc::OwnerPairingController<Profile>;
using Record = Profile::Record;
using Reason = Profile::Reason;

namespace {
int failures = 0;
void Check(bool passed, const char *message) {
  if (passed) return;
  ++failures;
  std::printf("FAIL: %s\n", message);
}

Controller::BondInventory Inventory(uint8_t count, bool available = true,
                                    bool remote = false) {
  Controller::BondInventory inventory;
  inventory.available = available;
  inventory.count = count;
  inventory.remoteMetadataPresent = remote;
  inventory.identities.count = count;
  for (uint8_t index = 0U; index < count; ++index) {
    inventory.identities.peers[index] = static_cast<uint8_t>(index + 1U);
  }
  return inventory;
}

Controller::ConnectionSecurity Security(uint8_t count) {
  Controller::ConnectionSecurity security;
  security.bonds = Inventory(count);
  security.nativeSucceeded = true;
  security.encrypted = true;
  security.bonded = true;
  security.peerMatches = true;
  return security;
}

void PairingAndUnpairing() {
  Profile::Persistence persistence;
  Controller owner(persistence);
  owner.Boot(Record::Absent, Inventory(0U));
  Check(owner.Pairable(), "available empty inventory is pairable");
  Check(owner.ArmPair(7U, 12U, 23U, Profile::EitherEnd),
        "wildcard pairing arm is accepted");
  Check(!owner.ConfirmPair(7U, 12U, 23U, Profile::EitherEnd),
        "wildcard value cannot be confirmed as a physical input");
  Check(owner.ConfirmPair(7U, 12U, 23U, 1U),
        "physical confirmation chooses one end");
  const auto securityEffect = owner.PendingEffect();
  Check(owner.AcknowledgeSecurity(securityEffect.token + 1U, 7U, 12U, 23U,
                                  1U, Security(1U)) == Controller::AckResult::Stale,
        "stale security token cannot advance pairing");
  persistence.releaseAllowed = false;
  Check(owner.AcknowledgeSecurity(securityEffect.token, 7U, 12U, 23U,
                                  1U, Security(1U)) ==
            Controller::AckResult::AcceptedSuccess,
        "exact native security result begins durable owner save");
  persistence.outcome = Profile::Persistence::Outcome::Saved;
  owner.PollPersistence();
  Check(owner.GetPhase() == Controller::Phase::AwaitReceiptRelease &&
            !owner.Pairable(),
        "failed receipt release holds authority in recovery");
  persistence.releaseAllowed = true;
  Check(owner.RetryReceiptRelease() && owner.GetOwnership() == Controller::Ownership::Owned &&
            owner.SavedPeerCount() == 1U,
        "receipt release retry completes pairing exactly once");
  const auto paired = owner.PendingEffect();
  Check(owner.AcknowledgeSuccess(paired.token) == Controller::AckResult::AcceptedSuccess,
        "pair success acknowledgement retires the effect");

  Check(owner.ArmUnpair(9U, 0U) && owner.CancelUnpair(9U, 0U),
        "unpair prompt can be cancelled before native effects");
  Check(owner.ArmUnpair(10U, 1U) && owner.ConfirmUnpair(10U, 1U),
        "unpair confirmation starts durable tombstone save");
  persistence.outcome = Profile::Persistence::Outcome::Saved;
  owner.PollPersistence();
  auto effect = owner.PendingEffect();
  Check(effect.type == Controller::EffectType::QuiesceAndRejectWork &&
            owner.AcknowledgeQuiesce(effect.token, true) ==
                Controller::AckResult::AcceptedSuccess,
        "durable tombstone quiesces active work");
  effect = owner.PendingEffect();
  Check(effect.type == Controller::EffectType::DeleteAllBonds &&
            owner.AcknowledgeBondDelete(effect.token, true) ==
                Controller::AckResult::AcceptedSuccess,
        "bond deletion starts absent record save");
  persistence.outcome = Profile::Persistence::Outcome::Saved;
  owner.PollPersistence();
  effect = owner.PendingEffect();
  Check(effect.type == Controller::EffectType::UnpairSucceeded &&
            !owner.Pairable(),
        "absent record awaits delivery of the unpair success effect");
  Check(owner.AcknowledgeSuccess(effect.token) == Controller::AckResult::AcceptedSuccess,
        "unpair success acknowledgement retires the effect");
  effect = owner.PendingEffect();
  Check(effect.type == Controller::EffectType::Disconnect &&
            owner.AcknowledgeDisconnect(effect.token, true) ==
                Controller::AckResult::AcceptedSuccess && owner.Pairable(),
        "authenticated owner link disconnects after unpair success");
}

void InventoryAndFailedPersistence() {
  Profile::Persistence persistence;
  Controller owner(persistence);
  owner.Boot(Record::Absent, Inventory(0U, false));
  Check(owner.GetOwnership() == Controller::Ownership::RecoveryRequired &&
            !owner.Pairable(),
        "unavailable inventory is never treated as empty");

  Controller orphan(persistence);
  orphan.Boot(Record::Absent, Inventory(1U, true, true));
  Check(orphan.GetOperation() == Controller::Operation::OrphanCleanup,
        "orphaned keys or metadata require cleanup");

  Profile::Persistence failing;
  Controller retry(failing);
  retry.Boot(Record::Active, Inventory(1U));
  Check(retry.ArmUnpair(3U, 0U), "owned profile can arm unpair");
  failing.saveAllowed = false;
  Check(!retry.ConfirmUnpair(3U, 0U) &&
            retry.GetPhase() == Controller::Phase::Failed &&
            retry.GetReason() == Reason::StorageFailed,
        "failed tombstone save stays in recovery");
  failing.saveAllowed = true;
  Check(retry.RetryClearingSave(), "failed tombstone save can be retried");
}

void AdditionalPeerRollback() {
  Profile::Persistence persistence;
  Profile::AddBaseline baseline;
  baseline.saved.count = 1U;
  baseline.saved.peers[0U] = 7U;
  persistence.baseline = baseline;
  Controller owner(persistence);
  owner.Boot(Record::Active, Inventory(1U));
  Check(owner.ArmPair(4U, 8U, 11U, Profile::EitherEnd, baseline) &&
            owner.ConfirmPair(4U, 8U, 11U, 0U),
        "additional peer requires consent journal before native security");
  persistence.outcome = Profile::Persistence::Outcome::Saved;
  owner.PollPersistence();
  const auto request = owner.PendingEffect();
  auto security = Security(2U);
  security.bonds.identities.peers[0U] = 7U;
  security.bonds.identities.peers[1U] = 9U;
  Check(owner.AcknowledgeSecurity(request.token, 4U, 8U, 11U, 0U, security) ==
            Controller::AckResult::AcceptedSuccess,
        "exact baseline plus one authenticated peer begins active save");
  persistence.outcome = Profile::Persistence::Outcome::Failed;
  owner.PollPersistence();
  Check(owner.GetPhase() == Controller::Phase::SavingAddJournal,
        "failed active save records rollback intent");
  persistence.outcome = Profile::Persistence::Outcome::Saved;
  owner.PollPersistence();
  auto effect = owner.PendingEffect();
  Check(effect.type == Controller::EffectType::QuiesceAndRejectWork &&
            owner.AcknowledgeQuiesce(effect.token, true) ==
                Controller::AckResult::AcceptedSuccess,
        "rollback first quiesces the connection");
  effect = owner.PendingEffect();
  Check(effect.type == Controller::EffectType::RollbackAddedPeers &&
            owner.AcknowledgeBondDelete(effect.token, true) ==
                Controller::AckResult::AcceptedSuccess,
        "rollback removes only added peers through injected backend");
  persistence.outcome = Profile::Persistence::Outcome::Saved;
  owner.PollPersistence();
  Check(owner.GetOwnership() == Controller::Ownership::Owned &&
            owner.SavedPeerCount() == 1U &&
            owner.GetPhase() == Controller::Phase::Idle,
        "restored journal returns to the original saved peer set");
}
} // namespace

int main() {
  PairingAndUnpairing();
  InventoryAndFailedPersistence();
  AdditionalPeerRollback();
  std::printf("[OWNER_PAIRING] failures=%d\n", failures);
  return failures == 0 ? 0 : 1;
}

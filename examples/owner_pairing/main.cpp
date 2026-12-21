// SPDX-License-Identifier: MPL-2.0
// Copyright (c) Foxie Products, LLC

#include "fxc/owner_pairing.hpp"
#include "profile.hpp"

#include <cstdio>

int main() {
  using Controller = fxc::OwnerPairingController<ExamplePairingProfile>;
  using Profile = ExamplePairingProfile;

  Profile::Persistence persistence;
  Controller owner(persistence);
  owner.Boot(Profile::Record::Absent, {true, 0U, {}, false});
  if (!owner.ArmPair(17U, 4U, 9U, Profile::EitherEnd) ||
      !owner.ConfirmPair(17U, 4U, 9U, 1U)) {
    return 1;
  }

  const auto request = owner.PendingEffect();
  if (request.type != Controller::EffectType::RequestSecurity) return 2;
  Controller::ConnectionSecurity security;
  security.bonds.available = true;
  security.bonds.count = 1U;
  security.bonds.identities.count = 1U;
  security.bonds.identities.peers[0U] = 0x41U;
  security.nativeSucceeded = true;
  security.encrypted = true;
  security.bonded = true;
  security.peerMatches = true;
  if (owner.AcknowledgeSecurity(request.token, 17U, 4U, 9U, 1U, security) !=
      Controller::AckResult::AcceptedSuccess) {
    return 3;
  }
  persistence.outcome = Profile::Persistence::Outcome::Saved;
  owner.PollPersistence();
  const auto success = owner.PendingEffect();
  if (success.type != Controller::EffectType::PairSucceeded ||
      owner.GetOwnership() != Controller::Ownership::Owned ||
      owner.SavedPeerCount() != 1U ||
      owner.AcknowledgeSuccess(success.token) != Controller::AckResult::AcceptedSuccess) {
    return 4;
  }

  std::puts("OWNER_PAIRING owned=1 peers=1 receipt_released=1");
  return 0;
}

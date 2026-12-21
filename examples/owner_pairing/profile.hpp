// SPDX-License-Identifier: MPL-2.0
// Copyright (c) Foxie Products, LLC
#pragma once

#include <array>
#include <cstdint>

struct ExamplePairingProfile {
  enum class Reason : uint8_t {
    None,
    Timeout,
    StorageFailed,
    SecurityFailed,
    Busy,
    BondDeleteFailed,
    WrongConnection,
  };
  enum class ProtocolState : uint8_t { Idle, Pairing, Owned, Recovery };
  enum class Record : uint8_t { Absent, Active, Clearing, Adding, Invalid };

  struct PeerSet {
    uint8_t count = 0U;
    std::array<uint8_t, 3U> peers{};

    bool Valid() const { return count <= MaxPeers; }
    bool ContainsAll(const PeerSet &other) const {
      if (!Valid() || !other.Valid() || count < other.count) return false;
      for (uint8_t index = 0U; index < other.count; ++index) {
        bool found = false;
        for (uint8_t candidate = 0U; candidate < count; ++candidate) {
          found = found || peers[candidate] == other.peers[index];
        }
        if (!found) return false;
      }
      return true;
    }
  };

  struct AddBaseline {
    PeerSet saved{};
    bool valid = true;
    bool Valid() const { return valid && saved.Valid(); }
  };

  struct Persistence {
    using Receipt = uint32_t;
    enum class Outcome : uint8_t { Unknown, Pending, Saved, Failed };

    bool SaveOwnerRecord(Record record, Receipt &receipt) {
      if (!saveAllowed) return false;
      writtenRecord = record;
      receipt = ++nextReceipt;
      outcome = Outcome::Pending;
      return true;
    }
    bool SaveAddingJournal(const AddBaseline &value, Receipt &receipt) {
      if (!saveAllowed) return false;
      writtenBaseline = value;
      receipt = ++nextReceipt;
      outcome = Outcome::Pending;
      return true;
    }
    AddBaseline AddingBaseline() const { return baseline; }
    Outcome GetOutcome(Receipt receipt) const {
      return receipt == nextReceipt ? outcome : Outcome::Unknown;
    }
    bool Release(Receipt receipt) {
      if (!releaseAllowed || receipt != nextReceipt || outcome == Outcome::Pending) {
        return false;
      }
      ++releases;
      return true;
    }

    AddBaseline baseline{};
    AddBaseline writtenBaseline{};
    Record writtenRecord = Record::Invalid;
    Outcome outcome = Outcome::Unknown;
    Receipt nextReceipt = 0U;
    uint32_t releases = 0U;
    bool saveAllowed = true;
    bool releaseAllowed = true;
  };

  static constexpr uint8_t MaxPeers = 3U;
  static constexpr uint8_t EitherEnd = 2U;
};

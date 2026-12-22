// SPDX-License-Identifier: MPL-2.0
// Copyright (c) Foxie Products, LLC
#include "fxc/storage.hpp"

#include <cstdlib>
#include <map>
#include <string>
#include <vector>

static void Check(bool condition) { if (!condition) std::abort(); }

struct FakeStorage {
  std::map<std::string, std::string> files;
  std::vector<std::string> events;
  unsigned writes = 0;
  unsigned verifyFailures = 0;
  bool failPromotion = false;
  bool failPendingCleanup = false;
  fxc::StorageStageFailure stageFailure = fxc::StorageStageFailure::None;
  const char* candidate = nullptr;

  fxc::StorageStageResult WriteCandidate(const char* path) {
    events.push_back("write:" + std::string(path));
    ++writes;
    if (stageFailure != fxc::StorageStageFailure::None) {
      return {stageFailure, 0U, 0U, false, false};
    }
    files[path] = "new-settings";
    return {fxc::StorageStageFailure::None, 12U, 0x1234U, false, false};
  }
  fxc::StorageVerifyResult VerifyCandidate(const char* path, std::uint32_t hash,
                                            std::size_t bytes) {
    (void)path; (void)hash; (void)bytes;
    events.push_back("verify");
    if (verifyFailures != 0U) {
      --verifyFailures;
      return {false, true, 11U, 0x9999U};
    }
    return {true, false, 12U, 0x1234U};
  }
  void OnVerifyFailure(std::uint8_t, std::uint32_t, std::size_t,
                       const fxc::StorageVerifyResult&) {}
  void OnVerifyRetry(std::uint8_t, std::uint32_t, std::size_t) {}
  bool Exists(const char* path) { return files.count(path) != 0U; }
  bool Remove(const char* path) {
    events.push_back("remove:" + std::string(path));
    if (failPendingCleanup && std::string(path) == "settings.tmp") return false;
    return files.erase(path) != 0U;
  }
  bool Rename(const char* from, const char* to) {
    events.push_back("rename:" + std::string(from) + ":" + to);
    if (failPromotion && std::string(from) == "settings.tmp" &&
        std::string(to) == "settings") return false;
    auto found = files.find(from);
    if (found == files.end()) return false;
    files[to] = found->second;
    files.erase(found);
    return true;
  }
  void RemoveOldBackup(const char* path) { (void)Remove(path); }
  void RestoreBackup(const char* from, const char* to) { (void)Rename(from, to); }
  bool DefinitelyMissing(const char* path) { return !Exists(path); }
  void SetCandidatePath(const char* path) { candidate = path; }
};

static fxc::StorageTransactionResult Run(FakeStorage& fs, const char* candidate,
                                         bool preserve = false,
                                         bool replace = false) {
  const fxc::StorageTransactionPlan plan{
      "settings", "settings.tmp", "settings.bak", candidate, preserve,
      replace, true};
  return fxc::RunStorageTransaction(plan, fs);
}

int main() {
  {
    FakeStorage fs;
    fs.files["settings.tmp"] = "recovered";
    const auto result = Run(fs, "settings.retry", true);
    Check(result && result.verified && result.attempts == 1U);
    Check(fs.files.at("settings") == "new-settings");
    Check(fs.files.count("settings.tmp") == 0U);
    Check(fs.writes == 1U);
  }
  {
    FakeStorage fs;
    fs.verifyFailures = 1U;
    const auto result = Run(fs, "settings.tmp");
    Check(result && result.attempts == 2U && result.verified);
    Check(fs.writes == 2U);
    Check(fs.events[1] == "verify");
    Check(fs.events[2] == "remove:settings.tmp");
  }
  {
    FakeStorage fs;
    fs.files["settings"] = "old";
    fs.files["settings.tmp"] = "pending";
    fs.verifyFailures = 2U;
    const auto result = Run(fs, "settings.retry", true);
    Check(!result && result.failure == fxc::StorageTransactionFailure::Verification);
    Check(fs.files.at("settings") == "old");
    Check(fs.files.at("settings.tmp") == "pending");
  }
  {
    FakeStorage fs;
    fs.files["settings"] = "old";
    fs.files["settings.bak"] = "older";
    fs.failPromotion = true;
    const auto result = Run(fs, "settings.tmp");
    Check(!result && result.failure == fxc::StorageTransactionFailure::Promotion);
    Check(fs.files.at("settings") == "old");
    Check(fs.files.count("settings.bak") == 0U);
  }
  {
    FakeStorage fs;
    fs.files["settings.tmp"] = "recovered";
    const auto result = Run(fs, "settings.retry", true, true);
    Check(static_cast<bool>(result));
    Check(fs.events[0] == "write:settings.retry");
    bool replacedPending = false;
    for (const auto& event : fs.events) {
      replacedPending = replacedPending ||
          event == "rename:settings.retry:settings.tmp";
    }
    Check(replacedPending);
    Check(fs.files.at("settings") == "new-settings");
  }
  {
    FakeStorage fs;
    fs.files["settings.tmp"] = "old pending";
    fs.failPendingCleanup = true;
    const auto result = Run(fs, "settings.retry", true);
    Check(!result && result.failure == fxc::StorageTransactionFailure::PendingCleanup);
    Check(fs.files.at("settings") == "new-settings");
    Check(fs.files.at("settings.tmp") == "old pending");
  }
  {
    FakeStorage fs;
    fs.files["settings.retry"] = "untouched retry";
    fs.stageFailure = fxc::StorageStageFailure::TooLarge;
    const auto result = Run(fs, "settings.retry", true);
    Check(!result && result.failure == fxc::StorageTransactionFailure::StageWrite);
    Check(fs.files.at("settings.retry") == "untouched retry");
    Check(fs.events.size() == 1U);
  }
  {
    FakeStorage fs;
    const auto bad = fxc::StorageTransactionPlan{
        "settings", "settings.tmp", "settings.bak", "settings", false, false, true};
    const auto result = fxc::RunStorageTransaction(bad, fs);
    Check(!result && result.failure == fxc::StorageTransactionFailure::InvalidPlan);
    Check(fs.events.empty() && fs.writes == 0U);
  }
  {
    FakeStorage fs;
    const auto bad = fxc::StorageTransactionPlan{
        "settings", "settings.tmp", "settings.bak", "settings.tmp", true, false, true};
    const auto result = fxc::RunStorageTransaction(bad, fs);
    Check(!result && result.failure == fxc::StorageTransactionFailure::InvalidPlan);
    Check(fs.events.empty() && fs.writes == 0U);
  }
  return 0;
}

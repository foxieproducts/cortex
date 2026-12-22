// SPDX-License-Identifier: MPL-2.0
// Copyright (c) Foxie Products, LLC
#include "fxc/storage.hpp"

#include <iostream>
#include <map>
#include <string>

// A product adapter replaces these memory operations with its filesystem.
// Validation, candidate verification, rotation and rollback stay in Cortex.
struct MemoryFiles {
  std::map<std::string, std::string> files;
  unsigned attempt = 0;
  fxc::StorageStageResult WriteCandidate(const char* path) {
    files[path] = "brightness=40\n";
    ++attempt;
    return {fxc::StorageStageFailure::None, files[path].size(), 0x40U, false, false};
  }
  fxc::StorageVerifyResult VerifyCandidate(const char* path, std::uint32_t hash,
                                            std::size_t bytes) {
    (void)hash;
    const bool matches = files.count(path) && files[path].size() == bytes;
    return {matches, false, matches ? bytes : 0U, matches ? 0x40U : 0U};
  }
  void OnVerifyFailure(std::uint8_t, std::uint32_t, std::size_t,
                       const fxc::StorageVerifyResult&) {}
  void OnVerifyRetry(std::uint8_t, std::uint32_t, std::size_t) {}
  bool Exists(const char* path) { return files.count(path) != 0U; }
  bool Remove(const char* path) { return files.erase(path) != 0U; }
  bool Rename(const char* from, const char* to) {
    auto it = files.find(from);
    if (it == files.end()) return false;
    files[to] = it->second;
    files.erase(it);
    return true;
  }
  void RemoveOldBackup(const char* path) { (void)Remove(path); }
  void RestoreBackup(const char* from, const char* to) { (void)Rename(from, to); }
  bool DefinitelyMissing(const char* path) { return !Exists(path); }
  void SetCandidatePath(const char*) {}
};

int main() {
  MemoryFiles files;
  files.files["settings"] = "brightness=25\n";
  const fxc::StorageTransactionPlan plan{
      "settings", "settings.tmp", "settings.bak", "settings.tmp", false, false, true};
  const auto result = fxc::RunStorageTransaction(plan, files);
  if (!result || files.files["settings"] != "brightness=40\n") return 1;
  std::cout << "verified brightness setting promoted; previous value retained in backup\n";
  return files.files["settings.bak"] == "brightness=25\n" ? 0 : 2;
}

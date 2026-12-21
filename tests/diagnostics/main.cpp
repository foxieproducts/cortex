// SPDX-License-Identifier: MPL-2.0
// Copyright (c) Foxie Products, LLC

#include "fxc/console_input_buffer.hpp"
#include "fxc/crash_record.hpp"
#include "fxc/support_history.hpp"
#include "fxc/support_snapshot.hpp"

#include <array>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <limits>

namespace {
enum class Kind : std::uint8_t {
  InputChanged = 1U,
  SetLevel = 2U,
  OperatingMode = 6U,
};
enum class Origin : std::uint8_t { Board = 0U, App = 1U, Console = 2U };
enum class Outcome : std::uint8_t {
  Requested = 0U,
  Accepted = 1U,
  Applied = 2U,
  Rejected = 3U,
  Failed = 4U,
  Canceled = 5U,
  Unconfirmed = 6U,
  Observed = 7U,
  NoChange = 8U,
};
struct Action {
  std::uint64_t uptimeMs = 0U;
  std::uint32_t sequence = 0U;
  std::uint32_t durationMs = UINT32_MAX;
  Kind kind = Kind::InputChanged;
  Origin origin = Origin::Board;
  Outcome outcome = Outcome::Requested;
  std::uint8_t count = 0U;
  std::uint8_t secondCount = 0U;
};
using History = fxc::SupportActionHistory<Action, Kind, Origin, Outcome, 3U,
                                          Origin::Board>;

int failures = 0;
std::uint64_t nowMs = 0U;

std::uint64_t Clock() { return nowMs; }

void Check(bool passed, const char *message) {
  if (passed) {
    return;
  }
  ++failures;
  std::printf("FAIL: %s\n", message);
}

struct Stats {
  bool available = true;
  std::uint64_t boots = 0U;
  std::uint64_t priorRuntimeMs = 0U;
  std::uint64_t uptimeMs = 0U;
  std::uint64_t savedCheckpointMs = 0U;
  std::uint64_t automaticSleeps = 0U;
  std::uint64_t manualSleeps = 0U;
  std::uint64_t otherSleeps = 0U;
};

struct ProgressRecord {
  std::uint32_t uptimeMs = 0U;
  std::uint64_t expectedOutputs = 0U;
  std::uint64_t observedOutputs = 0U;
  std::uint16_t healthCauses = 0U;
  std::uint8_t interactionPhase = 0U;
  std::uint8_t operatingMode = 0U;
  std::uint8_t storageError = 0U;
  std::uint8_t flags = 0U;
  std::array<std::uint8_t, 4U> stages{};
  std::array<std::uint32_t, 4U> stageAtMs{};
  std::array<std::uint8_t, 8U> recentStages{};
};

struct Progress {
  std::uint32_t resetReason = 0U;
  std::uint32_t bootCount = 0U;
  std::uint32_t watchdogRestarts = 0U;
  bool previousValid = false;
  ProgressRecord current{};
  ProgressRecord previous{};
};

void WriteProgress(fxc::support_snapshot::Writer &writer,
                   const ProgressRecord &record) {
  writer.Put(record.uptimeMs, 4U);
  writer.Put(record.expectedOutputs, 8U);
  writer.Put(record.observedOutputs, 8U);
  writer.Put(record.healthCauses, 2U);
  writer.Put(record.interactionPhase, 1U);
  writer.Put(record.operatingMode, 1U);
  writer.Put(record.storageError, 1U);
  writer.Put(record.flags, 1U);
  for (std::uint8_t stage : record.stages) {
    writer.Put(stage, 1U);
  }
  for (std::uint32_t at : record.stageAtMs) {
    writer.Put(at, 4U);
  }
  for (std::uint8_t stage : record.recentStages) {
    writer.Put(stage, 1U);
  }
}

void TestCrashRecord() {
  std::uint8_t elf[8] = {1U, 2U, 3U, 4U, 5U, 6U, 7U, 8U};
  fxc::crash_record::Evidence evidence{};
  evidence.flags = fxc::crash_record::ElfValid | fxc::crash_record::PcValid;
  evidence.core = 1U;
  evidence.category = 7U;
  evidence.pc = 0x42001234U;
  std::memcpy(evidence.elf, elf, sizeof(elf));

  volatile fxc::crash_record::Retained retained{};
  fxc::crash_record::Publish(retained, evidence);
  Check(fxc::crash_record::Intact(retained) &&
            fxc::crash_record::Valid(retained, true, elf),
        "published retained evidence is checksummed and identity-bound");
  fxc::crash_record::Evidence consumed{};
  Check(fxc::crash_record::Consume(retained, true, elf, consumed) &&
            std::memcmp(&consumed, &evidence, sizeof(evidence)) == 0 &&
            retained.magic == 0U,
        "consume copies valid evidence once and clears its retained marker");

  fxc::crash_record::Evidence untouched{};
  untouched.flags = fxc::crash_record::Aborted;
  volatile fxc::crash_record::Retained invalid{};
  Check(!fxc::crash_record::Consume(invalid, true, elf, untouched) &&
            untouched.flags == fxc::crash_record::Aborted && invalid.magic == 0U,
        "invalid consume clears magic without touching caller output");

  fxc::crash_record::Publish(invalid, evidence);
  invalid.evidence.pc = 0x42009999U;
  Check(!fxc::crash_record::Intact(invalid) &&
            !fxc::crash_record::Valid(invalid, true, elf),
        "retained evidence corruption is rejected");
  Check(fxc::crash_record::Valid(invalid, true, elf) == false,
        "damaged evidence remains rejected on repeat validation");

  Check(fxc::crash_record::OptedIn(0xd1000009U) &&
            !fxc::crash_record::OptedIn(0xd1000000U) &&
            !fxc::crash_record::OptedIn(9U),
        "private evidence opt-in requires a nonzero request counter");
  std::array<std::uint8_t, 180U> bytes{};
  Check(fxc::crash_record::AppendIncident(bytes.data(), bytes.size(), 136U,
                                          0xd1000009U, &evidence) == 180U &&
            bytes[136U] == 1U && bytes[137U] == evidence.flags &&
            bytes[138U] == evidence.core,
        "opted-in incident appends the stable 44-byte evidence extension");
  Check(fxc::crash_record::AppendIncident(bytes.data(), bytes.size(), 136U,
                                          0xd1000000U, &evidence) == 136U &&
            fxc::crash_record::AppendIncident(bytes.data(), 179U, 136U,
                                              0xd1000009U, &evidence) == 0U,
        "zero-counter opt-in and short evidence output are refused");
}

void TestHistoryAndSnapshot() {
  nowMs = (std::uint64_t{1U} << 32U) + 100U;
  History history(&Clock);
  const std::uint32_t first = history.Begin(Kind::SetLevel, 2U, 0U);
  Check(history.At(0U).origin == Origin::Board,
        "default origin is supplied as a template value without per-object state");
  history.SetKind(first, Kind::InputChanged);
  nowMs += 25U;
  history.Finish(first, Outcome::Accepted);
  nowMs += 35U;
  history.Finish(first, Outcome::Applied, 4U, 1U);
  history.Finish(first, Outcome::Rejected);
  Check(history.Size() == 1U && history.At(0U).durationMs == 60U &&
            history.At(0U).kind == Kind::InputChanged &&
            history.At(0U).outcome == Outcome::Applied &&
            history.At(0U).count == 4U && history.At(0U).secondCount == 1U,
        "accepted action settles once with 64-bit time and bounded duration");

  const std::uint32_t stale = history.Begin(Kind::OperatingMode, Origin::App);
  history.Finish(stale, Outcome::Applied);
  history.Begin(Kind::SetLevel);
  history.Begin(Kind::OperatingMode, Origin::Console);
  history.Begin(Kind::SetLevel, Origin::App);
  history.Begin(Kind::InputChanged);
  Check(history.Size() == 3U && history.Omitted() == 3U &&
            history.At(0U).sequence == 4U && history.At(1U).sequence == 5U &&
            history.At(2U).sequence == 6U,
        "ring order is oldest-to-newest, bounded, and counts omissions");
  const Action before = history.At(0U);
  history.SetKind(stale, Kind::OperatingMode);
  history.Finish(stale, Outcome::Rejected);
  Check(history.At(0U).sequence == before.sequence &&
            history.At(0U).outcome == before.outcome &&
            history.At(0U).kind == before.kind,
        "evicted sequence cannot be revived or overwrite a newer row");

  std::array<std::uint8_t, fxc::support_snapshot::CAPACITY> bytes{};
  Stats stats{};
  stats.uptimeMs = nowMs;
  const std::size_t historySize = fxc::support_snapshot::EncodeHistory(
      bytes.data(), bytes.size(), 8U, stats, 10U, 2U, 1U, history);
  Check(historySize == fxc::support_snapshot::HISTORY_HEADER_BYTES +
                           history.Size() * fxc::support_snapshot::ACTION_BYTES &&
            bytes[7U] == history.Size(),
        "history snapshot preserves row order and typed action fields");
  Check(fxc::support_snapshot::EncodeHistory(bytes.data(), historySize - 1U,
                                              8U, stats, 10U, 2U, 1U,
                                              history) == 0U,
        "undersized history output refuses a partial capsule");

  fxc::support_snapshot::PublicHealth health{};
  health.validity = 4U;
  health.uptimeMs = nowMs;
  health.releaseLabel = "a-release-label-that-is-deliberately-longer-than-28";
  Check(fxc::support_snapshot::EncodePublic(bytes.data(), 105U, 7U, health) ==
            0U &&
            fxc::support_snapshot::EncodePublic(bytes.data(), bytes.size(), 7U,
                                                health) == 106U &&
            bytes[53U] == 28U && bytes[82U] == 7U,
        "public capsule keeps 106-byte layout and bounds its label scan");

  Progress progress{};
  progress.resetReason = 4U;
  progress.bootCount = 9U;
  progress.current.uptimeMs = 300U;
  fxc::crash_record::Evidence crash{};
  crash.flags = fxc::crash_record::ElfValid;
  crash.elf[0] = 0x42U;
  unsigned progressCalls = 0U;
  unsigned crashCalls = 0U;
  auto writeProgress = [&progressCalls](fxc::support_snapshot::Writer &writer,
                                        const ProgressRecord &record) {
    ++progressCalls;
    WriteProgress(writer, record);
  };
  auto previousCrash = [&crash, &crashCalls](fxc::crash_record::Evidence &out) {
    ++crashCalls;
    return (out.flags = crash.flags, out.elf[0] = crash.elf[0], true);
  };
  Check(fxc::support_snapshot::EncodeIncident(
            bytes.data(), 135U, 0xd1000009U, progress, 2U, 1U, 3U,
            writeProgress, previousCrash) == 0U &&
            crashCalls == 0U,
        "short incident output is refused before retained evidence is queried");
  progressCalls = 0U;
  Check(fxc::support_snapshot::EncodeIncident(
            bytes.data(), bytes.size(), 0xd1000000U, progress, 2U, 1U, 3U,
            writeProgress, previousCrash) == 136U &&
            progressCalls == 2U && crashCalls == 0U,
        "zero-counter request returns ordinary incident without crash query");
  progressCalls = 0U;
  Check(fxc::support_snapshot::EncodeIncident(
            bytes.data(), bytes.size(), 0xd1000009U, progress, 2U, 1U, 3U,
            writeProgress, previousCrash) == 180U &&
            progressCalls == 2U && crashCalls == 1U && bytes[6U] == 4U &&
            bytes[137U] == fxc::crash_record::ElfValid,
        "opted-in incident keeps its 136-byte base and queries one extension");
  auto shortProgress = [](fxc::support_snapshot::Writer &writer,
                          const ProgressRecord &) { writer.Put(0U, 53U); };
  crashCalls = 0U;
  Check(fxc::support_snapshot::EncodeIncident(
            bytes.data(), bytes.size(), 0xd1000009U, progress, 2U, 1U, 3U,
            shortProgress, previousCrash) == 0U &&
            crashCalls == 0U,
        "malformed progress record width is rejected before crash query");
}

void TestConsoleInputBuffer() {
  fxc::ConsoleInputBuffer<> buffer;
  Check(buffer.kCapacity == 256U, "default console capacity remains 256 bytes");
  Check(buffer.Enqueue("xy", 2U) == 2U && buffer.BeginStagedRecord(3U),
        "console can stage a bounded record");
  const std::uint8_t first[] = {'a', 'b'};
  const std::uint8_t last[] = {'c'};
  Check(buffer.AppendStaged(first, sizeof(first)) &&
            !buffer.AppendStaged(last, std::numeric_limits<std::size_t>::max()) &&
            buffer.HasStagedRecord(),
        "SIZE_MAX staged append cannot wrap past the remaining record bound");
  char value = 0;
  Check(buffer.TryDequeue(value) && value == 'x' &&
            buffer.TryDequeue(value) && value == 'y' && !buffer.TryDequeue(value),
        "uncommitted bytes remain invisible to the console reader");
  Check(buffer.AppendStaged(last, sizeof(last)) && buffer.CommitStagedRecord() &&
            buffer.TryDequeue(value) && value == 'a' &&
            buffer.TryDequeue(value) && value == 'b' &&
            buffer.TryDequeue(value) && value == 'c' &&
            !buffer.TryDequeue(value),
        "complete staged record commits atomically in byte order");
  Check(buffer.BeginStagedRecord(2U) && buffer.AppendStaged(last, 1U),
        "partial record can be staged for discard");
  buffer.DiscardStagedRecord();
  Check(!buffer.HasStagedRecord() && !buffer.TryDequeue(value),
        "discard removes staged bytes without exposing them");

  const std::array<char, 256U> full{};
  Check(buffer.Enqueue(full.data(), full.size()) == 255U &&
            buffer.Enqueue("z", 1U) == 0U,
        "ring preserves its sentinel slot and refuses overflow");
  buffer.Clear();
  Check(!buffer.TryDequeue(value) && !buffer.HasStagedRecord(),
        "clear retires committed and staged input");
}
} // namespace

int main() {
  TestCrashRecord();
  TestHistoryAndSnapshot();
  TestConsoleInputBuffer();
  std::printf("[DIAGNOSTICS] failures=%d\n", failures);
  return failures == 0 ? 0 : 1;
}

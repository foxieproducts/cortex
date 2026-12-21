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

namespace {
enum class Kind : std::uint8_t { SetLevel = 2U, OperatingMode = 6U };
enum class Origin : std::uint8_t { Board = 0U, App = 1U, Console = 2U };
enum class Outcome : std::uint8_t {
  Requested = 0U,
  Accepted = 1U,
  Applied = 2U,
  Rejected = 3U,
};
struct Action {
  std::uint64_t uptimeMs = 0U;
  std::uint32_t sequence = 0U;
  std::uint32_t durationMs = UINT32_MAX;
  Kind kind = Kind::SetLevel;
  Origin origin = Origin::Board;
  Outcome outcome = Outcome::Requested;
  std::uint8_t count = 0U;
  std::uint8_t secondCount = 0U;
};
using History = fxc::SupportActionHistory<Action, Kind, Origin, Outcome, 20U,
                                          Origin::Board>;

struct Stats {
  bool available = true;
  std::uint64_t boots = 3U;
  std::uint64_t priorRuntimeMs = 800U;
  std::uint64_t uptimeMs = 1200U;
  std::uint64_t savedCheckpointMs = 1000U;
  std::uint64_t automaticSleeps = 1U;
  std::uint64_t manualSleeps = 0U;
  std::uint64_t otherSleeps = 0U;
};

struct ProgressRecord {
  std::uint32_t uptimeMs = 1200U;
  std::uint64_t expectedOutputs = 0U;
  std::uint64_t observedOutputs = 0U;
  std::uint16_t healthCauses = 0U;
  std::uint8_t interactionPhase = 0U;
  std::uint8_t operatingMode = 0U;
  std::uint8_t storageError = 0U;
  std::uint8_t flags = 0U;
  std::array<std::uint8_t, 4U> stages{{1U, 2U, 3U, 4U}};
  std::array<std::uint32_t, 4U> stageAtMs{{10U, 20U, 30U, 40U}};
  std::array<std::uint8_t, 8U> recentStages{{1U, 2U, 3U, 4U, 0U, 0U, 0U, 0U}};
};
struct Progress {
  std::uint32_t resetReason = 4U;
  std::uint32_t bootCount = 3U;
  std::uint32_t watchdogRestarts = 0U;
  bool previousValid = false;
  ProgressRecord current{};
  ProgressRecord previous{};
};

std::uint64_t nowMs = 1000U;
std::uint64_t Clock() { return nowMs; }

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
  for (std::uint8_t stage : record.stages) writer.Put(stage, 1U);
  for (std::uint32_t at : record.stageAtMs) writer.Put(at, 4U);
  for (std::uint8_t stage : record.recentStages) writer.Put(stage, 1U);
}

template <std::size_t N>
void PrintHex(const std::array<std::uint8_t, N> &bytes, std::size_t size) {
  for (std::size_t index = 0U; index < size; ++index) {
    std::printf("%02x", static_cast<unsigned>(bytes[index]));
  }
  std::putchar('\n');
}
} // namespace

int main(int argc, char **argv) {
  const bool wire = argc == 2 && std::strcmp(argv[1], "--wire") == 0;
  if (argc > 1 && !wire) {
    return 2;
  }

  History actions(&Clock);
  const std::uint32_t level = actions.Begin(Kind::SetLevel, Origin::App, 4U);
  nowMs += 40U;
  actions.Finish(level, Outcome::Applied);
  const std::uint32_t mode = actions.Begin(Kind::OperatingMode, Origin::Board);
  nowMs += 10U;
  actions.Finish(mode, Outcome::Accepted);

  fxc::ConsoleInputBuffer<64U> console;
  if (console.Enqueue("diagnostics ready\n", 18U) != 18U) {
    return 1;
  }

  std::array<std::uint8_t, fxc::support_snapshot::CAPACITY> publicBytes{};
  std::array<std::uint8_t, fxc::support_snapshot::CAPACITY> historyBytes{};
  std::array<std::uint8_t, 180U> incidentBytes{};
  fxc::support_snapshot::PublicHealth health{};
  health.validity = 1U;
  health.healthRevision = 12U;
  health.healthState = 1U;
  health.uptimeMs = nowMs;
  health.releaseLabel = "portable-demo";
  const std::size_t publicSize = fxc::support_snapshot::EncodePublic(
      publicBytes.data(), publicBytes.size(), 7U, health);

  Stats stats{};
  stats.uptimeMs = nowMs;
  const std::size_t historySize = fxc::support_snapshot::EncodeHistory(
      historyBytes.data(), historyBytes.size(), 8U, stats, 4U, 2U, 0U,
      actions);

  Progress progress{};
  progress.current.uptimeMs = static_cast<std::uint32_t>(nowMs);
  fxc::crash_record::Evidence priorCrash{};
  priorCrash.flags = fxc::crash_record::ElfValid;
  priorCrash.core = 0U;
  priorCrash.elf[0] = 0x42U;
  priorCrash.elf[1] = 0x91U;
  const auto previousCrash = [&priorCrash](fxc::crash_record::Evidence &out) {
    out = priorCrash;
    return true;
  };
  const auto writeProgress = [](fxc::support_snapshot::Writer &writer,
                                const ProgressRecord &record) {
    WriteProgress(writer, record);
  };
  const std::size_t incidentSize = fxc::support_snapshot::EncodeIncident(
      incidentBytes.data(), incidentBytes.size(), 0xd1000009U, progress, 2U,
      0U, 3U, writeProgress, previousCrash);

  if (publicSize != fxc::support_snapshot::PUBLIC_BYTES ||
      historySize != fxc::support_snapshot::HISTORY_HEADER_BYTES +
                         actions.Size() * fxc::support_snapshot::ACTION_BYTES ||
      incidentSize != 180U) {
    return 1;
  }
  if (wire) {
    PrintHex(publicBytes, publicSize);
    PrintHex(historyBytes, historySize);
    PrintHex(incidentBytes, incidentSize);
    return 0;
  }

  std::printf("diagnostics ready: public=%zu history=%zu incident=%zu actions=%zu\n",
              publicSize, historySize, incidentSize, actions.Size());
  return 0;
}

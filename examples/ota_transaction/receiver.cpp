// SPDX-License-Identifier: MPL-2.0
// Copyright (c) Foxie Products, LLC
#include "fxc/ota_transaction.hpp"

#include <array>
#include <cstdio>
#include <cstring>
#include <iostream>
#include <string>

namespace {
struct Offer {
  uint32_t offset = 0;
  bool ValidFor(uint32_t size) const { return offset > 0 && offset < size; }
};
struct Backend {
  std::array<uint8_t, 64> image{};
  size_t received = 0;
  bool active = false;
};
bool Begin(void *p, uint32_t size) {
  auto &b = *static_cast<Backend *>(p);
  b.received = 0;
  b.active = size <= b.image.size();
  return b.active;
}
bool Write(void *p, const uint8_t *bytes, size_t count) {
  auto &b = *static_cast<Backend *>(p);
  if (!b.active || count > b.image.size() - b.received)
    return false;
  std::memcpy(b.image.data() + b.received, bytes, count);
  b.received += count;
  return true;
}
bool Flush(void *p) { return static_cast<Backend *>(p)->active; }
bool End(void *p, bool evenIfRemaining) {
  auto &b = *static_cast<Backend *>(p);
  if (evenIfRemaining)
    return false;
  b.active = false;
  return true;
}
void Abort(void *p) {
  auto &b = *static_cast<Backend *>(p);
  b.active = false;
  b.received = 0;
}
using Tx = fxc::OtaTransaction<Offer, 64U, 16U, 30000U>;
} // namespace
int main() {
  Backend backend;
  Tx transaction;
  bool aborted = false;
  fxc::OtaTransactionOps<Offer> ops{&backend, &Begin, &Write, &Flush,
                                    &End,     &Abort, nullptr};
  std::string line;
  while (std::getline(std::cin, line)) {
    if (line.rfind("B ", 0) == 0) {
      unsigned size = 0, chunk = 0;
      if (std::sscanf(line.c_str(), "B %u %u", &size, &chunk) != 2 ||
          transaction.Begin(
              {size, static_cast<uint16_t>(chunk), 1U, 0U, true, {}}, ops) !=
              fxc::OtaTransactionResult::Accepted) {
        std::cout << "ERROR begin\n" << std::flush;
        continue;
      }
      std::cout << "BEGIN 0 " << chunk << "\n" << std::flush;
    } else if (line.rfind("C ", 0) == 0) {
      const std::string hex = line.substr(2);
      std::array<uint8_t, 16> bytes{};
      if (hex.empty() || (hex.size() & 1U) != 0U ||
          hex.size() / 2U > bytes.size()) {
        std::cout << "ERROR chunk\n" << std::flush;
        continue;
      }
      size_t count = hex.size() / 2U;
      for (size_t i = 0; i < count; ++i) {
        unsigned value = 0;
        if (std::sscanf(hex.c_str() + i * 2U, "%2x", &value) != 1) {
          count = 0;
          break;
        }
        bytes[i] = static_cast<uint8_t>(value);
      }
      if (count == 0 ||
          transaction.WriteChunk(
              1U, bytes.data(), count,
              static_cast<uint32_t>(transaction.LastActivityMs() + 1U),
              ops) != fxc::OtaTransactionResult::Accepted) {
        std::cout << "ERROR chunk\n" << std::flush;
        continue;
      }
      std::cout << "PROGRESS " << transaction.ReceivedSize() << "\n"
                << std::flush;
    } else if (line.rfind("E ", 0) == 0) {
      unsigned size = 0;
      char crc[16]{};
      if (std::sscanf(line.c_str(), "E %u %15s", &size, crc) != 2 ||
          transaction.End({true, size, crc}, ops) !=
              fxc::OtaTransactionResult::Accepted) {
        std::cout << "ERROR end\n" << std::flush;
        continue;
      }
      std::cout << "DONE\n" << std::flush;
      break;
    } else if (line == "A") {
      transaction.Abort(ops);
      aborted = true;
      std::cout << "ABORTED\n" << std::flush;
    } else {
      std::cout << "ERROR protocol\n" << std::flush;
    }
  }
  return transaction.IsComplete() || aborted ? 0 : 1;
}

// SPDX-License-Identifier: MPL-2.0
// Copyright (c) Foxie Products, LLC
#include "fxc/ota_transaction.hpp"

#include <array>
#include <cstdio>
#include <cstring>

namespace {
struct Offer {
  uint32_t offset = 0;
  bool valid = false;
  bool ValidFor(uint32_t size) const {
    return valid && offset > 0U && offset < size;
  }
};
struct Backend {
  bool beginOk = true, writeOk = true, flushOk = true, endOk = true;
  bool resumeOk = false;
  unsigned begins = 0, writes = 0, flushes = 0, ends = 0, aborts = 0,
           resumes = 0;
  uint32_t bytes = 0, resumeCrc = 0;
};
bool Begin(void *p, uint32_t) {
  auto &b = *static_cast<Backend *>(p);
  ++b.begins;
  return b.beginOk;
}
bool Write(void *p, const uint8_t *, size_t n) {
  auto &b = *static_cast<Backend *>(p);
  ++b.writes;
  if (b.writeOk)
    b.bytes += static_cast<uint32_t>(n);
  return b.writeOk;
}
bool Flush(void *p) {
  auto &b = *static_cast<Backend *>(p);
  ++b.flushes;
  return b.flushOk;
}
bool End(void *p, bool even) {
  auto &b = *static_cast<Backend *>(p);
  ++b.ends;
  return b.endOk && !even;
}
void Abort(void *p) { ++static_cast<Backend *>(p)->aborts; }
bool Resume(void *p, uint32_t, const Offer &, uint32_t &crc) {
  auto &b = *static_cast<Backend *>(p);
  ++b.resumes;
  crc = b.resumeCrc;
  return b.resumeOk;
}
using Tx = fxc::OtaTransaction<Offer, 1024U, 32U, 100U>;
using Result = fxc::OtaTransactionResult;
using Ops = fxc::OtaTransactionOps<Offer>;
Ops MakeOps(Backend &b) {
  return {&b, &Begin, &Write, &Flush, &End, &Abort, &Resume};
}
fxc::OtaBeginRequest<Offer> Request(uint32_t size = 9U, uint16_t chunk = 8U,
                                    uint32_t epoch = 7U, uint32_t now = 10U) {
  return {size, chunk, epoch, now, true, {}};
}
unsigned checks = 0;
bool Check(bool ok, const char *msg) {
  ++checks;
  if (!ok)
    std::printf("FAIL: %s\n", msg);
  return ok;
}

bool boundsAndRejectedChunks() {
  Backend b;
  auto ops = MakeOps(b);
  Tx tx;
  bool ok = true;
  ok &= Check(tx.Begin(Request(0), ops) == Result::InvalidSize,
              "reject zero image");
  ok &= Check(tx.Begin(Request(1025), ops) == Result::ImageTooLarge,
              "reject image above injected slot");
  ok &= Check(tx.Begin(Request(9, 33), ops) == Result::InvalidNegotiatedChunk,
              "reject chunk above injected maximum");
  ok &= Check(b.begins == 0, "invalid begin never reaches backend");
  ok &= Check(tx.Begin(Request(), ops) == Result::Accepted, "valid begin");
  uint8_t bytes[9] = {'1', '2', '3', '4', '5', '6', '7', '8', '9'};
  const auto crc = tx.ComputedCrc32();
  const auto activity = tx.LastActivityMs();
  ok &= Check(tx.WriteChunk(6, bytes, 4, 11, ops) == Result::StaleSession,
              "reject stale epoch");
  ok &= Check(tx.WriteChunk(7, bytes, 0, 11, ops) == Result::EmptyChunk,
              "reject empty chunk");
  ok &=
      Check(tx.WriteChunk(7, bytes, 9, 11, ops) == Result::ChunkOverNegotiated,
            "reject chunk above negotiated size");
  ok &= Check(tx.ReceivedSize() == 0 && tx.ComputedCrc32() == crc &&
                  tx.LastActivityMs() == activity && b.writes == 0,
              "rejected data does not advance bytes, CRC, clock, or backend");
  ok &= Check(tx.WriteChunk(7, bytes, 8, 11, ops) == Result::Accepted,
              "accept valid prefix");
  ok &= Check(tx.WriteChunk(7, bytes, 2, 12, ops) == Result::ChunkOvershoot,
              "reject overshoot before write");
  ok &=
      Check(tx.ReceivedSize() == 8 && b.bytes == 8 && tx.LastActivityMs() == 11,
            "overshoot leaves transaction unchanged");
  tx.Abort(ops);
  tx.Abort(ops);
  ok &= Check(b.aborts == 1 && !tx.IsActive(), "abort cleanup is idempotent");
  return ok;
}

bool strictCrcAndCompletion() {
  Backend b;
  auto ops = MakeOps(b);
  Tx tx;
  bool ok = true;
  uint8_t bytes[] = {'1', '2', '3', '4', '5', '6', '7', '8', '9'};
  ok &= Check(tx.Begin(Request(), ops) == Result::Accepted,
              "strict transfer begins");
  ok &=
      Check(tx.WriteChunk(7, bytes, 9, 11, ops) == Result::ChunkOverNegotiated,
            "oversized frame rejected");
  ok &= Check(tx.WriteChunk(7, bytes, 8, 11, ops) == Result::Accepted,
              "first payload segment accepted");
  ok &= Check(tx.End({true, 9, "cbf43926"}, ops) == Result::Incomplete,
              "incomplete End does not finalize");
  ok &= Check(tx.WriteChunk(7, bytes + 8, 1, 12, ops) == Result::Accepted,
              "tail accepted");
  ok &= Check(tx.ComputedCrc32() == 0xCBF43926U, "CRC uses IEEE convention");
  ok &= Check(tx.ValidateEnd({true, 9, "cbf4392g"}) == Result::MalformedCrc,
              "reject non-hex CRC");
  ok &= Check(tx.ValidateEnd({true, 9, "00000000"}) == Result::ChecksumMismatch,
              "reject wrong CRC");
  ok &= Check(tx.End({true, 9, "CBF43926"}, ops) == Result::Accepted,
              "exact size and case-insensitive CRC finalize");
  ok &= Check(tx.IsComplete() && b.flushes == 1 && b.ends == 1 && b.aborts == 0,
              "flush then end without cleanup");
  ok &= Check(tx.End({true, 9, "cbf43926"}, ops) == Result::AlreadyComplete,
              "duplicate End is explicit");
  return ok;
}

bool timeoutWrapResumeAndFailure() {
  bool ok = true;
  Backend b;
  auto ops = MakeOps(b);
  Tx tx;
  auto req = Request(9, 8, 3, 0xFFFFFFF0U);
  ok &= Check(tx.Begin(req, ops) == Result::Accepted,
              "wraparound timeout begins");
  ok &= Check(tx.CheckTimeout(0x00000020U, ops) == Result::Accepted,
              "elapsed time wraps without timeout");
  ok &= Check(tx.CheckTimeout(0x00000054U, ops) == Result::TimedOut &&
                  b.aborts == 1,
              "timeout at boundary aborts backend");

  Backend resumed;
  resumed.resumeOk = true;
  uint8_t prefix[] = {'1', '2', '3'};
  resumed.resumeCrc = fxc::UpdateCrc32(0xFFFFFFFFU, prefix, sizeof(prefix));
  auto resumeOps = MakeOps(resumed);
  Tx resumedTx;
  auto resumeRequest = Request();
  resumeRequest.resume = {3, true};
  ok &= Check(resumedTx.Begin(resumeRequest, resumeOps) == Result::Accepted &&
                  resumedTx.ResumeAccepted() && resumed.begins == 0 &&
                  resumedTx.ReceivedSize() == 3,
              "valid resume avoids restarting backend");
  uint8_t tail[] = {'4', '5', '6', '7', '8', '9'};
  ok &= Check(resumedTx.WriteChunk(7, tail, 6, 11, resumeOps) ==
                      Result::Accepted &&
                  resumedTx.ComputedCrc32() == 0xCBF43926U,
              "resume CRC continues across prefix");

  Backend invalid;
  invalid.resumeOk = true;
  auto invalidOps = MakeOps(invalid);
  Tx invalidTx;
  auto invalidRequest = Request();
  invalidRequest.resume = {9, true};
  ok &= Check(invalidTx.Begin(invalidRequest, invalidOps) == Result::Accepted &&
                  invalid.resumes == 0 && invalid.begins == 1 &&
                  invalidTx.ReceivedSize() == 0,
              "out-of-range resume falls back to fresh begin");

  Backend declined;
  declined.resumeOk = false;
  auto declinedOps = MakeOps(declined);
  Tx declinedTx;
  auto declinedRequest = Request();
  declinedRequest.resume = {3, true};
  ok &= Check(declinedTx.Begin(declinedRequest, declinedOps) ==
                      Result::Accepted &&
                  declined.resumes == 1 && declined.begins == 1 &&
                  declinedTx.ReceivedSize() == 0,
              "backend-rejected valid resume falls back to fresh begin");
  declinedTx.Abort(declinedOps);

  Backend failed;
  failed.writeOk = false;
  auto failedOps = MakeOps(failed);
  Tx failedTx;
  ok &= Check(failedTx.Begin(Request(), failedOps) == Result::Accepted,
              "failure fixture begins");
  ok &= Check(failedTx.WriteChunk(7, tail, 1, 11, failedOps) ==
                      Result::WriteFailed &&
                  failed.aborts == 1 && !failedTx.IsActive() &&
                  failedTx.ReceivedSize() == 0,
              "failed write aborts and clears without advancing receive state");

  for (bool failFlush : {true, false}) {
    Backend finalization;
    finalization.flushOk = !failFlush;
    finalization.endOk = failFlush;
    auto finalOps = MakeOps(finalization);
    Tx finalTx;
    ok &= Check(finalTx.Begin(Request(1, 8), finalOps) == Result::Accepted,
                "finalization failure fixture begins");
    const uint8_t one = 'x';
    ok &=
        Check(finalTx.WriteChunk(7, &one, 1, 11, finalOps) == Result::Accepted,
              "finalization failure fixture receives bytes");
    const Result expected = failFlush ? Result::FlushFailed : Result::EndFailed;
    ok &= Check(finalTx.End({true, 1, "8cdc1683"}, finalOps) == expected &&
                    finalization.aborts == 1 && !finalTx.IsActive(),
                failFlush ? "flush failure aborts exactly once"
                          : "end failure aborts exactly once");
    finalTx.Abort(finalOps);
    ok &= Check(finalization.aborts == 1,
                "failed finalization cleanup remains idempotent");
  }
  return ok;
}
} // namespace

int main() {
  const bool ok = boundsAndRejectedChunks() && strictCrcAndCompletion() &&
                  timeoutWrapResumeAndFailure();
  std::printf("%u checks, %s\n", checks, ok ? "passed" : "failed");
  return ok ? 0 : 1;
}

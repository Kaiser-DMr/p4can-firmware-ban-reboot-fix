#pragma once
// SmartShift read-only diagnostic journal.
//
// Purpose: explain WHY a candidate was not executed (e.g. D->R on Model Y
// Juniper) without changing any decision. Nothing in this file can create,
// widen or retry a shift request. Records are written by the 10 ms service
// task while it already holds gearHintDisplayMux + gearShiftMux, and read by
// HTTP under the same locks. Only state *changes* are journaled, so a quiet
// car produces no entries.
#include <stdint.h>
#include <string.h>

namespace gearshiftdiag {

constexpr uint8_t kEntries = 96;

// Raw last-seen payloads on the physical buses, captured BEFORE any
// observer gating so the log shows whether the vehicle publishes the
// V13/V14 pair (PARTY 0x255/0x12B) in D at all, and whether BODY 0x678 /
// 0x229 templates are being rejected in D.
struct RawSeen {
  uint8_t data[8] = {};
  uint8_t dlc = 0;
  uint32_t ms = 0, count = 0;
  bool seen = false;
};
inline void saveRaw(RawSeen &r, const uint8_t *data, uint8_t dlc, uint32_t now) {
  r.seen = true; r.ms = now; r.dlc = dlc > 8 ? 8 : dlc;
  if (r.count != UINT32_MAX) ++r.count;
  memset(r.data, 0, sizeof(r.data));
  if (data && r.dlc) memcpy(r.data, data, r.dlc);
}

struct Entry {
  uint32_t ms = 0;
  uint32_t brakeEpoch = 0;
  int16_t speedCentiKph = 0;
  int8_t gear = -1, driverBrake = -1, brakeApply = -1, accelerator = -1;
  int8_t brakeLamp = -1;
  uint8_t deny = 0;            // gearshift::Deny (final engine verdict)
  uint8_t safetyDeny = 0;      // gearshift::Deny of the safety gate alone
  uint8_t prearmReason = 0;    // gearhintv12live::Reason
  uint8_t prearmSource = 0;    // gearhintv12live::CandidateSource
  uint8_t prearmCandidate = 0; // gearhintv12live::Candidate
  uint8_t engineState = 0;     // gearshift::ExecutionState
  uint8_t decisionTarget = 0;  // gearshift::Target
  uint8_t pairReason = 0;      // gearhint::HintReason (1500 ms prearm hold)
  uint8_t pairHint = 0;        // gearhint::DisplayHint
  uint8_t adviceRaw3 = 0xFF;   // last raw PARTY 0x255 byte 3 (requested = &3)
  uint8_t directionRaw1 = 0xFF;// last raw PARTY 0x12B byte 1 (orientation = >>4 &7)
  uint16_t adviceAgeMs = 0xFFFF, directionAgeMs = 0xFFFF;
  uint8_t flags = 0;
};
enum Flag : uint8_t {
  FlagBrakeEdge = 1, FlagBrakeEpochValid = 2, FlagTplV12Ready = 4,
  FlagTplV13Ready = 8, FlagSameGearIgnored = 16, FlagPrearmReady = 32,
  FlagSpeedValid = 64, FlagProfileAvailable = 128
};

struct Journal {
  Entry ring[kEntries];
  uint8_t head = 0, used = 0;
  uint32_t total = 0;
  Entry last;
  bool haveLast = false;
  // Counters for frames the template observer silently ignores.
  uint32_t t678Rejected = 0, t229Rejected = 0;
  RawSeen advice, direction, rej678, rej229;

  void clear() { *this = Journal{}; }
  static bool sameKey(const Entry &a, const Entry &b) {
    // Timestamp, ages and speed are excluded: they change every tick.
    return a.gear == b.gear && a.driverBrake == b.driverBrake &&
        a.brakeApply == b.brakeApply && a.brakeLamp == b.brakeLamp && a.accelerator == b.accelerator &&
        a.deny == b.deny && a.safetyDeny == b.safetyDeny &&
        a.prearmReason == b.prearmReason && a.prearmSource == b.prearmSource &&
        a.prearmCandidate == b.prearmCandidate && a.engineState == b.engineState &&
        a.decisionTarget == b.decisionTarget && a.pairReason == b.pairReason &&
        a.pairHint == b.pairHint && a.adviceRaw3 == b.adviceRaw3 &&
        a.directionRaw1 == b.directionRaw1 && a.brakeEpoch == b.brakeEpoch &&
        (a.flags & ~FlagBrakeEdge) == (b.flags & ~FlagBrakeEdge);
  }
  // Returns true when an entry was appended.
  bool record(const Entry &e) {
    if (haveLast && sameKey(last, e) && !(e.flags & FlagBrakeEdge)) return false;
    last = e; haveLast = true;
    ring[head] = e;
    head = static_cast<uint8_t>((head + 1) % kEntries);
    if (used < kEntries) ++used;
    if (total != UINT32_MAX) ++total;
    return true;
  }
  // i = 0 is the oldest retained entry.
  const Entry &at(uint8_t i) const {
    const uint8_t start = used < kEntries ? 0 : head;
    return ring[(start + i) % kEntries];
  }
};

}  // namespace gearshiftdiag

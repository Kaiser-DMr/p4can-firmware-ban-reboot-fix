// Host test for battery_runtime.h (ingest -> snapshot), with millis() and the
// critical section stubbed:
//   c++ -std=c++17 -Wall -Wextra -o /tmp/t tests/test_battery_runtime.cpp && /tmp/t
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <cstring>

using portMUX_TYPE = int;
#define portMUX_INITIALIZER_UNLOCKED 0
#define portENTER_CRITICAL(m) ((void)(m))
#define portEXIT_CRITICAL(m) ((void)(m))
static uint32_t fakeNow = 1000;
static uint32_t millis() { return fakeNow; }
// T2CAN routing: Vehicle bus on CAN A (MCP2515) or CAN B (TWAI) by profile.
struct can_frame { uint32_t can_id; uint8_t can_dlc; uint8_t data[8]; };
struct twai_message_t { bool extd, rtr; uint32_t identifier; uint8_t data_length_code; uint8_t data[8]; };
static bool vehicleOnA = true, vehicleOnB = false;
static bool activeProfileVehicleBusOnCanA() { return vehicleOnA; }
static bool activeProfileVehicleBusOnCanB() { return vehicleOnB; }

#include "../battery_runtime.h"

// bus 0 = CAN A, 1 = CAN B in these helpers.
static void batteryRuntimeIngestPhysical(uint8_t bus, uint32_t id, uint8_t dlc, const uint8_t *data) {
  if (!data) return;
  if (bus == 0) {
    can_frame f = {}; f.can_id = id; f.can_dlc = dlc; memcpy(f.data, data, dlc > 8 ? 8 : dlc);
    batteryRuntimeIngestCanA(f);
  } else if (bus == 1) {
    twai_message_t f = {}; f.identifier = id; f.extd = id > 0x7FFu; f.data_length_code = dlc;
    memcpy(f.data, data, dlc > 8 ? 8 : dlc);
    batteryRuntimeIngestCanB(f);
  }
}

static void putBits(uint8_t *d, uint8_t start, uint8_t len, uint32_t v) {
  for (uint8_t i = 0; i < len; i++) {
    const uint8_t bit = (uint8_t)(start + i);
    if ((v >> i) & 1u) d[bit >> 3] |= (uint8_t)(1u << (bit & 7u));
    else d[bit >> 3] &= (uint8_t)~(1u << (bit & 7u));
  }
}
static void send292(uint16_t ui, uint16_t bol, uint8_t bus = 0) {
  uint8_t d[8] = {};
  putBits(d, 0, 10, ui - 5); putBits(d, 10, 10, ui); putBits(d, 20, 10, ui + 5);
  putBits(d, 30, 10, ui); putBits(d, 40, 10, bol);
  batteryRuntimeIngestPhysical(bus, 0x292, 8, d);
}
static void send352(uint16_t full, uint16_t remaining, uint8_t buffer, uint8_t bus = 0) {
  uint8_t d[8] = {};
  putBits(d, 0, 11, full); putBits(d, 11, 11, remaining); putBits(d, 55, 8, buffer);
  batteryRuntimeIngestPhysical(bus, 0x352, 8, d);
}
static void reset() {
  batterySocSeen = batteryEnergySeen = batteryBolValid = false;
  batterySocMs = batteryEnergyMs = 0;
  batterySoc = {}; batteryEnergy = {}; batteryBolKwhX10 = 0;
  batterySocLastStatus = batteryEnergyLastStatus = BATTERY_STATUS_NO_DATA;
  batteryRx292 = batteryRx352 = batteryBad292 = batteryBad352 = 0;
  batteryLastBadReason = BATTERY_STATUS_NO_DATA; batteryLastBadId = 0;
  fakeNow = 1000;
}

int main() {
  BatteryRuntimeSnapshot s;

  // Nothing received yet.
  reset();
  batteryRuntimeSnapshot(fakeNow, s);
  assert(!s.socValid && s.socStatus == BATTERY_STATUS_NO_DATA);
  assert(!s.healthValid && s.healthStatus == BATTERY_STATUS_NO_DATA);

  // Both frames: SOC from the UI field, health from 0x352 / BOL.
  reset();
  send292(684, 788);
  send352(729, 513, 38);
  batteryRuntimeSnapshot(fakeNow, s);
  assert(s.socValid && s.socX10 == 684 && s.socSource == BATTERY_SOC_SOURCE_UI);
  assert(s.healthValid && s.healthX10 == 925 && s.healthStatus == BATTERY_STATUS_OK);
  assert(s.energyValid && s.fullPackKwhX10 == 729 && s.bolKwhX10 == 788);

  // Only 0x352: SOC falls back to energy, health has no baseline.
  reset();
  send352(750, 513, 38);
  batteryRuntimeSnapshot(fakeNow, s);
  assert(s.socValid && s.socSource == BATTERY_SOC_SOURCE_ENERGY && s.socX10 == 667);
  assert(!s.healthValid && s.healthStatus == BATTERY_STATUS_NO_BASELINE);

  // Standard Body+Chassis: Vehicle bus is CAN A, CAN B frames are ignored.
  reset();
  send292(684, 788, 1);
  send352(729, 513, 38, 1);
  batteryRuntimeSnapshot(fakeNow, s);
  assert(s.rx292 == 0 && s.rx352 == 0 && !s.socValid);

  // YL PARTY+VH: Vehicle bus is CAN B, CAN A frames are ignored.
  reset();
  vehicleOnA = false; vehicleOnB = true;
  send292(684, 788, 0);
  batteryRuntimeSnapshot(fakeNow, s);
  assert(s.rx292 == 0);
  send292(684, 788, 1);
  send352(729, 513, 38, 1);
  batteryRuntimeSnapshot(fakeNow, s);
  assert(s.socValid && s.healthValid && s.healthX10 == 925);

  // PARTY+CHASSIS: no Vehicle bus, nothing is read.
  reset();
  vehicleOnA = false; vehicleOnB = false;
  send292(684, 788, 0); send292(684, 788, 1);
  batteryRuntimeSnapshot(fakeNow, s);
  assert(s.rx292 == 0 && s.socStatus == BATTERY_STATUS_NO_DATA);
  vehicleOnA = true; vehicleOnB = false;

  // A bad frame does not overwrite the last good value.
  reset();
  send292(684, 788);
  send292(1015, 788);                      // out of range
  batteryRuntimeSnapshot(fakeNow, s);
  assert(s.socValid && s.socX10 == 684);
  assert(s.bad292 == 1 && s.lastBadReason == BATTERY_STATUS_OUT_OF_RANGE && s.lastBadId == 0x292);

  // BOL is sticky: a later frame with SNA BOL keeps the baseline.
  reset();
  send292(684, 788);
  send292(683, BATTERY_BOL_SNA);
  send352(729, 513, 38);
  batteryRuntimeSnapshot(fakeNow, s);
  assert(s.bolValid && s.bolKwhX10 == 788 && s.healthValid);

  // Stale: no fresh frames for longer than BATTERY_FRESH_MS.
  reset();
  send292(684, 788);
  send352(729, 513, 38);
  fakeNow += BATTERY_FRESH_MS + 1;
  batteryRuntimeSnapshot(fakeNow, s);
  assert(!s.socValid && s.socStatus == BATTERY_STATUS_STALE);
  assert(!s.healthValid && s.healthStatus == BATTERY_STATUS_STALE);
  assert(s.socAgeMs == BATTERY_FRESH_MS + 1);

  // 0x292 stale but 0x352 fresh: falls back instead of going blank.
  reset();
  send292(684, 788);
  fakeNow += BATTERY_FRESH_MS + 1;
  send352(750, 513, 38);
  batteryRuntimeSnapshot(fakeNow, s);
  assert(s.socValid && s.socSource == BATTERY_SOC_SOURCE_ENERGY);
  assert(s.healthValid);   // baseline survived, energy fresh

  // Only bad frames ever: the reason is reported, not NO_DATA.
  reset();
  send352(BATTERY_ENERGY_SNA, 0, 0);
  batteryRuntimeSnapshot(fakeNow, s);
  assert(!s.energyValid && s.energyStatus == BATTERY_STATUS_SNA);
  assert(s.socStatus == BATTERY_STATUS_SNA && s.healthStatus == BATTERY_STATUS_SNA);

  // Frames of the wrong length are counted as bad.
  reset();
  uint8_t shortFrame[6] = {};
  batteryRuntimeIngestPhysical(0, 0x292, 6, shortFrame);
  batteryRuntimeSnapshot(fakeNow, s);
  assert(s.rx292 == 1 && s.bad292 == 1 && s.socStatus == BATTERY_STATUS_BAD_DLC);

  // Extended / oversize inputs never reach the decoder.
  reset();
  { can_frame f = {}; f.can_id = 0x80000292u; f.can_dlc = 8; batteryRuntimeIngestCanA(f); }  // extended
  { can_frame f = {}; f.can_id = 0x292u; f.can_dlc = 9; batteryRuntimeIngestCanA(f); }          // oversize
  { twai_message_t f = {}; f.identifier = 0x292u; f.rtr = true; f.data_length_code = 8;
    vehicleOnB = true; batteryRuntimeIngestCanB(f); vehicleOnB = false; }                         // remote
  batteryRuntimeSnapshot(fakeNow, s);
  assert(s.rx292 == 0);

  printf("battery_runtime (T2CAN): all assertions passed\n");
  return 0;
}

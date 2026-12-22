#pragma once
#include "gear_hint_display_pure.h"
#include "gear_hint_v12_raw_pure.h"
#include "gear_hint_v12_live_pure.h"
#include "gear_shift_pure.h"
#include "gear_shift_diag.h"
#include "../vehicle_profile.h"

#define P4CAN_GEAR_HINT_DISPLAY 1
static gearhint::DisplayHintObserver gearHintDisplayObserver;
static gearhint::DisplayHintObserver gearHintPrearmVisionObserver = [] {
  gearhint::DisplayHintObserver observer;
  observer.brakeGated = false;
  return observer;
}();
static portMUX_TYPE gearHintDisplayMux = portMUX_INITIALIZER_UNLOCKED;
static gearhintv12::RawObserver gearHintV12RawObserver;
static gearhintv12live::Observer gearHintV12LiveObserver;
static gearshift::TemplateObserver gearShiftTemplateObserver;
// Read-only SmartShift journal (guarded by gearHintDisplayMux).
static gearshiftdiag::Journal gearShiftDiag;

// The physical brake-light status is a BODY diagnostic source. It is kept
// separate from the driver-brake switch in 0x145 so Park requests can wait for
// the actual lamp state when Unlock-more Park synchronization is enabled.
struct BrakeLightObserver {
  uint8_t status = 0;
  uint32_t observedMs = 0;
  bool seen = false;
  void reset() { status = 0; observedMs = 0; seen = false; }
  void observe(uint8_t bus, uint32_t id, uint8_t dlc, const uint8_t *data,
               uint32_t now) {
    if (bus == 0 && (id == 0x3E2 || id == 0x3E3) && dlc >= 1 && data) {
      status = data[0] & 3;
      observedMs = now;
      seen = true;
    }
  }
};
static BrakeLightObserver gearShiftBrakeLightObserver;

// Physical CAN port -> SmartShift logical bus
// (0 = VEH/BODY, 1 = CHASSIS, 2 = PARTY). The YL topology moves the chassis
// source to physical PARTY while retaining the same logical signal layout.
static inline bool gearHintChassisPort(uint8_t physicalBus) {
  return activeProfileIsYl() ? physicalBus == 2u : physicalBus == 1u;
}
static inline int gearHintLogicalBus(uint8_t physicalBus, uint32_t id) {
  switch (id) {
    case 0x118:  // VCLEFT gear
    case 0x145:  // ESP status / brake
    case 0x20E:  // PARK front
    case 0x22E:  // PARK rear
    case 0x257:  // DI speed
    case 0x129:  // steering angle
      return gearHintChassisPort(physicalBus) ? 1 : -1;
    case 0x3C2:  // switch status / wheel MUX1
    case 0x102:
    case 0x103:
    case 0x229:  // V12 stalk template
    case 0x678:  // V13/V14 stalk template
    case 0x3E2:  // left brake light
    case 0x3E3:  // right brake light
      return 0;
    case 0x255:  // V13/V14 gear suggestion
    case 0x12B:  // V13/V14 direction
    case 0x30A:
      return 2;
    default:
      return -1;
  }
}

// Logical routing is independent of feature A/B route names. This observer is
// read-only and never modifies a received frame.
static inline void gearHintDisplayObserveRaw(uint8_t bus, uint32_t id,
    uint8_t dlc, bool extended, bool remote, const uint8_t *data) {
  const int logical = gearHintLogicalBus(bus, id);
  if (logical < 0 || extended || remote || dlc > 8 || (dlc && !data)) return;
  const uint32_t now = static_cast<uint32_t>(millis());
  const uint8_t engineBus = static_cast<uint8_t>(logical);
  portENTER_CRITICAL(&gearHintDisplayMux);
  if (id == 0x229 || id == 0x678) {
    gearShiftTemplateObserver.observe(engineBus, id, dlc, extended, remote, data, now);
  } else if (id == 0x3E2 || id == 0x3E3) {
    gearShiftBrakeLightObserver.observe(engineBus, id, dlc, data, now);
  } else {
    if (id == 0x118 || id == 0x145 || id == 0x255 || id == 0x12B) {
      gearHintDisplayObserver.observe(engineBus, id, dlc, extended, remote, data, now);
      gearHintPrearmVisionObserver.observe(engineBus, id, dlc, extended, remote, data, now);
    }
    gearHintV12RawObserver.observe(engineBus, id, dlc, extended, remote, data, now);
    gearHintV12LiveObserver.observe(engineBus, id, dlc, extended, remote, data, now);
  }
  // Diagnostics only: raw pair payloads before gating, and templates that the
  // observer rejects (for example a non-zero request nibble while in D).
  if (!extended && !remote && dlc <= 8 && (!dlc || data)) {
    if (engineBus == 2 && id == 0x255)
      gearshiftdiag::saveRaw(gearShiftDiag.advice, data, dlc, now);
    else if (engineBus == 2 && id == 0x12B)
      gearshiftdiag::saveRaw(gearShiftDiag.direction, data, dlc, now);
    else if (engineBus == 0 && id == 0x678 && !gearshift::validTemplate678(data, dlc)) {
      if (gearShiftDiag.t678Rejected != UINT32_MAX) ++gearShiftDiag.t678Rejected;
      gearshiftdiag::saveRaw(gearShiftDiag.rej678, data, dlc, now);
    } else if (engineBus == 0 && id == 0x229 && !(gearshift::validTemplate229(data, dlc) &&
               ((data[1] >> 4) & 7) == 0)) {
      if (gearShiftDiag.t229Rejected != UINT32_MAX) ++gearShiftDiag.t229Rejected;
      gearshiftdiag::saveRaw(gearShiftDiag.rej229, data, dlc, now);
    }
  }
  portEXIT_CRITICAL(&gearHintDisplayMux);
}

static inline void gearHintDisplayInvalidateBus(uint8_t bus) {
  if (bus >= gearhintv12::kBusCount) return;
  portENTER_CRITICAL(&gearHintDisplayMux);
  if (bus == 1 || bus == 2) {
    gearHintDisplayObserver = {};
    gearHintPrearmVisionObserver = {};
    gearHintPrearmVisionObserver.brakeGated = false;
  }
  // On YL, logical VEH/0 (including 0x229/0x678) is carried by physical
  // PARTY/2, so invalidate the template/lamp cache when that controller is
  // recovered as well.
  if (bus == 0 || (activeProfileIsYl() && bus == 2)) {
    gearShiftTemplateObserver.reset();
    gearShiftBrakeLightObserver.reset();
  }
  gearHintV12RawObserver.reset();
  gearHintV12LiveObserver.reset();
  portEXIT_CRITICAL(&gearHintDisplayMux);
}

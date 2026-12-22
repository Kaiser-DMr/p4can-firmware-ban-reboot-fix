#pragma once
#include "gear_shift_pure.h"

// AUTO on Juniper must never infer a direction from V12 distances.
inline bool gearShiftVehiclePairOnly(bool juniper, gearshift::Protocol protocol) {
  return protocol == gearshift::Protocol::V13V14 ||
      (juniper && protocol == gearshift::Protocol::Auto);
}

inline gearshift::Protocol gearShiftEffectiveProtocol(bool juniper, gearshift::Protocol protocol) {
  return juniper ? gearshift::Protocol::V13V14 : protocol;
}

// Read-only interpretation from the Juniper source. The calibrated execution
// selector continues to use its existing relative-motion rule.
inline gearshift::Target gearShiftJuniperParkSteeringHint(int deltaDeci, int angleDeci, uint16_t thresholdDeg) {
  const int threshold = 10 * int(thresholdDeg);
  if (deltaDeci <= -threshold) return gearshift::Target::Drive;
  if (deltaDeci >= threshold) return gearshift::Target::Reverse;
  if (angleDeci <= -threshold) return gearshift::Target::Drive;
  if (angleDeci >= threshold) return gearshift::Target::Reverse;
  return gearshift::Target::None;
}

#pragma once
#include <stdint.h>

// YL CHASSIS retains RX without ACK/error-frame participation.
static inline bool p4CanReceiveOnlyPure(bool yl, uint8_t physicalBus, bool usbPassive) {
  return usbPassive || (yl && physicalBus == 1u);
}

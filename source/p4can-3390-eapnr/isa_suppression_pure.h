#pragma once
#include <stdint.h>
#include "das_status_pure.h"

// DAS_suppressSpeedWarning is bit 13, independent of Hands-On/Nag state.
// ISA suppression is independent of AP state.
static inline bool isaSuppressSpeedWarningPure(uint8_t *data, uint8_t dlc) {
  if (!data || dlc < 8u) return false;
  if ((data[1] & 0x20u) != 0u)
    return false;
  data[1] |= 0x20u;
  return true;
}

#pragma once
#include <stdint.h>
#include <string.h>
// Model3_CH/ModelY_CH: both payloads use signed latitude28 + longitude29,
// little-endian, 1e-6 degree. Accuracy occupies bits57..63 and is NOT copied.
static inline int32_t summonTestSignedPure(uint32_t raw,uint8_t width){
  return (raw&(1u<<(width-1u)))?int32_t(int64_t(raw)-(int64_t(1)<<width)):int32_t(raw);
}
static inline bool summonTestCoordinatesValidPure(const uint8_t *data){
  if(!data)return false;
  uint64_t bits=0;for(uint8_t i=0;i<8;i++)bits|=uint64_t(data[i])<<(8u*i);
  const int32_t lat=summonTestSignedPure(uint32_t(bits&0xfffffffu),28u);
  const int32_t lon=summonTestSignedPure(uint32_t((bits>>28)&0x1fffffffu),29u);
  return lat>=-90000000&&lat<=90000000&&lon>=-180000000&&lon<=180000000;
}
static inline bool summonTestCopyPure(const uint8_t *vehicle,const uint8_t *phone,uint8_t *out){
  if(!vehicle||!phone||!out||!summonTestCoordinatesValidPure(vehicle))return false;
  // Every received phone frame is echoed, even if its coordinates already match.
  memcpy(out,phone,8u);memcpy(out,vehicle,7u);out[7]=(phone[7]&0xfeu)|(vehicle[7]&1u);
  return true;
}

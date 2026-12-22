#pragma once
#include <stdint.h>
#include <stdbool.h>
// Packed settings: bit0 Park/Summon, bit1 Summon-only, bits8..9 bus mask.
// Bus mask: 1 CHASSIS, 2 PARTY, 3 both. No cached or periodic emission.
static inline bool hcEchoConfigValidPure(uint32_t word){return (word&~0x303u)==0u&&((word>>8)&3u)!=0u;}
static inline bool hcEchoStatePure(uint32_t word,bool park,bool summon){return ((word&1u)&&(park||summon))||((word&2u)&&summon);}
static inline bool hcEchoFramePure(uint32_t id,uint8_t dlc,bool ext,bool rtr,const uint8_t *data){return id==0x3fdu&&dlc==8u&&!ext&&!rtr&&data&&(data[0]&7u)==1u;}
static inline bool hcEchoPairPure(const uint8_t *stock,const uint8_t *out){
  if(!stock||!out||!(out[5]&0x80u))return false;
  for(unsigned i=0;i<8u;++i)if(out[i]!=(i==5u?(uint8_t)(stock[i]|0x80u):stock[i]))return false;
  return true;
}

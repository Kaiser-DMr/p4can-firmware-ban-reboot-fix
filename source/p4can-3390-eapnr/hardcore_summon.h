#pragma once
// Runtime admission follows current decoded P/Summon, not the legacy Park fallback.
static uint32_t hcEchoOk[3]={},hcEchoFail[3]={};
static void hcEchoLoad(){Preferences p;uint32_t word=0x100u;if(p.begin("r79",true)){word=p.getUInt("hcEcho",word);p.end();}if(!hcEchoConfigValidPure(word))word=0x100u;__atomic_store_n(&hcEchoSettings,word,__ATOMIC_RELEASE);}
static bool hcEchoSave(uint32_t word){
  if(!hcEchoConfigValidPure(word)||!canTxBarrierMutex)return false;
  Preferences p;if(!p.begin("r79",false))return false;
  const bool saved=p.putUInt("hcEcho",word)==sizeof(uint32_t)&&p.getUInt("hcEcho",~word)==word;p.end();if(!saved)return false;
  if(xSemaphoreTake(canTxBarrierMutex,portMAX_DELAY)!=pdTRUE)return false;
  const bool previousMode=hcEchoYlChassisEnabled();__atomic_store_n(&hcEchoSettings,word,__ATOMIC_RELEASE);
  __atomic_add_fetch(&r79ApGateGeneration,1u,__ATOMIC_ACQ_REL);
  const bool reconfigure=previousMode!=hcEchoYlChassisEnabled();xSemaphoreGive(canTxBarrierMutex);
  if(reconfigure)requestCanSubsystemRestart(CAN_SUP_HARD_MANUAL,CAN_REC_MANUAL);
  return true;
}
// Claim a selected stock MUX1 while the override owns it, even if hardware is busy.
// A dropped echo is never queued for a later vehicle state.
static bool hcEchoObserve(uint8_t bus,uint32_t id,uint8_t dlc,bool ext,bool rtr,const uint8_t *data,uint32_t epoch,uint32_t receivedMs){
  if(!hcEchoFramePure(id,dlc,ext,rtr,data)||!hcEchoOwns(bus))return false;
  if(canUsbPassive()||canTxAdministrativeHold||epoch==0u||uint32_t((uint32_t)millis()-receivedMs)>100u||!canTxBarrierMutex||xSemaphoreTake(canTxBarrierMutex,0)!=pdTRUE)return true;
  if(!canTxAdministrativeHold&&!canUsbPassive()&&epoch==canTxBarrierState.epoch&&uint32_t((uint32_t)millis()-receivedMs)<=100u&&hcEchoOwns(bus)){
    CanFrame stock={};stock.bus=bus;stock.can_id=id;stock.can_dlc=dlc;memcpy(stock.data,data,8u);
    CanFrame out=stock;out.data[5]|=0x80u;
    const auto result=p4CanSendHardcoreEcho(stock,out);
    if(result==ESP_OK)__atomic_add_fetch(&hcEchoOk[bus],1u,__ATOMIC_RELAXED);
    else __atomic_add_fetch(&hcEchoFail[bus],1u,__ATOMIC_RELAXED);
  }
  xSemaphoreGive(canTxBarrierMutex);return true;
}
static String hcEchoStats(){
  const uint32_t word=hcEchoConfigSnapshot();String json;JsonWriterArduino jw(json);
  jw.boolean("parkSummon",word&1u);jw.boolean("summonOnly",word&2u);jw.u32("busMask",(word>>8)&3u);
  jw.boolean("active",hcEchoOwns(P4_CHASSIS)||hcEchoOwns(P4_PARTY));
  jw.u32("txOk",__atomic_load_n(&hcEchoOk[P4_CHASSIS],__ATOMIC_RELAXED)+__atomic_load_n(&hcEchoOk[P4_PARTY],__ATOMIC_RELAXED));
  jw.u32("txFail",__atomic_load_n(&hcEchoFail[P4_CHASSIS],__ATOMIC_RELAXED)+__atomic_load_n(&hcEchoFail[P4_PARTY],__ATOMIC_RELAXED));
  jw.finish();return json;
}

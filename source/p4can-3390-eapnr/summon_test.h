#pragma once
#include "summon_test_pure.h"
static portMUX_TYPE summonTestMux=portMUX_INITIALIZER_UNLOCKED;
static bool summonTestEnabled=false;
struct SummonTestFix {bool valid=false;uint8_t raw[8]={},profile=0,topology=0;uint32_t epoch=0,ms=0;};
static SummonTestFix summonTestFix;
static uint32_t summonTestPhoneMs=0,summonTestPhoneEpoch=0,summonTestTxOk=0,summonTestTxFail=0;
static uint8_t summonTestPhoneProfile=0,summonTestPhoneTopology=0;
static bool summonTestPhoneSeen=false;
static constexpr uint32_t SUMMON_TEST_FIX_FRESH_MS=3000u;
static void summonTestLoad(){Preferences p;summonTestEnabled=false;if(p.begin("features",true)){summonTestEnabled=p.getBool("sumGpsTest",false);p.end();}}
static bool summonTestSave(bool enabled){
  if(!canTxBarrierMutex)return false;
  Preferences p;bool saved=false;
  if(p.begin("features",false)){saved=p.putBool("sumGpsTest",enabled)==sizeof(bool)&&p.getBool("sumGpsTest",!enabled)==enabled;p.end();}
  if(!saved||xSemaphoreTake(canTxBarrierMutex,portMAX_DELAY)!=pdTRUE)return false;
  portENTER_CRITICAL(&summonTestMux);summonTestEnabled=enabled;portEXIT_CRITICAL(&summonTestMux);
  xSemaphoreGive(canTxBarrierMutex);return true;
}
static bool summonTestFixFresh(const SummonTestFix &fix,uint32_t epoch,uint32_t now){
  return fix.valid&&epoch!=0u&&fix.epoch==epoch&&fix.profile==activeVehicleProfile&&fix.topology==activeVehicleTopology&&uint32_t(now-fix.ms)<=SUMMON_TEST_FIX_FRESH_MS;
}
// Passive observation on all routes, but only physical CHASSIS is accepted.
// TX is triggered ONLY by a fresh received 0x3DB, never by 0x309 or a timer.
// Copy the latest valid 0x309 coordinates on every eligible 0x3DB reception.
static void summonTestObserve(uint8_t bus,uint32_t id,uint8_t dlc,bool ext,bool rtr,const uint8_t *data,uint32_t epoch,uint32_t ms){
  if(bus!=P4_CHASSIS||ext||rtr||dlc!=8u||!data||(id!=0x309u&&id!=0x3dbu))return;
  if(id==0x309u){
    portENTER_CRITICAL(&summonTestMux);
    summonTestFix.valid=epoch!=0u&&summonTestCoordinatesValidPure(data);memcpy(summonTestFix.raw,data,8u);
    summonTestFix.epoch=epoch;summonTestFix.ms=ms;summonTestFix.profile=activeVehicleProfile;summonTestFix.topology=activeVehicleTopology;
    portEXIT_CRITICAL(&summonTestMux);return;
  }
  portENTER_CRITICAL(&summonTestMux);
  summonTestPhoneSeen=epoch!=0u;summonTestPhoneMs=ms;summonTestPhoneEpoch=epoch;summonTestPhoneProfile=activeVehicleProfile;summonTestPhoneTopology=activeVehicleTopology;
  portEXIT_CRITICAL(&summonTestMux);
  if(!canTxBarrierMutex||xSemaphoreTake(canTxBarrierMutex,0)!=pdTRUE)return;
  const uint32_t now=millis();SummonTestFix fix;bool enabled;
  portENTER_CRITICAL(&summonTestMux);fix=summonTestFix;enabled=summonTestEnabled;portEXIT_CRITICAL(&summonTestMux);
  if(enabled&&!canTxAdministrativeHold&&!canUsbPassive()&&!p4CanParkTxBlocked()&&p4CanAllRunning()&&epoch!=0u&&epoch==canTxBarrierState.epoch&&uint32_t(now-ms)<=100u&&summonTestFixFresh(fix,epoch,now)){
    CanFrame out={};out.bus=P4_CHASSIS;out.can_id=0x3dbu;out.can_dlc=8u;
    if(summonTestCopyPure(fix.raw,data,out.data)){
      // Ordinary sender/driver retain global block, profile and controller guards.
      const esp_err_t err=p4CanSendFrame(&out);
      portENTER_CRITICAL(&summonTestMux);if(err==ESP_OK)++summonTestTxOk;else ++summonTestTxFail;portEXIT_CRITICAL(&summonTestMux);
    }
  }
  xSemaphoreGive(canTxBarrierMutex);
}
static String summonTestStats(){
  const uint32_t now=millis(),epoch=canTxEpochSnapshot();SummonTestFix fix;bool enabled,phoneSeen;uint32_t phoneMs,phoneEpoch,ok,fail;uint8_t profile,topology;
  portENTER_CRITICAL(&summonTestMux);fix=summonTestFix;enabled=summonTestEnabled;phoneSeen=summonTestPhoneSeen;phoneMs=summonTestPhoneMs;phoneEpoch=summonTestPhoneEpoch;profile=summonTestPhoneProfile;topology=summonTestPhoneTopology;ok=summonTestTxOk;fail=summonTestTxFail;portEXIT_CRITICAL(&summonTestMux);
  String json;JsonWriterArduino jw(json);jw.boolean("enabled",enabled);jw.boolean("sourceFresh",summonTestFixFresh(fix,epoch,now));
  jw.boolean("phoneFresh",phoneSeen&&epoch!=0u&&phoneEpoch==epoch&&profile==activeVehicleProfile&&topology==activeVehicleTopology&&uint32_t(now-phoneMs)<=3000u);
  jw.boolean("blocked",p4CanParkTxBlocked());jw.u32("txOk",ok);jw.u32("txFail",fail);jw.finish();return json;
}

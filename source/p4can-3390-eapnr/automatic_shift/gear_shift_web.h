#pragma once

#include <stdint.h>
#include <strings.h>
#include "../json_writer_arduino.h"
#include "gear_shift_runtime.h"

static String gearShiftHex(const uint8_t *data,uint8_t dlc){String result;char value[4];for(uint8_t i=0;i<dlc&&i<8;i++){snprintf(value,sizeof(value),"%02X",data[i]);if(i)result+=' ';result+=value;}return result;}
static bool gearShiftBoolArg(const char *name, bool &out) {
  const String value = server.arg(name);
  if (value == "1" || strcasecmp(value.c_str(), "true") == 0) { out = true; return true; }
  if (value == "0" || strcasecmp(value.c_str(), "false") == 0) { out = false; return true; }
  return false;
}
static bool gearShiftU32Arg(const char *name, uint32_t lo, uint32_t hi, uint32_t &out) {
  const String value = server.arg(name);
  if (!value.length() || value.length() > 10) return false;
  // HTML form encoders commonly send checkboxes as true/false. Accept that
  // spelling for boolean-valued 0/1 fields while retaining numeric validation.
  if (lo == 0 && hi == 1) {
    if (strcasecmp(value.c_str(), "true") == 0) { out = 1; return true; }
    if (strcasecmp(value.c_str(), "false") == 0) { out = 0; return true; }
  }
  uint32_t parsed = 0;
  for (char c : value) {
    if (c < '0' || c > '9') return false;
    if (parsed > (UINT32_MAX - (c - '0')) / 10) return false;
    parsed = parsed * 10 + (c - '0');
  }
  if (parsed < lo || parsed > hi) return false;
  out = parsed; return true;
}
static void gearShiftParkScanToJson(JsonWriterArduino &j, const char *name,
                                    const gearhintv12live::ParkScanEvaluation &scan) {
  if (!scan.valid) {
    j.raw(name, "null");
    return;
  }
  j.beginObject(name);
  j.boolean("near", scan.near);
  j.u32("measuredCount", scan.measuredCount);
  if (scan.measuredCount) j.i32("minCm", scan.minCm);
  else j.raw("minCm", "null");
  j.endObject();
}

static String gearShiftStatusToJson() {
  gearshift::Config cfg;
  gearshift::EngineState engine;
  gearshift::TemplateObserver templates;
  gearshift::SafetyInputs safety;
  gearshift::Decision decision;
  gearhintv12live::PrearmResult prearm;
  gearhintv12live::Inputs liveInputs;
  gearshift::Deny deny;
  int32_t txResult;
  uint32_t now, txMs, serviceCount;
  bool readOk, writeOk;
  bool inPark;
  int brakeLamp;
  gearhintv12live::Track front, rear;
  int8_t scrollLeft = 0, scrollRight = 0;
  bool scrollSeen = false, scrollAuthorized = false;
  uint32_t scrollMs = 0;
  uint8_t scrollAction = 0;
  uint8_t rightPress = 1;
  bool rightPressSeen = false;
  uint32_t rightPressMs = 0;
  portENTER_CRITICAL(&gearHintDisplayMux);
  portENTER_CRITICAL(&gearShiftMux);
  cfg=gearShiftConfig; engine=gearShiftEngine.state;
  templates=gearShiftTemplateObserver; safety=gearShiftLastSafety;
  liveInputs=gearShiftLastInputs;
  decision=gearShiftLastDecision; prearm=gearShiftPrearmSnapshot(static_cast<uint32_t>(millis())); deny=gearShiftLastDeny;
  txResult=gearShiftLastTxResult; txMs=gearShiftLastTxMs;
  serviceCount=gearShiftServiceCount; readOk=gearShiftConfigReadOk;
  writeOk=gearShiftConfigWriteOk;
  now=static_cast<uint32_t>(millis());
  scrollLeft=gearHintV12LiveObserver.scrollLeft;
  scrollRight=gearHintV12LiveObserver.scrollRight;
  scrollSeen=gearHintV12LiveObserver.scrollSeen;
  scrollMs=gearHintV12LiveObserver.scrollMs;
  scrollAuthorized=gearScrollAuthorized;
  scrollAction=gearScrollLastAction;
  rightPress=gearHintV12LiveObserver.rightPress;
  rightPressSeen=gearHintV12LiveObserver.rightPressSeen;
  rightPressMs=gearHintV12LiveObserver.rightPressMs;
  portEXIT_CRITICAL(&gearShiftMux);
  const auto &chassis = gearHintV12LiveObserver.tracks[1];
  const auto &gear = chassis[gearhintv12live::Gear];
  const auto &brake = chassis[gearhintv12live::Brake];
  inPark = gearhintv12live::freshTrack(gear, now) && gearhintv12::referenceGearRaw(gear.frame) == 1;
  brakeLamp = gearhintv12live::brakeLampRaw(brake, now);
  if (inPark) {
    front = chassis[gearhintv12live::Front];
    rear = chassis[gearhintv12live::Rear];
  }
  portEXIT_CRITICAL(&gearHintDisplayMux);

  const bool profileSupported=!vehicleProfileSetupMode && !vehicleProfileNvsError &&
      ((activeCanAIsBody() && activeCanBIsChassis()) || activeProfileIsYl());
  String out; out.reserve(2600); JsonWriterArduino j(out);
  j.boolean("ok",true); j.string("schema","p4can.gear-shift.control.v1");
  j.boolean("executionEnabled",cfg.enabled); j.boolean("displayOnly",!cfg.enabled);
  const bool juniper = activeVehicleProfile == VEHICLE_MODEL_Y_JUNIPER;
  const bool protocolSupported = gearShiftProtocolSupported(juniper, cfg.protocol);
  j.boolean("controlPermission",cfg.enabled && profileSupported && protocolSupported);
  j.boolean("protocolSupported",protocolSupported);
  j.boolean("profileSupported",profileSupported); j.boolean("brakeRequired",true);
  j.string("brakeRule", (activeVehicleProfile==VEHICLE_MODEL_Y_JUNIPER)
      ? "MODEL_Y_JUNIPER_DRIVER_STATE_2" : "DRIVER_STATE_2_AND_APPLY_1");
  j.boolean("heldPrearmFix",P4CAN_SMARTSHIFT_HELD_PREARM_FIX!=0);
  j.boolean("protocolVerified",false); j.boolean("vehicleBehaviorVerified",false);
  j.string("configuredProtocol",gearshift::protocolName(cfg.protocol));
  j.string("protocol",gearshift::protocolName(cfg.protocol));
  j.string("profileProtocol",gearshift::protocolName(gearShiftEffectiveProtocol(juniper, cfg.protocol)));
  j.string("source",decision.valid?decision.source:""); j.string("target",gearshift::targetName(decision.target));
  j.string("reason",gearshift::denyName(deny)); j.string("state",gearshift::executionStateName(engine.state));
  j.u32("nowMs",now); j.u32("serviceCount",serviceCount);
  j.boolean("configReadOk",readOk); j.boolean("configWriteOk",writeOk);
  j.i32("lastTxResult",txResult); j.u32("lastTxMs",txMs);
  if(txMs) j.u32("lastTxAgeMs",now-txMs); else j.raw("lastTxAgeMs","null");
  j.beginObject("config");
  j.boolean("requireSeatbelt",cfg.requireSeatbelt); j.boolean("requireSteering",cfg.requireSteering); j.boolean("steeringFallback",cfg.steeringFallback); j.boolean("parkSteeringFallback",cfg.parkSteeringFallback);
  j.boolean("brakeBypass",cfg.brakeBypass); j.u32("shiftLimit",cfg.shiftLimit);
  j.boolean("scrollEnabled",cfg.scrollEnabled); j.boolean("scrollBrakeAuth",cfg.scrollBrakeAuth);
  j.u32("scrollLP",cfg.scrollLP); j.u32("scrollLN",cfg.scrollLN);
  j.u32("scrollRP",cfg.scrollRP); j.u32("scrollRN",cfg.scrollRN);
  j.u32("pressParkMode",cfg.pressParkMode);
  j.u32("maxSpeedKph",cfg.maxSpeedKph); j.u32("hardCutSpeedKph",cfg.hardCutSpeedKph); j.u32("speedBus",cfg.speedBus);
  j.u32("cooldownMs",cfg.cooldownMs); j.u32("parkConfirmDeg",cfg.parkConfirmDeg);
  j.u32("driveReverseConfirmDeg",cfg.driveReverseConfirmDeg); j.u32("obstacleConfirmDeg",cfg.obstacleConfirmDeg);
  j.u32("obstacleThresholdCm",cfg.obstacleThresholdCm);
  j.u32("parkSideThresholdCm",cfg.parkSideThresholdCm);
  j.u32("parkRearDeltaCm",cfg.parkRearDeltaCm);
  j.endObject();
  j.beginObject("prearm");
  j.boolean("ready",prearm.ready); j.boolean("speedCut",prearm.speedCut);
  j.string("candidate",gearhintv12live::candidateName(prearm.candidate));
  j.string("source",gearhintv12live::sourceName(prearm.source));
  j.boolean("sameGearIgnored",prearm.sameGearIgnored);j.boolean("radarAvailable",prearm.radarAvailable);
  j.boolean("radarSteeringRequired",prearm.radarSteeringRequired);j.boolean("radarPriority",prearm.radarPriority);
  j.string("reason",gearhintv12live::reasonName(prearm.reason));
  j.string("rule",prearm.rule); j.u32("stableForMs",prearm.stableForMs);
  j.i32("baselineWheelDeciDeg",prearm.baselineWheelDeci);
  j.i32("wheelDeltaDeciDeg",prearm.wheelDeltaDeci); j.u32("brakeEpoch",prearm.brakeEpoch);
  j.u32("remainingMs",prearm.remainingMs); j.i32("wheelAngleDeciDeg",prearm.wheelAngleDeci); j.endObject();
  j.beginObject("templates");
  j.beginObject("v12"); j.boolean("seen",templates.v12.seen); j.u32("count",templates.v12.count);
  j.boolean("ready",gearshift::templateReady(templates.v12,now));
  if(templates.v12.seen) j.u32("ageMs",now-templates.v12.observedMs); else j.raw("ageMs","null");
  j.string("data",templates.v12.seen?gearShiftHex(templates.v12.data,templates.v12.dlc):String("")); j.endObject();
  j.beginObject("v13V14"); j.boolean("seen",templates.v13V14.seen); j.u32("count",templates.v13V14.count);
  j.boolean("ready",gearshift::templateReady(templates.v13V14,now));
  if(templates.v13V14.seen) j.u32("ageMs",now-templates.v13V14.observedMs); else j.raw("ageMs","null");
  j.string("data",templates.v13V14.seen?gearShiftHex(templates.v13V14.data,templates.v13V14.dlc):String("")); j.endObject();
  j.endObject();
  j.beginObject("safety");
  j.i32("gearRaw",safety.gear); j.i32("driverBrakeRaw",safety.driverBrake);
  j.i32("brakeApplyRaw",safety.brakeApply); j.i32("acceleratorRaw",safety.accelerator);
  if (brakeLamp >= 0) j.i32("brakeLampRaw", brakeLamp);
  else j.raw("brakeLampRaw", "null");
  j.i32("speedCentiKph",safety.speedCentiKph); j.boolean("speedValid",safety.speedValid);
  j.u32("brakeEpoch",safety.brakeEpoch); j.boolean("brakeEpochValid",safety.brakeEpochValid);
  j.boolean("brakeEdge",safety.brakeEdge);
  j.i32("buckleRaw",safety.buckle); j.i32("leftFront",safety.leftFront);
  j.i32("leftRear",safety.leftRear); j.i32("rightFront",safety.rightFront);
  j.i32("rightRear",safety.rightRear); j.i32("trunk",safety.trunk); j.endObject();
  if (juniper && inPark && cfg.parkSteeringFallback && prearm.parkSteeringSample && prearm.remainingMs) {
    const auto hint = gearShiftJuniperParkSteeringHint(prearm.wheelDeltaDeci, prearm.wheelAngleDeci, cfg.parkConfirmDeg);
    j.string("parkSteeringHint", gearshift::targetName(hint));
  } else j.raw("parkSteeringHint", "null");
  if (inPark) {
    const auto frontScan = gearhintv12live::evaluateParkScan(front, now, cfg.parkSideThresholdCm);
    const auto rearScan = gearhintv12live::evaluateParkScan(rear, now, cfg.parkSideThresholdCm);
    const auto hint = gearhintv12live::parkDistanceHint(frontScan, rearScan, cfg.obstacleThresholdCm,
                                                        cfg.parkRearDeltaCm, cfg.parkSteeringFallback);
    j.beginObject("parkScans");
    j.u32("sideThresholdCm", cfg.parkSideThresholdCm);
    j.u32("rearDeltaCm", cfg.parkRearDeltaCm);
    gearShiftParkScanToJson(j, "front", frontScan);
    gearShiftParkScanToJson(j, "rear", rearScan);
    j.string("distanceHint", gearhintv12live::candidateName(hint.candidate));
    j.string("distanceRule", hint.rule);
    j.endObject();
  } else {
    j.raw("parkScans", "null");
  }
  j.beginObject("scroll");
  j.boolean("seen",scrollSeen);
  j.i32("leftTicks",static_cast<int32_t>(scrollLeft));
  j.i32("rightTicks",static_cast<int32_t>(scrollRight));
  if(scrollMs) j.u32("ageMs",now-scrollMs); else j.raw("ageMs","null");
  j.boolean("authorized",scrollAuthorized);
  j.string("lastAction",gearshift::scrollActionName(scrollAction));
  j.boolean("pressSeen",rightPressSeen);
  j.boolean("pressed",rightPress==2u);
  if(rightPressMs) j.u32("pressAgeMs",now-rightPressMs); else j.raw("pressAgeMs","null");
  j.endObject();
  String frontArray("[");
  for(uint8_t i=0;i<6;++i){if(i)frontArray+=',';frontArray+=liveInputs.front.raw[i];}
  frontArray+=']';
  String rearArray("[");
  for(uint8_t i=0;i<6;++i){if(i)rearArray+=',';rearArray+=liveInputs.rear.raw[i];}
  rearArray+=']';
  j.beginObject("radar");
  j.boolean("frontValid",liveInputs.front.valid); j.boolean("rearValid",liveInputs.rear.valid);
  j.i32("frontMinCm",liveInputs.front.minCm); j.i32("rearMinCm",liveInputs.rear.minCm);
  j.raw("front",frontArray); j.raw("rear",rearArray); j.endObject();
  j.beginObject("engine");
  j.u32("sends",engine.sends); j.u32("confirmations",engine.confirmations);
  j.u32("failures",engine.failures); j.u32("fromGear",engine.fromGear);
  j.string("target",gearshift::targetName(static_cast<gearshift::Target>(engine.target)));
  if(engine.sentMs) j.u32("sentAgeMs",now-engine.sentMs); else j.raw("sentAgeMs","null");
  j.u32("lastCanId",engine.lastCanId); j.u32("lastDlc",engine.lastDlc);
  j.string("lastData",gearShiftHex(engine.lastData,engine.lastDlc)); j.endObject();
  j.finish(); return out;
}
static void httpGearShiftStatus() {
  server.sendHeader("Cache-Control","no-store");
  server.send(200,"application/json",gearShiftStatusToJson());
}
static void httpGearShiftConfig() {
  gearshift::Config next=gearShiftConfigSnapshot();
  bool changed=false;
  if(server.hasArg("enabled")) {
    bool value; if(!gearShiftBoolArg("enabled",value)) {
      server.send(400,"application/json","{\"ok\":false,\"error\":\"invalid enabled\"}");return;
    } next.enabled=value; changed=true;
  }
  if(server.hasArg("protocol")) {
    String value=server.arg("protocol"); value.toUpperCase();
    if(value=="AUTO"||value=="0") next.protocol=gearshift::Protocol::Auto;
    else if(value=="V12"||value=="1") next.protocol=gearshift::Protocol::V12;
    else if(value=="V13V14"||value=="2") next.protocol=gearshift::Protocol::V13V14;
    else {server.send(400,"application/json","{\"ok\":false,\"error\":\"invalid protocol\"}");return;}
    changed=true;
  }
  struct Numeric { const char *name; uint32_t lo,hi; uint32_t *value; };
  uint32_t speed=next.speedBus,belt=next.requireSeatbelt?1:0,steer=next.requireSteering?1:0,steerFallback=next.steeringFallback?1:0,parkSteer=next.parkSteeringFallback?1:0;
  uint32_t brakeBypass=next.brakeBypass?1:0,shiftLimit=next.shiftLimit;
  uint32_t scrollEnabled=next.scrollEnabled?1:0,scrollBrakeAuth=next.scrollBrakeAuth?1:0;
  uint32_t scrollLP=next.scrollLP,scrollLN=next.scrollLN,scrollRP=next.scrollRP,scrollRN=next.scrollRN;
  uint32_t pressParkMode=next.pressParkMode;
  uint32_t maxKph=next.maxSpeedKph,hardCut=next.hardCutSpeedKph,cooldown=next.cooldownMs,pDeg=next.parkConfirmDeg,
      drDeg=next.driveReverseConfirmDeg,obstacle=next.obstacleConfirmDeg,obstacleCm=next.obstacleThresholdCm;
  uint32_t parkSideCm=next.parkSideThresholdCm, parkRearDeltaCm=next.parkRearDeltaCm;
  Numeric fields[]={{"speedBus",0,2,&speed},{"requireSeatbelt",0,1,&belt},
      {"requireSteering",0,1,&steer},{"steeringFallback",0,1,&steerFallback},{"parkSteeringFallback",0,1,&parkSteer},
      {"brakeBypass",0,1,&brakeBypass},{"shiftLimit",0,255,&shiftLimit},
      {"scrollEnabled",0,1,&scrollEnabled},{"scrollBrakeAuth",0,1,&scrollBrakeAuth},
      {"scrollLP",0,4,&scrollLP},{"scrollLN",0,4,&scrollLN},{"scrollRP",0,4,&scrollRP},{"scrollRN",0,4,&scrollRN},
      {"pressParkMode",0,2,&pressParkMode},{"maxKph",0,8,&maxKph},{"hardCutKph",1,30,&hardCut},{"cooldownMs",0,10000,&cooldown},
      {"pDeg",1,720,&pDeg},{"drDeg",1,720,&drDeg},{"obstacleDeg",1,720,&obstacle},
      {"obstacleCm",1,499,&obstacleCm},{"parkSideThresholdCm",10,200,&parkSideCm},
      {"parkRearDeltaCm",50,450,&parkRearDeltaCm}};
  for(auto &field:fields) if(server.hasArg(field.name)) {
    if(!gearShiftU32Arg(field.name,field.lo,field.hi,*field.value)) {
      server.send(400,"application/json",String("{\"ok\":false,\"error\":\"invalid ")+field.name+"\"}");return;
    } changed=true;
  }
  if(!changed) {server.send(400,"application/json","{\"ok\":false,\"error\":\"missing settings\"}");return;}
  next.speedBus=static_cast<uint8_t>(speed); next.requireSeatbelt=belt!=0;
  next.requireSteering=steer!=0; next.steeringFallback=steerFallback!=0; next.parkSteeringFallback=parkSteer!=0;
  next.brakeBypass=brakeBypass!=0; next.shiftLimit=static_cast<uint8_t>(shiftLimit);
  next.scrollEnabled=scrollEnabled!=0; next.scrollBrakeAuth=scrollBrakeAuth!=0;
  next.scrollLP=static_cast<uint8_t>(scrollLP); next.scrollLN=static_cast<uint8_t>(scrollLN);
  next.scrollRP=static_cast<uint8_t>(scrollRP); next.scrollRN=static_cast<uint8_t>(scrollRN);
  next.pressParkMode=static_cast<uint8_t>(pressParkMode);
  next.maxSpeedKph=static_cast<uint8_t>(maxKph); next.hardCutSpeedKph=static_cast<uint8_t>(hardCut);
  next.cooldownMs=static_cast<uint16_t>(cooldown); next.parkConfirmDeg=static_cast<uint16_t>(pDeg);
  next.driveReverseConfirmDeg=static_cast<uint16_t>(drDeg); next.obstacleConfirmDeg=static_cast<uint16_t>(obstacle);
  next.obstacleThresholdCm=static_cast<uint16_t>(obstacleCm);
  next.parkSideThresholdCm=static_cast<uint16_t>(parkSideCm);
  next.parkRearDeltaCm=static_cast<uint16_t>(parkRearDeltaCm);
  if(!gearshift::configValid(next)) {server.send(400,"application/json","{\"ok\":false,\"error\":\"invalid configuration\"}");return;}
  const bool profileSupported=!vehicleProfileSetupMode && !vehicleProfileNvsError &&
      ((activeCanAIsBody() && activeCanBIsChassis()) || activeProfileIsYl());
  if(next.enabled && !profileSupported) {server.send(409,"application/json","{\"ok\":false,\"error\":\"gear shift unavailable for current profile\"}");return;}
  if(next.enabled && !gearShiftProtocolSupported(activeVehicleProfile == VEHICLE_MODEL_Y_JUNIPER, next.protocol)) {
    server.send(409,"application/json","{\"ok\":false,\"error\":\"V12 unavailable on Juniper\"}");return;
  }
  if(!gearShiftConfigSave(next)) {server.send(500,"application/json","{\"ok\":false,\"error\":\"Settings could not be saved\"}");return;}
  server.sendHeader("Cache-Control","no-store");
  server.send(200,"application/json",gearShiftStatusToJson());
}

// ---- Read-only SmartShift journal: GET /api/smartshift/log -------------
// Explains every verdict change (deny / prearm reason / engine state / gear /
// brake / pair) with timestamps. Clearing only erases the journal.
static String gearShiftDiagRawJson(const gearshiftdiag::RawSeen &r, uint32_t now) {
  if (!r.seen) return String("null");
  String o("{\"dlc\":"); o += (unsigned long)r.dlc; o += ",\"count\":"; o += (unsigned long)r.count;
  o += ",\"ageMs\":"; o += (unsigned long)(now - r.ms); o += ",\"data\":\"";
  o += gearShiftHex(r.data, r.dlc); o += "\"}"; return o;
}
static String gearShiftDiagToJson() {
  static gearshiftdiag::Journal snap;  // ~3 KB; copied under lock, then formatted.
  uint32_t now;
  portENTER_CRITICAL(&gearHintDisplayMux);
  snap = gearShiftDiag;
  now = static_cast<uint32_t>(millis());
  portEXIT_CRITICAL(&gearHintDisplayMux);
  String out; out.reserve(300 + snap.used * 330); JsonWriterArduino j(out);
  j.boolean("ok", true); j.string("schema", "p4can.gear-shift.log.v1");
  j.boolean("heldPrearmFix", P4CAN_SMARTSHIFT_HELD_PREARM_FIX != 0);
  j.u32("nowMs", now); j.u32("total", snap.total); j.u32("retained", snap.used);
  j.u32("profile", static_cast<uint32_t>(activeVehicleProfile));
  j.u32("t678Rejected", snap.t678Rejected); j.u32("t229Rejected", snap.t229Rejected);
  j.raw("rawAdvice255", gearShiftDiagRawJson(snap.advice, now));
  j.raw("rawDirection12B", gearShiftDiagRawJson(snap.direction, now));
  j.raw("lastRejected678", gearShiftDiagRawJson(snap.rej678, now));
  j.raw("lastRejected229", gearShiftDiagRawJson(snap.rej229, now));
  String arr("[");
  char buf[640];
  for (uint8_t i = 0; i < snap.used; ++i) {
    const auto &e = snap.at(i);
    const uint8_t a = e.adviceRaw3, d = e.directionRaw1;
    snprintf(buf, sizeof(buf),
      "%s{\"ms\":%lu,\"gear\":%d,\"drvBrake\":%d,\"apply\":%d,\"brakeLamp\":%d,\"accel\":%d,\"speedCKph\":%d,"
      "\"epoch\":%lu,\"edge\":%s,\"armed\":%s,\"deny\":\"%s\",\"safety\":\"%s\",\"engine\":\"%s\","
      "\"target\":\"%s\",\"prearm\":\"%s\",\"prearmReady\":%s,\"candidate\":\"%s\",\"source\":\"%s\","
      "\"sameGearIgnored\":%s,\"pair\":\"%s\",\"pairReason\":\"%s\",\"req255\":%d,\"dir12B\":%d,"
      "\"age255\":%u,\"age12B\":%u,\"tplV12\":%s,\"tplV13V14\":%s,\"profileOk\":%s}",
      i ? "," : "", (unsigned long)e.ms, e.gear, e.driverBrake, e.brakeApply, e.brakeLamp, e.accelerator, e.speedCentiKph,
      (unsigned long)e.brakeEpoch, (e.flags & gearshiftdiag::FlagBrakeEdge) ? "true" : "false",
      (e.flags & gearshiftdiag::FlagBrakeEpochValid) ? "true" : "false",
      gearshift::denyName(static_cast<gearshift::Deny>(e.deny)),
      gearshift::denyName(static_cast<gearshift::Deny>(e.safetyDeny)),
      gearshift::executionStateName(static_cast<gearshift::ExecutionState>(e.engineState)),
      gearshift::targetName(static_cast<gearshift::Target>(e.decisionTarget)),
      gearhintv12live::reasonName(static_cast<gearhintv12live::Reason>(e.prearmReason)),
      (e.flags & gearshiftdiag::FlagPrearmReady) ? "true" : "false",
      gearhintv12live::candidateName(static_cast<gearhintv12live::Candidate>(e.prearmCandidate)),
      gearhintv12live::sourceName(static_cast<gearhintv12live::CandidateSource>(e.prearmSource)),
      (e.flags & gearshiftdiag::FlagSameGearIgnored) ? "true" : "false",
      gearhint::hintName(static_cast<gearhint::DisplayHint>(e.pairHint)),
      gearhint::reasonName(static_cast<gearhint::HintReason>(e.pairReason)),
      a == 0xFF ? -1 : (a & 3), d == 0xFF ? -1 : ((d >> 4) & 7),
      (unsigned)e.adviceAgeMs, (unsigned)e.directionAgeMs,
      (e.flags & gearshiftdiag::FlagTplV12Ready) ? "true" : "false",
      (e.flags & gearshiftdiag::FlagTplV13Ready) ? "true" : "false",
      (e.flags & gearshiftdiag::FlagProfileAvailable) ? "true" : "false");
    arr += buf;
  }
  arr += "]";
  j.raw("entries", arr);
  j.finish(); return out;
}
static void httpGearShiftLog() {
  server.sendHeader("Cache-Control","no-store");
  server.send(200,"application/json",gearShiftDiagToJson());
}
static void httpGearShiftLogClear() {
  portENTER_CRITICAL(&gearHintDisplayMux);
  gearShiftDiag.clear();
  portEXIT_CRITICAL(&gearHintDisplayMux);
  server.send(200,"application/json","{\"ok\":true}");
}

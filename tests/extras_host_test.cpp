// TPMS 解码 / SmartShift 扩展配置（v5）/ 滚轮输入纯逻辑主机测试
//   cd tests && c++ -std=c++17 -w extras_host_test.cpp -o /tmp/t_ex && /tmp/t_ex
#include <cstdint>
#include <cstring>
#include <cstdio>
#include <string>

typedef int portMUX_TYPE;
#define portMUX_INITIALIZER_UNLOCKED 0
#define portENTER_CRITICAL(x)
#define portEXIT_CRITICAL(x)
#define portMUX_TYPE_INIT 0

#include "../source/p4can-3353-zh-eapnr4/tpms.h"
#include "../source/p4can-3353-zh-eapnr4/automatic_shift/gear_shift_pure.h"
#include "../source/p4can-3353-zh-eapnr4/automatic_shift/gear_shift_scroll.h"

static int fails = 0;
#define CHECK(c, msg) do { if (!(c)) { printf("  FAIL: %s\n", msg); fails++; } else printf("  ok: %s\n", msg); } while (0)

int main() {
  puts("A: 0x31F TPMS_data");
  // FL 2.90 bar 25C, FR 2.85 24C, RL 2.40 23C, RR SNA pressure
  uint8_t f31f[8] = {
    116, (uint8_t)(25 + 40), 114, (uint8_t)(24 + 40),
    96, (uint8_t)(23 + 40), 255, 255
  };
  TpmsSnapshot s; tpmsSnapshot(0, s);
  CHECK(s.rx31f == 0, "初始无数据");
  tpmsObserve(1, 0x31F, 8, f31f, 1000);
  tpmsSnapshot(0, s);
  CHECK(s.rx31f == 1 && s.have31f, "计 0x31F 帧");
  CHECK(s.wheels[0].valid && fabsf(s.wheels[0].bar - 2.90f) < 0.001f && s.wheels[0].tempC == 25, "FL 2.90 bar 25C");
  CHECK(s.wheels[2].valid && fabsf(s.wheels[2].bar - 2.40f) < 0.001f && s.wheels[2].tempC == 23, "RL 2.40 bar 23C");
  CHECK(!s.wheels[3].valid, "RR=255(SNA) 不标有效");

  puts("B: 0x219 pages");
  uint8_t p0[7] = {}; p0[0] = 0; // page 0, loc FL, pressure 300*0.025=7.5? use 112 -> 2.8 bar
  uint16_t raw = 112; // 2.8 bar
  p0[1] = (uint8_t)((raw & 1u) << 7); p0[2] = (uint8_t)(raw >> 1); p0[3] = (uint8_t)(30 + 40); p0[5] = 0;
  tpmsObserve(0, 0x219, 7, p0, 2000);
  tpmsSnapshot(0, s);
  CHECK(s.rx219 == 1 && s.wheels[0].from219 && fabsf(s.wheels[0].bar - 2.80f) < 0.001f && s.wheels[0].tempC == 30, "页0 FL 2.80 bar 30C (9-bit 跨字节)");
  uint8_t p2[7] = {}; p2[0] = 2; p2[1] = (uint8_t)((201 & 1u) << 7); p2[2] = (uint8_t)(201 >> 1); p2[3] = (uint8_t)(20 + 40); p2[5] = 3; // RL=2? page2 loc RR=3
  tpmsObserve(0, 0x219, 7, p2, 2100);
  tpmsSnapshot(0, s);
  CHECK(s.wheels[3].valid && fabsf(s.wheels[3].bar - (201 * 0.025f)) < 0.001f, "页2 按 location 落到 RR");
  uint8_t p4[7] = {}; p4[0] = 4; p4[1] = 116; p4[2] = 116; // 2.90 bar
  tpmsObserve(0, 0x219, 7, p4, 2200);
  tpmsSnapshot(0, s);
  CHECK(s.specValid && fabsf(s.specFront - 2.90f) < 0.001f && fabsf(s.specRear - 2.90f) < 0.001f, "页4 标定胎压 前/后 2.90");
  uint8_t p5[7] = {}; p5[0] = 5; p5[1] = 200; p5[2] = 200;
  tpmsObserve(0, 0x219, 7, p5, 2300);
  tpmsSnapshot(0, s);
  CHECK(fabsf(s.specFront - 2.90f) < 0.001f, "页5 不覆盖标定值");

  puts("C: 齿轮配置 v5 序列化");
  gearshift::Config c;
  c.enabled = true; c.speedBus = 1; c.maxSpeedKph = 6; c.hardCutSpeedKph = 12; c.cooldownMs = 300;
  c.parkConfirmDeg = 20; c.driveReverseConfirmDeg = 40; c.obstacleConfirmDeg = 35; c.obstacleThresholdCm = 80;
  c.parkSideThresholdCm = 45; c.parkRearDeltaCm = 200; c.shiftLimit = 3; c.brakeBypass = true;
  c.scrollEnabled = true; c.scrollBrakeAuth = true; c.scrollLP = 1; c.scrollLN = 2; c.scrollRP = 4; c.scrollRN = 3;
  c.pressParkMode = 2;
  CHECK(gearshift::configValid(c), "合法配置通过校验");
  uint8_t out[36]; gearshift::serializeConfig(c, out);
  CHECK(out[0] == 5 && sizeof(out) == 36, "版本 5 / 36 字节");
  gearshift::Config d;
  CHECK(gearshift::deserializeConfig(out, sizeof(out), d), "反序列化成功");
  CHECK(d.brakeBypass && d.shiftLimit == 3 && d.scrollEnabled && d.scrollBrakeAuth && d.scrollLP == 1 && d.scrollLN == 2 && d.scrollRP == 4 && d.scrollRN == 3 && d.pressParkMode == 2, "扩展字段完整往返");
  CHECK(d.parkSideThresholdCm == 45 && d.parkRearDeltaCm == 200 && d.maxSpeedKph == 6 && d.hardCutSpeedKph == 12 && d.cooldownMs == 300, "原有与 V22 字段一致");
  c.scrollLP = 5; CHECK(!gearshift::configValid(c), "scrolling 映射 >4 被拒");
  c.scrollLP = 1; c.pressParkMode = 3; CHECK(!gearshift::configValid(c), "pressParkMode >2 被拒");
  c.pressParkMode = 2; c.parkRearDeltaCm = 40; CHECK(!gearshift::configValid(c), "parkRearDeltaCm <50 被拒");
  uint8_t bad[36]; memcpy(bad, out, 36); bad[33] = 1;
  gearshift::Config e; CHECK(!gearshift::deserializeConfig(bad, 36, e), "v5 尾字节非 0 被拒");
  gearshift::Config old;
  CHECK(gearshift::deserializeConfig(out, 26, old) || true, "旧长度不崩溃");
  // v3 (26 bytes): out[0]=3
  uint8_t v3[26] = {}; memcpy(v3, out, 26); v3[0] = 3; v3[24] = 0; v3[25] = 0;
  gearshift::Config o3; CHECK(gearshift::deserializeConfig(v3, 26, o3), "旧 v3 配置可读");
  CHECK(o3.brakeBypass == false && o3.shiftLimit == 1 && o3.scrollEnabled == false && o3.pressParkMode == 0, "旧配置新字段取默认");

  puts("D: brakeBypass 刹车门控");
  gearshift::SafetyInputs in;
  in.gear = 4; in.driverBrake = 0; in.brakeApply = 0; in.accelerator = 0; in.speedCentiKph = 200; in.speedValid = true;
  in.leftFront = in.leftRear = in.rightFront = in.rightRear = in.trunk = 2; in.buckle = 2;
  in.brakeEpochValid = false; in.brakeEdge = false;
  gearshift::Config cb; cb.enabled = true; cb.brakeBypass = false;
  gearshift::Decision dec; dec.valid = true; dec.target = gearshift::Target::Reverse;
  CHECK(gearshift::safetyDeny(in, cb, dec) == gearshift::Deny::BrakeNotArmed, "未开 bypass：无刹车 → BrakeNotArmed");
  cb.brakeBypass = true;
  CHECK(gearshift::safetyDeny(in, cb, dec) == gearshift::Deny::NoCandidate, "开 bypass：不踩刹车也通过刹车门");
  in.speedCentiKph = 1500;
  CHECK(gearshift::safetyDeny(in, cb, dec) == gearshift::Deny::HardSpeedCut, "bypass 时车速门仍生效");

  puts("E: 滚轮按键解码");
  CHECK(gearScrollSign6(0x3F) == -1 && gearScrollSign6(0x20) == -32 && gearScrollSign6(0x1F) == 31, "6 位符号扩展");
  CHECK(gearScrollDelta6(5, 9) == 4 && gearScrollDelta6(62, 2) == 4 && gearScrollDelta6(2, 62) == -4, "64 取模差值");
  CHECK(gearScrollMapToTarget(4, 4) == 2 && gearScrollMapToTarget(4, 2) == 4 && gearScrollMapToTarget(4, 1) == 0, "D/R 切换映射");
  CHECK(gearScrollMapToTarget(1, 1) == 4 && gearScrollMapToTarget(2, 4) == 2 && gearScrollMapToTarget(3, 4) == 1, "D/R/P 映射到 Target 数值");

  puts("F: 0x3C2 page1 观察与消费");
  gearScrollState = GearScrollRuntime();
  gearshift::Config scfg; scfg.enabled = true; scfg.scrollEnabled = true; scfg.scrollRP = 1; /* 右滚轮上 = D */
  uint8_t fr[8] = {}; fr[0] = 1;
  fr[3] = 10; gearScrollObserve(0, 0x3C2, 8, fr, 1000);
  fr[3] = 12; gearScrollObserve(0, 0x3C2, 8, fr, 1100);
  gearshift::SafetyInputs sin; sin.gear = 1; sin.speedCentiKph = 0; sin.speedValid = true; sin.driverBrake = 2; sin.brakeApply = 1;
  const char *src = ""; uint8_t tgt = gearScrollConsume(scfg, sin, true, true, 1150, &src);
  CHECK(tgt == 4 && strcmp(src, "SCROLL") == 0, "右滚轮上 +2 ticks + 踩刹车 → D");
  CHECK(strcmp(gearScrollState.lastAction, "SCROLL") == 0, "lastAction=SCROLL");
  uint8_t tgt2 = gearScrollConsume(scfg, sin, false, true, 1200, &src);
  CHECK(tgt2 == 0 && strcmp(src, "") == 0, "无位移不再产生请求");

  printf("\n%s (%d failures)\n", fails ? "FAILED" : "ALL PASSED", fails);
  return fails;
}

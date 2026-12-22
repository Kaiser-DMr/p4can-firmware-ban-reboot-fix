// 方向盘滚轮输入（0x3C2 VCLEFT_switchStatus page 1）→ 滚轮换挡 / 右滚轮按压挂 P
//
// 0x3C2（BODY 总线，8 字节）：page = data[0] bit0（1 = page 1）
//   swcLeftPressed      bits 5|2    （0 SNA / 1 OFF / 2 ON）
//   swcRightPressed     bits 12|2   （0 SNA / 1 OFF / 2 ON）
//   swcLeftScrollTicks  bits 16|6   有符号（累计编码器值，-32..31，按 64 取模回绕）
//   swcRightScrollTicks bits 24|6   有符号
// （位定义来自 talas9/tesla-can-signal-db 2026.26.6.5 veh/vcleft/vcleft_switchstatus）
//
// 方向假设：编码器差值 > 0 视为「滚轮上」（scrollLP / scrollRP），< 0 视为「滚轮下」
// （scrollLN / scrollRN）。如果实车方向相反，把 App 里上下两项映射对调即可。
#pragma once
#include "gear_shift_pure.h"

// 6 位有符号（-32..31）
static inline int8_t gearScrollSign6(uint8_t raw) {
  raw &= 0x3Fu;
  return (int8_t)(raw & 0x20u ? (int)raw - 64 : (int)raw);
}
// 两个 6 位编码器值之间的差值（按 64 取模，-32..31）
static inline int8_t gearScrollDelta6(uint8_t prevRaw, uint8_t nowRaw) {
  return gearScrollSign6((uint8_t)((nowRaw - prevRaw) & 0x3Fu));
}

struct GearScrollRuntime {
  bool seen = false;
  int32_t leftTicks = 0, rightTicks = 0;     // 累计位移（诊断）
  uint8_t lastLeftRaw = 0, lastRightRaw = 0;
  bool haveLeft = false, haveRight = false;
  int16_t pendingLeft = 0, pendingRight = 0; // 尚未被 tick 消费的位移
  bool pressSeen = false;                    // 见过 pressed 的有效 SWITCH_ON/OFF
  bool pressed = false;
  uint32_t pressDownMs = 0;
  uint32_t pressAgeMs = 0;
  bool pressHoldFired = false;               // 长按已触发
  uint32_t pressReleaseMs = 0;               // 最近一次「单击释放」的时刻（0=无）
  bool authorized = false;                   // scrollBrakeAuth 锁存
  char lastAction[8] = "NONE";               // NONE / SCROLL / PRESS
  uint32_t rx = 0;
};

static portMUX_TYPE gearScrollMux = portMUX_INITIALIZER_UNLOCKED;
static GearScrollRuntime gearScrollState;
// 合成 epoch 的全局序列（runtime 用；放这里只是为了共用类型）
static uint32_t gearScrollEpochSerial = 0;

// CAN 收包循环调用（任意总线；只处理 0x3C2 的 page 1）。
static void gearScrollObserve(uint8_t bus, uint32_t id, uint8_t dlc, const uint8_t *data, uint32_t ms) {
  (void)bus;
  if (id != 0x3C2u || dlc != 8u || !data) return;
  if ((data[0] & 0x01u) == 0u) return;   // 只要 page 1
  const uint8_t leftRaw = (uint8_t)(data[2] & 0x3Fu);
  const uint8_t rightRaw = (uint8_t)(data[3] & 0x3Fu);
  const uint8_t rpRaw = (uint8_t)((data[1] >> 4) & 0x03u);

  portENTER_CRITICAL(&gearScrollMux);
  GearScrollRuntime &st = gearScrollState;
  st.seen = true;
  st.rx++;
  if (st.haveLeft) {
    const int8_t d = gearScrollDelta6(st.lastLeftRaw, leftRaw);
    if (d) { st.leftTicks += d; st.pendingLeft = (int16_t)(st.pendingLeft + d); }
  }
  st.lastLeftRaw = leftRaw; st.haveLeft = true;
  if (st.haveRight) {
    const int8_t d = gearScrollDelta6(st.lastRightRaw, rightRaw);
    if (d) { st.rightTicks += d; st.pendingRight = (int16_t)(st.pendingRight + d); }
  }
  st.lastRightRaw = rightRaw; st.haveRight = true;

  if (rpRaw <= 2u) {                     // 0=SNA 不计；1=OFF；2=ON
    st.pressSeen = true;
    const bool nowPressed = (rpRaw == 2u);
    if (nowPressed && !st.pressed) {
      st.pressed = true; st.pressDownMs = ms; st.pressHoldFired = false;
    } else if (!nowPressed && st.pressed) {
      st.pressed = false;
      const uint32_t dur = (uint32_t)(ms - st.pressDownMs);
      st.pressAgeMs = 0;
      if (!st.pressHoldFired && dur < 600u) st.pressReleaseMs = ms ? ms : 1u;  // 单击释放
    }
  }
  portEXIT_CRITICAL(&gearScrollMux);
}

static inline void gearScrollSetLastAction(const char *a) {
  portENTER_CRITICAL(&gearScrollMux);
  strncpy(gearScrollState.lastAction, a, sizeof(gearScrollState.lastAction) - 1);
  gearScrollState.lastAction[sizeof(gearScrollState.lastAction) - 1] = '\0';
  portEXIT_CRITICAL(&gearScrollMux);
}

// 把映射值（0 无 / 1 D / 2 R / 3 P / 4 D↔R 切换）换成 gearshift::Target 的数值
// （Park=1 / Reverse=2 / Drive=4）；无法映射时返回 0。
static inline uint8_t gearScrollMapToTarget(uint8_t mapVal, int currentGear) {
  switch (mapVal) {
    case 1: return (uint8_t)gearshift::Target::Drive;
    case 2: return (uint8_t)gearshift::Target::Reverse;
    case 3: return (uint8_t)gearshift::Target::Park;
    case 4:
      if (currentGear == (int)gearshift::Target::Drive) return (uint8_t)gearshift::Target::Reverse;
      if (currentGear == (int)gearshift::Target::Reverse) return (uint8_t)gearshift::Target::Drive;
      return 0;
    default: return 0;
  }
}

// 在 gearShiftServiceTick 里、engine.service 之前调用：
//   · 更新 scrollBrakeAuth 锁存 / pressAgeMs
//   · 从滚轮位移与按压事件里产出本 tick 的换挡请求（target：0 无 / 1 P / 2 R / 4 D）
//   · 返回请求来源文本（"SCROLL" / "PRESS" / ""），写进 sourceOut
static uint8_t gearScrollConsume(const gearshift::Config &cfg, const gearshift::SafetyInputs &safety,
                                 bool realBrakePressed, bool realBrakeValid, uint32_t now,
                                 const char **sourceOut) {
  if (sourceOut) *sourceOut = "";
  const bool speedOk = safety.speedValid && safety.speedCentiKph >= 0 &&
                       safety.speedCentiKph <= (int)cfg.maxSpeedKph * 100 &&
                       safety.speedCentiKph <= (int)cfg.hardCutSpeedKph * 100;
  const bool underHardCut = safety.speedValid && safety.speedCentiKph >= 0 &&
                            safety.speedCentiKph <= (int)cfg.hardCutSpeedKph * 100;

  uint8_t target = 0;
  const char *src = "";
  portENTER_CRITICAL(&gearScrollMux);
  GearScrollRuntime &st = gearScrollState;
  // 授权锁存：踩下真实刹车 → 授权；超过硬切断车速 / 关掉「保持授权」→ 撤销
  if (realBrakeValid && realBrakePressed) st.authorized = true;
  if (!underHardCut || !cfg.scrollBrakeAuth) st.authorized = false;
  const bool allowedByBrake = cfg.brakeBypass || realBrakePressed || (cfg.scrollBrakeAuth && st.authorized);

  const int16_t dl = st.pendingLeft; const int16_t dr = st.pendingRight;
  st.pendingLeft = 0; st.pendingRight = 0;
  if (st.pressed) st.pressAgeMs = (uint32_t)(now - st.pressDownMs);

  // —— 右滚轮按压 → P（单击=释放时；长按=按住 ≥600 ms 触发一次）——
  if (cfg.pressParkMode != 0 && cfg.enabled) {
    if (cfg.pressParkMode == 2 && st.pressed && !st.pressHoldFired && st.pressAgeMs >= 600u) {
      st.pressHoldFired = true;
      if (speedOk && allowedByBrake) { target = (uint8_t)gearshift::Target::Park; src = "PRESS"; }
      st.pressReleaseMs = 0;
    } else if (cfg.pressParkMode == 1 && st.pressReleaseMs != 0) {
      const bool recent = (uint32_t)(now - st.pressReleaseMs) <= 1000u;  // 释放后 1 s 内由 tick 消费
      st.pressReleaseMs = 0;
      if (recent && speedOk && allowedByBrake) { target = (uint8_t)gearshift::Target::Park; src = "PRESS"; }
    }
  } else {
    st.pressReleaseMs = 0;
  }

  // —— 滚轮换挡 ——
  if (target == 0 && cfg.scrollEnabled && cfg.enabled && dl != 0) {
    const bool up = dl > 0;
    const int8_t steps = (int8_t)(up ? dl : -dl);
    int rem = steps > 8 ? 8 : steps;   // 单帧最多算 8 格，防异常帧
    while (rem-- > 0 && target == 0) {
      const uint8_t mapVal = up ? cfg.scrollLP : cfg.scrollLN;
      const uint8_t t = gearScrollMapToTarget(mapVal, safety.gear);
      if (t && speedOk && allowedByBrake) { target = t; src = "SCROLL"; }
      else break;
    }
  }
  if (target == 0 && cfg.scrollEnabled && cfg.enabled && dr != 0) {
    const bool up = dr > 0;
    const int8_t steps = (int8_t)(up ? dr : -dr);
    int rem = steps > 8 ? 8 : steps;
    while (rem-- > 0 && target == 0) {
      const uint8_t mapVal = up ? cfg.scrollRP : cfg.scrollRN;
      const uint8_t t = gearScrollMapToTarget(mapVal, safety.gear);
      if (t && speedOk && allowedByBrake) { target = t; src = "SCROLL"; }
      else break;
    }
  }
  if (target != 0) {
    strncpy(st.lastAction, src, sizeof(st.lastAction) - 1);
    st.lastAction[sizeof(st.lastAction) - 1] = '\0';
    st.authorized = false;   // 一次换挡消耗授权
  }
  portEXIT_CRITICAL(&gearScrollMux);
  if (sourceOut) *sourceOut = src;
  return target;
}

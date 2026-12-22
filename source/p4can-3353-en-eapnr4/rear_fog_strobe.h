#pragma once
// 后雾灯爆闪
//
// 控制路径（参照 Tesla Model 3/Y 车身 DBC）：
//   0x273  UI_vehicleControl   —— byte2 bit7 = UI_rearFogSwitch（1=请求后雾灯开）
//   0x3E3  VCRIGHT_lightStatus —— byte1 bit1:0 = VCRIGHT_rearFogLightStatus（整车回读）
//
// 做法：收到整车自己的 0x273 后，立刻回发一份「只翻转后雾灯位」的副本（与固件里
// 0x293 变道注入相同的时序策略，避免与整车同 ID 报文抢占）。停止注入后，整车下一帧
// 就会把灯带回它自己的状态，因此不需要额外「恢复」帧也能自然恢复；stop 时仍会补发
// 一帧带原始状态的副本，让恢复更即时。
//
// 单次最长 30 秒；间隔沿用「前大灯爆闪」的 intervalMs（默认 100 ms）。
//
// 触发方式（NVS rfog/trigger，配置版本 2，默认 0）：
//   0 = 双击左滚轮（默认，对齐 baicyber）：0x3C2 page1 的 swcLeftPressed（bits 5|2）
//       在 700 ms 内连按两次（ON 上升沿 ×2），触发一次 20 下、100 ms 半周期的突发
//       （约 3.9 秒）；爆闪中再双击一次立即停止。
//   1 = 手动：仅 App / 网页按钮调用 /api/rear-fog-strobe/start（手动按钮任何模式都可用）。

#pragma once

static constexpr uint16_t REAR_FOG_FRAME_ID = 0x273;
static constexpr uint8_t REAR_FOG_BIT_BYTE = 2;
static constexpr uint8_t REAR_FOG_BIT_MASK = 0x80;
static constexpr uint32_t REAR_FOG_MAX_MS = 30000;
static constexpr uint32_t REAR_FOG_TEMPLATE_TTL_MS = 2000;
// 滚轮手势突发：20 下 × 100 ms 半周期（对齐 baicyber 的 LIGHTING_REAR_FOG_*）。
static constexpr uint32_t REAR_FOG_GESTURE_HALF_MS = 100;
static constexpr uint32_t REAR_FOG_GESTURE_FLASHES = 20;
static constexpr uint32_t REAR_FOG_GESTURE_TOTAL_MS =
    REAR_FOG_GESTURE_HALF_MS * (REAR_FOG_GESTURE_FLASHES * 2u);  // 4 s 上限（第 20 下结束即停）
static constexpr uint32_t REAR_FOG_GESTURE_COOLDOWN_MS = 500;

enum RearFogStopReason : uint8_t {
  REAR_FOG_STOP_NONE = 0,
  REAR_FOG_STOP_USER = 1,
  REAR_FOG_STOP_TIMEOUT = 2,
  REAR_FOG_STOP_NO_FRAME = 3,
  REAR_FOG_STOP_BURST = 4,
};

enum RearFogTriggerMode : uint8_t {
  REAR_FOG_TRIGGER_DOUBLE_LEFT = 0,  // 双击左滚轮（默认）
  REAR_FOG_TRIGGER_MANUAL = 1,       // 仅手动（App / 网页按钮）
};
static constexpr uint8_t REAR_FOG_CFG_VER = 2;
static constexpr uint32_t REAR_FOG_DOUBLE_PRESS_MS = 700;  // 两次按压上升沿的最大间隔

struct RearFogStrobeConfig {
  uint8_t trigger;
};

struct RearFogStrobeState {
  bool active = false;
  bool templateValid = false;
  uint8_t bus = 1;          // 0 = CAN A（Body/Vehicle），1 = CAN B
  uint8_t templateData[8] = {0, 0, 0, 0, 0, 0, 0, 0};
  uint8_t templateDlc = 8;
  uint32_t templateMs = 0;
  uint32_t startedAtMs = 0;
  uint32_t lastToggleMs = 0;
  uint32_t lastSendMs = 0;   // 最近一次真正发出 0x273 的时刻（自走节拍用）
  bool phaseOn = false;
  uint32_t pulses = 0;
  uint32_t txOk = 0;
  uint32_t txFail = 0;
  bool stockFogOn = false;          // 整车自己的后雾灯状态（出发前）
  uint8_t stopReason = REAR_FOG_STOP_NONE;
  uint32_t maxMs = REAR_FOG_MAX_MS;  // 本次运行总时长上限
  uint32_t burstLimit = 0;           // >0 = 闪满这么多下提前停（滚轮手势 20）
  uint8_t runTrigger = REAR_FOG_TRIGGER_MANUAL;
  uint32_t gestureCount = 0;
  uint32_t lastGestureMs = 0;
};

static portMUX_TYPE rearFogStrobeMux = portMUX_INITIALIZER_UNLOCKED;
static RearFogStrobeState rearFogStrobeState;
static RearFogStrobeConfig rearFogStrobeConfig = {REAR_FOG_TRIGGER_DOUBLE_LEFT};
static bool rearFogStrobeConfigLoaded = false;
// 左滚轮双击检测（0x3C2 page1 swcLeftPressed：0 SNA / 1 OFF / 2 ON）
static uint8_t rearFogPrevLeftPressed = 0xFF;  // 0xFF = 未知
static uint8_t rearFogPressCount = 0;
static uint32_t rearFogFirstPressMs = 0;

static void rearFogStrobeLoadConfig() {
  if (rearFogStrobeConfigLoaded) return;
  Preferences p;
  if (p.begin("rfog", true)) {
    const uint8_t ver = p.getUChar("ver", 0);
    const uint8_t t = p.getUChar("trigger", 0);
    if (ver < REAR_FOG_CFG_VER) {
      // 旧版 0=手动 / 1=旧滚轮手势：升级后统一改为默认「双击左滚轮」。
      rearFogStrobeConfig.trigger = REAR_FOG_TRIGGER_DOUBLE_LEFT;
    } else {
      rearFogStrobeConfig.trigger = (t == REAR_FOG_TRIGGER_MANUAL) ? REAR_FOG_TRIGGER_MANUAL
                                                                   : REAR_FOG_TRIGGER_DOUBLE_LEFT;
    }
    p.end();
  }
  rearFogStrobeConfigLoaded = true;
}

static bool rearFogStrobeSaveConfig(uint8_t trigger) {
  if (trigger != REAR_FOG_TRIGGER_MANUAL && trigger != REAR_FOG_TRIGGER_DOUBLE_LEFT) return false;
  Preferences p;
  if (!p.begin("rfog", false)) return false;
  const size_t n = p.putUChar("trigger", trigger);
  const size_t v = p.putUChar("ver", REAR_FOG_CFG_VER);
  p.end();
  if (n != 1) return false;
  (void)v;
  rearFogStrobeConfig.trigger = trigger;
  rearFogStrobeConfigLoaded = true;
  return true;
}

static inline bool rearFogBitOn(const uint8_t *data) {
  return (data[REAR_FOG_BIT_BYTE] & REAR_FOG_BIT_MASK) != 0;
}

static inline void rearFogWriteBit(uint8_t *data, bool on) {
  if (on) {
    data[REAR_FOG_BIT_BYTE] |= REAR_FOG_BIT_MASK;
  } else {
    data[REAR_FOG_BIT_BYTE] &= (uint8_t)~REAR_FOG_BIT_MASK;
  }
}

static inline uint16_t rearFogStrobeHalfPeriodMs() {
  return headlightStrobeClampInterval(headlightStrobeConfig.intervalMs);
}

static bool rearFogStrobeIsActive() {
  bool active;
  portENTER_CRITICAL(&rearFogStrobeMux);
  active = rearFogStrobeState.active;
  portEXIT_CRITICAL(&rearFogStrobeMux);
  return active;
}

static uint32_t rearFogStrobeRemainingMs() {
  uint32_t remaining = 0;
  portENTER_CRITICAL(&rearFogStrobeMux);
  if (rearFogStrobeState.active) {
    const uint32_t elapsed = (uint32_t)millis() - rearFogStrobeState.startedAtMs;
    const uint32_t maxMs = rearFogStrobeState.maxMs;
    remaining = elapsed >= maxMs ? 0 : (maxMs - elapsed);
  }
  portEXIT_CRITICAL(&rearFogStrobeMux);
  return remaining;
}

// 在对应总线上发送一帧：镜像 src，把后雾灯位改成 on。
static void rearFogStrobeSend(uint8_t bus, const uint8_t *src, uint8_t dlc, bool on) {
  if (dlc < 8 || moduleControlDisabled) return;   // 模块总开关停用车控
  uint8_t out[8];
  memcpy(out, src, 8);
  rearFogWriteBit(out, on);
  const uint32_t txEpoch = canTxEpochSnapshot();
  bool ok = false;
  if (bus == 0) {
    struct CanFrame frame = {};
    frame.can_id = REAR_FOG_FRAME_ID;
    frame.can_dlc = 8;
    memcpy(frame.data, out, 8);
    esp_err_t err = ESP_FAIL;
    const bool attempted = canTxNativeASend(&frame, txEpoch, err, nullptr);
    ok = attempted && err == ESP_OK;
  } else {
    twai_message_t msg = {};
    msg.identifier = REAR_FOG_FRAME_ID;
    msg.data_length_code = 8;
    memcpy(msg.data, out, 8);
    ok = canTxTwaiTransmit(&msg, txEpoch) == ESP_OK;
    researchCaptureObserveTxVh(REAR_FOG_FRAME_ID, 8, out, ok);
  }
  portENTER_CRITICAL(&rearFogStrobeMux);
  if (ok) {
    rearFogStrobeState.txOk++;
    rearFogStrobeState.lastSendMs = (uint32_t)millis();
  } else {
    rearFogStrobeState.txFail++;
  }
  portEXIT_CRITICAL(&rearFogStrobeMux);
}

// RX 钩子：记录模板；若正在爆闪，立刻回发一帧带当前相位的副本。
static void rearFogStrobeObserve(uint8_t bus, const uint8_t *data, uint8_t dlc) {
  if (dlc < 8) return;
  const uint32_t now = (uint32_t)millis();
  bool active;
  bool phaseOn;
  portENTER_CRITICAL(&rearFogStrobeMux);
  rearFogStrobeState.stockFogOn = rearFogBitOn(data);
  memcpy(rearFogStrobeState.templateData, data, 8);
  rearFogStrobeState.templateDlc = dlc;
  rearFogStrobeState.bus = bus;
  rearFogStrobeState.templateMs = now;
  rearFogStrobeState.templateValid = true;
  active = rearFogStrobeState.active;
  phaseOn = rearFogStrobeState.phaseOn;
  portEXIT_CRITICAL(&rearFogStrobeMux);
  if (!active) return;
  rearFogStrobeSend(bus, data, dlc, phaseOn);
}

static void rearFogStrobeStop(uint8_t reason) {
  uint8_t bus = 1;
  uint8_t dlc = 8;
  uint8_t snapshot[8];
  bool stockOn = false;
  bool wasActive = false;
  bool templateValid = false;
  uint32_t templateAgeMs = 0;
  portENTER_CRITICAL(&rearFogStrobeMux);
  wasActive = rearFogStrobeState.active;
  rearFogStrobeState.active = false;
  rearFogStrobeState.phaseOn = false;
  if (wasActive) rearFogStrobeState.stopReason = reason;
  bus = rearFogStrobeState.bus;
  dlc = rearFogStrobeState.templateDlc;
  memcpy(snapshot, rearFogStrobeState.templateData, 8);
  stockOn = rearFogStrobeState.stockFogOn;
  templateValid = rearFogStrobeState.templateValid;
  templateAgeMs = (uint32_t)((uint32_t)millis() - rearFogStrobeState.templateMs);
  const bool templateFresh = templateValid && templateAgeMs <= REAR_FOG_TEMPLATE_TTL_MS;
  portEXIT_CRITICAL(&rearFogStrobeMux);
  if (!wasActive) return;
  // 模板刚好过期（NO_FRAME 停止就是这种场景）也要尽力补发一次：
  // 最后一次注入可能是 ON 相位，不发就会把后雾灯留在常亮。
  // 但太旧的模板（>10 s）不再使用，避免把很早以前的状态写回车上。
  if (!templateFresh && !(templateValid && templateAgeMs <= 10000u)) return;
  // 补发一帧「整车原始状态」，让灯立刻回到触发前，而不是等下一帧。
  rearFogStrobeSend(bus, snapshot, dlc, stockOn);
}

static bool rearFogStrobeStart(bool byGesture = false) {
  if (vehicleProfileSetupMode) return false;
  const uint32_t now = (uint32_t)millis();
  uint8_t snap[8] = {0, 0, 0, 0, 0, 0, 0, 0};
  uint8_t sbus = 1, sdlc = 8;
  bool started = false;
  portENTER_CRITICAL(&rearFogStrobeMux);
  const bool busy = rearFogStrobeState.active;
  const bool fresh =
      rearFogStrobeState.templateValid &&
      (uint32_t)(now - rearFogStrobeState.templateMs) <= REAR_FOG_TEMPLATE_TTL_MS;
  if (!busy && fresh) {
    rearFogStrobeState.active = true;
    rearFogStrobeState.startedAtMs = now;
    rearFogStrobeState.lastToggleMs = now;
    rearFogStrobeState.phaseOn = true;
    rearFogStrobeState.pulses = 1;
    rearFogStrobeState.txOk = 0;
    rearFogStrobeState.txFail = 0;
    rearFogStrobeState.stopReason = REAR_FOG_STOP_NONE;
    rearFogStrobeState.runTrigger = byGesture ? REAR_FOG_TRIGGER_DOUBLE_LEFT : REAR_FOG_TRIGGER_MANUAL;
    rearFogStrobeState.maxMs = byGesture ? REAR_FOG_GESTURE_TOTAL_MS : REAR_FOG_MAX_MS;
    rearFogStrobeState.burstLimit = byGesture ? REAR_FOG_GESTURE_FLASHES : 0;
    sbus = rearFogStrobeState.bus;
    sdlc = rearFogStrobeState.templateDlc;
    memcpy(snap, rearFogStrobeState.templateData, 8);
    started = true;
  }
  portEXIT_CRITICAL(&rearFogStrobeMux);
  if (started) rearFogStrobeSend(sbus, snap, sdlc, true);  // 立即发出第一帧（ON 相位）
  return started;
}

// 左滚轮双击手势：0x3C2 page1 swcLeftPressed bits 5|2（0=SNA/1=OFF/2=ON）。
// 700 ms 内两次 ON 上升沿：空闲时启动 20 下 × 100 ms 突发；爆闪中再双击则立即停止。
// 只在触发方式 = 双击左滚轮（0）时生效；手动按钮在任何模式都可用。
static void rearFogStrobeGestureObserve(uint8_t bus, uint32_t id, uint8_t dlc,
                                        const uint8_t *data) {
  rearFogStrobeLoadConfig();
  if (id != 0x3C2u || dlc < 3u || !data) return;
  if ((data[0] & 0x01u) == 0u) return;   // 只要 page 1
  const uint8_t lp = (uint8_t)((data[0] >> 5) & 0x03u);
  if (lp > 2u) return;                   // 0=SNA 不更新边沿状态
  if (rearFogStrobeConfig.trigger != REAR_FOG_TRIGGER_DOUBLE_LEFT) {
    rearFogPrevLeftPressed = lp;
    rearFogPressCount = 0;
    return;
  }
  if (bus != P4_BODY) return;
  const uint32_t now = (uint32_t)millis();
  bool fire = false;
  bool stop = false;
  portENTER_CRITICAL(&rearFogStrobeMux);
  const bool wasPressed = (rearFogPrevLeftPressed == 2u);
  rearFogPrevLeftPressed = lp;
  if (lp == 2u && !wasPressed) {  // 按下的上升沿
    if (rearFogPressCount > 0 &&
        (uint32_t)(now - rearFogFirstPressMs) <= REAR_FOG_DOUBLE_PRESS_MS) {
      rearFogPressCount = 0;
      if (rearFogStrobeState.active) stop = true;
      else { fire = true; rearFogStrobeState.gestureCount++; }
    } else {
      rearFogPressCount = 1;
      rearFogFirstPressMs = now;
    }
  }
  portEXIT_CRITICAL(&rearFogStrobeMux);
  if (stop) rearFogStrobeStop(REAR_FOG_STOP_USER);
  else if (fire) rearFogStrobeStart(true);
}

// 周期任务：30 秒封顶、按 intervalMs 翻相位、整车帧断了就停。
static void rearFogStrobeTick() {
  bool active;
  uint32_t startedAt;
  uint32_t lastToggle;
  uint32_t templateMs;
  bool templateValid;
  portENTER_CRITICAL(&rearFogStrobeMux);
  active = rearFogStrobeState.active;
  startedAt = rearFogStrobeState.startedAtMs;
  lastToggle = rearFogStrobeState.lastToggleMs;
  templateMs = rearFogStrobeState.templateMs;
  templateValid = rearFogStrobeState.templateValid;
  portEXIT_CRITICAL(&rearFogStrobeMux);
  if (!active) return;

  const uint32_t now = (uint32_t)millis();
  // 整车 0x273 是事件/低频帧：原来 500 ms 断流就停，实测会出现「刚起爆 1 帧就 NO_FRAME」。
  // 放宽到模板 TTL（2 s），期间用最后一份模板自走节拍继续翻相位。
  if (!templateValid || (uint32_t)(now - templateMs) > REAR_FOG_TEMPLATE_TTL_MS) {
    rearFogStrobeStop(REAR_FOG_STOP_NO_FRAME);
    return;
  }
  uint32_t maxMs = REAR_FOG_MAX_MS;
  uint32_t burstLimit = 0;
  uint8_t runTrigger = REAR_FOG_TRIGGER_MANUAL;
  portENTER_CRITICAL(&rearFogStrobeMux);
  maxMs = rearFogStrobeState.maxMs;
  burstLimit = rearFogStrobeState.burstLimit;
  runTrigger = rearFogStrobeState.runTrigger;
  portEXIT_CRITICAL(&rearFogStrobeMux);
  if ((uint32_t)(now - startedAt) >= maxMs) {
    rearFogStrobeStop(REAR_FOG_STOP_TIMEOUT);
    return;
  }
  const uint32_t half = runTrigger == REAR_FOG_TRIGGER_DOUBLE_LEFT ? REAR_FOG_GESTURE_HALF_MS
                                                                    : rearFogStrobeHalfPeriodMs();
  if ((uint32_t)(now - lastToggle) < half) return;
  uint8_t bus = 1;
  uint8_t dlc = 8;
  uint8_t snapshot[8] = {0, 0, 0, 0, 0, 0, 0, 0};
  bool phase = false;
  bool needsSend = false;
  bool burstDone = false;
  const uint32_t halfPeriod = half;
  portENTER_CRITICAL(&rearFogStrobeMux);
  rearFogStrobeState.phaseOn = !rearFogStrobeState.phaseOn;
  rearFogStrobeState.lastToggleMs = now;
  if (rearFogStrobeState.phaseOn) rearFogStrobeState.pulses++;
  else if (burstLimit > 0 && rearFogStrobeState.pulses >= burstLimit) burstDone = true;
  phase = rearFogStrobeState.phaseOn;
  bus = rearFogStrobeState.bus;
  dlc = rearFogStrobeState.templateDlc;
  memcpy(snapshot, rearFogStrobeState.templateData, 8);
  // 整车帧没到、或者这半个周期内还没发过：自己补一帧，让灯真的闪起来。
  needsSend = (uint32_t)(now - rearFogStrobeState.lastSendMs) >= halfPeriod;
  portEXIT_CRITICAL(&rearFogStrobeMux);
  if (needsSend) rearFogStrobeSend(bus, snapshot, dlc, phase);
  if (burstDone) rearFogStrobeStop(REAR_FOG_STOP_BURST);
}

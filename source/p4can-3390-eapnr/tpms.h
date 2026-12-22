// ─────────────────────────────────────────────────────────────
// 四轮胎压 / 胎温（只读解码）—— 对齐 baicyber/P4can-No-Reboot tpms2 的 /api/feifan/gauge
//
// 帧（位定义来自 talas9/tesla-can-signal-db，2026.26.6.5）：
//   0x31F TPMS_data（CHASSIS 总线，1 s，8 字节，TPMS ECU 直发）：
//     byte0 压力 FL（u8 ×0.025 bar，255 = SNA）  byte1 温度 FL（u8 − 40 °C，255 = SNA）
//     byte2/3 FR、byte4/5 RL、byte6/7 RR；254 = OVER_RANGE
//   0x219 VCSEC_TPMSData（VEH 总线，100 ms，7 字节）：
//     bits 0..2 = 页号（0..3 轮位，4 = 标定胎压，5 = 自动驾驶/最后已知）
//     页 0..3：压力 bits 15|9（×0.025 bar，511 = SNA）、温度 bits 24|8（−40）、
//              轮位 bits 40|3（0 FL / 1 FR / 2 RL / 3 RR）
//     页 4  ：前轮标定冷胎压 bits 8|8、后轮 bits 16|8（×0.025 bar，255 = SNA）
//
// 输出（GET /api/feifan/gauge）：
//   {ok, tpms:[{bar,temp,ageMs,src}×4 顺序 FL/FR/RL/RR], src, ageMs,
//    counts:{31f,219}, spec:{front,rear}, raw31f, raw219, raw219m:[…]}
//
// 只读，不发任何帧。旧固件此接口不存在；App 用 tpms 字段是否存在判断显示胎压卡。
// ─────────────────────────────────────────────────────────────
#pragma once
#include <stdint.h>
#include <string.h>

// ── 纯解码（主机可测）─────────────────────────────────────────
static constexpr uint8_t TPMS_PRESSURE_SNA = 255u;      // 0x31F / 页4 的 SNA
static constexpr uint16_t TPMS_PRESSURE_SNA_9 = 511u;   // 页 0..3 的 9-bit SNA
static constexpr uint8_t TPMS_TEMP_SNA = 255u;

static inline float tpmsBarFromU8(uint8_t raw) { return (float)raw * 0.025f; }
static inline float tpmsBarFromU9(uint16_t raw) { return (float)raw * 0.025f; }
static inline int16_t tpmsTempFromU8(uint8_t raw) { return (int16_t)raw - 40; }

// 0x219 页 0..3 的 9 位压力（bits 15..23，小端）：byte1 bit7 为最低位，byte2 为高 8 位。
static inline uint16_t tpms219PressureRaw(const uint8_t *d) {
  return (uint16_t)(((uint16_t)(d[1] >> 7) & 1u) | ((uint16_t)d[2] << 1));
}
static inline uint8_t tpms219Page(const uint8_t *d) { return (uint8_t)(d[0] & 0x07u); }
static inline uint8_t tpms219Location(const uint8_t *d) { return (uint8_t)(d[5] & 0x07u); }

// 0x31F 单轮解码：返回 true 表示该轮有有效压力（非 SNA）。
static inline bool tpmsDecode31fWheel(const uint8_t *d, uint8_t wheel, float &bar, int16_t &tempC) {
  if (!d || wheel > 3u) return false;
  const uint8_t rawP = d[wheel * 2u];
  const uint8_t rawT = d[wheel * 2u + 1u];
  if (rawP == TPMS_PRESSURE_SNA) return false;
  bar = tpmsBarFromU8(rawP);
  tempC = (rawT == TPMS_TEMP_SNA) ? (int16_t)-1000 : tpmsTempFromU8(rawT);
  return true;
}

// ── 运行时状态 ────────────────────────────────────────────────
struct TpmsWheelState {
  bool valid = false;
  float bar = 0.0f;
  int16_t tempC = -1000;   // -1000 = 无温度（SNA 或未收到）
  uint32_t ms = 0;         // 最近一次有效更新的时间
  bool from219 = false;
};

struct TpmsSnapshot {
  TpmsWheelState wheels[4];
  uint32_t rx31f = 0, rx219 = 0;
  uint32_t last31fMs = 0, last219Ms = 0;
  bool have31f = false, have219 = false;
  uint8_t raw31f[8] = {};
  uint8_t raw219[8] = {};
  bool raw219PageSeen[5] = {};
  uint8_t raw219Pages[5][8] = {};
  bool specValid = false;
  float specFront = -1.0f, specRear = -1.0f;
  uint32_t specMs = 0;
};

static portMUX_TYPE tpmsMux = portMUX_INITIALIZER_UNLOCKED;
static TpmsSnapshot tpmsState;

// tx 下发来的 0x31F / 0x219 都进这里（can_runtime.h 的各总线收包循环调用）。
static void tpmsObserve(uint8_t bus, uint32_t id, uint8_t dlc, const uint8_t *data, uint32_t ms) {
  (void)bus;
  if (!data) return;
  if (id == 0x31Fu && dlc == 8u) {
    portENTER_CRITICAL(&tpmsMux);
    tpmsState.rx31f++;
    tpmsState.have31f = true;
    tpmsState.last31fMs = ms;
    memcpy(tpmsState.raw31f, data, 8);
    for (uint8_t w = 0; w < 4u; ++w) {
      float bar = 0.0f; int16_t tempC = -1000;
      if (tpmsDecode31fWheel(data, w, bar, tempC)) {
        TpmsWheelState &s = tpmsState.wheels[w];
        s.valid = true; s.bar = bar; s.tempC = tempC; s.ms = ms; s.from219 = false;
      }
    }
    portEXIT_CRITICAL(&tpmsMux);
    return;
  }
  if (id == 0x219u && (dlc == 7u || dlc == 8u)) {
    const uint8_t page = tpms219Page(data);
    portENTER_CRITICAL(&tpmsMux);
    tpmsState.rx219++;
    tpmsState.have219 = true;
    tpmsState.last219Ms = ms;
    memcpy(tpmsState.raw219, data, dlc);
    if (page <= 4u) {
      memcpy(tpmsState.raw219Pages[page], data, dlc);
      tpmsState.raw219PageSeen[page] = true;
    }
    if (page <= 3u) {
      const uint16_t rawP = tpms219PressureRaw(data);
      const uint8_t rawT = data[3];
      const uint8_t loc = tpms219Location(data);
      if (rawP != TPMS_PRESSURE_SNA_9 && loc <= 3u) {
        TpmsWheelState &s = tpmsState.wheels[loc];
        s.valid = true; s.bar = tpmsBarFromU9(rawP);
        s.tempC = (rawT == TPMS_TEMP_SNA) ? (int16_t)-1000 : tpmsTempFromU8(rawT);
        s.ms = ms; s.from219 = true;
      }
    } else if (page == 4u) {
      const uint8_t rawF = data[1], rawR = data[2];
      if (rawF != TPMS_PRESSURE_SNA && rawR != TPMS_PRESSURE_SNA) {
        tpmsState.specFront = tpmsBarFromU8(rawF);
        tpmsState.specRear = tpmsBarFromU8(rawR);
        tpmsState.specMs = ms;
        tpmsState.specValid = true;
      }
    }
    portEXIT_CRITICAL(&tpmsMux);
    return;
  }
}

static void tpmsSnapshot(uint32_t now, TpmsSnapshot &out) {
  (void)now;
  portENTER_CRITICAL(&tpmsMux);
  out = tpmsState;
  portEXIT_CRITICAL(&tpmsMux);
}

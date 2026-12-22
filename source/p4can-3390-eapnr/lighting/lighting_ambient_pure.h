#pragma once
#include <stdint.h>
#include <string.h>

// Ambient light flash synchronised to the turn-signal lamp.
//
// Signal sources (all BODY, verified against seven RAW captures):
//   0x3E2 DLC7  d0 bit4 : turn-signal lamp state, ~710 ms cycle (ON ~350 ms)
//   0x3E3 DLC4  d0 bit4 : second lamp group, same cadence
//   0x679 DLC7  d0 bit3 = "value changed", d1/d2/d3 = R/G/B,
//               d4 = brightness, d5 = 0xF9, d6 = 0x01
//
// 0x679 uses the car's frame as a template for d0/d6, but the flashing path
// overrides RGB (d1-d3), brightness (d4) and the fixed 0xF9 byte (d5) so the
// blinking colour and its brightness are always ours, never the car's current
// ambient setting. Unknown template fields are preserved.

#define LIGHTING_AMBIENT_PRESET_COUNT 7u
#define LIGHTING_AMBIENT_PERIOD_MIN_MS 400u
#define LIGHTING_AMBIENT_PERIOD_MAX_MS 1200u
// The car's lamp frame arrives on a ~150 ms grid, so an observed edge is
// always late. Subtracting a fixed estimate makes the predicted window lead
// the reported one instead of trailing it.
#define LIGHTING_AMBIENT_EDGE_LEAD_MS 60u
// How long after the last ON edge the lamp still counts as blinking. Kept
// below 1.5 cycles so a finished indicator never produces a phantom flash.
#define LIGHTING_AMBIENT_ACTIVE_NUM 14u
#define LIGHTING_AMBIENT_ACTIVE_DEN 10u
// 音乐暂停后车机会停止推 0x679。模板只用于我们覆盖的 d0/d6，RGB/亮度/d5
// 都由我们显式写入；1.2 s 就过期会让下一脚转向灯完全没有模板而退回车机亮度。
#define LIGHTING_AMBIENT_TEMPLATE_MAX_AGE_MS 30000u
// Keep-alive cadence while blinking, used only when the car is NOT streaming
// 0x679 (music sync off → car frame every ~500 ms). 21 ms is coprime with 500 ms
// so the two grids never lock into the 100 ms alignment that used to produce
// same-ID bit errors. While the car streams (20 ms), the runtime follows the
// real frame instead of free-running — see lightingAmbientStepLocked.
#define LIGHTING_AMBIENT_TX_INTERVAL_MS 21u
// 跟发窗口：车机 0x679 落地后多久之内回我们那一帧。太早（<2 ms）车机那帧
// 可能还没结束；太晚（>14 ms）下一帧车机帧（20 ms 周期）就要来了，容易再次
// 同刻起步。5 ms 的灯光 tick 正常会落在 5~10 ms，稳在窗口中间。
#define LIGHTING_AMBIENT_FOLLOW_MIN_MS 2u
#define LIGHTING_AMBIENT_FOLLOW_MAX_MS 14u
// 车机「在主动推」的门槛：两次车机真帧间隔小于这个值就认定总线归车机。
// 播放音乐 / 音潮律动时 GTW 的 0x679 节拍跟着音频走（实测 8~30 ms 抖动且不
// 恒定），任何固定回发窗口迟早会落进下一帧的起始位，同 ID 同步起步无法仲裁，
// 连读 32 次位错误就把 TEC 顶到 256 → BUS OFF。音乐停止后车机回到 ~500 ms
// 一帧，远大于这个门槛，我们才接管注入。
#define LIGHTING_AMBIENT_CAR_BUSY_MS 60u
// 硬下限：任何两次 0x679 注入之间至少 10 ms。原先 5 ms 允许 200 fps 泛洪，
// 在打灯 + 音潮律动时�住 core0 的 IDLE0 喂狗，触发 TASK_WDT 热重启。
#define LIGHTING_AMBIENT_TX_MIN_GAP_MS 10u
// Echo window must outlast one alternating half-cycle (~355 ms), otherwise the
// previous colour's loopback is mistaken for a new car colour and pollutes
// colour 2 ("current ambient colour").
#define LIGHTING_AMBIENT_ECHO_WINDOW_MS 600u
// Breath speed as a percentage of the real turn-signal period:
// 100 = same cadence, 50 = half speed, 200 = double speed.
#define LIGHTING_AMBIENT_RATE_MIN 20u
#define LIGHTING_AMBIENT_RATE_MAX 200u

struct LightingAmbientColorPure {
  uint8_t r, g, b;
  const char *name;
};

// The seven presets captured from the touchscreen ambient colour picker.
static const LightingAmbientColorPure LIGHTING_AMBIENT_PRESETS[LIGHTING_AMBIENT_PRESET_COUNT] = {
  {255u, 255u, 255u, "warm-white"},
  {  0u,  43u, 255u, "blue"},
  {143u,  57u, 255u, "purple"},
  {255u,  53u, 195u, "magenta"},
  {255u,   0u,   0u, "red"},
  {255u, 164u,   0u, "orange"},
  { 84u, 255u, 160u, "mint"},
};

static inline bool lightingAmbientPresetValidPure(uint8_t preset) {
  return preset >= 1u && preset <= LIGHTING_AMBIENT_PRESET_COUNT;
}
static inline uint8_t lightingAmbientPresetIndexPure(uint8_t preset) {
  return lightingAmbientPresetValidPure(preset) ? (uint8_t)(preset - 1u) : 0u;
}

// Predicts the lamp window from the last observed rising edge. Reporting each
// edge became the flashing clock, so a late frame only nudges the phase.
struct LightingAmbientPhasePure {
  bool seen = false;
  bool lamp = false;      // last reported lamp state
  bool timing = false;    // at least one rising edge observed
  uint32_t edgeMs = 0;    // predicted start of the current ON window
  uint32_t lastOnMs = 0;  // raw timestamp of the last rising edge
  uint32_t periodMs = 710;
};

static inline void lightingAmbientPhaseResetPure(LightingAmbientPhasePure &s) {
  const uint32_t period = 710;
  s = LightingAmbientPhasePure{};
  s.periodMs = period;
}

static inline void lightingAmbientPhaseObservePure(LightingAmbientPhasePure &s, bool lamp,
                                                   uint32_t ms) {
  const bool rising = lamp && (!s.seen || !s.lamp);
  s.seen = true;
  s.lamp = lamp;
  if (!rising) return;
  if (s.timing) {
    const uint32_t delta = ms - s.lastOnMs;
    if (delta >= LIGHTING_AMBIENT_PERIOD_MIN_MS && delta <= LIGHTING_AMBIENT_PERIOD_MAX_MS)
      s.periodMs = delta;
  }
  s.timing = true;
  s.lastOnMs = ms;
  s.edgeMs = ms - LIGHTING_AMBIENT_EDGE_LEAD_MS;
}

static inline bool lightingAmbientPhaseActivePure(const LightingAmbientPhasePure &s, uint32_t ms) {
  if (!s.timing) return false;
  const uint32_t limit = (s.periodMs * LIGHTING_AMBIENT_ACTIVE_NUM) / LIGHTING_AMBIENT_ACTIVE_DEN;
  return (uint32_t)(ms - s.lastOnMs) <= limit;
}

static inline bool lightingAmbientPhaseOnPure(const LightingAmbientPhasePure &s, uint32_t ms) {
  const uint32_t period = s.periodMs < LIGHTING_AMBIENT_PERIOD_MIN_MS ? 710u : s.periodMs;
  return (uint32_t)(ms - s.edgeMs) % period < (period / 2u);
}

// Single-colour breath. Peak at the real lamp edge, then down to the low level
// and back up, so the chosen colour is brightest the moment the indicator comes
// on. RGB never changes: no white or stock colour can leak in.
static inline uint8_t lightingAmbientBreathPure(const LightingAmbientPhasePure &s, uint32_t ms,
                                                uint8_t loLevel, uint8_t hiLevel, uint8_t rate) {
  if (!s.timing) return hiLevel;
  const uint32_t turnPeriod = s.periodMs < LIGHTING_AMBIENT_PERIOD_MIN_MS ? 710u : s.periodMs;
  const uint32_t period = (turnPeriod * 100u) /
      (rate < LIGHTING_AMBIENT_RATE_MIN ? LIGHTING_AMBIENT_RATE_MIN : rate);
  const uint32_t half = period / 2u;
  const uint32_t t = (uint32_t)(ms - s.edgeMs) % period;
  // The frame reporting the lamp edge arrives ~60 ms late; hold peak until then.
  if (t < LIGHTING_AMBIENT_EDGE_LEAD_MS) return hiLevel;
  const uint32_t level = t < half
      ? ((half - t) * 255u) / half
      : ((t - half) * 255u) / (period - half);
  if (hiLevel <= loLevel) return loLevel;
  return (uint8_t)(loLevel + (uint32_t)(hiLevel - loLevel) * level / 255u);
}

// Copies the car template and substitutes only RGB plus the "changed" bit.
static inline void lightingAmbientComposePure(uint8_t out[7], const uint8_t car[7], uint8_t r,
                                              uint8_t g, uint8_t b, bool announce) {
  memcpy(out, car, 7);
  out[1] = r;
  out[2] = g;
  out[3] = b;
  out[0] = (uint8_t)((car[0] & 0xF7u) | (announce ? 0x08u : 0u));
}

static inline bool lightingAmbientSameRgbPure(const uint8_t a[7], uint8_t r, uint8_t g, uint8_t b) {
  return a[1] == r && a[2] == g && a[3] == b;
}

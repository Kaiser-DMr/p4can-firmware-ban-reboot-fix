// ─────────────────────────────────────────────────────────────
// 重启记录 / 启动诊断（对齐 baicyber/P4can-No-Reboot 的
//   GET  /api/system/reboot-record[?before=<cursor>]
//   GET/POST /api/system/boot-diagnostics[?enabled=0|1]）
//
// · 启动计数（bootCount）与最近 8 次「前一次运行」的复位原因 / 运行秒数存 NVS（bootrec），
//   跨断电保持；复位原因名沿用 resetReasonName()（POWERON / SOFTWARE_RESET / BROWNOUT…）。
// · 采样只存 RAM（每秒一条，环形 180 条 = 最近 3 分钟）：uptimeMs、挡位、三路 CAN 的
//   RX / 队列 / 发送拒绝 / BUS OFF / 恢复次数。P4 自己重启后采样清空（与 baicyber 一致）。
// · 启动诊断开关（bootrec/diag）默认开；切换后下次上电生效（本次记录条数照常显示）。
// · 运行秒数每 30 秒写一次 NVS，供下次上电时的「前次运行 N 秒」使用。
// ─────────────────────────────────────────────────────────────
#pragma once

static constexpr uint8_t RR_HISTORY_MAX = 8u;
static constexpr uint16_t RR_SAMPLE_CAP = 180u;
static constexpr uint16_t RR_PAGE_SIZE = 60u;

struct RebootHistoryItem {
  uint8_t reason;
  uint32_t uptimeSec;
};

struct RebootSample {
  uint32_t uptimeMs;
  char gear[4];
  uint32_t rx[3];
  uint32_t queued[3];
  uint32_t rejected[3];
  uint32_t busOff[3];
  uint32_t recoveries[3];
};

static portMUX_TYPE rrMux = portMUX_INITIALIZER_UNLOCKED;
static RebootHistoryItem rrHistory[RR_HISTORY_MAX];
static uint8_t rrHistoryCount = 0;
static uint32_t rrBootCount = 0;
static bool rrBootDiagEnabled = true;      // 本次上电是否每秒采样
static RebootSample rrSamples[RR_SAMPLE_CAP];
static uint16_t rrSampleHead = 0;          // 下一个写入位置（环形）
static uint16_t rrSampleCount = 0;
static uint32_t rrLastSampleMs = 0;
static uint32_t rrLastUptimePersistSec = 0;
static uint8_t rrLastResetReason = 0;

static void rrPersistMetaLocked() {
  Preferences p;
  if (!p.begin("bootrec", false)) return;
  p.putUInt("count", rrBootCount);
  uint8_t buf[1 + RR_HISTORY_MAX * 5] = {};
  buf[0] = rrHistoryCount;
  for (uint8_t i = 0; i < rrHistoryCount; ++i) {
    uint8_t *e = buf + 1 + i * 5;
    e[0] = rrHistory[i].reason;
    memcpy(e + 1, &rrHistory[i].uptimeSec, 4);
  }
  p.putBytes("hist", buf, (size_t)(1 + rrHistoryCount * 5));
  p.end();
}

static void rrPersistUptime(uint32_t sec) {
  Preferences p;
  if (!p.begin("bootrec", false)) return;
  p.putUInt("up", sec);
  p.end();
}

static void rrHistoryClear() {
  portENTER_CRITICAL(&rrMux);
  rrHistoryCount = 0;
  memset(rrHistory, 0, sizeof(rrHistory));
  portEXIT_CRITICAL(&rrMux);
}

// setup() 里调用一次（NVS 已可用之后）。
static void rebootRecordBoot() {
  rrLastResetReason = (uint8_t)esp_reset_reason();
  rrBootCount = 0;
  rrBootDiagEnabled = true;
  uint32_t prevUptime = 0;
  uint8_t histCount = 0;
  RebootHistoryItem hist[RR_HISTORY_MAX] = {};
  {
    Preferences p;
    if (p.begin("bootrec", true)) {
      rrBootCount = p.getUInt("count", 0);
      rrBootDiagEnabled = p.getBool("diag", true);
      prevUptime = p.getUInt("up", 0);
      const size_t len = p.getBytesLength("hist");
      if (len >= 1 && len <= 1 + RR_HISTORY_MAX * 5) {
        uint8_t buf[1 + RR_HISTORY_MAX * 5] = {};
        if (p.getBytes("hist", buf, len) == len) {
          histCount = buf[0] <= RR_HISTORY_MAX ? buf[0] : RR_HISTORY_MAX;
          for (uint8_t i = 0; i < histCount; ++i) {
            const uint8_t *e = buf + 1 + i * 5;
            hist[i].reason = e[0];
            memcpy(&hist[i].uptimeSec, e + 1, 4);
          }
        }
      }
      p.end();
    }
  }
  const bool firstBoot = (rrBootCount == 0 && histCount == 0 && prevUptime == 0);
  rrBootCount++;
  // 本次上电读到的复位原因描述的是「上一次运行怎么结束的」；上次运行秒数来自 NVS。
  // 首次上电（NVS 为空）没有“前一次运行”，不记。
  if (!firstBoot) {
    const uint8_t keep = histCount < RR_HISTORY_MAX ? histCount : (uint8_t)(RR_HISTORY_MAX - 1);
    for (int i = keep; i > 0; --i) hist[i] = hist[i - 1];
    hist[0].reason = rrLastResetReason;
    hist[0].uptimeSec = prevUptime;
    histCount = (uint8_t)(keep + 1);
  }
  portENTER_CRITICAL(&rrMux);
  rrHistoryCount = histCount;
  memcpy(rrHistory, hist, sizeof(hist));
  rrSampleHead = 0; rrSampleCount = 0; rrLastSampleMs = 0;
  portEXIT_CRITICAL(&rrMux);
  rrPersistMetaLocked();
  // 本次运行秒数从 0 重新开始（避免下次上电读到上一轮的旧值）
  if (prevUptime != 0) rrPersistUptime(0);
  rrLastUptimePersistSec = 0;
}

static inline char rrGearChar() {
  const int g = (int)gearShiftLastSafety.gear;
  switch (g) {
    case 1: return 'P';
    case 2: return 'R';
    case 3: return 'N';
    case 4: return 'D';
    default: return '-';
  }
}

// loop() 每秒调用（与 eapNrService 同处）。
static void rebootRecordService() {
  const uint32_t now = (uint32_t)millis();
  const uint32_t upSec = now / 1000u;
  if (upSec != rrLastUptimePersistSec && (upSec % 30u) == 0u && upSec > 0) {
    rrLastUptimePersistSec = upSec;
    rrPersistUptime(upSec);
  }
  if (!rrBootDiagEnabled) return;
  if (rrSampleCount > 0 && (uint32_t)(now - rrLastSampleMs) < 1000u) return;
  RebootSample s = {};
  s.uptimeMs = now;
  s.gear[0] = rrGearChar();
  s.gear[1] = '\0';
  for (uint8_t i = 0; i < 3u; ++i) {
    s.rx[i] = p4CanRxCount[i];
    s.queued[i] = p4CanTxQueued[i];
    s.rejected[i] = p4CanTxRejected[i];
    s.busOff[i] = p4CanBusOffCount[i];
    s.recoveries[i] = p4CanRecoveries[i];
  }
  portENTER_CRITICAL(&rrMux);
  rrSamples[rrSampleHead] = s;
  rrSampleHead = (uint16_t)((rrSampleHead + 1u) % RR_SAMPLE_CAP);
  if (rrSampleCount < RR_SAMPLE_CAP) rrSampleCount++;
  portEXIT_CRITICAL(&rrMux);
  rrLastSampleMs = now;
}

static bool rebootRecordSetDiag(bool on) {
  Preferences p;
  if (!p.begin("bootrec", false)) return false;
  const size_t n = p.putBool("diag", on);
  p.end();
  if (n == 0) return false;
  rrBootDiagEnabled = on;   // 下次 rebootRecordBoot() 前只在 JSON 的 enabled 里反映
  return true;
}

struct RebootRecordMeta {
  uint32_t bootCount;
  char lastResetName[24];
  uint8_t historyCount;
  RebootHistoryItem history[RR_HISTORY_MAX];
  uint16_t sampleCount;
  bool diagEnabled;
};

static void rebootRecordMetaSnapshot(RebootRecordMeta &out) {
  memset(&out, 0, sizeof(out));
  portENTER_CRITICAL(&rrMux);
  out.bootCount = rrBootCount;
  out.historyCount = rrHistoryCount;
  memcpy(out.history, rrHistory, sizeof(out.history));
  out.sampleCount = rrSampleCount;
  portEXIT_CRITICAL(&rrMux);
  const char *name = resetReasonName((esp_reset_reason_t)rrLastResetReason);
  strncpy(out.lastResetName, name ? name : "UNKNOWN", sizeof(out.lastResetName) - 1);
  out.diagEnabled = rrBootDiagEnabled;
}

// 取一页采样：beforeMs == 0 表示最新一页；否则取 uptimeMs < beforeMs 的较旧一页。
// out 按时间升序（旧 → 新）。more=true 表示还有更旧的采样在 RAM 里，*nextBefore 为下一页游标。
static uint16_t rebootRecordPage(uint32_t beforeMs, RebootSample *out, uint16_t outMax,
                                 bool &more, uint32_t &nextBefore) {
  more = false; nextBefore = 0;
  if (!out || outMax == 0) return 0;
  portENTER_CRITICAL(&rrMux);
  const uint16_t count = rrSampleCount;
  const uint16_t head = rrSampleHead;
  auto at = [&](uint16_t i) -> const RebootSample & {
    const uint16_t idx = (uint16_t)((head + RR_SAMPLE_CAP - count + i) % RR_SAMPLE_CAP);
    return rrSamples[idx];
  };
  uint16_t end = count;   // all[0..end) 满足 uptimeMs < beforeMs
  if (beforeMs != 0) {
    while (end > 0 && at((uint16_t)(end - 1)).uptimeMs >= beforeMs) end--;
  }
  const uint16_t start = end > RR_PAGE_SIZE ? (uint16_t)(end - RR_PAGE_SIZE) : 0;
  uint16_t n = (uint16_t)(end - start);
  if (n > outMax) n = outMax;
  for (uint16_t i = 0; i < n; ++i) out[i] = at((uint16_t)(start + i));
  more = start > 0;
  nextBefore = n ? out[0].uptimeMs : 0;
  portEXIT_CRITICAL(&rrMux);
  return n;
}

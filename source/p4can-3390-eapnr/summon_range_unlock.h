// ─────────────────────────────────────────────────────────────
// 无限距离召唤（Summon Range Unlock，SRU）
//
// 行为对齐 baicyber/P4can-No-Reboot 的「无限距离召唤」：
//   原厂召唤把手机发上来的 GPS 当成「手机在哪」（0x3DB），车与手机距离超过约 30 m
//   就自动停车。本模块把 0x3DB 里的手机坐标换成车自己的 GPS（0x309），再以 10 Hz
//   持续补发一帧，车机一直认为手机就在车旁。
//
// 帧（都在 CHASSIS 总线上，8 字节，原厂周期 1 s；位定义来自 tesla-can-signal-db）：
//   0x309 UI_locationStatus        lat 0|28 有符号 LE 1e-6°; lon 28|29 有符号 LE 1e-6°;
//                                  bits 57..63 = UI_gpsAccuracy（0.2 m/LSB，127 = SNA）
//   0x3DB UI_phoneLocationStatus   坐标位布局同 0x309；bits 57..63 = 手机精度（0.5 m/LSB）
//   0x3DC UI_summonGoal            lat/lon 同布局；bits 57..63 = goal orientation
//
// 只改 0x3DB 的 lat/lon 两段（bits 0..56）：byte7 的精度位保留原厂 0x3DB 的，
// 只取 byte7 最低位（bit 56 = 经度最高位）来自 0x309；0x3DC 目标点一个字节都不动。
//
// 行为（与 baicyber 固件一致）：
//   · 开关存 NVS（命名空间 "sru"，键 "on"），断电保持，默认关。
//   · 只在 CAN B = CHASSIS 的布线（标准 3 / Y 拓扑）生效；YL 的 CAN B 是 BODY，
//     此时 supported=false，不读不发。
//   · 收到原厂 0x3DB：缓存它的 byte7（精度位）；若车坐标新鲜（≤ 5 s）且有效，
//     立刻回发一帧改写后的 0x3DB（modified++）；车坐标不新鲜/无效则只记 skipped++。
//   · 每 100 ms 用最新车坐标 + 缓存精度位补发一帧（hb++）。
//   · 只有当「5 s 内确实收到过原厂 0x3DB」且「车坐标 5 s 内更新过且有效」才补发；
//     任一不满足就停发（车辆休眠 / 召唤结束 / 没有手机在途时不会自己往总线上打帧）。
//   · 自己发出的帧被 TWAI 控制器收回来时，用「内容等于最近一次发送 + 250 ms 窗」识别
//     并丢弃：不会刷新 rx3db / 原厂 0x3DB 时间戳，也不会触发自我重发。
//   · 发送走与其它注入相同的闸门：twaiReady、非管理员挂起、非 USB 被动、三路总线
//     运行中、TX barrier epoch 一致、summon 准入（twaiNonSummonAdmissionOpen）。
//   · 松手即停的原厂 deadman 没有绕开。
//
// 接口：
//   GET  /api/sru/stats  → 状态 JSON
//   GET  /api/sru/config → 同 stats
//   POST /api/sru/config?enabled=1|0（或 value=1|0）→ 写 NVS 并返回状态 JSON
//
// 未做实车验证：主机测试只覆盖纯逻辑与状态机；上车先看 0x309 / 0x3DB 帧计数与改写数。
// ─────────────────────────────────────────────────────────────
#pragma once
#include <math.h>
#include <stdint.h>
#include <string.h>

// ── 常量 ────────────────────────────────────────────────────────
static constexpr uint32_t SRU_ID_CAR = 0x309u;    // UI_locationStatus      车自身坐标
static constexpr uint32_t SRU_ID_PHONE = 0x3DBu;  // UI_phoneLocationStatus 车认为的手机坐标
static constexpr uint32_t SRU_ID_GOAL = 0x3DCu;   // UI_summonGoal          召唤目标点
static constexpr uint8_t SRU_DLC = 8u;
static constexpr uint32_t SRU_HEARTBEAT_MS = 100u;  // 10 Hz 补发
static constexpr uint32_t SRU_CAR_TTL_MS = 5000u;   // 0x309 超过 5 s 没更新就不再用
static constexpr uint32_t SRU_STOCK_TTL_MS = 5000u; // 5 s 内必须见过原厂 0x3DB
static constexpr uint32_t SRU_GOAL_TTL_MS = 10000u; // 0x3DC 只用于显示目标距离
static constexpr uint32_t SRU_ECHO_MS = 250u;       // 自收帧识别窗口
static constexpr const char *SRU_NVS_NS = "sru";
static constexpr const char *SRU_NVS_KEY = "on";

// ── 纯逻辑（主机可测）─────────────────────────────────────────

// 8 字节帧按小端拼成一个 64 位字：位号 i 对应第 i 位（与 tesla-can-signal-db 的 start_position 一致）。
static inline uint64_t sruLoadLE(const uint8_t *d) {
  uint64_t v = 0;
  for (int i = 7; i >= 0; --i) v = (v << 8) | (uint64_t)d[i];
  return v;
}

static inline void sruStoreLE(uint8_t *d, uint64_t v) {
  for (int i = 0; i < 8; ++i) d[i] = (uint8_t)(v >> (8 * i));
}

static inline int32_t sruSignExtend(uint32_t raw, uint8_t bits) {
  const uint32_t mask = (bits >= 32u) ? 0xFFFFFFFFu : ((1u << bits) - 1u);
  raw &= mask;
  const uint32_t sign = 1u << (bits - 1u);
  return (int32_t)((raw & sign) ? (raw | ~mask) : raw);
}

// UI_latitude / UI_phoneLatitude / UI_goalLatitude: start 0, len 28, LE, signed, 1e-6 deg
// UI_longitude / UI_phoneLongitude / UI_goalLongitude: start 28, len 29, LE, signed, 1e-6 deg
static inline bool sruDecodeLatLon(const uint8_t *d, int32_t &latE6, int32_t &lonE6) {
  if (!d) return false;
  const uint64_t v = sruLoadLE(d);
  const uint32_t rawLat = (uint32_t)(v & 0x0FFFFFFFull);          // bits 0..27
  const uint32_t rawLon = (uint32_t)((v >> 28) & 0x1FFFFFFFull);  // bits 28..56
  latE6 = sruSignExtend(rawLat, 28u);
  lonE6 = sruSignExtend(rawLon, 29u);
  return true;
}

// bits 57..63：0x309 / 0x3DB 是 GPS 精度（127 = SNA），0x3DC 是目标朝向。
static inline uint8_t sruTop7(const uint8_t *d) { return (uint8_t)(d[7] >> 1); }

static inline bool sruCoordsSane(int32_t latE6, int32_t lonE6) {
  if (latE6 < -90000000 || latE6 > 90000000) return false;
  if (lonE6 < -180000000 || lonE6 > 180000000) return false;
  if (latE6 == 0 && lonE6 == 0) return false;  // (0, 0) = 没有定位
  return true;
}

// 车坐标帧可用：只看坐标是否在合法范围内（非 (0,0)、lat/lon 不越界）。
// bits 57..63 的「精度 / SNA」位不参与可用性判断：实车停在地库/室内时该字段
// 可能长期为 127(SNA) 或异常值，但 0x309 里的 lat/lon 仍是可用的最后定位；
// 之前要求精度位 != 127 会让整个 SRU 直接停摆（skipped 涨、modified 不涨）。
static inline bool sruCarFixUsable(const uint8_t *d) {
  int32_t lat = 0, lon = 0;
  if (!d) return false;
  sruDecodeLatLon(d, lat, lon);
  return sruCoordsSane(lat, lon);
}

// 把 stock（原厂 0x3DB）里的 lat/lon 两段换成 car（0x309）的；byte7 的精度位保留 stock。
static inline void sruRewritePhoneFrame(const uint8_t *stock, const uint8_t *car, uint8_t *out) {
  int32_t lat = 0, lon = 0;
  sruDecodeLatLon(car, lat, lon);
  memcpy(out, stock, SRU_DLC);
  uint64_t v = sruLoadLE(out);
  const uint64_t latMask = (1ULL << 28) - 1ULL;
  const uint64_t lonMask = (1ULL << 29) - 1ULL;
  v &= ~latMask;
  v &= ~(lonMask << 28);
  v |= (uint64_t)((uint32_t)lat & (uint32_t)latMask);
  v |= (uint64_t)((uint32_t)lon & (uint32_t)lonMask) << 28;
  sruStoreLE(out, v);
}

// 球面距离（米），Haversine；输入为 1e-6 度。
static inline double sruDistanceMeters(int32_t lat1E6, int32_t lon1E6,
                                       int32_t lat2E6, int32_t lon2E6) {
  const double kEarthM = 6371000.0;
  const double kRad = 3.14159265358979323846 / 180.0;
  const double p1 = (double)lat1E6 * 1e-6 * kRad;
  const double p2 = (double)lat2E6 * 1e-6 * kRad;
  const double dLat = (double)(lat2E6 - lat1E6) * 1e-6 * kRad;
  const double dLon = (double)(lon2E6 - lon1E6) * 1e-6 * kRad;
  const double s = sin(dLat / 2.0) * sin(dLat / 2.0) +
                   cos(p1) * cos(p2) * sin(dLon / 2.0) * sin(dLon / 2.0);
  if (s <= 0.0) return 0.0;
  if (s >= 1.0) return kEarthM * 3.14159265358979323846;
  return 2.0 * kEarthM * asin(sqrt(s));
}

// ── 运行时状态（仅 CAN 任务写；sruSnapshot 在临界区里读）───────
static portMUX_TYPE sruMux = portMUX_INITIALIZER_UNLOCKED;
static volatile bool sruEnabled = false;

static uint8_t sruCarRaw[SRU_DLC] = {};      // 最近一帧 0x309
static uint32_t sruCarMs = 0;
static bool sruCarHave = false;
static bool sruCarSane = false;
static uint32_t sruCarGapMs = 0;             // 相邻两帧 0x309 的间隔

static uint8_t sruStockRaw[SRU_DLC] = {};    // 最近一帧原厂 0x3DB（未经改写）
static uint32_t sruStockMs = 0;
static bool sruStockHave = false;

static uint8_t sruGoalRaw[SRU_DLC] = {};     // 最近一帧 0x3DC
static uint32_t sruGoalMs = 0;
static bool sruGoalHave = false;
static bool sruGoalSane = false;

static uint8_t sruOutRaw[SRU_DLC] = {};      // 最近一帧改写后的 0x3DB（发出去的）
static uint32_t sruOutMs = 0;
static bool sruOutHave = false;

static uint32_t sruLastHbMs = 0;
static uint8_t sruLastTxRaw[SRU_DLC] = {};   // 最近一次成功送入发送队列的帧（识别自收）
static uint32_t sruLastTxMs = 0;
static bool sruLastTxValid = false;

static uint32_t sruRx309 = 0, sruRx3db = 0, sruRx3dc = 0;
static uint32_t sruModified = 0, sruHeartbeat = 0, sruSkipped = 0;
static uint32_t sruTxFail = 0, sruTxBusy = 0, sruEcho = 0;
static uint32_t sruCarBad = 0;   // 0x309 坐标不合法（(0,0)/越界）被忽略的帧数

// 只有 CAN B = CHASSIS 的布线（标准 3 / Y）才能改写 CHASSIS 上的 0x3DB。
static inline bool sruSupportedNow() { return p4CanBusB() == P4_CHASSIS; }

static void sruResetRuntimeLocked() {
  memset(sruCarRaw, 0, sizeof(sruCarRaw));
  sruCarMs = 0; sruCarHave = false; sruCarSane = false; sruCarGapMs = 0;
  memset(sruStockRaw, 0, sizeof(sruStockRaw));
  sruStockMs = 0; sruStockHave = false;
  memset(sruGoalRaw, 0, sizeof(sruGoalRaw));
  sruGoalMs = 0; sruGoalHave = false; sruGoalSane = false;
  memset(sruOutRaw, 0, sizeof(sruOutRaw));
  sruOutMs = 0; sruOutHave = false;
  sruLastHbMs = 0;
  memset(sruLastTxRaw, 0, sizeof(sruLastTxRaw));
  sruLastTxMs = 0; sruLastTxValid = false;
  sruRx309 = 0; sruRx3db = 0; sruRx3dc = 0;
  sruModified = 0; sruHeartbeat = 0; sruSkipped = 0;
  sruTxFail = 0; sruTxBusy = 0; sruEcho = 0;
  sruCarBad = 0;
}

static void sruLoad() {
  bool have = false;
  bool on = false;
  {
    Preferences p;
    if (p.begin(SRU_NVS_NS, true)) {
      if (p.isKey(SRU_NVS_KEY)) { on = p.getBool(SRU_NVS_KEY, false); have = true; }
      p.end();
    }
  }
  if (!have) {
    // 兼容上游 v3.39.0 的 NVS（命名空间 feifan / 键 sruOn）
    Preferences p;
    if (p.begin("feifan", true)) {
      if (p.isKey("sruOn")) { on = p.getBool("sruOn", false); have = true; }
      p.end();
    }
  }
  sruEnabled = have ? on : false;
}

static bool sruSetEnabled(bool on, const char *&note) {
  bool saved = false;
  {
    Preferences p;
    if (p.begin(SRU_NVS_NS, false)) {
      saved = p.putBool(SRU_NVS_KEY, on) != 0;
      p.end();
    }
  }
  if (!saved) { note = "nvs-write-failed"; return false; }
  // 同步写一份到上游键，便于与官方分支共享设置
  {
    Preferences p;
    if (p.begin("feifan", false)) { p.putBool("sruOn", on); p.end(); }
  }
  if (on != sruEnabled) {
    portENTER_CRITICAL(&sruMux);
    sruResetRuntimeLocked();  // 切换开关都从干净状态开始，诊断计数不自带旧值
    portEXIT_CRITICAL(&sruMux);
    sruEnabled = on;
  }
  note = "applied";
  return true;
}

// 上游 web_api.h 使用的旧签名包装
static bool sruSet(bool on, const char *&note) { return sruSetEnabled(on, note); }

// 0x3DB 本身就是召唤帧：summon 期间不要按「非召唤流量」的 6 帧上限被挡掉。
// 先走原准入；被拒时只在 TX 队列还有余量（<14/16）时放行，仍给 R79 留出两格。
static bool sruAdmissionOpen() {
  if (twaiNonSummonAdmissionOpen()) return true;
  twai_status_info_t st = {};
  if (!twaiReadQueueStatus(&st)) return false;
  return st.msgs_to_tx < 14u;
}

// 发一帧改写后的 0x3DB。返回 ESP_OK = 已送进 TWAI 发送队列；
// ESP_ERR_INVALID_STATE = 闸门关闭（不计失败）；其余算失败/忙。
static esp_err_t sruTransmit(const uint8_t *bytes, uint32_t now) {
  if (!sruEnabled || !sruSupportedNow()) return ESP_ERR_INVALID_STATE;
  if (!twaiReady || canTxAdministrativeHold || canUsbPassive() || !p4CanAllRunning())
    return ESP_ERR_INVALID_STATE;
  if (!canTxBarrierMutex) return ESP_ERR_INVALID_STATE;
  // epoch 必须在拿屏障锁之前快照：canTxEpochSnapshot() 自己也会以 0 超时去拿同一把
  // 非递归锁，持锁时调用只会拿到 0（eapNrTick 的旧写法就是这样，已同步修正）。
  const uint32_t epoch = canTxEpochSnapshot();
  if (epoch == 0u) return ESP_ERR_INVALID_STATE;
  if (xSemaphoreTake(canTxBarrierMutex, 0) != pdTRUE) { sruTxBusy++; return ESP_ERR_TIMEOUT; }

  CanFrame out = {};
  out.bus = P4_CHASSIS;
  out.can_id = SRU_ID_PHONE;
  out.can_dlc = SRU_DLC;
  memcpy(out.data, bytes, SRU_DLC);

  esp_err_t err = ESP_ERR_INVALID_STATE;
  if (sruEnabled && sruSupportedNow() && !canTxAdministrativeHold && !canUsbPassive() &&
      p4CanAllRunning() && epoch == canTxBarrierState.epoch && sruAdmissionOpen()) {
    err = p4CanSendFrame(&out);
  }
  xSemaphoreGive(canTxBarrierMutex);

  if (err == ESP_ERR_INVALID_STATE) return err;   // 闸门关闭：不算失败
  if (err == ESP_OK) {
    portENTER_CRITICAL(&sruMux);
    memcpy(sruLastTxRaw, bytes, SRU_DLC);
    sruLastTxMs = now;
    sruLastTxValid = true;
    portEXIT_CRITICAL(&sruMux);
    return ESP_OK;
  }
  if (err == ESP_ERR_TIMEOUT) { sruTxBusy++; return err; }
  sruTxFail++;
  return err;
}

// CAN B 收包分发处调用（can_runtime.h，每帧 0x309 / 0x3DB / 0x3DC 一次）。
static void sruObserve(uint8_t bus, uint32_t id, uint8_t dlc, const uint8_t *data, uint32_t ms) {
  if (!sruEnabled || !data) return;
  if (bus != P4_CHASSIS || dlc != SRU_DLC) return;
  if (!sruSupportedNow()) return;

  if (id == SRU_ID_CAR) {
    // 只缓存坐标合法的 0x309：遇到 (0,0)/越界帧不覆盖上一帧可用定位
    // （与 CARyanChan / Victor 固件一致，地库/室内丢失定位时仍能继续改写）。
    if (!sruCarFixUsable(data)) {
      portENTER_CRITICAL(&sruMux);
      sruCarBad++;
      portEXIT_CRITICAL(&sruMux);
      return;
    }
    portENTER_CRITICAL(&sruMux);
    if (sruCarHave) sruCarGapMs = (uint32_t)(ms - sruCarMs);
    memcpy(sruCarRaw, data, SRU_DLC);
    sruCarMs = ms;
    sruCarHave = true;
    sruCarSane = true;
    sruRx309++;
    portEXIT_CRITICAL(&sruMux);
    return;
  }

  if (id == SRU_ID_GOAL) {
    int32_t lat = 0, lon = 0;
    sruDecodeLatLon(data, lat, lon);
    portENTER_CRITICAL(&sruMux);
    memcpy(sruGoalRaw, data, SRU_DLC);
    sruGoalMs = ms;
    sruGoalHave = true;
    sruGoalSane = sruCoordsSane(lat, lon);
    sruRx3dc++;
    portEXIT_CRITICAL(&sruMux);
    return;
  }

  if (id != SRU_ID_PHONE) return;

  uint8_t out[SRU_DLC] = {};
  bool carFresh = false;
  portENTER_CRITICAL(&sruMux);
  // 自收帧：本机刚发出去的帧被控制器收回（内容一致且在时间窗内）→ 丢弃。
  // 不丢弃的话 rx3db 与「原厂 0x3DB 时间戳」会被自己的心跳一直续命，停不下来也会自我重发。
  if (sruLastTxValid && (uint32_t)(ms - sruLastTxMs) <= SRU_ECHO_MS &&
      memcmp(data, sruLastTxRaw, SRU_DLC) == 0) {
    sruEcho++;
    portEXIT_CRITICAL(&sruMux);
    return;
  }
  memcpy(sruStockRaw, data, SRU_DLC);
  sruStockMs = ms;
  sruStockHave = true;
  sruRx3db++;
  carFresh = sruCarHave && sruCarSane && (uint32_t)(ms - sruCarMs) <= SRU_CAR_TTL_MS;
  if (carFresh) sruRewritePhoneFrame(data, sruCarRaw, out);
  portEXIT_CRITICAL(&sruMux);

  if (!carFresh) { sruSkipped++; return; }  // 车坐标没新鲜：这帧改不了

  portENTER_CRITICAL(&sruMux);
  memcpy(sruOutRaw, out, SRU_DLC);
  sruOutMs = ms;
  sruOutHave = true;
  portEXIT_CRITICAL(&sruMux);

  const esp_err_t err = sruTransmit(out, ms);
  if (err == ESP_OK) sruModified++;
}

// CAN 任务 service 段（can_runtime.h，eapNrTick 之后）每轮调用。
static void sruTick() {
  if (!sruEnabled) return;
  const uint32_t now = (uint32_t)millis();
  if (!sruSupportedNow()) return;

  uint8_t out[SRU_DLC] = {};
  bool due = false;
  portENTER_CRITICAL(&sruMux);
  const bool carFresh = sruCarHave && sruCarSane && (uint32_t)(now - sruCarMs) <= SRU_CAR_TTL_MS;
  const bool stockFresh = sruStockHave && (uint32_t)(now - sruStockMs) <= SRU_STOCK_TTL_MS;
  if (carFresh && stockFresh &&
      (sruLastHbMs == 0 || (uint32_t)(now - sruLastHbMs) >= SRU_HEARTBEAT_MS)) {
    sruRewritePhoneFrame(sruStockRaw, sruCarRaw, out);
    memcpy(sruOutRaw, out, SRU_DLC);
    sruOutMs = now;
    sruOutHave = true;
    sruLastHbMs = now;
    due = true;
  }
  portEXIT_CRITICAL(&sruMux);
  if (!due) return;

  const esp_err_t err = sruTransmit(out, now);
  if (err == ESP_OK) sruHeartbeat++;
}

// ── 状态快照（web 任务用）─────────────────────────────────────
struct SruStatusSnapshot {
  bool enabled;
  bool supported;
  bool carValid;
  uint32_t carAgeMs;
  uint32_t carGapMs;
  bool goalValid;
  double goalM, stockM, outM;  // 米；< 0 表示未知
  uint32_t rx309, rx3db, rx3dc;
  uint32_t modified, hb, skipped, txFail, txBusy, echo;
  uint32_t carBad;
  bool carHave, stockHave, outHave, goalHave;
  uint8_t carRaw[SRU_DLC], stockRaw[SRU_DLC], outRaw[SRU_DLC], goalRaw[SRU_DLC];
};

static void sruSnapshot(uint32_t now, SruStatusSnapshot &out) {
  memset(&out, 0, sizeof(out));
  portENTER_CRITICAL(&sruMux);
  out.enabled = sruEnabled;
  out.carHave = sruCarHave;
  out.carValid = sruCarHave && sruCarSane && (uint32_t)(now - sruCarMs) <= SRU_CAR_TTL_MS;
  out.carAgeMs = sruCarHave ? (uint32_t)(now - sruCarMs) : 0;
  out.carGapMs = sruCarGapMs;
  memcpy(out.carRaw, sruCarRaw, SRU_DLC);
  out.stockHave = sruStockHave;
  memcpy(out.stockRaw, sruStockRaw, SRU_DLC);
  out.goalHave = sruGoalHave;
  out.goalValid = sruGoalHave && sruGoalSane && (uint32_t)(now - sruGoalMs) <= SRU_GOAL_TTL_MS;
  memcpy(out.goalRaw, sruGoalRaw, SRU_DLC);
  out.outHave = sruOutHave;
  memcpy(out.outRaw, sruOutRaw, SRU_DLC);
  out.rx309 = sruRx309; out.rx3db = sruRx3db; out.rx3dc = sruRx3dc;
  out.modified = sruModified; out.hb = sruHeartbeat; out.skipped = sruSkipped;
  out.txFail = sruTxFail; out.txBusy = sruTxBusy; out.echo = sruEcho;
  out.carBad = sruCarBad;
  portEXIT_CRITICAL(&sruMux);
  out.supported = sruSupportedNow();

  out.goalM = out.stockM = out.outM = -1.0;
  if (out.carHave) {
    int32_t clat = 0, clon = 0;
    sruDecodeLatLon(out.carRaw, clat, clon);
    if (sruCoordsSane(clat, clon)) {
      if (out.stockHave) {
        int32_t plat = 0, plon = 0;
        sruDecodeLatLon(out.stockRaw, plat, plon);
        if (sruCoordsSane(plat, plon)) out.stockM = sruDistanceMeters(clat, clon, plat, plon);
      }
      if (out.goalValid) {
        int32_t glat = 0, glon = 0;
        sruDecodeLatLon(out.goalRaw, glat, glon);
        out.goalM = sruDistanceMeters(clat, clon, glat, glon);
      }
      if (out.outHave) {
        int32_t olat = 0, olon = 0;
        sruDecodeLatLon(out.outRaw, olat, olon);
        out.outM = sruDistanceMeters(clat, clon, olat, olon);
      }
    }
  }
}

// ── 上游 can_runtime.h / ino 使用的函数名包装（仅固件构建）────
#if defined(ARDUINO)
static void sruObserveCar(const twai_message_t &f) {
  sruObserve(p4CanBusB(), f.identifier, f.data_length_code, f.data, (uint32_t)millis());
}
static void sruHandlePhone(const twai_message_t &f) {
  sruObserve(p4CanBusB(), f.identifier, f.data_length_code, f.data, (uint32_t)millis());
}
static void sruObserveGoal(const twai_message_t &f) {
  sruObserve(p4CanBusB(), f.identifier, f.data_length_code, f.data, (uint32_t)millis());
}
static void sruTask(void *param) {
  (void)param;
  for (;;) {
    sruTick();
    vTaskDelay(pdMS_TO_TICKS(20));
  }
}
#endif  // ARDUINO

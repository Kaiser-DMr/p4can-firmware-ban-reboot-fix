// SRU（无限距离召唤）主机端测试：
//   cd tests && c++ -std=c++17 -w sru_host_test.cpp -o /tmp/t_sru && /tmp/t_sru
#include <cstdint>
#include <cstring>
#include <cstdio>
#include <cmath>
#include <map>
#include <string>

// ---- stubs ----
typedef int esp_err_t;
enum { ESP_OK = 0, ESP_FAIL = -1, ESP_ERR_INVALID_STATE = 0x103, ESP_ERR_TIMEOUT = 0x107 };
static uint32_t g_ms = 1000;
static uint32_t millis() { return g_ms; }

typedef int portMUX_TYPE;
#define portMUX_INITIALIZER_UNLOCKED 0
#define portENTER_CRITICAL(x)
#define portEXIT_CRITICAL(x)

static std::map<std::string, bool> g_nvsb;
struct Preferences {
  bool begin(const char *, bool) { return true; }
  void end() {}
  bool getBool(const char *k, bool d) { return g_nvsb.count(k) ? g_nvsb[k] : d; }
  bool isKey(const char *k) { return g_nvsb.count(k) != 0; }
  size_t putBool(const char *k, bool v) { g_nvsb[k] = v; return 1; }
};

enum { P4_BODY = 0, P4_CHASSIS = 1, P4_PARTY = 2 };
static uint8_t g_busB = P4_CHASSIS;
static uint8_t p4CanBusB() { return g_busB; }

static bool twaiReady = true, canTxAdministrativeHold = false;
static bool canUsbPassive() { return false; }
static bool g_allRunning = true;
static bool p4CanAllRunning() { return g_allRunning; }

static int dummyMutex;
static void *canTxBarrierMutex = &dummyMutex;
static int xSemaphoreTake(void *, int) { return 1; }
static void xSemaphoreGive(void *) {}
#define pdTRUE 1

static uint32_t g_epoch = 7;
static uint32_t canTxEpochSnapshot() { return g_epoch; }
struct { uint32_t epoch = 7; } canTxBarrierState;
static bool g_admission = true;
static bool twaiNonSummonAdmissionOpen() { return g_admission; }
struct twai_status_info_t { uint32_t msgs_to_tx = 0; };
static uint32_t g_queueTx = 0;
static bool twaiReadQueueStatus(twai_status_info_t *out = nullptr) {
  if (out) out->msgs_to_tx = g_queueTx;
  return true;
}

struct CanFrame { uint8_t bus = 0; uint32_t can_id = 0; uint8_t can_dlc = 0; uint8_t data[8] = {}; };
static esp_err_t g_sendErr = ESP_OK;
static int g_sent = 0;
static CanFrame g_lastSent;
static esp_err_t p4CanSendFrame(const CanFrame *f) {
  if (g_sendErr != ESP_OK) return g_sendErr;
  g_sent++; g_lastSent = *f; return ESP_OK;
}

#include "../source/p4can-3390-eapnr/summon_range_unlock.h"

// ---- helpers ----
static int fails = 0;
#define CHECK(c, msg) do { if (!(c)) { printf("  FAIL: %s\n", msg); fails++; } else printf("  ok: %s\n", msg); } while (0)

static void putLatLon(uint8_t *d, int32_t latE6, int32_t lonE6, uint8_t top7) {
  memset(d, 0, 8);
  uint64_t v = 0;
  v |= (uint64_t)((uint32_t)latE6 & 0x0FFFFFFFu);
  v |= (uint64_t)((uint32_t)lonE6 & 0x1FFFFFFFu) << 28;
  v |= (uint64_t)(top7 & 0x7Fu) << 57;
  for (int i = 0; i < 8; ++i) d[i] = (uint8_t)(v >> (8 * i));
}

static void boot() {
  g_nvsb.clear();
  g_sent = 0; g_ms = 1000; g_busB = P4_CHASSIS; g_sendErr = ESP_OK; g_epoch = 7; canTxBarrierState.epoch = 7;
  g_allRunning = true; g_admission = true; g_queueTx = 0; twaiReady = true; canTxAdministrativeHold = false;
  // 模拟冷启动：静态状态清零（直接走模块的重置函数）
  portENTER_CRITICAL(&sruMux);
  sruResetRuntimeLocked();
  portEXIT_CRITICAL(&sruMux);
  sruEnabled = false;
  sruLoad();
}

static uint8_t g_car[8], g_phone[8], g_goal[8];
static void makeFrames() {
  putLatLon(g_car, 37394800, -122150300, 3);     // 车坐标: 37.3948, -122.1503
  putLatLon(g_phone, 37450000, -122160000, 42);  // 手机坐标: 37.45, -122.16  (约 5.6 km 外)
  putLatLon(g_goal, 37395800, -122150300, 0);    // 目标点: 向北约 111 m
}

static SruStatusSnapshot snap() {
  SruStatusSnapshot s;
  sruSnapshot(g_ms, s);
  return s;
}

int main() {
  puts("A: 位布局（lat 0|28、lon 28|29、top7 57|7，小端有符号 1e-6）");
  makeFrames();
  int32_t lat, lon;
  sruDecodeLatLon(g_car, lat, lon);
  CHECK(lat == 37394800 && lon == -122150300, "正负坐标解码正确");
  uint8_t neg[8];
  putLatLon(neg, -33860000, 151210000, 5);
  sruDecodeLatLon(neg, lat, lon);
  CHECK(lat == -33860000 && lon == 151210000, "南纬 / 东经符号扩展正确");
  CHECK(sruTop7(g_car) == 3 && sruTop7(g_phone) == 42, "bits 57..63 读出精度位");

  puts("B: 改写 0x3DB");
  uint8_t out[8];
  sruRewritePhoneFrame(g_phone, g_car, out);
  int32_t olat, olon;
  sruDecodeLatLon(out, olat, olon);
  CHECK(olat == 37394800 && olon == -122150300, "改写后坐标 = 车坐标");
  CHECK(sruTop7(out) == 42, "byte7 精度位保留原厂 0x3DB");
  CHECK((out[7] & 1u) == (g_car[7] & 1u), "bit56 取自 0x309");
  bool bytesMatch = true;
  for (int i = 0; i < 7; ++i) if (out[i] != g_car[i]) bytesMatch = false;
  CHECK(bytesMatch, "byte0..6 与 0x309 一致");
  uint8_t car127[8];
  putLatLon(car127, 37394800, -122150300, 127);
  CHECK(sruCarFixUsable(car127), "精度 127(SNA) 但坐标合法仍视为可用");
  uint8_t zero[8] = {};
  CHECK(!sruCarFixUsable(zero), "(0,0) 不算有效定位");
  uint8_t oob[8];
  putLatLon(oob, 95000000, 0, 3);
  CHECK(!sruCarFixUsable(oob), "纬度越界被拒");
  CHECK(sruCarFixUsable(g_car), "正常 0x309 判定有效");

  puts("C: 距离");
  double d = sruDistanceMeters(0, 0, 1000, 0);  // 0.001° 纬度 ≈ 111.19 m
  CHECK(fabs(d - 111.195) < 0.5, "0.001° ≈ 111.2 m");
  CHECK(sruDistanceMeters(37394800, -122150300, 37394800, -122150300) == 0.0, "同点 0 m");
  double d2 = sruDistanceMeters(37394800, -122150300, 37395800, -122150300);
  CHECK(fabs(d2 - 111.195) < 0.5, "目标点 111 m");

  puts("D: 关闭时零开销");
  boot(); makeFrames();
  sruObserve(P4_CHASSIS, 0x309, 8, g_car, g_ms);
  sruObserve(P4_CHASSIS, 0x3DB, 8, g_phone, g_ms + 50);
  g_ms += 200; sruTick();
  CHECK(g_sent == 0, "关闭时不发帧");
  SruStatusSnapshot s = snap();
  CHECK(!s.enabled && s.rx309 == 0 && s.rx3db == 0, "关闭时不计数");

  puts("E: 打开后 0x309 + 原厂 0x3DB → 立即改发 + 10 Hz 心跳");
  const char *note = "";
  CHECK(sruSetEnabled(true, note) && strcmp(note, "applied") == 0, "开关写入 NVS 成功");
  CHECK(g_nvsb["on"] == true, "NVS 里 on=true");
  g_ms = 2000;
  sruObserve(P4_CHASSIS, 0x309, 8, g_car, g_ms);
  g_ms = 2100;
  sruObserve(P4_CHASSIS, 0x3DB, 8, g_phone, g_ms);
  CHECK(g_sent == 1, "收到原厂 0x3DB 立刻回发一帧");
  CHECK(g_lastSent.bus == P4_CHASSIS && g_lastSent.can_id == 0x3DB && g_lastSent.can_dlc == 8, "帧头 0x3DB / CHASSIS / DLC 8");
  sruDecodeLatLon(g_lastSent.data, olat, olon);
  CHECK(olat == 37394800 && olon == -122150300 && sruTop7(g_lastSent.data) == 42, "回发内容是改写后的坐标且保留精度位");
  // 心跳：每 100 ms 一帧
  int base = g_sent;
  for (int i = 0; i < 30; ++i) { g_ms += 10; sruTick(); }   // 2100 -> 2400
  CHECK(g_sent - base == 3, "300 ms 内补发 3 帧心跳（100 ms 一帧）");
  s = snap();
  CHECK(s.modified == 1 && s.hb == 3, "modified=1 hb=3");
  CHECK(fabs(s.stockM - 6197.0) < 20.0, "原厂距离算出约 6.2 km");
  CHECK(s.outM >= 0.0 && s.outM < 0.001, "改写后距离 ≈ 0");
  CHECK(s.carValid && s.carAgeMs == 400, "车坐标有效，age 正确");

  puts("F: 自收帧过滤（控制器把自己的注入帧收回来）");
  g_ms += 5;
  sruObserve(P4_CHASSIS, 0x3DB, 8, g_lastSent.data, g_ms);
  s = snap();
  CHECK(s.echo == 1 && s.rx3db == 1 && s.modified == 1, "自收帧不计 rx3db、不触发改写");
  g_ms += 400;  // 超出 250 ms 窗
  sruObserve(P4_CHASSIS, 0x3DB, 8, g_lastSent.data, g_ms);
  s = snap();
  CHECK(s.rx3db == 2, "超窗后同内容帧按原厂帧计数");

  puts("G: 原厂 0x3DB 断流 5 s 后停发");
  boot(); makeFrames(); sruSetEnabled(true, note);
  g_ms = 3000; sruObserve(P4_CHASSIS, 0x309, 8, g_car, g_ms);
  g_ms = 3100; sruObserve(P4_CHASSIS, 0x3DB, 8, g_phone, g_ms);
  for (int i = 0; i < 200; ++i) {   // 3100 -> 5100，逐秒补车坐标
    g_ms += 10;
    if ((g_ms % 1000) == 0) sruObserve(P4_CHASSIS, 0x309, 8, g_car, g_ms);
    sruTick();
  }
  s = snap();
  CHECK(s.hb >= 15, "5 s 内持续心跳");
  int hbBefore = g_sent;
  for (int i = 0; i < 320; ++i) {   // 5100 -> 8300 不再有原厂 0x3DB，到 8100 正好满 5 s
    g_ms += 10; if ((g_ms % 1000) == 0) sruObserve(P4_CHASSIS, 0x309, 8, g_car, g_ms); sruTick();
  }
  const int hbAfterWindow = g_sent;
  CHECK(hbAfterWindow - hbBefore >= 28 && hbAfterWindow - hbBefore <= 31, "断流后 5 s 窗口内仍按 10 Hz 心跳（约 30 帧）");
  for (int i = 0; i < 80; ++i) {   // 8300 -> 9100 仍无原厂 0x3DB
    g_ms += 10; if ((g_ms % 1000) == 0) sruObserve(P4_CHASSIS, 0x309, 8, g_car, g_ms); sruTick();
  }
  CHECK(g_sent == hbAfterWindow, "原厂 0x3DB 断流 5 s 后停止心跳");

  puts("H: 车坐标过期 → 跳过并停发心跳");
  boot(); makeFrames(); sruSetEnabled(true, note);
  g_ms = 4000; sruObserve(P4_CHASSIS, 0x309, 8, g_car, g_ms);
  g_ms = 4100; sruObserve(P4_CHASSIS, 0x3DB, 8, g_phone, g_ms);
  int sentBefore = g_sent; sruModified = 0;
  g_ms = 9200;  // 车坐标 5.2 s 没更新
  sruObserve(P4_CHASSIS, 0x3DB, 8, g_phone, g_ms);
  s = snap();
  CHECK(s.carValid == false, "5 s 未更新 → carValid=false");
  CHECK(s.skipped == 1 && s.modified == 0, "这帧 0x3DB 记 skipped，不改写");
  int sentAfterSkip = g_sent;
  for (int i = 0; i < 50; ++i) { g_ms += 10; sruTick(); }
  CHECK(g_sent == sentAfterSkip, "车坐标过期时不发心跳");

  puts("I: 车坐标可用性（精度 SNA 仍可用；非法坐标忽略且不覆盖上次有效定位）");
  boot(); makeFrames(); sruSetEnabled(true, note);
  g_ms = 5000; sruObserve(P4_CHASSIS, 0x309, 8, car127, g_ms);
  g_ms = 5050; sruObserve(P4_CHASSIS, 0x3DB, 8, g_phone, g_ms);
  CHECK(g_sent == 1 && snap().carValid == true && snap().modified == 1,
        "精度 SNA 的 0x309 仍用于改写（地库/室内常见）");
  g_ms = 5100; sruObserve(P4_CHASSIS, 0x309, 8, zero, g_ms);
  g_ms = 5150; sruObserve(P4_CHASSIS, 0x3DB, 8, g_phone, g_ms);
  CHECK(g_sent == 2 && snap().carValid == true && snap().carBad == 1,
        "(0,0) 的 0x309 被忽略并保留上次有效定位");

  puts("J: 闸门关闭 / 发送失败计数");
  boot(); makeFrames(); sruSetEnabled(true, note);
  g_ms = 6000; sruObserve(P4_CHASSIS, 0x309, 8, g_car, g_ms);
  g_admission = false; g_queueTx = 15;
  g_ms = 6100; sruObserve(P4_CHASSIS, 0x3DB, 8, g_phone, g_ms);
  s = snap();
  CHECK(g_sent == 0 && s.modified == 0, "非召唤准入关闭且 TX 队列无空间时不发");
  g_queueTx = 8;  // summon 期间非召唤上限 6，但队列仍有空间
  g_ms = 6150; sruObserve(P4_CHASSIS, 0x3DB, 8, g_phone, g_ms);
  s = snap();
  CHECK(g_sent == 1 && s.modified == 1, "summon 期间队列有空间时 0x3DB 仍放行");
  g_admission = true; g_queueTx = 0; g_sendErr = ESP_FAIL;
  g_ms = 6200; sruObserve(P4_CHASSIS, 0x3DB, 8, g_phone, g_ms);
  s = snap();
  CHECK(s.modified == 1 && s.txFail == 1, "发送失败计入 txFail");
  g_sendErr = ESP_OK;
  g_ms = 6300; sruObserve(P4_CHASSIS, 0x3DB, 8, g_phone, g_ms);
  CHECK(snap().modified == 2 && g_sent == 2, "闸门恢复后能发");

  puts("K: 目标点 0x3DC 距离");
  g_ms = 6500; sruObserve(P4_CHASSIS, 0x309, 8, g_car, g_ms);
  g_ms = 6600; sruObserve(P4_CHASSIS, 0x3DC, 8, g_goal, g_ms);
  s = snap();
  CHECK(s.goalValid && fabs(s.goalM - 111.2) < 0.6, "goalM ≈ 111 m");
  g_ms = 17000;  // 0x3DC 超过 10 s
  CHECK(snap().goalValid == false, "0x3DC 过期后 goalValid=false");

  puts("L: YL 布线（CAN B 不是 CHASSIS）→ unsupported，不读不发");
  boot(); makeFrames(); sruSetEnabled(true, note);
  g_busB = P4_BODY;
  g_ms = 7000; sruObserve(P4_CHASSIS, 0x309, 8, g_car, g_ms);
  g_ms = 7050; sruObserve(P4_CHASSIS, 0x3DB, 8, g_phone, g_ms);
  for (int i = 0; i < 20; ++i) { g_ms += 10; sruTick(); }
  s = snap();
  CHECK(!s.supported && g_sent == 0 && s.rx309 == 0 && s.rx3db == 0, "YL 不发、不计数");
  g_busB = P4_CHASSIS;

  puts("M: 开关持久化");
  sruSetEnabled(false, note);
  CHECK(g_nvsb["on"] == false && snap().enabled == false, "关闭写 NVS，状态为关");
  sruSetEnabled(true, note);
  sruEnabled = false;  // 模拟重启后静态变量清零再 sruLoad
  sruLoad();
  CHECK(sruEnabled == true, "重启后 sruLoad 读回开");
  sruSetEnabled(false, note);
  sruEnabled = true;
  sruLoad();
  CHECK(sruEnabled == false, "关闭状态也能读回");

  printf("\n%s (%d failures)\n", fails ? "FAILED" : "ALL PASSED", fails);
  return fails;
}

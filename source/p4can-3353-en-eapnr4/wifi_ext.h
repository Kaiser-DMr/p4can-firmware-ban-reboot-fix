// ─────────────────────────────────────────────────────────────
// Wi-Fi 中继（AP+STA+NAPT）与 Wi-Fi 电源策略
// 对齐 baicyber/P4can-No-Reboot：/api/wifi/uplink、/api/wifi/power
//
// GET  /api/wifi/uplink → {"ok":true,"uplink":{enabled,connected,ssid,ip,rssi,napt,error}}
// POST /api/wifi/uplink?ssid=..&password=..  连接（password 留空沿用已存密码）
// POST /api/wifi/uplink?off=1                关闭中继（STA 断开，热点照常）
//
// GET  /api/wifi/power → {"ok":true,"radio":{on,pending,offInSec,bootOn,sleepEn,sleepMin,
//                                             sleepLeftSec,sleepEverConnected,sleepSuppressed}}
// POST /api/wifi/power?off=1                 30 秒后关闭射频（可撤销）
// POST /api/wifi/power?cancel=1              撤销关闭，并取消本次开机的自动休眠
// POST /api/wifi/power?save=1&bootOn=&sleepEn=&sleepMin=   保存自动电源策略（下次上电生效）
//
// 说明：P4 的 Wi-Fi 走 ESP-Hosted 外挂 C6（Arduino WiFi API）。中继靠 lwIP NAPT
// （CONFIG_LWIP_IPV4_NAPT=1，esp_netif_napt_enable(AP netif)），不靠额外路由。
// ★ 这一段没有硬件（C6 hosted）环境可测：编译通过 + 逻辑自检，**未实机验证**。
// ─────────────────────────────────────────────────────────────
#pragma once
#include "esp_netif.h"

static constexpr uint32_t WIFI_RADIO_OFF_DELAY_MS = 30000u;

// 电源策略 / 运行状态
static bool wifipolLoaded = false;
static bool wifipolBootOn = true;          // 上电自动恢复 Wi-Fi
static bool wifipolSleepEn = false;        // 无人连接自动休眠
static uint16_t wifipolSleepMin = 5;       // 1..120 分钟
static bool wifiRadioOn = true;
static bool wifiRadioPendingOff = false;
static uint32_t wifiRadioOffAtMs = 0;
static uint32_t wifiRadioBootMs = 0;
static bool wifiSleepEverConnected = false;
static bool wifiSleepSuppressed = false;

// 中继
static bool wifiUplinkEnabled = false;
static String wifiUplinkSsid;
static String wifiUplinkPass;
static bool wifiUplinkNaptOn = false;
static bool wifiUplinkStarted = false;     // 本次上电是否已调过 WiFi.begin
static bool wifiUplinkPolicyLoaded = false;

static void wifiExtPersistPolicy() {
  Preferences p;
  if (!p.begin("wifipol", false)) return;
  p.putBool("bootOn", wifipolBootOn);
  p.putBool("sleepEn", wifipolSleepEn);
  p.putUInt("sleepMin", wifipolSleepMin);
  p.end();
}

static void wifiExtPersistUplink() {
  Preferences p;
  if (!p.begin("wifiup", false)) return;
  p.putBool("enabled", wifiUplinkEnabled);
  p.putString("ssid", wifiUplinkSsid);
  p.putString("pass", wifiUplinkPass);
  p.end();
}

// setup() 早期调用（决定本次上电要不要起热点）。
static void wifiExtLoadPolicy() {
  if (wifipolLoaded) return;
  wifipolLoaded = true;
  wifiRadioBootMs = (uint32_t)millis();
  bool lastOff = false;
  Preferences p;
  if (p.begin("wifipol", true)) {
    wifipolBootOn = p.getBool("bootOn", true);
    wifipolSleepEn = p.getBool("sleepEn", false);
    const uint32_t m = p.getUInt("sleepMin", 5);
    wifipolSleepMin = (uint16_t)(m < 1 ? 1 : (m > 120 ? 120 : m));
    lastOff = p.getBool("lastOff", false);
    p.end();
  }
  // 上次关机前关了射频：只有「上电自动恢复」打开时才自动重新开热点
  if (lastOff && wifipolBootOn) {
    lastOff = false;
    if (p.begin("wifipol", false)) { p.putBool("lastOff", false); p.end(); }
  }
  wifiRadioOn = !lastOff;
  wifiRadioBootMs = (uint32_t)millis();
}

// 本次上电是否保持 Wi-Fi 关闭（bootOn=false 且上次是关的）
static bool wifiExtBootShouldStayOff() {
  if (!wifipolLoaded) wifiExtLoadPolicy();
  return !wifiRadioOn;
}

static void wifiExtLoadUplink() {
  if (wifiUplinkPolicyLoaded) return;
  wifiUplinkPolicyLoaded = true;
  Preferences p;
  if (!p.begin("wifiup", true)) return;
  wifiUplinkEnabled = p.getBool("enabled", false);
  wifiUplinkSsid = p.getString("ssid", "");
  wifiUplinkPass = p.getString("pass", "");
  p.end();
}

// 中继失败原因（给 App 状态行用）
static const char *wifiUplinkErrorText() {
  if (!wifiUplinkEnabled) return "";
  switch (WiFi.status()) {
    case WL_CONNECTED: return "";
    case WL_NO_SSID_AVAIL: return "no-ap";
    case WL_CONNECT_FAILED: return "auth-failed";
    case WL_CONNECTION_LOST: return "connection-lost";
    default: return "connecting";
  }
}

static void wifiUplinkApply(bool on, const String &ssid, const String &pass) {
  wifiExtLoadUplink();
  if (!on) {
    wifiUplinkEnabled = false;
    wifiUplinkStarted = false;
    if (wifiUplinkNaptOn) {
      esp_netif_t *ap = esp_netif_get_handle_from_ifkey("WIFI_AP_DEF");
      if (ap) esp_netif_napt_disable(ap);
      wifiUplinkNaptOn = false;
    }
    WiFi.disconnect(false, false);   // 只断 STA；热点保持
    wifiExtPersistUplink();
    return;
  }
  wifiUplinkEnabled = true;
  wifiUplinkSsid = ssid;
  wifiUplinkPass = pass;
  wifiUplinkStarted = false;          // 由 wifiExtTick 里 WiFi.begin（此时热点已就绪）
  wifiExtPersistUplink();
}

static void wifiUplinkTick() {
  wifiExtLoadUplink();
  if (!wifiRadioOn) return;
  if (!wifiUplinkEnabled) return;
  if (!wifiUplinkStarted) {
    if (WiFi.getMode() != WIFI_AP_STA) WiFi.mode(WIFI_AP_STA);
    WiFi.begin(wifiUplinkSsid.c_str(), wifiUplinkPass.c_str());
    wifiUplinkStarted = true;
    return;
  }
  if (WiFi.status() == WL_CONNECTED) {
    if (!wifiUplinkNaptOn) {
      esp_netif_t *ap = esp_netif_get_handle_from_ifkey("WIFI_AP_DEF");
      if (ap && esp_netif_napt_enable(ap) == ESP_OK) wifiUplinkNaptOn = true;
    }
  } else if (wifiUplinkNaptOn) {
    esp_netif_t *ap = esp_netif_get_handle_from_ifkey("WIFI_AP_DEF");
    if (ap) esp_netif_napt_disable(ap);
    wifiUplinkNaptOn = false;
  }
}

static void wifiPowerDoOff() {
  wifiRadioPendingOff = false;
  wifiRadioOn = false;
  wifiUplinkNaptOn = false;
  Preferences p;
  if (p.begin("wifipol", false)) { p.putBool("lastOff", true); p.end(); }
  WiFi.disconnect(false, false);
  WiFi.mode(WIFI_OFF);   // 关闭射频；之后只能靠重新上电（bootOn 开）恢复
}

static void wifiPowerRequestOff() {
  if (!wifiRadioOn) return;
  wifiRadioPendingOff = true;
  wifiRadioOffAtMs = (uint32_t)millis() + WIFI_RADIO_OFF_DELAY_MS;
}

static void wifiPowerCancelOff() {
  if (wifiRadioPendingOff) wifiRadioPendingOff = false;
  wifiSleepSuppressed = true;   // 「本轮已取消自动休眠」
}

static void wifiPowerSavePolicy(bool bootOn, bool sleepEn, uint16_t sleepMin) {
  wifipolBootOn = bootOn;
  wifipolSleepEn = sleepEn;
  wifipolSleepMin = (uint16_t)(sleepMin < 1 ? 1 : (sleepMin > 120 ? 120 : sleepMin));
  wifiExtPersistPolicy();
}

// loop() 每秒调用。
static void wifiExtTick() {
  if (!wifipolLoaded) wifiExtLoadPolicy();
  if (wifiUplinkPolicyLoaded == false) wifiExtLoadUplink();
  const uint32_t now = (uint32_t)millis();
  if (!wifiRadioOn) return;
  // 热点上有人连过 → 本次开机不再自动休眠
  if (!wifiSleepEverConnected && WiFi.softAPgetStationNum() > 0) wifiSleepEverConnected = true;
  if (wifiRadioPendingOff) {
    if ((int32_t)(now - wifiRadioOffAtMs) >= 0) { wifiPowerDoOff(); return; }
  } else if (wifipolSleepEn && !wifiSleepEverConnected && !wifiSleepSuppressed) {
    const uint32_t limitMs = (uint32_t)wifipolSleepMin * 60000u;
    if ((uint32_t)(now - wifiRadioBootMs) >= limitMs) { wifiPowerDoOff(); return; }
  }
  wifiUplinkTick();
}

static String wifiUplinkJson() {
  wifiExtLoadUplink();
  const bool connected = wifiRadioOn && wifiUplinkEnabled && WiFi.status() == WL_CONNECTED;
  String s;
  s.reserve(220);
  JsonWriterArduino jw(s);
  jw.boolean("ok", true);
  jw.beginObject("uplink");
  jw.boolean("enabled", wifiUplinkEnabled);
  jw.boolean("connected", connected);
  jw.string("ssid", wifiUplinkSsid);
  String ip = "";
  int32_t rssi = 0;
  if (connected) { ip = WiFi.localIP().toString(); rssi = (int32_t)WiFi.RSSI(); }
  jw.string("ip", ip);
  jw.i32("rssi", rssi);
  jw.boolean("napt", wifiUplinkNaptOn);
  jw.string("error", wifiUplinkEnabled && !connected ? wifiUplinkErrorText() : "");
  jw.endObject();
  jw.finish();
  return s;
}

static String wifiPowerJson() {
  if (!wifipolLoaded) wifiExtLoadPolicy();
  const uint32_t now = (uint32_t)millis();
  uint32_t offIn = 0;
  if (wifiRadioPendingOff) {
    const int32_t left = (int32_t)(wifiRadioOffAtMs - now);
    offIn = left > 0 ? (uint32_t)((left + 999) / 1000) : 0;
  }
  uint32_t leftSec = 0;
  if (wifiRadioOn && wifipolSleepEn && !wifiSleepEverConnected && !wifiSleepSuppressed) {
    const uint32_t lim = (uint32_t)wifipolSleepMin * 60000u;
    const uint32_t el = (uint32_t)(now - wifiRadioBootMs);
    leftSec = el >= lim ? 0 : (uint32_t)((lim - el) / 1000u);
  }
  String s;
  s.reserve(320);
  JsonWriterArduino jw(s);
  jw.boolean("ok", true);
  jw.beginObject("radio");
  jw.boolean("on", wifiRadioOn);
  jw.boolean("pending", wifiRadioPendingOff);
  jw.u32("offInSec", offIn);
  jw.boolean("bootOn", wifipolBootOn);
  jw.boolean("sleepEn", wifipolSleepEn);
  jw.u32("sleepMin", wifipolSleepMin);
  jw.u32("sleepLeftSec", leftSec);
  jw.boolean("sleepEverConnected", wifiSleepEverConnected);
  jw.boolean("sleepSuppressed", wifiSleepSuppressed);
  jw.endObject();
  jw.finish();
  return s;
}

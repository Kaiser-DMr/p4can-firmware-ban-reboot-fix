// 板载芯片温度（ESP32-P4 内置温度传感器）
//
// GET /api/system/chip-temp → {"ok":true,"seen":true,"chipTempC":36.5}
//   seen=false 表示传感器没起来 / 读不到（App 显示「—」）。
// 只读，不影响任何车控。App 3.82 起在首页胶囊、3.82+ 系统页显示。
#pragma once
#include "driver/temperature_sensor.h"

static temperature_sensor_handle_t boardTempHandle = nullptr;
static bool boardTempInitTried = false;

static void boardTempInit() {
  if (boardTempInitTried) return;
  boardTempInitTried = true;
  temperature_sensor_config_t cfg = TEMPERATURE_SENSOR_CONFIG_DEFAULT(-10, 80);
  if (temperature_sensor_install(&cfg, &boardTempHandle) != ESP_OK) {
    boardTempHandle = nullptr;
    return;
  }
  if (temperature_sensor_enable(boardTempHandle) != ESP_OK) {
    temperature_sensor_uninstall(boardTempHandle);
    boardTempHandle = nullptr;
  }
}

// 返回 true 时 outC 为最近一次有效读数。
static bool boardTempRead(float *outC) {
  if (!boardTempHandle) return false;
  float c = 0.0f;
  if (temperature_sensor_get_celsius(boardTempHandle, &c) != ESP_OK) return false;
  if (!(c > -40.0f && c < 150.0f)) return false;  // NaN / 越界 = 没读到
  if (outC) *outC = c;
  return true;
}

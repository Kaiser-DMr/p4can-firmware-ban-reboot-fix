// ─────────────────────────────────────────────────────────────
// 模块总开关（对齐 baicyber/P4can-No-Reboot 的 /api/system/module-switch）
//
// GET  /api/system/module-switch               → {"ok":true,"enabled":true}
// POST /api/system/module-switch?enabled=0|1   → 同上；只在 P 档允许切换
//
// 停用后：模块不再发任何车控帧（canTxAdministrativeHold = true，所有注入路径都检查它），
// 蓝牙 / 诊断 / 网页 / 只读数据照常。开关存 NVS（module/on），默认启用，断电保持。
// 启用方向随时允许（把车控恢复回来不需要条件）；停用方向要求当前为 P 档。
// ─────────────────────────────────────────────────────────────
#pragma once

static volatile bool moduleControlEnabled = true;

static bool moduleSwitchLoadFromNvs() {
  Preferences p;
  if (!p.begin("module", true)) return true;
  const bool on = p.getBool("on", true);
  p.end();
  return on;
}

static void moduleSwitchLoad() {
  moduleControlEnabled = moduleSwitchLoadFromNvs();
  moduleControlDisabled = !moduleControlEnabled;
  setCanTxAdministrativeHold(!moduleControlEnabled);
}

// 当前是否 P 档：SmartShift 自己解码的挡位（1 = P）优先，没有有效挡位帧时退回 summon 的 gateParked。
static inline bool moduleSwitchIsParked() {
  const int g = (int)gearShiftLastSafety.gear;
  if (g == 1) return true;
  if (g == 2 || g == 4) return false;
  return gateParked;
}

// 返回 false 时 err 为错误原因；note 固定为静态字符串。
static bool moduleSwitchSet(bool on, const char **err) {
  if (!on && !moduleSwitchIsParked()) {
    if (err) *err = "park-required";
    return false;
  }
  Preferences p;
  if (!p.begin("module", false)) {
    if (err) *err = "nvs-open-failed";
    return false;
  }
  const size_t n = p.putBool("on", on);
  p.end();
  if (n == 0) {
    if (err) *err = "nvs-write-failed";
    return false;
  }
  moduleControlEnabled = on;
  moduleControlDisabled = !on;
  setCanTxAdministrativeHold(!on);
  if (err) *err = nullptr;
  return true;
}

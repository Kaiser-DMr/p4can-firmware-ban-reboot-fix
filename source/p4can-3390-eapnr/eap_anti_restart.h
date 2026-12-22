// ─────────────────────────────────────────────────────────────
// 0x331 补发（0x331 replay）—— 「更多功能」里的一个独立开关
//
// 要解决的问题
// ------------
// TLSSC 恢复（vehicle_logic.h 的 doInjectTlsscRestore）只做一件事：
// 收到车自己发的 0x331 DAS_autopilotConfig → 把 byte0 低 6 位改成
// 0x1B（SELF_DRIVING）→ 原帧照发 + 我们再补一份改过的。
//
// 这是「车发一帧、我们改一帧」的旁路改写，不是主动造帧。而车机（MCU）
// 只在自己启动时读一次 DAS 配置并锁存：如果那一刻总线上还没有被改过的
// 0x331，车机就锁存「封禁」，必须人工重启车机让它重读 —— 于是每轮上电
// 都要捅一次，这正是用户抱怨的那个现象。上游 Flipper 项目的文档也把
// TLSSC Restore 直接标成 "Triggers MCU reboot"。
//
// 本开关做的事情
// --------------
//   1) 把「上一次成功补丁过的 0x331 载荷」缓存到 NVS（每个上电周期最多
//      写一次，避免频繁擦写）。断电后仍在，下一轮上电即可用。
//   2) 每次上电（CAN B 就绪）后开一个 60 秒窗口，以 10 Hz 把这条缓存帧
//      补发回总线 —— 不等车先发。这样车机在启动读配置的任何时刻，总线上
//      都已经有一条 SELF_DRIVING 的 0x331。
//   3) 一旦车自己开始发 0x331（2 秒内有新鲜帧），立刻停手，回到原来的
//      「跟随原厂 + 读改重发」模式，不跟真帧抢总线。
//   4) 窗口到期或补发次数到上限就彻底停手，不会无限期造帧。
//
// 边界与安全
// ----------
//   · 只在「被封车辆」+「TLSSC 恢复」都打开时才动作。少了任何一个都
//     直接返回，绝不替用户决定去改 DAS 配置。
//   · 只走 CAN B（chassis / VH），与 0x331 的原生路由一致。
//   · 过和普通注入一样的闸门：TX 屏障、管理员挂起、USB 被动、epoch。
//     0x331 只在 CAN B(VH) 上发，屏障只要求 VH fresh；旧版要求 CAN A(PARTY)
//     也 fresh，冷启动 CAN A 晚到时整窗口都发不出，车机就锁存封禁重启。
//   · CAN 任务绝不碰 flash：缓存帧的 NVS 落盘只由 Web 任务做，避免上电
//     关键窗口里一次擦写阻塞 CAN 收发几十毫秒（作者 v3.35.8 同做法）。
//   · 没有缓存帧（首次使用）时什么都不发，页面显示「等待首帧」，
//     不做无依据的合成帧。
//   · 所有发送失败只计数，不阻断 CAN 任务。
// ─────────────────────────────────────────────────────────────
#pragma once

#define FEIFAN_EAP_NR_NS      "features" // Universal v3.36 feature namespace
// 开关本身（跨上电保持）。key 必须与 v3.29.3-ui-final / nr-wifi9 / chiptemp
// 保持一致（"eapNrOn"，默认开）：这几版一直是默认开启，设备 NVS 里存的是这个
// key。曾有一版误照上游改成 "eapNr" 且默认 false —— 结果老设备的「已开启」
// 状态读不到，补发静默变成关闭，P 档休眠唤醒后车机读不到 SELF_DRIVING 的
// 0x331 又锁存封禁重启。改动 key 等于改用户设置，不要再改名。
#define FEIFAN_EAP_NR_KEY_ON  "eapNrOn"
// 分叉版（play4 / trig4）误用的 key：只读，用来继承用户在那两版页面里手动
// 设置过的开关状态；写入永远只落正式 key，下一版起不再产生这个 key。
#define FEIFAN_EAP_NR_KEY_ON_ALT "eapNr"
#define FEIFAN_EAP_NR_KEY_HEX "eapHex"   // 缓存的 0x331 载荷（8 字节 hex）

#define FEIFAN_EAP_NR_WINDOW_MS      60000u  // 每次上电的补发窗口
#define FEIFAN_EAP_NR_PERIOD_MS        100u  // 补发周期 = 10 Hz
#define FEIFAN_EAP_NR_MAX_FRAMES       600u  // 单次上电最多补发帧数
#define FEIFAN_EAP_NR_STOCK_FRESH_MS  2000u  // 车自己在发：2 秒内有帧就让位
#define FEIFAN_EAP_NR_PATCHED_GRADE  0x1Bu  // SELF_DRIVING in DAS_autopilotConfig

static bool eapNrRestoreEnabled() {
  portENTER_CRITICAL(&serviceSettingsMux);
  const bool enabled = chinaRestoreEnabled;
  portEXIT_CRITICAL(&serviceSettingsMux);
  return enabled;
}

// The universal project has no separate legacy Banned Car switch. Its
// Service-mode TLSSC Restore toggle is the explicit prerequisite, while the
// standard 3/Y chassis route remains the only supported replay route.
static bool eapNrRestorePrereq() {
  return eapNrRestoreEnabled() && activeCanBIsChassis() && !activeProfileIsYl();
}

// ── rebootfix（对齐作者 v3.35.8 eap_anti_restart.h）──────────────
// 背景：加爆闪后，灯光任务每 5 ms 抢同一把 TX 屏障锁。旧补发路径先
// canTxEpochSnapshot()（非阻塞拿锁）再 canTxTwaiTransmit()（再拿一次锁），
// 两次拿锁之间若被灯光插队，epoch 快照会过期甚至拿到 0，屏障判定随即拒绝
// 补发；休眠唤醒时车机重读 DAS 配置拿不到 SELF_DRIVING 的 0x331，就复现了
// 我们 PR 修过的车机重启。改为「拿一次锁 → 持锁读 epoch → 持锁判定屏障 →
// 直接发送」，与作者 rebootfix 完全一致，消除这段竞争窗口。
// 设 false 可恢复旧的两次拿锁行为做 A/B 对比。
static constexpr bool FEIFAN_EAP_NR_REBOOTFIX = true;
// 车辆休眠时 0x331 完全消失，唤醒后车机 MCU 重启并重读 DAS 配置。P4 设备
// 本身没断电，上电补发窗口早已过期；若不重新武装，车机读不到 SELF_DRIVING
// 的 0x331 就会锁存封禁并重启（PR 修过的现象在休眠唤醒场景复发）。
// 检测到 0x331 间隔超过此阈值后重新开窗、清零计数，恢复 PR 的补发行为。
// 补发仍受「车自己在发就立即让位」门控约束，不会和真帧长期抢总线。
#define FEIFAN_EAP_NR_WAKE_GAP_MS     15000u

// ── 换挡让位（v3.29.3-sru3 起）────────────────────────────────
// 背景：老款 3/Y 的换挡拨杆走 VEH 上的 0x229 SCCM_gearControl。
// 0x331 replay 是「不等车发、主动造帧」，上电窗口内 10 Hz 连发 60 s。
// 若用户在窗口内拨杆挂挡，总线上同时存在「我们伪造的 DAS 配置」和
// 「车自己的换挡请求」，车机会把这类非常规 0x331 判成配置不一致，
// 表现就是 P 档拨杆没反应 / 提示换挡不可用（焕新 Y 无杆，不走 0x229，
// 且 0x331 replay 已被 activeProfileIsYl() 排除，所以不会出现）。
//
// 处理：只要看到驾驶员真的在动换挡杆，立刻停手；本轮上电只要挂上过
// 非 P 档，就永久停手（车都开起来了，不需要再补 DAS 配置）。
// 休眠唤醒重新开窗时把「挂过挡」清掉，保证「唤醒后车机重读配置」这条
// 主路径不受影响 —— 那正是这个开关存在的理由。
#define FEIFAN_EAP_NR_STALK_YIELD_MS  8000u

// CAN 任务写缓存、Web 任务读缓存并落盘；8 字节虽小，仍用短临界区取快照，
// 避免 Web 侧读到半更新的一帧。
static portMUX_TYPE eapNrMux = portMUX_INITIALIZER_UNLOCKED;

static volatile bool eapNrEnabled = true;       // 开关（NVS 持久化，默认开启）
static uint8_t eapNrFrame[8] = {};              // 缓存的那条 0x331（已补丁）
static volatile uint8_t eapNrFrameLen = 0;
static volatile bool eapNrFrameValid = false;
static volatile bool eapNrPersisted = false;    // 本轮上电是否已写过 NVS
static volatile uint32_t eapNrStockRx = 0;      // 收到的车端 0x331 帧数
static volatile uint32_t eapNrStockMs = 0;      // 最近一次车端 0x331 的时刻
static volatile uint32_t eapNrReplayOk = 0;
static volatile uint32_t eapNrReplayFail = 0;
static volatile uint32_t eapNrReplayBusy = 0;   // TX 屏障锁被别的注入占用（让位，非真失败）
static volatile uint32_t eapNrReplaySkip = 0;   // 因门控/缺数据跳过的周期数
static volatile uint32_t eapNrGateReject = 0;   // 屏障 epoch/fresh 未放行的次数
static volatile uint32_t eapNrQueueBusy = 0;    // TWAI TX 队列满（wait=0 直接丢弃）
static volatile uint32_t eapNrYielded = 0;      // 因车端 0x331 仍新鲜而让位的周期数
static volatile uint32_t eapNrFirstReplayMs = 0; // 本轮首次真正发出补发的时刻
static volatile uint32_t eapNrLastReplayMs = 0;
static volatile int16_t eapNrLastErr = 0;   // esp_err_t 高字节非零（如 TIMEOUT=0x107），int8_t 会截断
static volatile uint32_t eapNrArmedMs = 0;      // 窗口起点（CAN B 首次就绪）
static volatile uint16_t eapNrBurst = 0;        // 本轮已补发帧数
static volatile uint32_t eapNrWakeRearms = 0;   // 休眠唤醒后重新开窗次数（诊断）
static volatile uint32_t eapNrStalkCount = 0;   // 观察到的换挡动作次数（诊断）
static volatile uint32_t eapNrStalkYield = 0;   // 因驾驶员动换挡杆而让位的帧数（诊断）
static volatile uint32_t eapNrDriveSkip = 0;    // 因本轮已挂过非 P 档而跳过的周期数
static volatile uint32_t eapNrStalkMs = 0;      // 最近一次真实换挡动作的时刻
static volatile uint8_t eapNrStalkLastReq = 0;  // 上一帧 0x229 的档位请求（做边沿判断）
static volatile bool eapNrDriveSeen = false;    // 本轮上电是否已经挂过非 P 档
static volatile uint32_t eapNrStalkActionMs = 0;

// 0x229 换挡杆观察：由 can_runtime.h 的 VEH 分发表调用。
// 只在「档位请求位从 0 变成非 0」的边沿记一次动作，不做持续状态判断 ——
// 否则常驻非零会让我们永远让位，反而把 P 档热重启的修复一起废掉。
static void feifanEapNrNoteGearStalk(const uint8_t *d, uint8_t n) {
  if (!d || n < 3) return;
  // 0x229 SCCM_rightStalk（老款 3/Y 的换挡杆）：
  //   d[0]      CRC
  //   d[1] 低4位 计数器，高4位 档位码（0=杆在中位、1=N、2=R、3=P、4=D）
  //   d[2] bit0  P 请求位（部分变体用 0 码 + 这一位表示 P）
  // 注意：d[2] 高位是 Reserved，不是档位 —— 早先按 0x118 的 bit21..23 读，
  // 结果永远是 0，让位保护形同虚设。
  const uint8_t code = (uint8_t)((d[1] >> 4) & 0x07u);
  const uint8_t req = (code != 0u) ? code : ((d[2] & 0x01u) ? 3u : 0u);
  const uint8_t prev = eapNrStalkLastReq;
  eapNrStalkLastReq = req;
  if (req == 0u) return;
  // 只有边沿才记账：杆推到位后 code 会连续保持几帧，不该算成多次请求。
  if (req != prev) {
    eapNrStalkMs = (uint32_t)millis();
    if (eapNrStalkMs == 0u) eapNrStalkMs = 1u;
    eapNrStalkActionMs = eapNrStalkMs;
    gearStalkActionMs = eapNrStalkMs;
    if (eapNrStalkCount != UINT32_MAX) eapNrStalkCount++;
  }
  // R / D 才是「驾驶员已经自己挂上挡」，这时不必再补 DAS 配置。
  if (req == 2u || req == 4u) eapNrDriveSeen = true;
}

// ── NVS ───────────────────────────────────────────────────────
static void feifanEapNrLoad() {
  Preferences p;
  if (!p.begin(FEIFAN_EAP_NR_NS, true)) return;
  // 默认开启（与 v3.29.3-ui-final 起的历次发布一致）。只有用户显式关过才关。
  // 读取顺序：先看误改那一版写下的 "eapNr"（它代表用户最近一次手动选择），
  // 没有再看历次发布用的 "eapNrOn"，两者都没有就用默认值开。
  bool on = true;
  if (p.isKey(FEIFAN_EAP_NR_KEY_ON_ALT))
    on = p.getBool(FEIFAN_EAP_NR_KEY_ON_ALT, true);
  else if (p.isKey(FEIFAN_EAP_NR_KEY_ON))
    on = p.getBool(FEIFAN_EAP_NR_KEY_ON, true);
  eapNrEnabled = on;
  String hex = p.getString(FEIFAN_EAP_NR_KEY_HEX, "");
  p.end();

  if (hex.length() == 16) {
    bool ok = true;
    for (uint8_t i = 0; i < 8; i++) {
      const char hi = hex[i * 2], lo = hex[i * 2 + 1];
      auto nib = [](char c) -> int8_t {
        if (c >= '0' && c <= '9') return (int8_t)(c - '0');
        if (c >= 'a' && c <= 'f') return (int8_t)(c - 'a' + 10);
        if (c >= 'A' && c <= 'F') return (int8_t)(c - 'A' + 10);
        return -1;
      };
      const int8_t a = nib(hi), b = nib(lo);
      if (a < 0 || b < 0) { ok = false; break; }
      eapNrFrame[i] = (uint8_t)((a << 4) | b);
    }
    // 与作者的 eapNrRecordValid 对齐：只接受已经打过 SELF_DRIVING 补丁的
    // 载荷。旧版/损坏 record 不能拿去补发，否则车机拿到语义错误的 0x331。
    if (ok && (eapNrFrame[0] & 0x3FU) == FEIFAN_EAP_NR_PATCHED_GRADE) {
      eapNrFrameLen = 8;
      eapNrFrameValid = true;
    }
  }
  eapNrPersisted = eapNrFrameValid;  // 已从 NVS 读回，本轮不必再写同一条
}
static void eapNrLoad() { feifanEapNrLoad(); }

// 每个上电周期最多写一次：0x331 的计数器每帧都变，逐帧落盘会把 flash 写废。
// 只允许 Web 任务调用（见 feifanEapNrConfigJson）；CAN 任务绝不写 flash。
static void feifanEapNrPersistFrame() {
  if (eapNrPersisted || !eapNrFrameValid) return;
  uint8_t frame[8] = {};
  uint8_t len = 0;
  portENTER_CRITICAL(&eapNrMux);
  if (eapNrPersisted || !eapNrFrameValid) { portEXIT_CRITICAL(&eapNrMux); return; }
  len = eapNrFrameLen > 8 ? 8 : eapNrFrameLen;
  memcpy(frame, eapNrFrame, 8);
  portEXIT_CRITICAL(&eapNrMux);
  char hex[17];
  for (uint8_t i = 0; i < len; i++)
    snprintf(hex + i * 2, 3, "%02X", frame[i]);
  hex[len * 2] = '\0';
  Preferences p;
  if (!p.begin(FEIFAN_EAP_NR_NS, false)) return;
  const size_t n = p.putString(FEIFAN_EAP_NR_KEY_HEX, hex);
  p.end();
  if (n > 0) eapNrPersisted = true;
}
static void eapNrPersistFrame() { feifanEapNrPersistFrame(); }

// ── 开关写入：落 NVS，重启后仍然是用户选的状态 ────────────────
// 这是「更多功能」里唯一一个跨上电保持的项 —— 它的全部意义就是
// 「以后每轮上电都不用人再点一次」，所以必须持久化。
static bool feifanEapNrSet(bool on, const char *&note) {
  note = "applied";
  Preferences p;
  if (!p.begin(FEIFAN_EAP_NR_NS, false)) {
    note = "nvs-open-failed";
    return false;
  }
  const size_t n = p.putBool(FEIFAN_EAP_NR_KEY_ON, on);
  p.end();
  if (n == 0) {
    note = "nvs-write-failed";
    return false;
  }
  eapNrEnabled = on;
  // 打开时重新开窗：用户在车上刚点开，应该立刻开始补发，而不是等下一轮上电。
  // 若本轮已经观察过 0x331（缓存里有 RAM 副本），顺手补一次 NVS，下次上电即可用。
  if (on && eapNrFrameValid && !eapNrPersisted) feifanEapNrPersistFrame();
  eapNrArmedMs = 0;
  eapNrBurst = 0;
  eapNrStockMs = 0;
  return true;
}
static bool eapNrSetEnabled(bool on) {
  const char *note = nullptr;
  return feifanEapNrSet(on, note);
}

// ── 车端 0x331 观察：记录「车确实在自己发」，并缓存补丁后的载荷 ──
// 由 can_runtime.h 的 CAN B 分发表调用（紧跟在 doInjectTlsscRestore 之后）。
// 注意：开关关着也要缓存（只写 RAM）。否则用户第一次打开时会因为「还没有
// 缓存帧」而白等一轮上电；关着时缓存不发任何帧，没有副作用。
static void eapNrObserve331(uint8_t bus, uint32_t id, uint8_t dlc,
                            const uint8_t *data, uint32_t epoch, uint32_t ms) {
  if (bus != serviceRestoreBus() || id != 0x331u || dlc < 1u || dlc > 8u ||
      !data || epoch == 0u || epoch != canTxBarrierState.epoch ||
      (uint32_t)((uint32_t)millis() - ms) > 100u) return;
  // 对齐作者 rebootfix：Model Y L 不缓存 0x331（该模型的 0x331 路由未验证）。
  if (FEIFAN_EAP_NR_REBOOTFIX && activeProfileIsYl()) return;
  const uint32_t now = (uint32_t)millis();
  eapNrStockRx++;
  // 休眠唤醒：0x331 长时间消失后重新出现，说明车辆刚休眠唤醒、车机 MCU
  // 重启并重读 DAS 配置。此时 P4 没断过电，上电补发窗口早已过期。重新开窗，
  // 让补发逻辑在车机读配置的头几百 ms 内提供 SELF_DRIVING 的 0x331。
  if (eapNrEnabled && eapNrFrameValid && eapNrStockMs != 0 &&
      (uint32_t)(now - eapNrStockMs) >= FEIFAN_EAP_NR_WAKE_GAP_MS) {
    eapNrArmedMs = now ? now : 1u;
    eapNrBurst = 0;
    eapNrLastReplayMs = 0;
    // 新的一轮「唤醒/重启后重读配置」，把挂过挡的标记清掉，否则停车休眠
    // 唤醒后不再补发，P 档热重启会在原地复发。
    eapNrDriveSeen = false;
    if (eapNrWakeRearms != UINT32_MAX) eapNrWakeRearms++;
  }
  eapNrStockMs = now;
  // 只缓存我们真正要用的形状：byte0 高 2 位保留、低 6 位强制 SELF_DRIVING。
  uint8_t patched[8] = {};
  const uint8_t n = dlc;
  for (uint8_t i = 0; i < n; i++) patched[i] = data[i];
  patched[0] = (uint8_t)((patched[0] & 0xC0U) | FEIFAN_EAP_NR_PATCHED_GRADE);
  bool changed = (eapNrFrameLen != n) || !eapNrFrameValid;
  for (uint8_t i = 0; i < n && !changed; i++)
    if (eapNrFrame[i] != patched[i]) changed = true;
  if (changed) {
    portENTER_CRITICAL(&eapNrMux);
    for (uint8_t i = 0; i < n; i++) eapNrFrame[i] = patched[i];
    eapNrFrameLen = n;
    eapNrFrameValid = true;
    portEXIT_CRITICAL(&eapNrMux);
    // 这里运行在 CAN B 的 RX 热路径上，绝不写 flash。NVS 落盘改由 Web 任务
    // 在 feifanEapNrConfigJson()（页面轮询）里完成；否则一次 NVS 擦写会卡住
    // CAN 任务几十毫秒，正好错过车机读 DAS 配置的窗口。
  }
}

// ── 周期性补发：由 CAN B 任务的 service 段调用 ─────────────────
static void feifanEapNrTick() {
  const uint32_t now = (uint32_t)millis();
  // 方案 A：只在补发真的有机会、且首帧还没成功发出时让灯光让路，
  // 最多 5 秒。门控不成立就不 hold，避免白禁用灯光功能。
  const bool eapReady = eapNrEnabled && eapNrRestorePrereq() && twaiReady && !canTxAdministrativeHold &&
      !canUsbPassive();
  // 跨核共享（CAN B 在 core 1 写、灯光在 core 0 读），用原子存取。
  __atomic_store_n(&eapNrPriorityHold,
      FEIFAN_EAP_NR_PRIORITY_HOLD && eapReady &&
          eapNrFirstReplayMs == 0 && eapNrArmedMs != 0 &&
          (uint32_t)(now - eapNrArmedMs) < FEIFAN_EAP_NR_PRIORITY_HOLD_MS,
      __ATOMIC_RELEASE);

  if (!eapNrEnabled) return;
  // Only the explicit Service-mode Restore prerequisite may arm replay.
  if (!eapNrRestorePrereq()) return;
  if (!twaiReady || canTxAdministrativeHold || canUsbPassive()) return;

  // 换挡让位（v3.29.3-sru3）：
  //   1) 驾驶员刚动过换挡杆（8 s 窗口）→ 立刻停，别和真实换挡请求抢总线。
  //   2) 本轮上电已经挂过非 P 档 → 车都在跑了，不需要再补 DAS 配置。
  // 两条都只影响「我们主动造帧」，不影响「跟随原厂 + 读改重发」那条路。
  if (eapNrDriveSeen) { eapNrDriveSkip++; return; }
  if (eapNrStalkMs && (uint32_t)(now - eapNrStalkMs) < FEIFAN_EAP_NR_STALK_YIELD_MS) {
    eapNrStalkYield++;
    return;
  }

  if (eapNrArmedMs == 0) eapNrArmedMs = now ? now : 1u;
  if ((uint32_t)(now - eapNrArmedMs) > FEIFAN_EAP_NR_WINDOW_MS) return;
  if (eapNrBurst >= FEIFAN_EAP_NR_MAX_FRAMES) return;
  if (!eapNrFrameValid) { eapNrReplaySkip++; return; }

  // 车自己在发 0x331 就让位：读改重发那条路已经覆盖，不要和真帧抢总线。
  if (eapNrStockMs && (uint32_t)(now - eapNrStockMs) < FEIFAN_EAP_NR_STOCK_FRESH_MS) {
    eapNrYielded++;
    return;
  }
  if (eapNrLastReplayMs && (uint32_t)(now - eapNrLastReplayMs) < FEIFAN_EAP_NR_PERIOD_MS)
    return;

  // 模型门控（对齐作者 rebootfix / v3.29.3）：Model Y L 不走 0x331 CHASSIS
  // 补发，避免语义未验证的 PARTY 路由。
  if (FEIFAN_EAP_NR_REBOOTFIX && activeProfileIsYl()) { eapNrReplaySkip++; return; }

  twai_message_t out = {};
  out.identifier = 0x331;
  out.extd = 0;
  out.rtr = 0;
  out.data_length_code = eapNrFrameLen;
  for (uint8_t i = 0; i < eapNrFrameLen; i++) out.data[i] = eapNrFrame[i];

  esp_err_t err;
  if (FEIFAN_EAP_NR_REBOOTFIX) {
    // 持锁一次完成「读 epoch → 判屏障 → 发送」，消除与灯光任务的两次拿锁竞争。
    if (!canTxBarrierMutex || xSemaphoreTake(canTxBarrierMutex, 0) != pdTRUE) {
      // 屏障锁正被灯光/AP/维护占用，本周期让位，下个 100 ms 周期自然重试。
      eapNrReplayBusy++;
      eapNrLastErr = (int16_t)ESP_ERR_TIMEOUT;
      return;
    }
    const uint32_t epoch = canTxBarrierState.epoch;  // 已持锁，不可再调 canTxEpochSnapshot()
    // 只要求 VH fresh：0x331 只在 CAN B 上发，且 YL 已在上面排除。旧版
    // 要求 PARTY 也 fresh，冷启动 CAN A 晚到时整个窗口的补发全被拒。
    const bool barrierFresh = canTxBarrierAllowsMaskedPure(
        canTxBarrierState, epoch, FEIFAN_EAP_NR_TX_MASK);
    if (!barrierFresh || !twaiReady) {
      eapNrGateReject++;
      err = ESP_ERR_INVALID_STATE;
    } else {
      err = p4CanSendB(&out, 0, P4_CAN_TX_SOURCE_TLSSC_ANTI_RESTART);
    }
    xSemaphoreGive(canTxBarrierMutex);
  } else {
    const uint32_t epoch = canTxEpochSnapshot();
    err = canTxTwaiTransmit(&out, epoch);
  }
  eapNrLastErr = (int16_t)err;
  if (err == ESP_ERR_TIMEOUT) {
    // TWAI TX 队列满（灯光/爆闪/AP 抢占）或屏障锁忙，本周期让位。
    // 不推进节流时间戳、不计入 burst，下一个 100 ms 周期自然重试。
    eapNrReplayBusy++;
    eapNrQueueBusy++;
    return;
  }
  eapNrLastReplayMs = now ? now : 1u;
  eapNrBurst++;
  // 只在真正发送成功时才记录首帧：否则屏障拒绝/队列失败也会让
  // 优先级让路窗口提前结束，违背「补发出来之前别的任务先别抢」。
  if (err == ESP_OK) {
    eapNrReplayOk++;
    if (eapNrFirstReplayMs == 0) eapNrFirstReplayMs = eapNrLastReplayMs;
  } else {
    eapNrReplayFail++;
  }
}

static String feifanEapNrConfigJson() {
  // 本函数只在 Web 任务里被调用：把 CAN RX 路径上缓存的新 0x331 落盘。
  // 绝不在 CAN 任务里写 flash —— 一次 NVS 擦写足以卡住 CAN 收发几十毫秒。
  eapNrPersistFrame();
  String j = "{";
  j += "\"enabled\":"; j += eapNrEnabled ? "true" : "false";
  j += ",\"prereq\":";  // 页面据此提示「还要开哪两个开关」
  j += eapNrRestorePrereq() ? "true" : "false";
  j += ",\"restore\":"; j += eapNrRestoreEnabled() ? "true" : "false";
  j += ",\"cacheValid\":"; j += eapNrFrameValid ? "true" : "false";
  j += ",\"cacheLen\":"; j += String((unsigned)eapNrFrameLen);
  j += ",\"cacheHex\":\"";
  if (eapNrFrameValid) {
    for (uint8_t i = 0; i < eapNrFrameLen; i++) {
      char b[3];
      snprintf(b, sizeof(b), "%02X", eapNrFrame[i]);
      j += b;
    }
  }
  j += "\",\"stockRx\":"; j += String((unsigned long)eapNrStockRx);
  j += ",\"stockMs\":"; j += String((unsigned long)eapNrStockMs);
  j += ",\"replayOk\":"; j += String((unsigned long)eapNrReplayOk);
  j += ",\"replayFail\":"; j += String((unsigned long)eapNrReplayFail);
  j += ",\"replayBusy\":"; j += String((unsigned long)eapNrReplayBusy);
  j += ",\"replaySkip\":"; j += String((unsigned long)eapNrReplaySkip);
  j += ",\"gateReject\":"; j += String((unsigned long)eapNrGateReject);
  j += ",\"queueBusy\":"; j += String((unsigned long)eapNrQueueBusy);
  j += ",\"yielded\":"; j += String((unsigned long)eapNrYielded);
  j += ",\"firstReplayMs\":"; j += String((unsigned long)eapNrFirstReplayMs);
  j += ",\"txMask\":"; j += String((unsigned)FEIFAN_EAP_NR_TX_MASK);
  j += ",\"priorityHold\":"; j += __atomic_load_n(&eapNrPriorityHold, __ATOMIC_ACQUIRE) ? "true" : "false";
  j += ",\"priorityHoldEnabled\":"; j += FEIFAN_EAP_NR_PRIORITY_HOLD ? "true" : "false";
  j += ",\"burst\":"; j += String((unsigned)eapNrBurst);
  j += ",\"wakeRearms\":"; j += String((unsigned long)eapNrWakeRearms);
  j += ",\"stalkCount\":"; j += String((unsigned long)eapNrStalkCount);
  j += ",\"stalkYield\":"; j += String((unsigned long)eapNrStalkYield);
  j += ",\"driveSkip\":"; j += String((unsigned long)eapNrDriveSkip);
  j += ",\"driveSeen\":"; j += eapNrDriveSeen ? "true" : "false";
  portENTER_CRITICAL(&serviceSettingsMux);
  const uint32_t restoreOk = chinaRestoreTxOk, restoreFail = chinaRestoreTxFail;
  portEXIT_CRITICAL(&serviceSettingsMux);
  j += ",\"restoreTxOk\":"; j += String((unsigned long)restoreOk);
  j += ",\"restoreTxFail\":"; j += String((unsigned long)restoreFail);
  j += ",\"lastMs\":"; j += String((unsigned long)eapNrLastReplayMs);
  j += ",\"lastErr\":"; j += String((int)eapNrLastErr);
  j += ",\"lastErrName\":\"";
  // 0x107 = ESP_ERR_TIMEOUT（锁忙，已单列 busy）；0x103 = INVALID_STATE；
  // 0x10B = ESP_FAIL。页面直接显示名字，不再只给一个截断的数字。
  switch ((uint16_t)eapNrLastErr) {
    case 0: j += "OK"; break;
    case 0x107: j += "TX-busy"; break;
    case 0x103: j += "gate-closed"; break;
    case 0x10B: j += "send-failed"; break;
    default: j += "other"; break;
  }
  j += "\",\"epoch\":\""; j += canTxEpochSnapshot() ? "live" : "boot";
  j += "\"}";
  return j;
}
static void eapNrTick() { feifanEapNrTick(); }
static void eapNrStatsAppend(JsonWriterArduino &jw) {
  jw.raw("eap", feifanEapNrConfigJson());
}

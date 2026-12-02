# P4CAN 固件 · 封禁重启修复

**Ban / TLSSC Restore Reboot Fix — P4-CAN Universal v3.35.3 firmware builds**

> 开启「封禁车辆」或「恢复 TLSSC」之后，车机不再频繁重启，也不用每次人工重启车机。
> 基于 P4-CAN Universal **v3.35.3** 源码重编，附带前后灯爆闪（App 一键触发），兼容 **P4CAN Companion** App。

[![Firmware](https://img.shields.io/badge/firmware-v3.35.3--eapnr2-blue)](../../releases)
[![Base](https://img.shields.io/badge/base-P4--CAN%20Universal%203.35.3-lightgrey)](https://github.com/06066060606060/P4can-universal-unlock)
[![App](https://img.shields.io/badge/app-P4CAN%20Companion%203.60%2B-green)](https://github.com/Kaiser-DMr/p4can-companion)
[![License](https://img.shields.io/badge/license-GPLv3-orange)](LICENSE)

---

## 目录

- [这是什么](#这是什么)
- [下载](#下载)
- [问题现象](#问题现象)
- [根因](#根因)
- [修复内容](#修复内容)
- [使用步骤](#使用步骤)
- [状态判读](#状态判读)
- [版本对照](#版本对照)
- [刷写](#刷写)
- [从源码编译](#从源码编译)
- [仓库结构](#仓库结构)
- [已知限制](#已知限制)
- [English](#english)

---

## 这是什么

本仓库只做一件事：**修掉 P4-CAN 固件开启封禁 / 恢复 TLSSC 后车机反复重启的问题**，并把成品 OTA 包、源码和说明集中放在这里，不再混在 App 仓库的 Release 里。

固件基线是上游 `06066060606060/P4can-universal-unlock` 的 **3.35.3**（目前最新公开源码），在此之上合并了两组改动：

1. **封禁 / TLSSC 恢复重启修复**（`eap_norestart.h`，代号 `eapnr2`）——本仓库的主题
2. **前大灯爆闪 + 后雾灯爆闪**（`headlight_strobe.h` / `rear_fog_strobe.h`），带 HTTP 接口，App 可一键触发

配套 App：**[P4CAN Companion](https://github.com/Kaiser-DMr/p4can-companion)**（3.60 起支持爆闪页面，3.69 起显示补发状态）。

---

## 下载

### 推荐：`eapnr2`（爆闪 + 封禁重启修复）

| 文件 | 芯片 | 语言 | 大小 | SHA-256（前 12 位） |
|---|---|---|---|---|
| [`P4CAN-v3.35.3-eapnr2-zh-OTA-REV3.X.bin`](firmware/P4CAN-v3.35.3-eapnr2-zh-OTA-REV3.X.bin) | P4 **v3.x** | 中文 | 1,571,184 | `338f7ad7e9c7` |
| [`P4CAN-v3.35.3-eapnr2-zh-OTA-REV1.X.bin`](firmware/P4CAN-v3.35.3-eapnr2-zh-OTA-REV1.X.bin) | P4 **v1.x** | 中文 | 1,569,440 | `5663635272dc` |
| [`P4CAN-v3.35.3-eapnr2-OTA-REV3.X.bin`](firmware/P4CAN-v3.35.3-eapnr2-OTA-REV3.X.bin) | P4 **v3.x** | English | 1,566,384 | `299f23ce6d19` |
| [`P4CAN-v3.35.3-eapnr2-OTA-REV1.X.bin`](firmware/P4CAN-v3.35.3-eapnr2-OTA-REV1.X.bin) | P4 **v1.x** | English | 1,566,440 | `a918859f0ae1` |

完整校验和见 [`firmware/SHA256SUMS.txt`](firmware/SHA256SUMS.txt)：

```bash
shasum -a 256 -c SHA256SUMS.txt
```

### 可选：`strobe-app`（只有爆闪，不含补发修复）

保留用于对照 / 回退。**不含** `eap_norestart.h`，封禁重启问题依旧存在。

| 文件 | 芯片 | 语言 | 大小 |
|---|---|---|---|
| [`P4CAN-v3.35.3-strobe-app-zh-OTA-REV3.X.bin`](firmware/P4CAN-v3.35.3-strobe-app-zh-OTA-REV3.X.bin) | P4 v3.x | 中文 | 1,568,496 |
| [`P4CAN-v3.35.3-strobe-app-zh-OTA-REV1.X.bin`](firmware/P4CAN-v3.35.3-strobe-app-zh-OTA-REV1.X.bin) | P4 v1.x | 中文 | 1,566,752 |
| [`P4CAN-v3.35.3-strobe-app-OTA-REV3.X.bin`](firmware/P4CAN-v3.35.3-strobe-app-OTA-REV3.X.bin) | P4 v3.x | English | 1,563,680 |
| [`P4CAN-v3.35.3-strobe-app-OTA-REV1.X.bin`](firmware/P4CAN-v3.35.3-strobe-app-OTA-REV1.X.bin) | P4 v1.x | English | 1,561,920 |

版本号：`v3.35.3-strobe1-eapnr2` / `-zh`（eapnr2），`v3.35.3-strobe1` / `-zh`（strobe-app）。

---

## 问题现象

- 在 App 里打开「封禁车辆」或「恢复红绿灯 / 停车标志辅助（TLSSC）」后，**车机没有生效**，必须人工重启车机
- 有时打开后**车机自己重启**，反复几次；开一下关一下更容易触发
- P4 设备本身跑得好好的，CAN 也没掉线，只是车机侧表现异常

## 根因

车机在**冷启动时只读一次** DAS 配置（CAN ID `0x331`）。固件原来的 `chinaRestoreEcho` 逻辑是「车端发 0x331 → 读改写 → 补发」，取决于时机：

1. 车机读配置那一刻总线上若没有改写过的 `0x331`，就锁存原厂「封禁」，必须人工重启车机再读一次。
2. 早期版本（`eapnr1`）的补发窗口在**运行中打开恢复**时也会立刻启动：60 秒内以 10 Hz 向已经唤醒的车机连续写 `0x331`。车机把持续变化的配置当成需要重载，反而触发重启。
3. `eapnr1` 关掉再打开会重新开窗，所以表现为「老是容易重启」。

## 修复内容

`source/*/eap_norestart.h`（代号 `eapnr2`）：

| # | 改动 | 效果 |
|---|---|---|
| 1 | `eapNrLoad()` 在上电时读取 `chinaRestoreEnabled`，记入 `eapNrBootEligible` | 只有「本次上电就已开启恢复」才有补发资格 |
| 2 | 运行中打开恢复**不补发** | 不会向已唤醒的车机连续写 `0x331`，不再诱发重启 |
| 3 | 窗口只开一次：60 s 或 600 帧后置 `eapNrWindowDone` | 切换开关不会重置窗口，不会无限重开 |
| 4 | 车端自己开始发 `0x331`（2 s 内新鲜）立即让位 | 回到正常的读-改-重发，不抢总线 |
| 5 | 新增状态字段 `bootEligible` / `windowDone` | App 维护模式可直接看到补发资格与窗口状态 |

补发失败原因也做了区分：`replayBusy`（让位给爆闪 / AP，不是故障）、`replayFail`、缓存为空等。

## 使用步骤

1. 刷入与芯片匹配的包（P4 **v3.x** → `REV3`，**v1.x** → `REV1`，不确定先试 REV3）
2. 确认版本号：`GET /api/system/stats` → `fwVersion = v3.35.3-strobe1-eapnr2` 或 `v3.35.3-strobe1-eapnr2-zh`
3. App → 系统 → 维护模式，打开「恢复红绿灯 / 停车标志辅助（TLSSC）」
4. **重启一次 P4 设备**（App 系统页「重启设备」），让 `bootEligible` 变 `true`
5. 车辆熄火 → 上电，让总线出现至少一帧车端 `0x331`
6. App → 维护模式 →「EAP 补发状态」应看到：
   - 本次上电可补发：**是**
   - 缓存：`1B…`
   - 补发 / 成功：数值增长
   - 补发窗口：进行中 → 已结束
7. 之后正常上电即可，不再需要人工重启车机

> 关键：第 4 步那次设备重启不能省。运行中打开恢复在本版本里**故意不补发**，这是修复的一部分，不是 bug。

## 状态判读

| 现象 | 含义 | 处理 |
|---|---|---|
| 本次上电可补发：**否** | 恢复是在设备上电后才打开的 | 重启一次 P4 设备 |
| 缓存为空 | 车辆还没发过 `0x331`，或恢复开关没开 | 先启动车辆，再开恢复 |
| 补发成功一直为 0 | 看 `replayFail` / `replayBusy` | `busy` 是让位给爆闪或 AP，正常 |
| 窗口已结束但车机仍重启 | 车机读配置时 P4 还没上线 | 让 P4 与车辆同时上电，或先给 P4 供电再启动车辆 |
| 刷完仍是旧版本号 | 选错了包或选到 `.merged.bin` | 重新选 `-OTA-REV*.X.bin` |

## 版本对照

| 版本 | 爆闪 | 补发修复 | 补发窗口行为 |
|---|---|---|---|
| 官方 3.35.3 | ✗ | ✗ | 无补发，靠车端回显 |
| 官方 3.35.8 | ✓（仅授权开关 + 拨杆） | 内置缓存补发 | 官方实现，无 HTTP 一键触发 |
| `strobe-app`（本仓库） | ✓ 一键 | ✗ | 无 |
| `eapnr1`（历史） | ✓ 一键 | 部分 | 运行中打开也开窗 → **易重启** |
| **`eapnr2`（本仓库推荐）** | ✓ 一键 | ✓ | 仅上电补发，窗口一次 |

本仓库固件基于 3.35.3，因此**不含** 3.35.6 / 3.35.8 的 Developer Test、网页语言切换、召唤版本、R79 驻车暂停等新功能。

## 刷写

- **App OTA（推荐）**：P4CAN Companion → 设置 → 固件升级 → 选择对应 `.bin`
  - 只接受 `.bin`，首字节 `0xE9`，大小 64 KB–8 MB
  - **不要选** `.merged.bin`（含分区表与 bootloader，App 会拒绝）
- **网页 OTA**：设备热点 `192.168.4.1` → 固件升级
- 首次刷 X179 线束后，到 **设置 → CAN GPIO** 确认 `BODY 4/5、CHASSIS 2/3、PARTY 26/27`

## 从源码编译

```bash
# 需要 Arduino CLI + esp32 core（ESP32-P4 支持版本）
arduino-cli compile \
  --fqbn "esp32:esp32:esp32p4:PartitionScheme=app3M_fat9M_16MB,PSRAM=enabled,USBMode=hwcdc,ChipVariant=postv3" \
  source/p4can-3353-zh-eapnr2

# REV1.X 用 ChipVariant=prev3
```

- 产物：`*.ino.bin` 即 OTA 包（约 1.5 MB）
- 中文版由官方 `zh-CN/dashboard_source.zh-CN.html` 重新生成 `index_html.h`，功能与英文版一致
- 两份源码差异仅：`.ino` 主文件名、`can_runtime.h`、`web_api.h`、`dashboard_source.html`、`index_html.h`

## 仓库结构

```
.
├── firmware/          # 8 个 OTA 包 + SHA256SUMS.txt
├── docs/
│   ├── 封禁重启修复-eapnr2.md      # 原理 / 用法 / 判读（详细版）
│   └── 3.35.3-App爆闪固件.md       # 爆闪接口与 App 字段对照
├── source/
│   ├── p4can-3353-zh-eapnr2/      # 中文 · 爆闪 + eapnr2（对应 -zh 包）
│   └── p4can-3353-en-eapnr2/      # 英文 · 爆闪 + eapnr2（对应英文包）
├── NOTICE.md          # 上游与第三方声明
└── LICENSE            # GPL v3.0
```

## 已知限制

- 基于 3.35.3，没有 3.35.6+ 的新功能；3.35.8 源码未公开，无法在其上补 HTTP 爆闪接口
- 补发依赖「设备上电时恢复已开启」这一前提；如果车机比 P4 更早读配置，仍可能失败（时序限制，非逻辑问题）
- 未做实车长时间验证：补发窗口、爆闪触发/停止建议在驻车或封闭场地先测
- 只在驻车 / 封闭场地切换恢复开关，不要在行驶中操作

## 免责声明

本项目与 Tesla, Inc. 无任何关联，未获其认可或支持。修改车辆 CAN 总线配置可能违反当地法规、影响车辆质保甚至造成安全风险。**一切后果由使用者自行承担**，仅在封闭场地 / 个人车辆上用于研究与学习。

## 许可

GPL v3.0，见 [LICENSE](LICENSE)。上游：[06066060606060/P4can-universal-unlock](https://github.com/06066060606060/P4can-universal-unlock)。

---

# English

**P4CAN Firmware — Ban / TLSSC Restore Reboot Fix**

Firmware builds for **P4-CAN Universal v3.35.3** (ESP32-P4) that stop the head unit from rebooting when "Ban vehicle" or "Restore TLSSC" is enabled, plus front headlight and rear fog strobe controllable from the **P4CAN Companion** app.

### The problem

The head unit reads the DAS configuration (`0x331`) **once at cold boot**. If no rewritten `0x331` is on the bus at that moment, it latches the factory "banned" state and needs a manual reboot. Early `eapnr1` builds opened a replay window whenever the restore toggle was flipped at runtime — 10 Hz of `0x331` writes for 60 s into an already-awake head unit made it reload its config and reboot.

### The fix (`eapnr2`)

1. Replay eligibility is captured **at power-on** (`eapNrBootEligible = chinaRestoreEnabled`).
2. Toggling restore while running does **not** replay — reboot the P4 once if you enabled it late.
3. The window opens **once**: closed after 60 s or 600 frames (`eapNrWindowDone`); toggling does not reopen it.
4. Yields immediately when the car itself sends fresh `0x331` (< 2 s).
5. New status fields `bootEligible` / `windowDone` are exposed to the app.

### Quick start

1. Flash the matching package — P4 **v3.x** → `REV3`, **v1.x** → `REV1` (try REV3 if unsure).
2. Check `GET /api/system/stats` → `fwVersion` is `v3.35.3-strobe1-eapnr2[-zh]`.
3. App → System → Service Mode → enable TLSSC restore.
4. **Reboot the P4 once** so `bootEligible` becomes true.
5. Cycle the vehicle ignition so at least one `0x331` frame appears.
6. Watch Service Mode: replayable = yes, cache `1B…`, replay/success counters increasing, window running → finished.
7. From then on, normal power-up works without touching the head unit.

### Version matrix

| Build | Strobe (one-tap) | Replay fix | Window behavior |
|---|---|---|---|
| Upstream 3.35.3 | ✗ | ✗ | none |
| Upstream 3.35.8 | ✓ (toggle + stalk only) | built-in | official, no HTTP trigger |
| `strobe-app` | ✓ | ✗ | none |
| `eapnr1` | ✓ | partial | opens at runtime → reboots |
| **`eapnr2`** | ✓ | ✓ | boot-only, single window |

### Flashing notes

- Use the app's OTA screen or the device web UI; `.bin` only, first byte `0xE9`, 64 KB–8 MB.
- Never flash `*.merged.bin` — it contains the partition table and bootloader.
- After flashing an X179 harness, verify **Settings → CAN GPIO**: `BODY 4/5`, `CHASSIS 2/3`, `PARTY 26/27`.

### Build

```bash
arduino-cli compile \
  --fqbn "esp32:esp32:esp32p4:PartitionScheme=app3M_fat9M_16MB,PSRAM=enabled,USBMode=hwcdc,ChipVariant=postv3" \
  source/p4can-3353-en-eapnr2
```

Use `ChipVariant=prev3` for REV1.X boards.

### Disclaimer

Not affiliated with, endorsed by, or sponsored by Tesla, Inc. Modifying CAN bus configuration may violate local regulations, void warranties or create safety risks. Use at your own risk, on private property, for research and learning only.

### License

GPL v3.0 — see [LICENSE](LICENSE). Based on [06066060606060/P4can-universal-unlock](https://github.com/06066060606060/P4can-universal-unlock).

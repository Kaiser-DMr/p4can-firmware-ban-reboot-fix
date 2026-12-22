# P4CAN 固件 · 封禁重启修复

**Ban / TLSSC Restore Reboot Fix — P4-CAN Universal v3.35.3 firmware builds**

> 开启「封禁车辆」或「恢复 TLSSC」之后，车机不再频繁重启，也不用每次人工重启车机。
> 基于 P4-CAN Universal **v3.35.3** 源码重编，附带前后灯爆闪（App 一键触发），兼容 **P4CAN Companion** App。

[![Firmware](https://img.shields.io/badge/firmware-v3.35.3--eapnr7--batt2--sru1--all-blue)](../../releases)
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

1. **封禁 / TLSSC 恢复重启修复**（`eap_norestart.h`，代号 `eapnr7`）——本仓库的主题，见 [`docs/免重启-根因与修复-eapnr5.md`](docs/免重启-根因与修复-eapnr5.md)
2. **前大灯爆闪 + 后雾灯爆闪**（`headlight_strobe.h` / `rear_fog_strobe.h`），带 HTTP 接口，App 可一键触发；**无拨杆车型**用合成 0x249 帧，并支持「连按远光灯 3 下开始 / 按住约 0.5 s 退出」，见 [`docs/无拨杆车型远光爆闪-eapnr6.md`](docs/无拨杆车型远光爆闪-eapnr6.md)、[`docs/无杆车型爆闪手势-eapnr7.md`](docs/无杆车型爆闪手势-eapnr7.md)
3. **电池电量与健康度**（`battery_pure.h` / `battery_runtime.h`，代号 `batt2`），只读，见 [`docs/电池电量与健康度.md`](docs/电池电量与健康度.md)

T2CAN（LilyGO T-2Can）另有一版：上游 3.30.3 + 电池电量与健康度（不含爆闪与补发修复）。

配套 App：**[P4CAN Companion](https://github.com/Kaiser-DMr/p4can-companion)**（3.60 起支持爆闪页面，3.69 起显示补发状态）。

---

## 下载

### 最新：`v3.39.0-eapnr7-batt2-sru1-all`（上游 v3.39.0 基线 · 多语言单包 · 移植全部自研功能）

以上游 `P4can-universal-unlock` **v3.39.0 Prerealease** 为基线，重做全部自研功能移植：上游又自带新版 EAP 免重启引擎、
新版灯光模块（无拨杆远光按钮 / 后雾灯双击左滚轮 / 可调频率时长）、SmartShift v6、座椅控制、开门双闪、R79 Hardcore / Summon Test、
DCAS 限速偏移、三语界面（EN / zh-CN / zh-TW）等；本仓库再叠加电池 SOC/健康度、胎压、芯片温度接口、Wi-Fi 中继/电源、
功能开关（模块总开关）、重启记录/启动诊断、SRU 强化与 Service Mode 兼容字段。详见
[`docs/固件-v3.39.0-移植说明.md`](docs/固件-v3.39.0-移植说明.md)。

| 文件 | 芯片 | 语言 | 大小 | SHA-256（前 12 位） |
|---|---|---|---|---|
| [`P4CAN-v3.39.0-eapnr7-batt2-sru1-all-OTA-REV3.X.bin`](firmware/P4CAN-v3.39.0-eapnr7-batt2-sru1-all-OTA-REV3.X.bin) | P4 **v3.x** | EN / 中文 / 繁體 | 1,890,464 | `f650d02a6d6b` |
| [`P4CAN-v3.39.0-eapnr7-batt2-sru1-all-OTA-REV1.X.bin`](firmware/P4CAN-v3.39.0-eapnr7-batt2-sru1-all-OTA-REV1.X.bin) | P4 **v1.x** | EN / 中文 / 繁體 | 1,888,736 | `deb6f61399b0` |

> 多语言已合入同一包，不再分 zh / en 两个文件；旧 `v3.35.3` 各包保留在下方用于回滚。

### 上一版（回滚）：P4：`eapnr7-batt2-sru1-all`（v3.35.3）（重启修复 + 无拨杆爆闪 + 电池 + 无限距离召唤 + 完整 SmartShift / 胎压 / 芯片温度 / Wi-Fi 中继与电源 / 模块总开关 / 重启记录）

| 文件 | 芯片 | 语言 | 大小 | SHA-256（前 12 位） |
|---|---|---|---|---|
| [`P4CAN-v3.35.3-eapnr7-batt2-sru1-all-zh-OTA-REV3.X.bin`](firmware/P4CAN-v3.35.3-eapnr7-batt2-sru1-all-zh-OTA-REV3.X.bin) | P4 **v3.x** | 中文 | 1,621,376 | `9b94ea4043c8` |
| [`P4CAN-v3.35.3-eapnr7-batt2-sru1-all-zh-OTA-REV1.X.bin`](firmware/P4CAN-v3.35.3-eapnr7-batt2-sru1-all-zh-OTA-REV1.X.bin) | P4 **v1.x** | 中文 | 1,619,648 | `fa292fd53090` |
| [`P4CAN-v3.35.3-eapnr7-batt2-sru1-all-OTA-REV3.X.bin`](firmware/P4CAN-v3.35.3-eapnr7-batt2-sru1-all-OTA-REV3.X.bin) | P4 **v3.x** | English | 1,616,288 | `2bb0d85f2ee3` |
| [`P4CAN-v3.35.3-eapnr7-batt2-sru1-all-OTA-REV1.X.bin`](firmware/P4CAN-v3.35.3-eapnr7-batt2-sru1-all-OTA-REV1.X.bin) | P4 **v1.x** | English | 1,614,560 | `c81d10a54254` |

上一版 `eapnr7-batt2-sru1`（只有 SRU，无后续 6 项）与 `eapnr7-batt2` 仍保留在同目录，回滚时用。

### 仅回滚：`eapnr4-batt2`（**不含 eapnr5 重启修复**）

> ⚠️ 这个包停在 eapnr5 之前：车端一发 `0x331` 窗口就永久关闭，也不会重开，**挂 P 档仍可能反复黑屏重启**。
> 只保留作回滚用（[`releases/fw-eapnr4`](../../releases/tag/fw-eapnr4)）；验证/日常使用请刷上面的 `eapnr7-batt2`。

| 文件 | 芯片 | 语言 | 大小 | SHA-256（前 12 位） |
|---|---|---|---|---|
| [`P4CAN-v3.35.3-eapnr4-batt2-zh-OTA-REV3.X.bin`](firmware/P4CAN-v3.35.3-eapnr4-batt2-zh-OTA-REV3.X.bin) | P4 **v3.x** | 中文 | 1,576,864 | `fd78f364979a` |
| [`P4CAN-v3.35.3-eapnr4-batt2-zh-OTA-REV1.X.bin`](firmware/P4CAN-v3.35.3-eapnr4-batt2-zh-OTA-REV1.X.bin) | P4 **v1.x** | 中文 | 1,575,120 | `f41149d0b97c` |
| [`P4CAN-v3.35.3-eapnr4-batt2-OTA-REV3.X.bin`](firmware/P4CAN-v3.35.3-eapnr4-batt2-OTA-REV3.X.bin) | P4 **v3.x** | English | 1,572,064 | `ea8b5ee49d54` |
| [`P4CAN-v3.35.3-eapnr4-batt2-OTA-REV1.X.bin`](firmware/P4CAN-v3.35.3-eapnr4-batt2-OTA-REV1.X.bin) | P4 **v1.x** | English | 1,570,320 | `7284f96501e6` |

### T2CAN：`3.30.3-batt2`（上游 3.30.3 + 电池电量 / 健康度）

| 文件 | 硬件 | 语言 | 大小 | SHA-256（前 12 位） |
|---|---|---|---|---|
| [`T2CAN-v3.30.3-batt2-zh-OTA.bin`](firmware/T2CAN-v3.30.3-batt2-zh-OTA.bin) | LilyGO T-2Can（ESP32-S3） | 中文 | 1,590,304 | `3b2eedf4adf9` |
| [`T2CAN-v3.30.3-batt2-OTA.bin`](firmware/T2CAN-v3.30.3-batt2-OTA.bin) | LilyGO T-2Can（ESP32-S3） | English | 1,586,032 | `99c6ddfb252f` |

T2 包不含爆闪与 0x331 补发修复（T2 上游没有这些模块）。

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

版本号：`v3.35.3-strobe1-eapnr4-batt2` / `-zh`（P4），`v3.30.3-batt2` / `-zh`（T2CAN），`v3.35.3-strobe1` / `-zh`（strobe-app）。

---

## 问题现象

- 在 App 里打开「封禁车辆」或「恢复红绿灯 / 停车标志辅助（TLSSC）」后，**车机没有生效**，必须人工重启车机
- 有时打开后**车机自己重启**，反复几次；开一下关一下更容易触发
- P4 设备本身跑得好好的，CAN 也没掉线，只是车机侧表现异常

## 根因

车机在**自己启动时只读一次** DAS 配置（CAN ID `0x331`，6 字节）。固件原来的 `chinaRestoreEcho` 是「车端发 0x331 → 读改写 → 补发」：车机读配置那一刻总线上若没有改写过的帧，就锁存封禁，必须人工重启车机。

之前的补发版本又引入了新的重启原因：

| 版本 | 问题 |
|---|---|
| eapnr1 | 运行中打开恢复就开窗，向已唤醒的车机 10 Hz 连写 60 s；开关一次重开一次 |
| eapnr2 | 补发帧按 **8 字节**发（原车 6 字节）；P4 上电不管车是否休眠都连发 60 s；P4 软件重启 / OTA 也开窗；P4 常电时之后的车辆唤醒都不补；原车帧间隔 > 2 s 时交替注入 |

## 修复内容（eapnr3）

补发只在「**车辆刚从休眠或断电醒来**」时进行，默认开启，不需要任何开关或手动重启设备：

| # | 规则 |
|---|---|
| 1 | 开窗：CHASSIS 总线安静 ≥ 10 s 后出现第一帧报文；P4 断电上电视为刚经历过安静 |
| 2 | 不开窗：P4 软件重启、OTA、看门狗、运行中切换开关、唤醒第一批报文已有车端 0x331 |
| 3 | 结束：看到车端 0x331 / 60 s / 600 帧 / 总线再次安静 1 s / 关闭开关，任一即停 |
| 4 | 帧格式固定 6 字节，只缓存 CHASSIS 总线上的 0x331 |
| 5 | 缓存写 NVS 放到 `loop()`，不阻塞 CAN 任务；启动时删除 eapnr1/2 的 8 字节旧缓存 |

详细说明见 [`docs/封禁重启修复-eapnr3.md`](docs/封禁重启修复-eapnr3.md)。

### eapnr5 追加（当前 eapnr7 包含）

eapnr4 及以前「车端一发 `0x331` 就永久关窗」，同一上电周期里车机再重启就没有补发，是挂 P 档反复重启的根因。eapnr5 改为：

| # | 规则 |
|---|---|
| 1 | 车端发 `0x331` 只**让位**（`stockHold=true`、`stockYield++`），窗口保持开启 |
| 2 | `0x331` 静默 ≥ 6 s 才恢复补发（`EAP_NR_STOCK_QUIET_MS`），不再与真帧交替 |
| 3 | 窗口结束后，总线仍活（1 s 内有报文）且 `0x331` 静默 ≥ 6 s → 有界重开窗口（`armReason=rearm`，每上电周期最多 3 次） |
| 4 | 诊断新增 `windows` / `stockHold` / `stockYield`，`version` 升到 `4` |

完整分析见 [`docs/免重启-根因与修复-eapnr5.md`](docs/免重启-根因与修复-eapnr5.md)。**仍未有实车长时间验证**，目前是主机测试通过。

### sru1 追加：无限距离召唤（当前推荐包包含）

`summon_range_unlock.h`（对齐 baicyber/P4can-No-Reboot 的「无限距离召唤」）：把 CHASSIS 上原厂 `0x3DB`
（车认为的手机坐标）的 lat/lon（bits 0..56）换成 `0x309`（车自己的 GPS）；收到原厂 `0x3DB` 立即改发一帧，
并每 100 ms 补发一帧（10 Hz）。`byte7` 的精度位保留原厂值、`0x3DC` 目标点不动。

- 只在「5 s 内见过原厂 `0x3DB`」且「车坐标 5 s 内更新过且有效」时发送；`0x3DC` 只用于显示目标距离；
  自己发出去被控制器收回的帧按「内容 + 250 ms」识别并丢弃
- 开关存 NVS（`sru/on`），默认关，断电保持；接口 `GET /api/sru/stats`、`POST /api/sru/config?enabled=1|0`
- 只在 CAN B = CHASSIS 的布线（标准 3 / Y）生效；Model Y L `supported=false`
- App **3.87** 起「功能 → 驾驶 → 无限距离召唤」在主线固件上可用（探测 `/api/sru/stats`）
- 顺手修了 `eapNrTick()` 在持锁状态下取 epoch 恒为 0、导致窗口补发一帧都发不出去的问题

详见 [`docs/无限距离召唤-sru.md`](docs/无限距离召唤-sru.md)。**未实车验证**，首次使用请驻车、全程看着车。

### sru1-all 追加（当前推荐包包含）

在 sru1 之上按 baicyber/P4can-No-Reboot 的接口补齐 6 项，App **3.89 (114)** 对应页面直接可用：

- 固件网页新增「后雾灯爆闪」「无限距离召唤」「功能开关」面板（开关 / 触发方式 / 实时状态）；后雾灯爆闪默认触发方式为**双击左滚轮**（0x3C2 page1 左滚轮按压位 ×2），可切到**手动**（仅 App / 网页按钮）；`/api/rear-fog-strobe/config?trigger=0|1` 存 NVS（0=双击左滚轮，1=手动）。

| 功能 | 接口 | 说明 |
|---|---|---|
| 完整 SmartShift | `/api/smartshift/stats`、`/update` | 配置格式 v5：`brakeBypass`、`shiftLimit`、滚轮换挡（`scrollEnabled/scrollBrakeAuth/scrollLP..RN`，解码 `0x3C2` page1 的滚轮计数与按压）、`pressParkMode`（右滚轮单击/长按 0.6 s 挂 P）、V22 动态泊车阈值 `parkSideThresholdCm/parkRearDeltaCm` |
| 胎压（只读） | `GET /api/feifan/gauge` | 解码 `0x31F` / `0x219`，四轮 bar/temp + 标定胎压 |
| 芯片温度 | `GET /api/system/chip-temp` | ESP32-P4 内置温度传感器 |
| Wi-Fi 中继 + 电源策略 | `/api/wifi/uplink`、`/api/wifi/power` | AP+STA+NAPT 中继；30 s 可撤销关射频、上电自动恢复、无人连接自动休眠 |
| 模块总开关 | `/api/system/module-switch` | 停用后不发任何车控帧（需 P 档），诊断/只读照常 |
| 重启记录 / 启动诊断 | `/api/system/reboot-record`、`/api/system/boot-diagnostics` | 启动计数、最近 8 次复位历史（NVS）、最近 3 分钟每秒 CAN/挡位采样（RAM，分页） |

详见 [`docs/固件扩展-sru1-all.md`](docs/固件扩展-sru1-all.md)。**新增 6 项未实车验证；Wi-Fi 中继/电源仅编译通过（未在带 C6 的板子上跑过）。**

## 使用步骤

1. 刷入与芯片匹配的包（P4 **v3.x** → `REV3`，**v1.x** → `REV1`，不确定先试 REV3）
2. 确认版本号：`GET /api/system/stats` → `fwVersion = v3.35.3-strobe1-eapnr7-batt2` 或 `-batt2-zh`
3. App 或网页（设置 → 服务模式）打开「恢复 TLSSC」
4. 正常用车。车辆第一次发出 0x331 后 P4 自动建立缓存，之后每次车辆唤醒自动补发

> 从 eapnr2 升级：旧缓存长度错误会被删除，升级后第一次唤醒不会补发，下一次开始生效。

## 状态判读

`GET /api/service-mode/stats` → `eapNr`（App 维护模式「EAP 补发状态」）：

| 字段 | 正常值 |
|---|---|
| `version` | `4`（eapnr5 起；旧包 eapnr4 为 3） |
| `cacheLen` / `cacheHex` | `6` / 以 `1B` 开头 |
| `armReason` | `wake` 或 `poweron`（本轮开过窗），`none` 表示车一直醒着 |
| `endReason` | 通常为 `stock`（车端 0x331 已接管） |
| `burst` / `replayOk` | 一次唤醒几帧到几十帧 |

| 现象 | 处理 |
|---|---|
| `cacheValid=false` | 刚升级或恢复没开，等车端发一次 0x331 |
| `endReason=timeout` 且车机仍封禁 | 车机在窗口内没读配置，把 `burst`、`stockRx`、`resetReason` 发来 |
| 车机仍重启 | 记录 `armReason`、`endReason`、`burst`；补发未开窗时可排除补发，查其他注入功能 |
| 刷完仍是旧版本号 | 选错包或选到 `.merged.bin` |

## 版本对照

| 版本 | 爆闪 | 补发修复 | 补发窗口行为 |
|---|---|---|---|
| 官方 3.35.3 | ✗ | ✗ | 无补发，靠车端回显 |
| 官方 3.35.8 | ✓（仅授权开关 + 拨杆） | 内置缓存补发 | 官方实现，无 HTTP 一键触发 |
| `strobe-app`（本仓库） | ✓ 一键 | ✗ | 无 |
| `eapnr1`（历史） | ✓ 一键 | 部分 | 运行中打开也开窗 → **易重启** |
| `eapnr2`（已撤下） | ✓ 一键 | 部分 | 8 字节帧、P4 上电即发、常电不补 |
| `eapnr3` | ✓ 一键 | ✓ | 每次车辆唤醒补发，车端接管即停 |
| `eapnr3-batt2` | ✓ 一键 | ✓ | 同 eapnr3，另加电池电量 / 健康度 |
| `eapnr4-batt2`（仅回滚） | ✓ 一键 | 旧逻辑 | 同 eapnr3；Model Y L 不改写不补发，车端已是恢复值时不重复发。**不含 eapnr5 修复，挂 P 档仍会反复重启** |
| `eapnr5`（仅源码） | ✓ 一键 | ✓✓ | 车端 `0x331` 只让位不结束窗口；静默 6 s 才恢复补发；窗口结束后有界重开（≤3 次） |
| `eapnr6`（仅源码） | ✓ 一键 | ✓✓ | eapnr5 + 无拨杆车型合成 0x249 帧爆闪 |
| `eapnr7-batt2`（上一版） | ✓ 一键 | ✓✓ | eapnr5 + 无拨杆合成帧 + 「连按远光 3 下开始 / 按住退出」+ 电池电量 / 健康度 |
| `eapnr7-batt2-sru1` | ✓ 一键 | ✓✓ | eapnr7 + 无限距离召唤：0x3DB 手机坐标改用 0x309 车坐标 + 10 Hz 心跳 |
| **`eapnr7-batt2-sru1-all`（当前推荐）** | ✓ 一键 | ✓✓ | sru1 + 完整 SmartShift（滚轮换挡/右滚轮挂 P/跳过刹车/多次换挡/V22 泊车阈值）+ 胎压 + 芯片温度 + Wi-Fi 中继/电源 + 模块总开关 + 重启记录 |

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
# Arduino CLI 要求 .ino 文件名与所在目录同名：先把源码目录复制成 P4-CAN-Universal-v3.35.3-zh 再编译
arduino-cli compile \
  --fqbn "esp32:esp32:esp32p4:PartitionScheme=app3M_fat9M_16MB,PSRAM=enabled,USBMode=hwcdc,CDCOnBoot=cdc,ChipVariant=postv3" \
  P4-CAN-Universal-v3.35.3-zh

# REV1.X 用 ChipVariant=prev3
```

- 产物：`*.ino.bin` 即 OTA 包（约 1.5 MB）
- 中文版由官方 `zh-CN/dashboard_source.zh-CN.html` 重新生成 `index_html.h`，功能与英文版一致
- 两份源码差异仅：`.ino` 主文件名、`can_runtime.h`、`web_api.h`、`dashboard_source.html`、`index_html.h`

## 仓库结构

```
.
├── firmware/          # P4 16 个 + T2CAN 2 个 OTA 包 + SHA256SUMS.txt
├── docs/
│   ├── 电池电量与健康度.md         # 信号、异常处理、接口、验证
│   ├── t2can-3.30.3-battery.patch  # T2CAN 相对上游的完整差异
│   ├── 封禁重启修复-eapnr4.md      # eapnr4 改动、新字段、重启排查顺序
│   ├── 封禁重启修复-eapnr3.md      # 复查结论 / 规则 / 字段 / 判读
│   ├── 封禁重启修复-eapnr2.md      # 上一版说明（历史）
│   ├── 无限距离召唤-sru.md          # SRU 原理、行为、接口、判读
│   ├── 固件扩展-sru1-all.md          # 完整 SmartShift / 胎压 / 温度 / Wi-Fi / 模块开关 / 重启记录
│   └── 3.35.3-App爆闪固件.md       # 爆闪接口与 App 字段对照
├── source/
│   ├── p4can-3353-zh-eapnr4/       # P4 中文源码 = eapnr7 + sru1（目录名沿用 eapnr4；summon_range_unlock.h）
│   ├── p4can-3353-en-eapnr4/       # P4 英文源码 = eapnr7 + sru1（目录名沿用 eapnr4）
│   └── t2can-3303-batt2/          # T2CAN 上游 3.30.3 + 电池
├── tests/eap_norestart_host_test.cpp  # 补发状态机主机测试（30 项，含 eapnr5 让位 / 重开窗）
├── tests/sru_host_test.cpp            # 无限距离召唤主机测试（45 项）
├── tests/extras_host_test.cpp         # 胎压解码 / SmartShift v5 配置 / 滚轮输入主机测试
├── NOTICE.md          # 上游与第三方声明
└── LICENSE            # GPL v3.0
```

## 已知限制

- 基于 3.35.3，没有 3.35.6+ 的新功能；3.35.8 源码未公开，无法在其上补 HTTP 爆闪接口
- 如果车机比 P4 更早读配置（P4 供电晚于车机），任何软件补发都来不及，属于时序限制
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

`batt2` adds read-only battery state of charge and state of health (`GET /api/battery/stats`, plus `slow.battery` in the home snapshot) on both P4 (`v3.35.3-strobe1-eapnr7-batt2`) and T2CAN (`v3.30.3-batt2`). See [`docs/电池电量与健康度.md`](docs/电池电量与健康度.md) for signals, failure states and validation.

### The problem

The head unit reads the DAS configuration (`0x331`, 6 bytes) **once at its own boot**. If no rewritten `0x331` is on the bus at that moment, it latches the banned state. Earlier replay builds added new reboot causes: `eapnr1` replayed whenever restore was toggled at runtime; `eapnr2` replayed **8-byte** frames, started on any P4 boot even with the vehicle asleep or already awake (software reboot / OTA), never replayed on later vehicle wake-ups when the P4 stays powered, and could interleave with stock frames.

### The fix (`eapnr3`)

Replay only when the **vehicle has just woken up**, enabled by default:

1. Arm when CHASSIS has been silent for ≥ 10 s and the first frame appears; a P4 power-on counts as silence.
2. Never arm on P4 software reset, OTA, watchdog, a runtime toggle, or when stock `0x331` is already in the first burst.
3. Stop on stock `0x331`, 60 s, 600 frames, 1 s of renewed silence, or when disabled.
4. Fixed 6-byte frames; only CHASSIS `0x331` is cached. NVS writes moved to `loop()`; the legacy 8-byte cache is erased.

### eapnr5 (included in eapnr7)

Up to eapnr4, the first stock `0x331` permanently closed the window, so a second head-unit restart in the same power cycle got no replay — the cause of repeated reboots in Park. eapnr5 changes this:

- Stock `0x331` only makes the replay **yield** (`stockHold=true`, `stockYield++`); the window stays open.
- Replay resumes only after `0x331` has been silent for 6 s (`EAP_NR_STOCK_QUIET_MS`), so it never interleaves with real frames.
- After a window closes, if the bus is still alive (a frame within 1 s) and `0x331` has been silent for 6 s, the window is reopened (`armReason=rearm`), at most 3 windows per power cycle.
- Diagnostics add `windows` / `stockHold` / `stockYield`; `version` is now `4`.

### sru1 (included in the recommended build)

Unlimited Summon (`summon_range_unlock.h`, behaviour matched to baicyber/P4can-No-Reboot):
the phone coordinates in the stock CHASSIS `0x3DB` (bits 0..56) are replaced with the car's own position from `0x309`;
the rewritten frame is sent as soon as a stock `0x3DB` arrives and re-sent every 100 ms (10 Hz). `byte7` keeps the stock
accuracy bits and `0x3DC` is untouched. Only sends while a stock `0x3DB` was seen within 5 s and the car position is fresh
and valid; self-echoes of our own frames (same bytes, ≤250 ms) are dropped. Switch is stored in NVS (`sru/on`), default off:
`GET /api/sru/stats`, `POST /api/sru/config?enabled=1|0`. Only on standard 3/Y wiring (CAN B = CHASSIS); YL reports
`supported=false`. App 3.87+ exposes it under Features → Driving → Unlimited Summon. **Not validated on a car.**

### sru1-all (included in the recommended build)

On top of sru1, six baicyber-compatible additions (App 3.89+ pages work unchanged): full SmartShift config v5
(`brakeBypass`, `shiftLimit`, scroll-wheel shifting from `0x3C2` page 1 ticks/press with `scrollEnabled/scrollBrakeAuth/scrollLP..RN`,
`pressParkMode` click/hold → P, V22 park thresholds `parkSideThresholdCm/parkRearDeltaCm`, 50×20 ms P bursts);
read-only tyre pressure (`/api/feifan/gauge`, decodes `0x31F` and `0x219`); ESP32-P4 chip temperature
(`/api/system/chip-temp`); Wi-Fi relay AP+STA+NAPT and power policy (`/api/wifi/uplink`, `/api/wifi/power`, 30 s
cancellable radio-off, restore on power-up, sleep when nobody connects); module switch (`/api/system/module-switch`,
no vehicle-control TX when disabled, Park required); reboot record / boot diagnostics (`/api/system/reboot-record`,
`/api/system/boot-diagnostics`). **New six items not validated on a car; Wi-Fi relay/power only compile-tested (no C6 board).**
The firmware web dashboard also has **Rear Fog Strobe** (default: double-press left scroll wheel; manual optional; `/api/rear-fog-strobe/config?trigger=0|1`), **Unlimited Summon** and **Feature Switch** (module master switch, `/api/system/module-switch`) panels with live status.
See [`docs/固件扩展-sru1-all.md`](docs/固件扩展-sru1-all.md).

**`eapnr4-batt2` does not include these changes — keep it for rollback only.** None of this has been validated on a car over a long period; only host tests pass so far.

### Quick start

1. Flash the matching package — P4 **v3.x** → `REV3`, **v1.x** → `REV1`.
2. Check `fwVersion` is `v3.35.3-strobe1-eapnr7-batt2-sru1-all[-zh]`.
3. Enable TLSSC restore in the app or the web UI (Settings → Service Mode).
4. Drive normally. After the first stock `0x331` the cache is built; every later wake-up replays automatically. No P4 reboot needed.

### Version matrix

| Build | Strobe (one-tap) | Replay fix | Window behavior |
|---|---|---|---|
| Upstream 3.35.3 | ✗ | ✗ | none |
| Upstream 3.35.8 | ✓ (toggle + stalk only) | built-in | official, no HTTP trigger |
| `strobe-app` | ✓ | ✗ | none |
| `eapnr1` | ✓ | partial | opens at runtime → reboots |
| `eapnr2` (withdrawn) | ✓ | partial | 8-byte frame, fires on any P4 boot |
| `eapnr3` | ✓ | ✓ | per vehicle wake-up, yields to stock |
| `eapnr3-batt2` | ✓ | ✓ | eapnr3 + battery SOC / SOH |
| `eapnr4-batt2` (rollback only) | ✓ | old logic | eapnr3 + Model Y L changes. **No eapnr5 fix: repeated reboots in Park can still happen** |
| `eapnr5` (source only) | ✓ | ✓✓ | yield instead of ending on stock 0x331; resume after 6 s quiet; bounded re-arm (≤3) |
| `eapnr6` (source only) | ✓ | ✓✓ | eapnr5 + synthetic 0x249 frames for stalkless strobe |
| `eapnr7-batt2` (previous) | ✓ | ✓✓ | eapnr5 + synthetic frames + triple high-beam press to start / hold to stop + battery SOC / SOH |
| `eapnr7-batt2-sru1` | ✓ | ✓✓ | eapnr7 + Unlimited Summon: rewrite 0x3DB phone position from 0x309 + 10 Hz heartbeat |
| **`eapnr7-batt2-sru1-all` (recommended)** | ✓ | ✓✓ | sru1 + full SmartShift (scroll shift, press→P, brake bypass, multi-shift, V22 park thresholds) + TPMS + chip temp + Wi-Fi relay/power + module switch + reboot record |

### Flashing notes

- Use the app's OTA screen or the device web UI; `.bin` only, first byte `0xE9`, 64 KB–8 MB.
- Never flash `*.merged.bin` — it contains the partition table and bootloader.
- After flashing an X179 harness, verify **Settings → CAN GPIO**: `BODY 4/5`, `CHASSIS 2/3`, `PARTY 26/27`.

### Build

```bash
arduino-cli compile \
  --fqbn "esp32:esp32:esp32p4:PartitionScheme=app3M_fat9M_16MB,PSRAM=enabled,USBMode=hwcdc,CDCOnBoot=cdc,ChipVariant=postv3" \
  P4-CAN-Universal-v3.35.3-app-eapnr
```

Use `ChipVariant=prev3` for REV1.X boards.

### Disclaimer

Not affiliated with, endorsed by, or sponsored by Tesla, Inc. Modifying CAN bus configuration may violate local regulations, void warranties or create safety risks. Use at your own risk, on private property, for research and learning only.

### License

GPL v3.0 — see [LICENSE](LICENSE). Based on [06066060606060/P4can-universal-unlock](https://github.com/06066060606060/P4can-universal-unlock).

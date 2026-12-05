## 这一版有什么

基于 P4-CAN Universal **v3.35.3** 源码重编，四包（中/英 × P4 v1.x / v3.x），含三组改动。

### 1. 车机重启修复（eapnr5，上一版已发布，这版仍含）

**根因**：TLSSC 恢复只做 0x331 的读-改-重发，而车机只在自己启动时读一次 DAS 配置并锁存；
那一刻总线上没有被改过的 0x331，就锁存「封禁」并自行重启去重读。

**原来的问题**：车端一发 0x331，补发窗口就永久关闭；车机之后任何一次自行重启，都回到封禁循环
（挂 P 档反复黑屏重启）。

**修复**：车端出现只**让位不结束**窗口；`0x331` 静默 6 s 才恢复补发（不再和真帧交替注入）；
窗口结束后静默 6 s 且有界（≤3 次）重开；重开要求总线 1 s 内有报文，不向休眠总线补发。

### 2. 无拨杆车型远光爆闪（eapnr6）

无拨杆车没有 0x249 拨杆帧，旧实现直接 `STALKLESS_UNSUPPORTED`。现在没有真帧时用**全 0 基帧**，
高灯位与计数器照写、CRC 按 0x249 模型计算；变体未判定拦 `VARIANT_UNKNOWN`，总线不可用拦
`BUS_UNSUPPORTED`。状态里新增 `templateSource`（`stock` / `synthetic`）。

### 3. 连按远光灯三下开始爆闪（eapnr7）

- **连按 3 下**（间隔 < 2.5 s）→ 开始连续爆闪
- **按住约 0.5 s** → 退出
- 信号源用 `0x3F5 VCFRONT_lighting` 的高灯状态（车自己报的结果），拨杆车与无拨杆车同一套逻辑
- 顺带修掉 S3XY 的死入口：`/trigger` 现在按保存的「触发入口」决定 source

## 下载

| 文件 | 芯片 | 语言 | 大小 |
|---|---|---|---|
| `P4CAN-v3.35.3-eapnr7-batt2-zh-OTA-REV3.X.bin` | P4 **v3.x** | 中文 | 1,578,352 |
| `P4CAN-v3.35.3-eapnr7-batt2-zh-OTA-REV1.X.bin` | P4 **v1.x** | 中文 | 1,576,608 |
| `P4CAN-v3.35.3-eapnr7-batt2-OTA-REV3.X.bin` | P4 **v3.x** | English | 1,573,552 |
| `P4CAN-v3.35.3-eapnr7-batt2-OTA-REV1.X.bin` | P4 **v1.x** | English | 1,571,808 |

`SHA256SUMS.txt` 一并附带。回滚用上一版 [`fw-eapnr4`](https://github.com/Kaiser-DMr/p4can-firmware-ban-reboot-fix/releases/tag/fw-eapnr4)。

## 页面上怎么判断状态

`GET /api/headlight-strobe/stats`：

- `stalkVariant`：`STALK` / `STALKLESS` / `UNSET`；`supported` 为「变体已判定」
- `templateSource`：`stock`（用车上真帧）/ `synthetic`（合成基帧，无拨杆车）
- `gesturePresses` / `gestureStarts` / `gestureStops` / `gestureActive`：手势计数
- `txOk` / `txFail` / `blockReason`：发帧结果

`GET /api/service-mode/stats` 的 `eapNr`：`windows`（本次上电开窗次数，≤3）、`stockHold`、
`stockYield`、`armReason`（`poweron` / `wake` / `rearm`）、`replayOk` / `replayFail`。

## 已知限制

- **没有无拨杆实车验证**。合成 0x249 是否真能点亮远光、0x3F5 在按键时到底报 1 还是 2，都需要实车抓包确认
- 手势退出只认「进入 LATCHED」或「非 IDLE 持续 ≥ 600 ms」：若该车把短按报成 INTERMITTENT，
  会和爆闪自身的状态混淆，这时用 App 的「停止并恢复」
- 爆闪仍受 `maxRunMs` 兜底（默认 30 s，可设到 60 s），不会无限期闪
- `0x331` 周期性常发的车型仍靠让位退回到读-改-重发，若车机在本机上线前已读完配置，那一次仍可能要重启一次

## 离线验证

- `tests/eap_norestart_host_test.cpp`：30 项
- `tests/stalkless_strobe_host_test.cpp`：11 项（合成帧结构 / CRC / 电平）
- `tests/strobe_gesture_host_test.cpp`：16 项（三下触发 / 超窗 / 去抖 / DAS_AUTO 不算按键）

三个测试都不需要硬件，编译命令见各文件头部注释。

## 刷写

App「系统 → 固件更新」选对应 REV 的 bin；或网页 OTA。**刷错 REV 会不启动**：
v1.x 芯片用 `REV1.X`，v3.x 用 `REV3.X`（不确定就先读一次固件版本）。

# 固件扩展：完整 SmartShift / 胎压 / 芯片温度 / Wi-Fi 中继与电源 / 模块总开关 / 重启记录

版本串：`v3.35.3-strobe1-eapnr7-batt2-sru1-all[-zh]`（在 sru1 基础上追加；以下 6 项都沿用
[baicyber/P4can-No-Reboot](https://github.com/baicyber/P4can-No-Reboot) 的接口与字段名，
P4CAN Companion **3.89 (114)** 的对应页面直接可用）。
**除主机测试 / 编译通过外，均未实车验证。**

## 1. 自动换挡 SmartShift（完整版）

- 纯逻辑同步到 kl79613/P4can-automatic-shifting 最新版（V22 动态泊车角度门 + P 挡确认期 50×20 ms 补发）。
- 新增配置字段（配置格式 v5，36 字节；v1–v4 旧配置自动读入、新字段取默认）：

| 字段 | 取值 | 说明 |
|---|---|---|
| `brakeBypass` | 0/1 | 跳过刹车确认（危险，App 端二次确认）。开时不需要踩刹车也会发换挡请求；车速/挡位/门/安全带/模板门照旧 |
| `shiftLimit` | 0..255 | 每脚刹车最多换挡次数；**默认 1**（官方一脚刹车一次），0 = 不限 |
| `scrollEnabled` | 0/1 | 滚轮换挡 |
| `scrollBrakeAuth` | 0/1 | 踩过一次刹车后保持授权：换一次挡或超过硬切断车速前滚轮可用 |
| `scrollLP/LN/RP/RN` | 0..4 | 左/右滚轮 上/下 映射：0 无 / 1 D / 2 R / 3 P / 4 D↔R 切换 |
| `pressParkMode` | 0/1/2 | 右滚轮按压 → P：0 关 / 1 单击 / 2 长按 0.6 s |
| `parkSideThresholdCm` | 10..200 | P 挡动态角度门：角落传感器近于此值才计入（默认 30） |
| `parkRearDeltaCm` | 50..450 | 后方比前方空旷超过此差值就挂 R，否则 D（默认 180） |

- 滚轮输入取 `0x3C2` VCLEFT_switchStatus page 1：`swcLeftScrollTicks` bits 16|6、`swcRightScrollTicks`
  bits 24|6（6 位有符号按 64 取模算差值），`swcRightPressed` bits 12|2（2 = 按下）。
  **方向假设：差值 > 0 = 滚轮上**；实车若相反，在 App 里把上/下两项映射对调即可。
- 滚轮换挡 / 按 P 的刹车条件：当前踩着刹车，或 `scrollBrakeAuth` 锁存已授权（`scroll.authorized`）。
- `GET /api/smartshift/stats` 新增 `configuredProtocol`、`config.{brakeBypass,shiftLimit,scroll*,pressParkMode,
  parkSideThresholdCm,parkRearDeltaCm}`、`safety.brakeLampRaw`、`scroll.{leftTicks,rightTicks,authorized,
  lastAction,pressSeen,pressed,pressAgeMs}`、`radar.*`。
- `POST /api/smartshift/update` 接受以上所有参数名（布尔可用 1/0 或 true/false）。
- 实现说明（与 baicyber 二进制行为对齐，但内部为自研）：
  - 多次换挡 / 跳过刹车：运行时用「合成 epoch」给引擎/tracker 制造新的刹车边沿，引擎自身的
    车速、挡位、门、安全带、模板、冷却时间等门控不变；一次换挡完成后等冷却结束才换新 epoch。
  - 滚轮/按 P 请求直接覆盖本轮 `decision`（source 记 `SCROLL` / `PRESS`），并合成刹车状态。

## 2. 胎压（只读）

- 解码 `0x31F TPMS_data`（CHASSIS，1 s）与 `0x219 VCSEC_TPMSData`（page 0..3 轮位、page 4 标定冷胎压）。
- `GET /api/feifan/gauge` → `{ok, tpms:[{bar,temp?,ageMs,src}×4 顺序 FL/FR/RL/RR], src, ageMs,
  counts:{31f,219}, spec:{front,rear}, raw31f, raw219, raw219m:[5]}`；`src` 为 `"0x31F"` / `"0x219"`。
- 只读、不发帧；App 首页胎压卡（低 0.3 bar 以上标黄）。

## 3. 芯片温度

- ESP32-P4 内置温度传感器（`driver/temperature_sensor.h`，范围 −10..80 °C）。
- `GET /api/system/chip-temp` → `{ok, seen, chipTempC}`；`seen=false` 时 `chipTempC=null`。
- App 首页胶囊与系统页显示（≥70 °C 黄，≥85 °C 红）。

## 4. Wi-Fi 中继（AP+STA+NAPT）与 Wi-Fi 电源策略

- `GET /api/wifi/uplink` → `{ok, uplink:{enabled,connected,ssid,ip,rssi,napt,error}}`。
  `POST ?ssid=&password=` 连接（密码留空沿用已存）；`POST ?off=1` 关闭（只断 STA，热点照常）。
  组网：`WiFi.mode(WIFI_AP_STA)` + `WiFi.begin()`，连上后对 `WIFI_AP_DEF` 调 `esp_netif_napt_enable()`。
  凭据存 NVS `wifiup/{enabled,ssid,pass}`。
- `GET /api/wifi/power` → `{ok, radio:{on,pending,offInSec,bootOn,sleepEn,sleepMin,sleepLeftSec,
  sleepEverConnected,sleepSuppressed}}`。
  `POST ?off=1` 30 秒后关射频（可撤销）；`?cancel=1` 撤销并取消本次开机的自动休眠；
  `?save=1&bootOn=&sleepEn=&sleepMin=` 存策略（NVS `wifipol`，`sleepMin` 1..120，下次上电生效）。
  电磁关断后记 `lastOff=true`；下次上电若 `bootOn=true` 自动恢复热点，若 `bootOn=false` 保持关闭（不再起 AP）。
  自动休眠：开机后 `sleepMin` 分钟内热点上没人连接过 → 关射频；有人连过或用户取消则本次不休眠。
- ⚠ 这一段依赖 ESP-Hosted（C6 协处理器）的 STA/AP+STA 与 NAPT 能力，**只做到编译通过**，
  没有在带 C6 的板子上实测；关射频用 `WiFi.mode(WIFI_OFF)`，恢复靠重新上电。

## 5. 模块总开关

- `GET /api/system/module-switch` → `{ok, enabled, parked}`；`POST ?enabled=0|1`。
- 停用后**不发任何车控帧**：`moduleControlDisabled=true`，`setCanTxAdministrativeHold()` 与
  `p4CanSendFrame()` 都叠加此门；爆闪发送路径额外检查。网页/诊断/只读数据照常。
- 停用要求 P 档（SmartShift 解码的挡位为 P；无有效挡位帧时退回 `gateParked`），否则 409 `park-required`；
  启用随时允许。开关存 NVS `module/on`（默认开），断电保持。

## 6. 重启记录 / 启动诊断

- `GET /api/system/reboot-record[?before=<uptimeMs>]` →
  `{ok, bootCount, system:{lastResetReasonName, resetHistory:[{name,uptimeSec}×≤8]},
  samples:[{uptimeMs, gear, can1Rx..can3Recoveries, canNQueued}], more, before}`。
  - 采样每秒一条存 RAM（环形 180 条 = 最近 3 分钟），P4 重启清空；`more=true` 时用 `before` 往前翻页（每页 60 条）。
  - 启动计数与最近 8 次「前一次运行」的复位原因 / 运行秒数存 NVS `bootrec`；运行秒数每 30 s 写一次。
- `GET/POST /api/system/boot-diagnostics[?enabled=0|1]` → `{ok, enabled, samples}`；
  `enabled` 是设置（默认开，存 NVS `bootrec/diag`，下次上电生效），`samples` 是本次已记录条数。

## 验证

- 主机测试 `tests/extras_host_test.cpp`（TPMS 0x31F/0x219 解码、SmartShift v5 配置往返与校验、
  brakeBypass 门控、6 位滚轮差值/映射、0x3C2 page1 观察与消费）+ `tests/sru_host_test.cpp`，全部通过。
- 四包编译通过，镜像内含新版本串与 `/api/feifan/gauge`、`/api/system/module-switch`、`/api/wifi/uplink` 等路由。
- **未实车验证、未在带 C6 的硬件上验证 Wi-Fi 功能。**

## 7. 固件网页与 App 的「无限召唤 / 后雾灯爆闪触发方式」UI

- 固件网页（`dashboard_source.html` → `index_html.h`，中/英双份）：设置页新增两行入口
  - **后雾灯爆闪**：触发方式下拉（0 手动 / 1 滚轮手势）、开始 / 停止按钮、剩余/总时长、
    半周期 / 下数 / 成功 / 失败、模板与手势次数、上次结束原因；
  - **无限距离召唤**：开关（带二次确认）、状态、目标 / 原厂 / 改写距离、0x309/0x3DB/0x3DC 计数、
    已改写 / 跳过 / 心跳、失败 / 忙 / 自收丢弃。
- App 3.89 (114)：
  - 「功能」页无限距离召唤卡片增加内联开关（打开前确认弹窗），详情页开关保留；主线固件走
    `/api/sru/*`，baicyber 固件走 `/api/feifan/status` 的 `sru` 段；
  - 后雾灯爆闪页新增「触发方式」分段选择：手动 / 滚轮手势（按住右滚轮 + 左滚轮向下），显示手势次数。
- 后雾灯爆闪触发方式（固件后端）：
  - 新增 `GET/POST /api/rear-fog-strobe/config?trigger=0|1`，存 NVS `rfog/trigger`（默认 0）。
  - `trigger=1` 时，CAN BODY 的 0x3C2 page1 满足「右滚轮按住（d1 bits5..4=2）+ 左滚轮向下（d2 六位有符号 < 0）」
    触发一次突发：20 下、100 ms 半周期（约 3.9 s），带 500 ms 冷却；`trigger=0` 时忽略手势。
  - 手动开始仍可用；开始瞬间立即发出第一帧 ON（不再等整车下一帧 0x273）。Stats 新增
    `trigger`、`triggerName`、`runTrigger`、`gestureFlashes`、`gestureHalfMs`、`gestureCount`、`gestureMs`、`maxMs`，
    `stopReason` 新增 `BURST_DONE`；`totalMs` 在滚轮手势模式下为 4000。
  - **未实车验证**：0x3C2 手势字段沿用 baicyber 的已验证解码（page1 右滚轮按住 + 左滚轮向下），
    但本固件的 0x3C2 用例需实车确认。

## 8. 2026-12-22 修订：SRU 实车排查

对照 VictorHall6055/P4can-universal-noreboot-plus 与 CARyanChan/P4can-universal-noreboot：
- 0x309 的精度/SNA 位不再参与可用性判断（地库/室内 127=SNA 仍可改写）；
- 非法 0x309（(0,0)/越界）不覆盖上次有效坐标，计数 `bad309`；
- summon READY/ACTIVE 时 0x3DB 不再受非召唤 6 帧队列上限限制（队列 <14 即放行，给 R79 留 2 格）。
- 四包重编并更新 SHA256SUMS；`sru_host_test` 全过。
- 注意：中国区 Tesla App 的 0–15 m 是 App 侧手机定位圈（超出后 App 停发指令）；本修订只保证车端改写链路
  在地库/召唤队列压力下不再哑火。App 侧 15 m 圈无法通过 CAN 改写解除。

## 9. 2026-12-22 调整：后雾灯触发方式改为「双击左滚轮」+ 网页增加「功能开关」

- **后雾灯爆闪触发方式**（`rfog/trigger`，配置版本 `rfog/ver=2`）：
  - `0` = **双击左滚轮（默认）**：0x3C2 page1 的 `swcLeftPressed`（byte0 bits 5..6，2=ON）在 700 ms 内两次 ON 上升沿；
    空闲时启动 20 下 × 100 ms 半周期突发，爆闪中再双击一次立即停止（`USER_STOP`）。
  - `1` = 手动：仅 App / 网页「开始爆闪」按钮；该按钮在任何模式下都可用。
  - 旧版 `rfog`（无 `ver` 键或 `ver<2`）升级后自动采用双击左滚轮；保存配置时写入 `ver=2`。
  - Stats：`trigger` 0/1，`triggerName` `"DOUBLE_LEFT"` / `"MANUAL"`，`runTrigger` 0=双击手势 / 1=手动。
- **网页「功能开关」（模块总开关）**：设置页「系统」分组新增入口 + 面板，调用
  `GET/POST /api/system/module-switch`（`enabled=0|1`）；停用前二次确认，非 P 挡后端返回 409 `park-required`。
- App 3.90 (115)：后雾灯页触发方式改为「双击左滚轮 / 手动」；系统页「功能开关」与网页同步命名。
- 四包重编并更新 `firmware/SHA256SUMS.txt` / README 表格。

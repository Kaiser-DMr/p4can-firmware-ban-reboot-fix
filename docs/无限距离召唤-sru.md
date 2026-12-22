# 无限距离召唤（SRU）· 主线固件 v3.35.3-eapnr7-batt2-sru1

功能对齐 [baicyber/P4can-No-Reboot](https://github.com/baicyber/P4can-No-Reboot) 的「无限距离召唤」：
原厂召唤把手机发上来的 GPS 当成「手机在哪」，车和手机距离超过约 30 m 就自动停；
本版把车认为的手机位置换成车自己的 GPS，再以 10 Hz 补发，车一直以为手机就在旁边。

> 上游 `summon_range_unlock.h` 没有公开源码，本实现按它的 README 描述 + 固件内嵌网页/JSON 字段
> 逐项对齐（帧 ID、位布局、10 Hz、5 s 门限、状态字段名都一致）。**未做实车验证。**

## 改了什么

| 文件 | 改动 |
|---|---|
| `summon_range_unlock.h` | 新增。帧解码/改写纯函数 + 状态机 + NVS 开关（命名空间 `sru`，键 `on`） |
| `P4-CAN-Universal-v3.35.3-zh.ino` / `…-app-eapnr.ino` | `#include "summon_range_unlock.h"`；`setup()` 里 `sruLoad()`；版本串加 `-sru1`；`CDCOnBoot=cdc` 才能编过 |
| `can_runtime.h` | CAN B 收包循环里 `sruObserve(p4CanBusB(), …)`；`eapNrTick()` 后 `sruTick()` |
| `web_api.h` | `sruJson()`、`/api/sru/stats`（GET）、`/api/sru/config`（GET/POST）路由 |
| `eap_norestart.h` | 顺手修：`eapNrTick()` 在持有 `canTxBarrierMutex` 时调 `canTxEpochSnapshot()`，非递归锁拿不到 → 恒为 0 → 窗口补发一帧都发不出去。epoch 改为取锁前快照 |

## 帧与位布局

三帧都在 **CHASSIS** 总线，8 字节，原厂周期 1 s（位定义来自 `talas9/tesla-can-signal-db`）：

| 帧 | 名称 | 用途 |
|---|---|---|
| `0x309` | `UI_locationStatus` | 车自己的 GPS：`UI_latitude` 0\|28、`UI_longitude` 28\|29（有符号 LE，1e-6°）；bits 57..63 `UI_gpsAccuracy`（0.2 m/LSB，127=SNA） |
| `0x3DB` | `UI_phoneLocationStatus` | 车认为的手机坐标，位布局同上；bits 57..63 手机精度（0.5 m/LSB） |
| `0x3DC` | `UI_summonGoal` | 召唤目标点 lat/lon 同布局；bits 57..63 目标朝向 |

改写规则（与 baicyber 一致）：
- 只改 `0x3DB` 的 lat/lon 两段（bits 0..56），换成 `0x309` 的；
- `byte7` 的精度位保留原厂 `0x3DB` 的，只取 `byte7` 最低位（bit 56 = 经度最高位）来自 `0x309`；
- 等价于：`out[0..6] = car[0..6]`，`out[7] = (stock[7] & 0xFE) | (car[7] & 0x01)`；
- `0x3DC` 一个字节都不动。

## 行为

| 条件 | 动作 |
|---|---|
| 开关关 | 零开销：不读帧、不计数、不发帧 |
| CAN B 不是 CHASSIS（Model Y L 的 CAN B 是 BODY） | `supported=false`，不读不发 |
| 收到 `0x309` | 记车坐标；坐标合法（精度≠127 且非 (0,0)）、5 s 内更新过才算 `carValid` |
| 收到原厂 `0x3DB` | 缓存精度位；车坐标新鲜 → 立刻回发一帧改写后的 `0x3DB`（`modified++`）；不新鲜 → `skipped++` |
| 每 100 ms（`sruTick`） | 车坐标新鲜 且 5 s 内见过原厂 `0x3DB` → 用最新车坐标 + 缓存精度位补发一帧（`hb++`） |
| 5 s 没再收到原厂 `0x3DB`（召唤结束 / 手机不在途） | 停止心跳 |
| 5 s 收到一次新的原厂 `0x3DB` | 恢复心跳 |
| 自己发的帧被 TWAI 收回来 | 内容等于最近一次发送且 ≤250 ms → 当自收帧丢弃（`echo++`），不刷新 `rx3db` / 原厂时间戳、不触发自我重发 |

心跳与改写帧走与其它注入相同的闸门：`twaiReady`、非管理员挂起、非 USB 被动、三路总线运行中、
TX barrier epoch 一致、`twaiNonSummonAdmissionOpen()`（召唤准入/让路）。
松手即停的原厂 deadman **没有绕开**。

## 接口

`GET /api/sru/stats`（`GET /api/sru/config` 返回同一份）：

```json
{"ok":true,"enabled":true,"supported":true,"carValid":true,"carAgeMs":412,
 "goalValid":true,"goalM":111.2,"stockM":6197.4,"outM":0.0,"carGapMs":1000,
 "rx309":37,"rx3db":36,"rx3dc":12,"modified":36,"hb":352,"skipped":0,
 "txFail":0,"txBusy":0,"echo":351,
 "carHex":"…","inHex":"…","outHex":"…","goalHex":"…"}
```

字段与 baicyber `feifan/status` 的 `sru` 段同名（`goalM`/`stockM`/`outM` 为米，-1 表示未知；
`outM` 是改写后手机坐标与车的距离，≈0 说明改写生效）。`echo` 与 `txBusy` 是本固件多出的诊断。

写入：

```bash
curl -X POST "http://192.168.4.1/api/sru/config?enabled=1"   # 开
curl -X POST "http://192.168.4.1/api/sru/config?enabled=0"   # 关
```

也兼容 `?value=1|0`，带 `id=sru` 时按 baicyber 风格同义；NVS 持久化（`sru/on`），断电保持，默认关。

**App**：P4CAN Companion **3.87 (112)** 起，「功能 → 驾驶 → 无限距离召唤」在主线固件上可见并可用
（`sruSupported` 探测 `/api/sru/stats`）；baicyber 固件上仍走它原有的 `feifan/status` 路径，行为不变。

## 状态行判读

| 状态 | 含义 |
|---|---|
| 已开启 · 当前总线不是 Chassis，无法改写 | 车型是 YL（CAN B 接的是 BODY） |
| 已开启 · 等 0x309 车坐标 | 还没收到有效 `0x309`，或车坐标超过 5 s 没更新 |
| 工作中 · 车坐标 N ms 前 | 有车坐标；再看 `modified`、`hb` 是否在涨：`modified` 不涨 → 原厂 `0x3DB` 没来（没在召唤/没开手机定位）；`hb` 不涨 → 发送闸门关闭或 `0x3DB` 断流超过 5 s |

## 已知限制

- **未做车验证**。主机测试 `tests/sru_host_test.cpp`（45 项）覆盖位布局、改写、距离、门限、心跳、自收帧过滤、YL 不支持、NVS。
- 原厂 `0x3DB` 是否在召唤时才有、周期是不是 1 s、`UI_gpsAccuracy` 的 SNA 约定，都来自公开 DBC 资料，没有实车抓包对照。
- 车上 TBD：`0x3DB` 注入后车机是否真的采信，以及一级 35 m 断点是否消失（baicyber README 说约 35 m 断一次、再点召唤可继续）。
- 自收帧过滤依赖「内容 + 250 ms 窗」；如果手机真的紧贴车（原厂坐标与车坐标相同），该帧可能被误当自收帧——不影响心跳（心跳本来就用相同字节补发）。

## 2026-12-22 修订：对齐 Victor/CARyanChan 的两处关键差异

实车仍 15 m 停车的排查中，对照 [VictorHall6055/P4can-universal-noreboot-plus](https://github.com/VictorHall6055/P4can-universal-noreboot-plus)
（其内嵌网页与固件里的 `/api/summon-range/*` 同样只做 0x309→0x3DB + 10 Hz 心跳）以及
[CARyanChan/P4can-universal-noreboot](https://github.com/CARyanChan/P4can-universal-noreboot) 的源码，修正了本固件两处
比它们更严格、实车会导致完全改写的差异：

1. **不再用 bits 57..63 的「精度/SNA」位否决 0x309**：车辆停在地库/室内时该字段可能长期为 127(SNA) 或异常值，
   但 0x309 的 lat/lon 仍可用。现在只看坐标是否合法（非 (0,0)、lat ±90°、lon ±180°）。
2. **非法 0x309 不再覆盖上一帧有效定位**：遇到 (0,0)/越界帧只累加 `bad309` 并忽略，保留上次有效坐标与时间；
   之前会把缓存冲掉并让 `carValid=false`，之后所有 0x3DB 都记 `skipped`、不再改写。
3. **召唤期间 0x3DB 不再被「非召唤」6 帧上限挡掉**：`sruAdmissionOpen()` 在原准入被拒时，只要 TX 队列
   `< 14/16` 就放行（仍给 R79 留两格），避免 READY/ACTIVE 期间心跳发不出去。

状态 JSON 新增 `bad309`（被忽略的非法 0x309 帧数）。测试 `tests/sru_host_test.cpp` 已同步更新并全部通过。

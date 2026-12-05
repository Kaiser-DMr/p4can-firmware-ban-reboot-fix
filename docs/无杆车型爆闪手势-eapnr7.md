# 无拨杆车型的爆闪触发：连按远光灯三下（eapnr7）

## 要做的事

无拨杆车上没有可以「拉住」的拨杆，原来的两条触发路都不通：`HS_TRIGGER_HOLD` 要求物理拨杆，
S3XY 那条固件里根本没有入口。目标：

- **连按 3 下远光灯键 → 开始连续爆闪**
- **再按下（按住约 0.5 s）→ 退出**
- 顺手把 S3XY 那个死选项修掉

## 为什么用 0x3F5 而不是按键位

`0x3F5 VCFRONT_lighting` 的 `d3 bit5:4` 是**车自己报的高灯状态**
（0 IDLE / 1 INTERMITTENT / 2 LATCHED / 3 DAS_AUTO）。不管司机按的是拨杆，还是无拨杆车型
方向盘上的远光键，车都会把这次请求的结果报出来。用这个信号做手势，两种车型同一套逻辑，
不用去猜无拨杆车的按键位在哪一帧的哪一位。

### 难点：爆闪时我们自己也在翻转这个状态

爆闪每 100 ms 把高灯 PULL/IDLE 翻一次，0x3F5 就会 1↔0 跳。这时候的边沿不能当司机按键。
所以退出判定只认两种「爆闪本身造不出来」的形态：

1. 状态进入 **LATCHED(2)**：远光常开，是司机按下去保持（爆闪只产生 0/1）；
2. 非 IDLE 状态**持续 ≥ 600 ms**：爆闪半周期只有 100 ms 左右，撑不了这么久。

短促一按若被车报成 INTERMITTENT，会和爆闪混淆 —— 这时用 App 的「停止并恢复」。
这一点写在这里，因为它是这套手势唯一的盲区。

## 改动

| 文件 | 改动 |
|---|---|
| `headlight_strobe_gesture_pure.h`（新） | 纯逻辑：边沿判定 `hsHighBeamPressEdgePure`、连按计数 `hsGestureEdgePure`（窗口 2500 ms、相邻去抖 120 ms、凑满清零） |
| `headlight_strobe.h` | 新触发源 `HS_TRIGGER_GESTURE=3`；`headlightStrobeObserveCan()` 读 0x3F5 做手势；`headlightStrobeGestureTick()` 判按住退出；`headlightStrobeBegin(source, manual)` 支持连续模式（不看保存的次数/时长，受 `maxRunMs` 兜底） |
| `can_runtime.h` | BODY 收帧处调用 `headlightStrobeObserveCan()`；CAN service 段调用 `headlightStrobeGestureTick()` |
| `web_api.h` | `/trigger` 按配置入口走（不再恒定 APP，S3XY 不再自锁）；stats 增 `gesturePresses/Required/Starts/Stops/Active` |
| App `HeadlightStrobeView` | 无拨杆车型隐藏「S3XY 按键」选项；显示「连按 3 下开始，按住约 0.5 s 退出」；合成帧时另有提示 |

`manual` 模式的意义：手势起的爆闪是「一直闪到再按」，不该被保存的 `count/duration` 截断，
但仍受 `maxRunMs`（默认 30 s，可设到 60 s）兜底 —— 不能让人走开后灯一直闪。

## 离线验证

```bash
cd tests
c++ -std=c++17 -w -I. -I../../P4CAN-Companion/build/firmware-build/P4-CAN-Universal-v3.35.3-zh \
    strobe_gesture_host_test.cpp -o /tmp/g && /tmp/g
```

16 项：三下触发、两下停久后重计、40 ms 抖动被忽略、状态不变/DAS_AUTO/回 IDLE 不算按键、
四连按第 4 下开始新一轮。另外 `stalkless_strobe_host_test.cpp` 的 11 项（合成帧）仍全过。

> 写测试时踩过一个坑：`WIN` 声明成 `uint8_t` 会把 2500 截断成 196，导致「每次都超窗」。
> 已改成 `uint32_t`，并留了注释。

## 实车验证步骤（无拨杆车）

1. 刷 `v3.35.3-strobe1-eapnr7-batt2[-zh]`，确认版本
2. 驻车、上电，打开「TLSSC 恢复」和「按住远光起爆」开关无关，爆闪页可正常打开
3. `GET /api/headlight-strobe/stats` 确认：`stalkVariant=STALKLESS`、`supported=true`
4. 连按 3 下远光灯键（间隔 < 2.5 s）：
   - 应开始连续爆闪，`gestureStarts` +1、`gestureActive=true`
   - 若没反应，看 `gesturePresses` 是否涨到 2/3 —— 不涨说明该车 0x3F5 没有随按键变化，需要抓包
5. 按住远光灯约 0.5 s → 应停止并恢复，`gestureStops` +1
6. 若短按无法停止（被报成 INTERMITTENT，和爆闪混淆）：用 App「停止并恢复」，并把这一现象记下来

## 仍然缺的

- 这台无拨杆车**按下远光键时 0x3F5 到底报什么**（1 还是 2、持续多久）。拿到一段抓包就能把
  「短按也能退出」的判断改成确定值，现在只能靠「LATCHED / 持续 600 ms」兜。
- 合成 0x249 在这台车上**是否真能点亮远光**（`txOk` 涨但灯不亮就是这个）。

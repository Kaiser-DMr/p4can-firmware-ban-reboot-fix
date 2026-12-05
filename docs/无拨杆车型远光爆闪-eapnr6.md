# 无拨杆车型远光爆闪（eapnr6）

## 问题

远光爆闪（`headlight_strobe.h`）依赖 **0x249 SCCM 拨杆帧模板**：读取车上真实的 0x249，
把 byte1 的高灯半字节改成 PULL / IDLE 交替再发回去。原实现有两处把无拨杆车型挡死：

1. `headlightStrobeBegin()` 里 `activeTurnSignalVariant != TURN_SIGNAL_STALK`
   → 直接 `STALKLESS_UNSUPPORTED` 返回；
2. `headlightStrobeSend()` 里 `stalkFrameSnapshot()` 失败就 `return false`
   （无拨杆车没有 SCCM 拨杆，总线上常常一帧 0x249 都没有）。

结果：Highland Model 3 / 新 Y 这类无拨杆车，开关能点、但没有反应，页面只报「暂不支持」。

## 参考做法（baicyber/P4can-No-Reboot `feifan_strobe.h`）

- 一直把 0x249 的杆按住（byte1 bit5:4 = PULL），远光常亮；
- 每 70 ms 翻一次电平（PULL → IDLE → PULL），灭的那 70 ms 就是「闪」；
- 帧内容从车上真实 0x249 派生；**车上一帧都没有时用全 0 基帧**（d2/d3=0，与原
  SUPER_3CAN 表等价），计数器与 CRC 仍按 0x249 模型算；
- 只走 BODY 总线；模板 300 ms 过期就不发，1.5 s 没有模板才改用合成基帧。

## 本仓库的改法（只动两个文件）

### `headlight_strobe.h`

新增模板解析：

```cpp
static bool headlightStrobeTemplate(uint8_t &counter, uint8_t stock[4], bool &synthetic) {
  if (stalkFrameSnapshot(counter, stock)) { synthetic = false; return true; }
  if (activeTurnSignalVariant != TURN_SIGNAL_STALKLESS) return false;
  memset(stock, 0, 4);          // 无拨杆：全 0 基帧
  synthetic = true;
  return true;
}
```

- `headlightStrobeSend()` 改用这个函数；无真帧时用全 0 基帧，高灯半字节与计数器照旧覆盖，
  CRC 由 `stalkFramePreparePure()` 按 0x249 模型算 → 帧本身合法；
- `headlightStrobeBegin()`：去掉 `STALKLESS_UNSUPPORTED` 硬拦，改为
  - 变体未判定（`TURN_SIGNAL_UNSET`）仍拦 `VARIANT_UNKNOWN`
  - 无可用总线（既非 YL 也非 CAN A BODY）拦 `BUS_UNSUPPORTED`
- 新增诊断：`hsSyntheticTemplate` / `hsSyntheticStarts` / `hsSyntheticTx`。

### `web_api.h`（`headlightStrobeJson`）

- `supported` 由「只有 STALK」改为「变体已判定」（无拨杆也算支持）
- `stalkVariant` 增加 `UNSET`
- 新增 `templateSource`（`stock` / `synthetic`）、`syntheticStarts`、`syntheticTx`

### App（可选但已一起改）

`HeadlightStrobeView` 读取 `templateSource`；无拨杆且是合成帧时显示提示
「无拨杆车型：设备用合成帧驱动 0x249 远光，实车未验证」，`supported=false` 的文案改为
「车型还没判定，先开一段路让设备识别」。

## 离线验证

```bash
cd tests
c++ -std=c++17 -w -I. -I../../P4CAN-Companion/build/firmware-build/P4-CAN-Universal-v3.35.3-zh \
    stalkless_strobe_host_test.cpp -o /tmp/s && /tmp/s
```

11 项：CRC 自洽、byte1 高灯半字节为 PULL、转向位保持 0、计数器写入低半字节、
IDLE/PULL/PUSH 三帧互不相同且不动 byte2/3、计数器 +1 帧变化、有真帧时保留真帧的
转向与其它位。

## 实车验证（必须有车）

1. 刷 `v3.35.3-strobe1-eapnr6-batt2[-zh]`
2. 无拨杆车上打开爆闪 → 页面应显示 `stalkVariant=STALKLESS`、`templateSource=synthetic`，
   `supported=true`
3. 触发一次短爆闪（count 3、interval 100），看：
   - `txOk` 增长、`txFail` 不变
   - 前大灯实际闪 3 次
   - 结束后高灯回到触发前状态（`restoreBeam`）
4. 失败判读：
   - `txFail` 增长且 `blockReason=BUS_UNSUPPORTED` → 该车 0x249 不在 CAN A BODY / 也没有 YL 路由
   - 灯不闪但 `txOk` 增长 → 帧发出去了但车不接受 0x249，需要抓包确认该车型是否还认这条报文
   - 转向灯异常 → 立即停止，说明 0x249 在这台车上还带别的语义，需要退回 `VARIANT_UNKNOWN`

## 风险

- 合成基帧是「按 0x249 模型造出来的合法帧」，不是车上真实帧。若该车型用 0x3C2 等新报文
  取代了 0x249 的转向/远光语义，可能无效，甚至影响转向灯显示。
- 因此爆闪仍保留原有的全部守卫：转向忙、恢复未完成、权限、总线活着；并且最长 30 s 自动停。
- **未在无拨杆实车验证**。首次上车请在驻车、空旷场地、有人看车灯的情况下试。

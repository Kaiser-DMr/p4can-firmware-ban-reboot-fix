# baicyber/P4can-No-Reboot · 无拨杆车型「远光键 ×3」爆闪（hb3）

## 基线

- 上游：<https://github.com/baicyber/P4can-No-Reboot>（MIT），提交 `32b2351`（v3.29.3 + pressp2）
- 补丁：[`patches/baicyber-hb3.patch`](../patches/baicyber-hb3.patch)，3 个文件，+70 / −2 行
- 版本号：`v3.29.3-hb3`

```bash
git clone https://github.com/baicyber/P4can-No-Reboot.git && cd P4can-No-Reboot
git checkout 32b2351
git apply /path/to/baicyber-hb3.patch
python3 source/firmware/P4can-unlock-more/tools/build_dashboard.py   # 重建内嵌页面
```

## 改了什么

| 文件 | 改动 |
|---|---|
| `feifan_lighting.h` | 新增 `ffLightHighBeamButtonFeed()`：读 0x3F5 高灯状态做「远光键 ×3」手势；状态 JSON 增 `highStrobeSupported` |
| `dashboard_source.html` | 「远光灯频闪」开关改为 `stalkSupported || highStrobeSupported` 任一满足即可点 |
| `P4can-unlock-more.ino` | `FW_VERSION` 改为 `v3.29.3-hb3` |

上游的问题：无拨杆车型（Highland / Juniper）上「远光灯频闪」开关被 `!stalkSupported` 锁成灰色，而触发手势又只有拉拨杆，等于完全不能用。

## 用法（无拨杆车型）

1. 网页或 App「灯光功能」→ 打开「远光灯频闪」（只是授权，不会立刻闪）
2. **2.5 秒内连按远光键 3 下** → 开始爆闪，亮灭各 70 ms
3. **停止**：把远光按到常亮（LATCHED），或按住远光键约 0.4 秒

有拨杆车型不受影响，仍是上游的「快拉拨杆三次开始，再拉一次停止」。

## 判定原理

信号取 `0x3F5 VCFRONT_lighting` 的高灯状态（车自己报的结果，0 IDLE / 1 INTERMITTENT / 2 LATCHED / 3 DAS_AUTO），不猜无拨杆车的按键位。

| 常量 | 值 | 用途 |
|---|---|---|
| `LIGHTING_HB_PRESSES` | 3 | 起爆所需按键次数 |
| `LIGHTING_HB_WINDOW_MS` | 2500 | 3 次必须落在这个窗口内 |
| `LIGHTING_HB_GUARD_MS` | 120 | 同一次按键的抖动去重 |
| `LIGHTING_HB_PRESS_MS` | 400 | 运行中非 IDLE 保持这么久 = 司机按住，停止 |

爆闪本身会让 0x3F5 在 0/1 之间翻转，所以运行中不能靠「再出现一次 1」判断停止。只认爆闪造不出来的两种形态：进入 LATCHED(2)，或非 IDLE 持续 ≥ 400 ms（爆闪半周期只有 70 ms）。

## 与 kl22 包的区别

`v3.29.3-kl22` 不在上游仓库历史里（8 个 tag 全查过），是别人的私有分支。

| | kl22 | hb3 |
|---|---|---|
| 无拨杆触发 | 左滚轮按压 ×4 | 远光键 ×3 |
| 停止 | 再按左滚轮 ×4 / 页面「手动停止」 | 远光按到常亮，或按住 0.4 s |
| 识别依据 | 0x3C2 按键帧 | 0x3F5 高灯状态 |
| 触发档位下拉、频率滑条、喇叭爆闪 | 有 | 无（上游没有这些代码） |

## 已知限制

- **没有实车验证**。首次上车请驻车、有人看灯
- 短按一下若被车报成 INTERMITTENT，会和爆闪自己的状态混淆，所以运行中只能「按到常亮」或「按住」才停
- 爆闪受上游原有的运行上限保护

## 产物

| 文件 | 芯片 | 大小 | SHA-256 |
|---|---|---|---|
| `firmware/baicyber/P4can-No-Reboot-v3.29.3-hb3-REV3-ota.bin` | P4 v3.x | 1,522,896 | `1da4e7089ab2` |
| `firmware/baicyber/P4can-No-Reboot-v3.29.3-hb3-REV1-ota.bin` | P4 v1.x | 1,521,152 | `30b1c38be098` |

两个包都由「干净克隆 `32b2351` + `git apply` 补丁」构建，内嵌页面已校验与 `dashboard_source.html` 逐字节一致。

## 电池电量与健康度 batt2 · P4 + T2CAN

在 [batt1](https://github.com/Kaiser-DMr/p4can-firmware-ban-reboot-fix/releases/tag/fw-batt1) 基础上的小改动：首页慢快照 `slow.battery` 增加 `fullPackKwh`（当前满充容量）和 `beginningOfLifeKwh`（出厂容量），App 卡片和容量对比图不用再额外请求。`/api/battery/stats` 字段不变。

**已刷 batt1 的不必重刷**：App 3.73 会自动回退到 `/api/battery/stats` 读取这两项，显示一致。

### P4（爆闪 + 封禁重启修复 eapnr3 + 电池）

| 文件 | 芯片 | 语言 |
|---|---|---|
| `P4CAN-v3.35.3-eapnr3-batt2-zh-OTA-REV3.X.bin` | P4 v3.x | 中文 |
| `P4CAN-v3.35.3-eapnr3-batt2-zh-OTA-REV1.X.bin` | P4 v1.x | 中文 |
| `P4CAN-v3.35.3-eapnr3-batt2-OTA-REV3.X.bin` | P4 v3.x | English |
| `P4CAN-v3.35.3-eapnr3-batt2-OTA-REV1.X.bin` | P4 v1.x | English |

### T2CAN（上游 3.30.3 + 电池）

| 文件 | 语言 |
|---|---|
| `T2CAN-v3.30.3-batt2-zh-OTA.bin` | 中文 |
| `T2CAN-v3.30.3-batt2-OTA.bin` | English |

版本号：P4 `v3.35.3-strobe1-eapnr3-batt2[-zh]`，T2CAN `v3.30.3-batt2[-zh]`。

### 配套 App

P4管家 **3.73**：状态页电池卡片两列显示剩余电量、健康度、预估续航、满充容量；点进去是「电池健康度」页（健康度圆环、容量对比图、健康度趋势图）。

主机测试全部通过，6 个包首字节 `0xE9`。**未做实车验证。** 校验：`shasum -a 256 -c SHA256SUMS.txt`。

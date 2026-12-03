## P4 3.35.3 · 封禁重启修复 eapnr4（+ 电池 batt2）· 4 包

在 eapnr3 基础上收紧 0x331 发送，并补齐排查「挂 P 档车机随机重启」所需的计数。补发窗口的开窗 / 结束规则与 eapnr3 相同。部分做法参考 [VictorHall6055/P4can-universal-noreboot-plus](https://github.com/VictorHall6055/P4can-universal-noreboot-plus)，其更激进的开窗与并行改写没有引入。

### 改动
- **Model Y L 不改写、不补发**：YL 的 0x331 路由未经实车确认；恢复开关在 YL 上只能关闭。
- **车端已是恢复值时不重复发送**：以前每帧都再发一份，总线上的 0x331 翻倍。
- **逐帧改写计数细分**：发出 / 失败 / 已是恢复值 / 让位 / 未放行，外加最近一次发出距今时间与车端原值。

### 文件

| 文件 | 芯片 | 语言 |
|---|---|---|
| `P4CAN-v3.35.3-eapnr4-batt2-zh-OTA-REV3.X.bin` | P4 v3.x | 中文 |
| `P4CAN-v3.35.3-eapnr4-batt2-zh-OTA-REV1.X.bin` | P4 v1.x | 中文 |
| `P4CAN-v3.35.3-eapnr4-batt2-OTA-REV3.X.bin` | P4 v3.x | English |
| `P4CAN-v3.35.3-eapnr4-batt2-OTA-REV1.X.bin` | P4 v1.x | English |

版本号 `v3.35.3-strobe1-eapnr4-batt2[-zh]`。电池功能与 batt2 相同。T2CAN 没有封禁功能，继续使用 [fw-batt2](https://github.com/Kaiser-DMr/p4can-firmware-ban-reboot-fix/releases/tag/fw-batt2) 的 T2CAN 包。

### 配套 App
P4管家 **3.74**：「系统 → Service Mode」新增「逐帧改写」一栏；Model Y L 上 TLSSC 开关置灰并提示。

### 排查车机重启
只开封禁、关闭「EAP 防重启补发」，挂 P 档 30 分钟；车机重启后立即查看「逐帧改写 → 最近一次发出」是否紧挨着重启时间。详见 [docs/封禁重启修复-eapnr4.md](https://github.com/Kaiser-DMr/p4can-firmware-ban-reboot-fix/blob/main/docs/%E5%B0%81%E7%A6%81%E9%87%8D%E5%90%AF%E4%BF%AE%E5%A4%8D-eapnr4.md)。

主机测试全部通过（补发状态机 27 项、逐帧改写、电池），4 个包首字节 `0xE9`。**未做实车验证。** 校验：`shasum -a 256 -c SHA256SUMS.txt`。

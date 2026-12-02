## 封禁 / TLSSC 恢复重启修复（eapnr2）

开启「封禁车辆」或「恢复 TLSSC」后车机反复重启的问题已修复：补发资格在**设备上电时**固定，运行中切换开关不再补发，补发窗口只开一次。

### 包

| 文件 | 芯片 | 语言 |
|---|---|---|
| `P4CAN-v3.35.3-eapnr2-zh-OTA-REV3.X.bin` | P4 v3.x | 中文 |
| `P4CAN-v3.35.3-eapnr2-zh-OTA-REV1.X.bin` | P4 v1.x | 中文 |
| `P4CAN-v3.35.3-eapnr2-OTA-REV3.X.bin` | P4 v3.x | English |
| `P4CAN-v3.35.3-eapnr2-OTA-REV1.X.bin` | P4 v1.x | English |

校验：`shasum -a 256 -c SHA256SUMS.txt`

### 使用要点

1. 刷对应 REV 的包，确认 `fwVersion = v3.35.3-strobe1-eapnr2[-zh]`
2. App → 维护模式打开 TLSSC 恢复
3. **重启一次 P4 设备**（`bootEligible` 变 true；运行中打开故意不补发）
4. 车辆熄火再上电，出现至少一帧车端 `0x331`
5. 维护模式「EAP 补发状态」：可补发=是、缓存 `1B…`、补发/成功递增、窗口 进行中→已结束

### 说明

- 基于上游 P4-CAN Universal **3.35.3**，含前后灯爆闪（App 一键触发）
- 不含 3.35.6 / 3.35.8 的 Developer Test、网页语言、召唤版本、R79 驻车暂停
- 仅供研究与封闭场地使用，风险自负

完整说明见仓库 [README](https://github.com/Kaiser-DMr/p4can-firmware-ban-reboot-fix) 与 [docs/封禁重启修复-eapnr2.md](https://github.com/Kaiser-DMr/p4can-firmware-ban-reboot-fix/blob/main/docs/%E5%B0%81%E7%A6%81%E9%87%8D%E5%90%AF%E4%BF%AE%E5%A4%8D-eapnr2.md)。

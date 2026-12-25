<!-- README_SYNC: source=working-tree; updated=2026-12-23 -->
<p align="center">简体中文 · <a href="./README_EN.md">English</a></p>

# P4CAN 固件 · 封禁重启修复

面向 Tesla Model 3 / Y / Model Y L 的 P4-CAN Universal 固件分支：在开源固件上修复「封禁车辆 / TLSSC 恢复」后车机反复重启，并补齐电池、胎压、芯片温度、Wi-Fi 中继、功能开关、重启记录与无限距离召唤等配套能力。

<p align="center">
  <a href="https://github.com/Kaiser-DMr/p4can-firmware-ban-reboot-fix/stargazers"><img src="https://img.shields.io/github/stars/Kaiser-DMr/p4can-firmware-ban-reboot-fix?style=flat-square&logo=github&label=Stars" alt="GitHub Stars"></a>
  <a href="https://github.com/Kaiser-DMr/p4can-firmware-ban-reboot-fix/releases/latest"><img src="https://img.shields.io/github/v/release/Kaiser-DMr/p4can-firmware-ban-reboot-fix?style=flat-square&label=Release" alt="Latest release"></a>
  <a href="https://github.com/06066060606060/P4can-universal-unlock"><img src="https://img.shields.io/badge/base-v3.39.0-blue?style=flat-square" alt="Upstream base"></a>
  <a href="./LICENSE"><img src="https://img.shields.io/badge/license-GPL--3.0-orange?style=flat-square" alt="License GPL-3.0"></a>
  <img src="https://img.shields.io/badge/board-ESP32--P4-lightgrey?style=flat-square" alt="ESP32-P4">
</p>

**如果这个固件帮你解决了重启或省去了一次次手动折腾，点一个 Star 方便以后回来，也让更多车主看到；问题、现象和补丁请直接提 Issue。**

> [!WARNING]
> 本项目与 Tesla, Inc. 无任何关联，未获其认可或支持。修改车辆 CAN 总线配置可能违反当地法规、影响质保甚至带来安全风险；**一切后果由使用者自行承担**，只在驻车或封闭场地研究与使用。部分功能未做实车验证，刷写前先读下方「验证与边界」。

## 下载：v3.39.0 基线（最新）

以上游 `06066060606060/P4can-universal-unlock` 的 **v3.39.0 Prerealease** 为基线，已合入全部自研功能，并改为**多语言单包**（EN / 简体中文 / 繁體中文网页内嵌，不再分中英文两个文件）。发布页：[fw-v3.39.0](https://github.com/Kaiser-DMr/p4can-firmware-ban-reboot-fix/releases/tag/fw-v3.39.0)。

| 文件 | 芯片 | 网页语言 | 大小 | SHA-256（前 12 位） |
|---|---|---|---|---|
| [`P4CAN-v3.39.0-eapnr7-batt2-sru1-all-OTA-REV3.X.bin`](firmware/P4CAN-v3.39.0-eapnr7-batt2-sru1-all-OTA-REV3.X.bin) | P4 **v3.x** | EN / 中文 / 繁體 | 1,890,464 | `f650d02a6d6b` |
| [`P4CAN-v3.39.0-eapnr7-batt2-sru1-all-OTA-REV1.X.bin`](firmware/P4CAN-v3.39.0-eapnr7-batt2-sru1-all-OTA-REV1.X.bin) | P4 **v1.x** | EN / 中文 / 繁體 | 1,888,736 | `deb6f61399b0` |

校验和统一见 [`firmware/SHA256SUMS.txt`](firmware/SHA256SUMS.txt)。旧 v3.35.3 的 `eapnr7-batt2-sru1-all`、`eapnr4-batt2` 与 T2CAN 包仍留在 `firmware/` 用于回滚。

## 为什么会有这个仓库

车机只在**自己启动时读一次** DAS 配置（CHASSIS 总线 `0x331`，6 字节）。原厂恢复逻辑是「车端发 0x331 → 读改 → 补发」，如果车机启动那一刻总线上没有改写后的帧，就会锁存封禁并自行重启，表现为挂 P 档反复黑屏。

本仓库从 3.35.3 的 `eapnr` 系列开始修这个问题：早期版本做过「只在车辆唤醒补发」「车端 `0x331` 只让位不结束窗口」「静默 6 秒恢复」「有界重开窗口」等规则；**新版 v3.39.0 基线已内置 EAP 免重启引擎**（`eap_anti_restart.h`：休眠唤醒重开窗、换挡杆让位、单锁 epoch 修复），旧的 `eap_norestart.h` 只保留在 v3.35.3 源码中。完整根因与历次修复见 [`docs/免重启-根因与修复-eapnr5.md`](docs/免重启-根因与修复-eapnr5.md)。

## 这版有什么

**上游 v3.39.0 自带**
- 三语网页：EN / zh-CN / zh-TW，`/api/dashboard/language` 切换
- 新版灯光模块（`/api/lighting/stats|update`）：远光爆闪支持有拨杆（`0x249`）与无拨杆（`0x3C2` 方向盘远光按钮）；后雾灯爆闪默认**双击左滚轮**，也可切旧手势；触发方式、时长、半周期、氛围灯可调
- SmartShift v6：刹车旁路、每刹车周期限挡、滚轮 D/R 映射、右滚轮按 P、Park 雷达阈值/后距/刹车灯同步、有界重发、日志与配置迁移
- 座椅控制（`/api/seat/stats|action|config`）、开门自动双闪（`/api/door-hazard/*`）、R79 Hardcore echo 与 Summon Test、DCAS / FSD 限速偏移（`/api/max-offset/*`）
- R79 Mode 1 恢复 v3.29.3 FIFO 行为；TSL9 滚轮 warning 清除补平衡；ISA 抑制不再要求 AP 状态

**本仓库重新移植**
- 电池 SOC / 健康度（慢快照 `battery` 分组 + `GET /api/battery/stats`）
- 四轮胎压（`GET /api/feifan/gauge`，解码 `0x31F` / `0x219`）
- 芯片温度（`GET /api/system/chip-temp`，复用板载传感器）
- Wi-Fi 中继 + 电源策略（`/api/wifi/uplink`、`/api/wifi/power`）
- 功能开关 / 模块总开关（`/api/system/module-switch`；停用需 P 挡，停用后不发任何车控帧；三语网页设置页有独立面板）
- 重启记录 / 启动诊断（`/api/system/reboot-record`、`/api/system/boot-diagnostics`）
- 无限距离召唤 SRU 强化：保留 `/api/summon-range/*` 与 `/api/sru/*` 双接口；SNA 位不否决 `0x309`、非法 `0x309` 不覆盖上一帧、自收帧丢弃、召唤期间队列放行
- Service Mode 统计补齐 App 兼容字段与 `/api/service-mode/eapnr` 别名

详细移植说明与字段对照见 [`docs/固件-v3.39.0-移植说明.md`](docs/固件-v3.39.0-移植说明.md)、[`docs/固件扩展-sru1-all.md`](docs/固件扩展-sru1-all.md)、[`docs/无限距离召唤-sru.md`](docs/无限距离召唤-sru.md)、[`docs/电池电量与健康度.md`](docs/电池电量与健康度.md)。

## 快速开始

1. 按芯片选包：P4 **v3.x** → REV3；P4 **v1.x** → REV1。不确定先试 REV3。
2. 通过 [P4管家 P4CAN Companion](https://github.com/Kaiser-DMr/p4can-companion) 的「设置 → 固件升级」或设备热点 `192.168.4.1` 的网页 OTA 刷入 `.bin`；**不要选 `.merged.bin`**（含分区表与 bootloader）。
3. 刷完看 `GET /api/system/stats` 的 `fwVersion` 应为 `v3.39.0-eapnr7-batt2-sru1-all`。
4. 首次刷写或更换线束后，在「设置 → CAN GPIO」确认三路 RX：默认 `BODY 20/21、CHASSIS 22/23、PARTY 26/27`；X179 线束为 `BODY 4/5、CHASSIS 2/3、PARTY 26/27`。
5. 需要重启修复时，在 App 或网页「Service Mode」打开「恢复 TLSSC」；车辆发出一次 `0x331` 后自动建立缓存，之后每次车辆唤醒自动补发。

```bash
# Build command verified for the v3.39.0 baseline source
cp -R source/p4can-3390-eapnr /tmp/P4-CAN-Universal-v3.39.0-eapnr
arduino-cli compile \
  --fqbn "esp32:esp32:esp32p4:ChipVariant=postv3,FlashSize=32M,PartitionScheme=app5M_fat24M_32MB,PSRAM=enabled,USBMode=hwcdc,CDCOnBoot=cdc,FlashMode=qio" \
  --output-dir /tmp/p4can-out \
  /tmp/P4-CAN-Universal-v3.39.0-eapnr

# REV1.X uses ChipVariant=prev3
```

改网页后需重新生成内嵌资源：在 `source/p4can-3390-eapnr` 下运行 `python3 tools/build_dashboard.py`，再用上面的编译命令重新生成 `*.ino.bin`（即 OTA 包）。

## 接口速查

| 模块 | 主要接口 |
|---|---|
| 灯光（远光 / 后雾爆闪、氛围灯） | `GET /api/lighting/stats`、`POST /api/lighting/update` |
| SmartShift | `GET /api/smartshift/stats`、`POST /api/smartshift/update`、`GET /api/smartshift/log` |
| 座椅 | `GET /api/seat/stats`、`POST /api/seat/action`、`POST /api/seat/config` |
| 无限距离召唤 | `GET /api/sru/stats`、`POST /api/sru/config`（兼容 `/api/summon-range/stats|update`） |
| 胎压 / 电池 / 芯片温度 | `GET /api/feifan/gauge`、`GET /api/battery/stats`、`GET /api/system/chip-temp` |
| 功能开关 / 重启记录 | `/api/system/module-switch`、`/api/system/reboot-record`、`/api/system/boot-diagnostics` |
| Wi-Fi 中继 / 电源 | `/api/wifi/uplink`、`/api/wifi/power` |
| Service Mode / EAP | `/api/service-mode/stats|enter|restore|anti-restart|eapnr` |

## 仓库结构

- `firmware/`：OTA 包与 `SHA256SUMS.txt`
- `source/p4can-3390-eapnr/`：v3.39.0 基线 + 全部移植（当前推荐）
- `source/p4can-3353-zh-eapnr4/`、`source/p4can-3353-en-eapnr4/`、`source/t2can-3303-batt2/`：旧版与 T2CAN 源码（回滚）
- `docs/`：根因、接口、移植说明与历史版本记录
- `tests/`：v3.35.3 时期的旧主机测试（`eap_norestart` / `sru` / 爆闪等）；v3.39.0 的测试在 `source/p4can-3390-eapnr/tests/`；[`NOTICE.md`](NOTICE.md) 为第三方声明，[`LICENSE`](LICENSE) 为 GPL-3.0

## 验证与边界

- **已验证**：v3.39.0 两包（REV3 / REV1）用 arduino-cli 1.6.0 + arduino-esp32 3.3.12 编译通过；三语网页 JS 语法检查通过、内嵌 gzip 与 HTML 一致；电池纯逻辑/运行时、service_settings 与 SRU 主机测试通过。发布包与从源码重编的结果不是逐字节一致，见下方「构建可复现性」。
- **未实车验证**：本次移植模块（胎压、电池、Wi-Fi 中继/电源、功能开关、重启记录、SRU 修正）以及上游 v3.39.0 自带的灯光/座椅/SmartShift v6/R79 改动，都只做了编译与主机逻辑测试；Wi-Fi 中继/电源也未在带 C6 的板子上实机跑过。
- **SRU 的边界**：把 `0x3DB` 手机坐标替换成 `0x309` 车坐标只能骗过车端距离判断；中国区 2026.26 之后 Tesla App 侧的 15 米手机定位圈属于手机端判定，CAN 改写无法绕过，请勿把它当作「任意距离遥控」。驻车并全程观察车辆，随时准备松手。
- **操作安全**：涉及座椅、换挡、灯光与召唤的功能会让车动作，首次请在 P 挡、封闭场地确认周围安全再试；不要在公共道路使用爆闪或强制远光。

## 构建可复现性

按 README 的命令可以编出可用的 `.bin`，但与 `firmware/` 的发布包**不是逐字节相同**：发布包嵌入了编译路径 `/tmp/fwbuild390final/P4-CAN-Universal-v3.39.0-eapnr` 与编译时间（`strings` 可见），重编产物大小也差 16 字节。具体数字和复现方法见 [`docs/build-reproducibility.md`](docs/build-reproducibility.md)。

## 许可

GPL-3.0，见 [`LICENSE`](LICENSE)；上游基线 [06066060606060/P4can-universal-unlock](https://github.com/06066060606060/P4can-universal-unlock)，第三方声明见 [`NOTICE.md`](NOTICE.md)。配套 App 在 [Kaiser-DMr/p4can-companion](https://github.com/Kaiser-DMr/p4can-companion)。

**如果这个项目对你有用，欢迎点亮 Star；想跟进新包可 Watch Releases，复现问题或提改进请开 [Issue](https://github.com/Kaiser-DMr/p4can-firmware-ban-reboot-fix/issues)。**

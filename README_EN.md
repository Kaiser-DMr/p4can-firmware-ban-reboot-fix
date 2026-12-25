<!-- README_SYNC: source=working-tree; updated=2026-12-23 -->
<p align="center"><a href="./README.md">简体中文</a> · English</p>

# P4CAN Firmware · No-Reboot Fixes

A P4-CAN Universal firmware fork for Tesla Model 3 / Y / Model Y L that fixes the head-unit reboot loop after enabling Banned Vehicle / TLSSC Restore, and adds battery, TPMS, chip temperature, Wi-Fi relay, feature switch, reboot record and unlimited-summon utilities.

<p align="center">
  <a href="https://github.com/Kaiser-DMr/p4can-firmware-ban-reboot-fix/stargazers"><img src="https://img.shields.io/github/stars/Kaiser-DMr/p4can-firmware-ban-reboot-fix?style=flat-square&logo=github&label=Stars" alt="GitHub Stars"></a>
  <a href="https://github.com/Kaiser-DMr/p4can-firmware-ban-reboot-fix/releases/latest"><img src="https://img.shields.io/github/v/release/Kaiser-DMr/p4can-firmware-ban-reboot-fix?style=flat-square&label=Release" alt="Latest release"></a>
  <a href="https://github.com/06066060606060/P4can-universal-unlock"><img src="https://img.shields.io/badge/base-v3.39.0-blue?style=flat-square" alt="Upstream base"></a>
  <a href="./LICENSE"><img src="https://img.shields.io/badge/license-GPL--3.0-orange?style=flat-square" alt="License GPL-3.0"></a>
  <img src="https://img.shields.io/badge/board-ESP32--P4-lightgrey?style=flat-square" alt="ESP32-P4">
</p>

**If this firmware saves you from reboots or repeated manual work, a Star helps others find it. Questions, field reports and patches are welcome in Issues.**

> [!WARNING]
> Not affiliated with, endorsed by, or sponsored by Tesla, Inc. Modifying CAN bus configuration may violate local laws, affect warranty, or create safety risk. **Use entirely at your own risk**, only while parked or on a closed course. Several features are not vehicle-validated; read “Verification and limits” below before flashing.

## Download: v3.39.0 baseline (latest)

Built on the **v3.39.0 Prerealease** of `06066060606060/P4can-universal-unlock`, with all custom features carried over. One multilingual image embeds EN / Simplified Chinese / Traditional Chinese web dashboards (no separate zh/en binaries). Release: [fw-v3.39.0](https://github.com/Kaiser-DMr/p4can-firmware-ban-reboot-fix/releases/tag/fw-v3.39.0).

| File | Chip | Web languages | Size | SHA-256 (first 12) |
|---|---|---|---|---|
| [`P4CAN-v3.39.0-eapnr7-batt2-sru1-all-OTA-REV3.X.bin`](firmware/P4CAN-v3.39.0-eapnr7-batt2-sru1-all-OTA-REV3.X.bin) | P4 **v3.x** | EN / 中文 / 繁體 | 1,890,464 | `f650d02a6d6b` |
| [`P4CAN-v3.39.0-eapnr7-batt2-sru1-all-OTA-REV1.X.bin`](firmware/P4CAN-v3.39.0-eapnr7-batt2-sru1-all-OTA-REV1.X.bin) | P4 **v1.x** | EN / 中文 / 繁體 | 1,888,736 | `deb6f61399b0` |

Checksums live in [`firmware/SHA256SUMS.txt`](firmware/SHA256SUMS.txt). Older v3.35.3 `eapnr7-batt2-sru1-all`, `eapnr4-batt2` and T2CAN packages remain under `firmware/` for rollback.

## Why this repo exists

The head unit reads its DAS configuration (`0x331` on CHASSIS, 6 bytes) **once at boot**. The stock restore path only rewrites and echoes a frame after the car sends one. If no patched frame exists at the moment the head unit boots, it latches the ban and reboots — the familiar Park-gear reboot loop.

This repo started fixing that with the 3.35.3 `eapnr` line (replay only after a vehicle wake, yield instead of ending the window, resume after 6 s of silence, bounded re-arm). **The v3.39.0 baseline now ships its own EAP anti-restart engine** (`eap_anti_restart.h`: wake re-arm, gear-stalk yield, single-lock epoch fix), so the old `eap_norestart.h` only remains in the v3.35.3 sources. See [`docs/免重启-根因与修复-eapnr5.md`](docs/免重启-根因与修复-eapnr5.md) for the root-cause history.

## What is in this build

**From upstream v3.39.0**
- Trilingual web dashboard: EN / zh-CN / zh-TW, switched via `/api/dashboard/language`
- New lighting module (`/api/lighting/stats|update`): high-beam strobe supports both stalk cars (`0x249`) and stalkless cars (`0x3C2` steering-wheel high-beam button); rear fog strobe defaults to **double-press left scroll wheel**, with the legacy gesture still selectable; trigger modes, duration, half-period and ambient lighting are configurable
- SmartShift v6: brake bypass, per-brake-cycle shift limit, scroll-wheel D/R mappings, right-wheel press-to-P, Park radar thresholds/rear clearance/brake-light sync, bounded retransmission, logs and config migration
- Seat control (`/api/seat/stats|action|config`), opening-door hazard lights (`/api/door-hazard/*`), R79 Hardcore echo and Summon Test, DCAS / FSD speed offset (`/api/max-offset/*`)
- R79 Mode 1 restored to v3.29.3 FIFO behavior; TSL9 scroll complete-on-warning-clear balancing; ISA suppression no longer requires AP state

**Ported back by this repo**
- Battery SOC / health (slow-snapshot `battery` group + `GET /api/battery/stats`)
- Four-wheel TPMS (`GET /api/feifan/gauge`, decodes `0x31F` / `0x219`)
- Chip temperature (`GET /api/system/chip-temp`, reuses onboard sensor)
- Wi-Fi relay + power policy (`/api/wifi/uplink`, `/api/wifi/power`)
- Feature switch / module master switch (`/api/system/module-switch`; disabling requires Park and blocks all vehicle-control frames; dedicated panel in all three web dashboards)
- Reboot record / boot diagnostics (`/api/system/reboot-record`, `/api/system/boot-diagnostics`)
- Hardened SRU: keeps both `/api/summon-range/*` and `/api/sru/*`; SNA bit no longer rejects `0x309`, invalid `0x309` keeps the last fix, self-echo is dropped, and summon TX admissions allow `0x3DB` when the queue has room
- Service Mode stats extended with App-compatible fields and a `/api/service-mode/eapnr` alias

Details and field maps: [`docs/固件-v3.39.0-移植说明.md`](docs/固件-v3.39.0-移植说明.md), [`docs/固件扩展-sru1-all.md`](docs/固件扩展-sru1-all.md), [`docs/无限距离召唤-sru.md`](docs/无限距离召唤-sru.md), [`docs/电池电量与健康度.md`](docs/电池电量与健康度.md).

## Quick start

1. Pick the package for your chip: P4 **v3.x** → REV3; P4 **v1.x** → REV1. If unsure, try REV3 first.
2. Flash the `.bin` through [P4CAN Companion](https://github.com/Kaiser-DMr/p4can-companion) (Settings → Firmware update) or the device web page at `192.168.4.1` (OTA). **Do not pick `.merged.bin`** (it contains partition table and bootloader).
3. Confirm `GET /api/system/stats` reports `fwVersion` = `v3.39.0-eapnr7-batt2-sru1-all`.
4. After first flash or rewiring, check Settings → CAN GPIO for all three RX pins: default `BODY 20/21, CHASSIS 22/23, PARTY 26/27`; X179 harness `BODY 4/5, CHASSIS 2/3, PARTY 26/27`.
5. For the no-reboot fix, enable TLSSC Restore in Service Mode (App or web). The P4 caches its first observed `0x331` and replays on later vehicle wakes.

```bash
# Build command verified for the v3.39.0 baseline source
cp -R source/p4can-3390-eapnr /tmp/P4-CAN-Universal-v3.39.0-eapnr
arduino-cli compile \
  --fqbn "esp32:esp32:esp32p4:ChipVariant=postv3,FlashSize=32M,PartitionScheme=app5M_fat24M_32MB,PSRAM=enabled,USBMode=hwcdc,CDCOnBoot=cdc,FlashMode=qio" \
  --output-dir /tmp/p4can-out \
  /tmp/P4-CAN-Universal-v3.39.0-eapnr

# REV1.X uses ChipVariant=prev3
```

Regenerate embedded web resources after editing dashboards: run `python3 tools/build_dashboard.py` inside `source/p4can-3390-eapnr`, then rerun the compile command above to produce the `*.ino.bin` OTA image.

## API map

| Module | Main endpoints |
|---|---|
| Lighting (high-beam / rear-fog strobe, ambient) | `GET /api/lighting/stats`, `POST /api/lighting/update` |
| SmartShift | `GET /api/smartshift/stats`, `POST /api/smartshift/update`, `GET /api/smartshift/log` |
| Seats | `GET /api/seat/stats`, `POST /api/seat/action`, `POST /api/seat/config` |
| Unlimited Summon | `GET /api/sru/stats`, `POST /api/sru/config` (also `/api/summon-range/stats|update`) |
| TPMS / battery / chip temp | `GET /api/feifan/gauge`, `GET /api/battery/stats`, `GET /api/system/chip-temp` |
| Feature switch / reboot record | `/api/system/module-switch`, `/api/system/reboot-record`, `/api/system/boot-diagnostics` |
| Wi-Fi relay / power | `/api/wifi/uplink`, `/api/wifi/power` |
| Service Mode / EAP | `/api/service-mode/stats|enter|restore|anti-restart|eapnr` |

## Repository layout

- `firmware/`: OTA packages and `SHA256SUMS.txt`
- `source/p4can-3390-eapnr/`: v3.39.0 baseline + all ports (recommended)
- `source/p4can-3353-zh-eapnr4/`, `source/p4can-3353-en-eapnr4/`, `source/t2can-3303-batt2/`: older / T2CAN sources (rollback)
- `docs/`: root-cause notes, API notes, porting notes and release history
- `tests/`: legacy v3.35.3 host tests (eap_norestart / SRU / strobes); v3.39.0 tests live in `source/p4can-3390-eapnr/tests/`; [`NOTICE.md`](NOTICE.md) lists third-party notices, [`LICENSE`](LICENSE) is GPL-3.0

## Verification and limits

- **Verified**: both v3.39.0 packages (REV3 / REV1) compile with arduino-cli 1.6.0 + arduino-esp32 3.3.12; trilingual dashboard JS passes syntax checks and embedded gzip matches the HTML sources; battery pure/runtime, service_settings and SRU host tests pass. The release binaries are not bit-identical to a clean rebuild from source — see "Build reproducibility" below.
- **Not vehicle-validated**: the ported modules (TPMS, battery, Wi-Fi relay/power, feature switch, reboot record, SRU tweaks) and upstream v3.39.0 changes (lighting, seats, SmartShift v6, R79) have only been compiled and host-tested. Wi-Fi relay/power has not been run on a board with a C6 either.
- **SRU limit**: replacing phone coordinates in `0x3DB` with vehicle coordinates from `0x309` only fools the car-side distance check. The ~15 m phone geofence enforced by the Tesla App in China (2026.26+) lives on the phone side; CAN rewriting cannot bypass it. Do not treat SRU as arbitrary-range remote control; stay parked, watch the car, and be ready to release.
- **Safety**: seats, shifting, lighting and summon can move the vehicle. Test first in Park on a closed course; do not use strobes or forced high beam on public roads.

## Build reproducibility

The README command builds a working `.bin`, but it is **not byte-identical** to the released package: the release embeds the build path `/tmp/fwbuild390final/P4-CAN-Universal-v3.39.0-eapnr` and build time (`strings` shows both), and the rebuilt image is 16 bytes smaller. See [`docs/build-reproducibility.md`](docs/build-reproducibility.md) for numbers and options.

## License

GPL-3.0, see [`LICENSE`](LICENSE). Upstream baseline: [06066060606060/P4can-universal-unlock](https://github.com/06066060606060/P4can-universal-unlock); third-party notices in [`NOTICE.md`](NOTICE.md). Companion app: [Kaiser-DMr/p4can-companion](https://github.com/Kaiser-DMr/p4can-companion).

**If this project helps you, a Star is appreciated; Watch Releases for new builds, and open an [Issue](https://github.com/Kaiser-DMr/p4can-firmware-ban-reboot-fix/issues) for bugs or ideas.**

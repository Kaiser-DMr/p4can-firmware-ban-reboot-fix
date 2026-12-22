# P4-CAN Universal Unlock v3.39.0

R79 Mode 1 transport uses the v3.29.3 ordinary TWAI FIFO behavior: selected 0/2 ms enqueue wait, Summon READY/ACTIVE timeout queue purge and immediate retry, followed by bounded 5/15/30 ms recovery. New RX MUX1 traffic does not interrupt this wait or revoke an already queued R79 frame. Explicit injection/maintenance blocks and current vehicle profiles remain effective. The MUX2 quiet slot keeps its configurable delay (150 ms default) and 340 ms limit. No native priority-slot or queued-frame generation/permission-expiry filtering is applied to this R79 path. Host differential regression: `python3 tests/test_r79_queue_preservation_host.py` (Linux g++/cc).

The ultimate solution for accessing all features using an ESP32-P4/C6 board + 3 × SN65HVD230 CAN transceivers.

DOESN'T WORK CORRECTLY BEFORE 2026.20 Update

[Dashboard Simulation](https://06066060606060.github.io/T-Unleash_APP/dashboard_demo.html)  
[仪表板模拟](https://06066060606060.github.io/T-Unleash_APP/dashboard_demo.zh-CN.html)

**Update 3.39.0** 
- Added FSD state and EU FSD improvement 
- Added toggle to disable summon on 44.1 
- Added TW translation 
- Removed non working features 
Feature ported from Baicyber fork. 
- Added new lighting Settings 
- Added Opening door lights feature 
- Added Seat control, Massage 
- Improved smartshift 
- Added Unlimited summon test 
- Added tlssc reboot fix 



**Update 3.35.5**
- Fix TLSSC Restore MCU reboot
- FSD visualisation can be disabled using driver door button!
- lighting option (High Beam Strobe and Rear Fog Strobe)
- Model YL Profile renamed Model Y/YL 2026


**Update 3.35.3**  
- Added Lighting option (Experimental)  
- Added Fix R79 injection error after AP disengage/reengage.  
- 
**Update 3.35.2**
- Added GPIO Settings.
- Added Battery Preheating Beta.
- Added experimental SmartShift feature from github.com/kl79613/P4Can-automatic-shifting
- Add FSD visualisation settings. (This will block AP & cause some autopark error!)  
- Added the S3XY action FSD Visualisation.
- Added Service mode entry.
- Organized settings for a better overview
- Added S3XY actions AP Lane Change
- Added zh-CN Variant
  and many more improvements check the changelog.


**Highlights:**

- Nag-killer
- Advanced EAP (automatically activates the turn signal in NOA)
- EU unlock (bypass R79 EU restrictions)
- Summon Unlock (±85 m) — ESP32-P4 stability fix
- Activate TLSSC if unavailable in your region
- Continuous AP (experimental)
- ISA chime suppression
- Country / Map Region Spoof
- Pedal map settings
- S3XY Button Bluetooth Support (some fixes still needed)
- Toggle to restore the “Confirm Free Lane Change” setting (doesn't work in the EU; use Auto Blinker)
- Option to disable Driver Monitoring

A valid EAP/FSD subscription is required for some features.

Multiple operating modes supporting five vehicle profiles for Model 3/Y/YL.

**Android mobile dashboard:** [Download the Android APK](https://github.com/06066060606060/t2can-universal-unlock/releases/tag/android_1.2.1)

## Wiring

| Physical bus | Controller | TX | RX |
| --- | --- | --- | --- |
| CAN 1 BODY | TWAI 0 | GPIO20 | GPIO21 |
| CAN 2 CHASSIS | TWAI 1 | GPIO22 | GPIO23 |
| CAN 3 PARTY | TWAI 2 | GPIO26 | GPIO27 |

**For Model Y/YL after April 2026:**(Use YL Profile)  
| Physical bus | Controller | TX | RX |
| --- | --- | --- | --- |
| CAN 1 VH | CAN 1 | GPIO20 | GPIO21 |
| CAN 2 BODY | CAN 2 | GPIO22 | GPIO23 |
| CAN 3 PARTY | CAN 3 | GPIO26 | GPIO27 |

<p align="left">
  <img width="300" alt="697721141-7cbf03c8-ebb4-41c9-b624-cad1b8879684" src="https://github.com/user-attachments/assets/68148b49-c256-4757-8ce5-80724e55a58d" />
</p>

### Recommended hardware setup

Recommended setup for maximum performance and stability:

- ESP32-P4 + 3 × SN65HVD230
- 120-ohm resistors removed
- High-speed mode enabled

<p align="left">
  <img width="165" alt="SN65HVD230 high-speed mode configuration" src="https://github.com/user-attachments/assets/de1fab24-3905-4dbf-b603-205c5784e361">
   <img width="200" alt="ESP32-P4 board" src="https://github.com/user-attachments/assets/b2f7f3c3-9c50-4bff-a29d-fbed4a528866">
</p>

Hardware links:

- [Amazon — link 1](https://link.amazon/B05fkkBto)
- [Amazon — link 2](https://link.amazon/B0eL8me5V)

## Build

Use Arduino-ESP32 3.3.12 with the following settings:

- Board: `ESP32P4 Dev Module`
- Chip variant: **Check your chip revision**
- Flash size: 32 MB
- Partition scheme: `app3M_fat16M_16MB`
- PSRAM: enabled
- USB mode: Hardware CDC/JTAG
- CDC on boot: enabled

postv3:
```text
esp32:esp32:esp32p4:ChipVariant=postv3,FlashSize=32M,PartitionScheme=app3M_fat9M_16MB,PSRAM=enabled,USBMode=hwcdc,CDCOnBoot=cdc,FlashMode=qio
```
prev3:
```text
esp32:esp32:esp32p4:ChipVariant=prev3,FlashSize=32M,PartitionScheme=app3M_fat9M_16MB,PSRAM=enabled,USBMode=hwcdc,CDCOnBoot=cdc,FlashMode=qio
```

### Chip revision

Check your ESP32-P4 chip revision and build with correct settings: **V1.X or V3.X**.

<p align="left">
  <img width="150" alt="ESP32-P4 chip revision reference" src="https://github.com/user-attachments/assets/31ea6408-9702-4741-8c8c-eb6e9a7402b7">
   <img width="150" alt="ESP32-P4 revision screenshot" src="https://github.com/user-attachments/assets/fd9561af-b6ea-43ff-9279-cd1bedd10084">
</p>


## ☕ Support the Project

<p align="left">
  <a href="https://tesla-mods.fkey.id/">
    <img height="30" alt="Donate with Crypto" src="https://img.shields.io/badge/Crypto-Donate-F7931A?style=for-the-badge&amp;logo=bitcoin&amp;logoColor=white">
  </a>
  <a href="https://www.paypal.com/donate/?hosted_button_id=Q2YMMMJYTAPJE">
    <img height="30" alt="Donate with PayPal" src="https://img.shields.io/badge/PayPal-Donate-00457C?style=for-the-badge&amp;logo=paypal&amp;logoColor=white">
  </a>
  <a href="https://www.buymeacoffee.com/xbmod">
    <img height="30" alt="Buy Me a Coffee" src="https://cdn.buymeacoffee.com/buttons/v2/default-yellow.png">
  </a>
</p>

  **各位，开发这个很不容易，费了好大劲，请大家适当赞赏，让我有持续更新的动力**  
<p align="left">
<img width="250" alt="368" src="https://github.com/user-attachments/assets/003791f1-f670-44b9-8728-73e8b48a24a6" />

</p>


## Discord

[Join the project Discord server](https://discord.gg/euPbYG8Npc)

## License

GNU GPL v3 or later. See [LICENSE](LICENSE).


### Dashboard language and builds

English, Simplified Chinese and Traditional Chinese are embedded together. Settings > Language selects
the dashboard globally for the board, saved across restarts. With no preference,
English is served. A language change reloads the page without rebooting the board.
Reset Firmware Settings clears the language preference back to English.

Edit `dashboard_source.html`, `zh-CN/dashboard_source.zh-CN.html` and
`zh-TW/dashboard_source.zh-TW.html` separately.
Run `python tools/build_dashboard.py` to regenerate `index_html.h` (English and
Chinese-header includes), `index_html_zh.h` (Simplified Chinese) and
`index_html_tw.h` (Traditional Chinese). Arduino IDE uses these
checked-in headers; rerun the generator after editing HTML before an IDE build.

`Compile-P4-All-Variants.cmd` automatically regenerates all three compressed pages in
isolated build copies, compiling one multilingual firmware per REV1.X/REV3.X.
Only four outputs are copied to Final-Build: OTA and FULLFLASH for each revision.
`Compile-P4-REV3.cmd` uses the same multilingual process for REV3.X only. Source HTML
and the project's generated headers are not overwritten by these build scripts.
A successful default build removes the temporary build_variants folder; failed
builds retain logs, and custom output directories are preserved.

GET `/api/dashboard/language` returns the selected `language` (`en`, `zh-CN` or `zh-TW`).
POST `/api/dashboard/language?language=zh-CN` saves Chinese; use `language=en` for
English; use `language=zh-TW` for Traditional Chinese. Existing saved English
and Simplified selections are retained. The setting only changes dashboard
delivery, not CAN behavior.


Traditional Chinese source and demo are in `zh-TW/`. Their wording is adapted
from the supplied P4-CAN-v3.35.3-traditional-preview.html, with current controls
retained. All demos include cross-links for the three language choices.


### TLSSC Restore timing

Service mode includes optional Force injection and an Interval (ms) field,
default 150 ms, range 10–60000 ms. Normal Restore continues to skip incoming
0x331 when DAS_autopilot and DAS_autopilotBase already equal 3. Force injection
requires the Restore master and periodically replays the latest real DLC6/8
payload, preserving all unrelated bytes and forcing those two fields to 3.
Its first eligible transmission is immediate; later attempts use the interval,
including failed enqueue attempts. It uses PARTY for Model Y/YL 2026 and CHASSIS
for other profiles. No frame is fabricated before receiving a template.

The force toggle and interval persist in features/restoreReplay; the retired
restoreForce key is ignored. Force is OFF on the first update, even if the
previously removed feature once had saved settings. Bus/profile changes,
recovery, transport hold, passive mode and Restore OFF invalidate templates.
A new valid reception is then required. Changing only the interval retains the
last received template. POST `/api/service-mode/force?enabled=1&intervalMs=150`
saves the force settings; GET `/api/service-mode/stats` includes restoreForce
and restoreIntervalMs. The existing Reset Firmware Settings clears them.


### R79 Mode > Summon version override

The Summon card independently enables CHASSIS 0x259 APP_status override of
APP_summonVersionIdentifier (little-endian bits42–43), selecting raw 1 or 2.
Default is OFF/value1; OFF preserves the incoming frame and both settings are
saved in features/sumVersion. A live readback displays raw 0–3, or unavailable
when the status checksum is invalid, older than 3 seconds or from an older CAN
epoch. This override remains independent of Disable All R79 Injections.

Echo authorization requires fresh real PARK from 0x118, or the existing
confirmed Summon monitor with fresh valid ACA and SPR. Unknown/stale PARK,
manual driving and AP driving without Summon do not authorize it. The legacy
compatibility PARK timeout is never used. Standard controller/passive-mode,
administrative-hold, source-age (100 ms), recovery-epoch and applicable CAN queue
admission checks remain. Only matching standard CHASSIS DLC8 DATA frames are
observed; BODY/PARTY copies are not modified.

A changed version advances APP_statusCounter (bits52–55) modulo 16 and recomputes
APP_statusChecksum (byte7: ID bytes + data bytes0–6 modulo 256). All other fields
are preserved. The checksum matched eight 0x259 frames in the supplied raw
CAN_Research_Capture_3.csv. No echo is needed when the selected value is already
present. The supplied JSON/DBC definitions agree on positions; the DBC labels 1
ACTUALLY_SMART_SUMMON and supplies no enum label for raw 2. Vehicle acceptance
remains unverified.

GET `/api/summon-version/stats` reports enabled, value, gateAllowed, stock and TX
counters. POST `/api/summon-version/update?enabled=1&value=2` saves the selection;
use enabled=0 to stop this override. Page visibility does not control injection.


### Summon Test (vehicle GPS to phone GPS)

R79 Mode > Summon includes a saved Summon Test switch (OFF by default).
On CHASSIS only, a received standard DLC8 0x309 UI_locationStatus caches the
vehicle's latitude/longitude. Each received standard DLC8 0x3DB
UI_phoneLocationStatus triggers an echo of those coordinates into UI_phoneLatitude
and UI_phoneLongitude, even when they already match the received phone position. No frame is generated on 0x309 reception or by a timer;
without a real 0x3DB there is no transmission. OFF preserves the phone location.

Model3_CH/ModelY_CH definitions agree: latitude is signed bits0–27, longitude is
signed bits28–56, both at 1e-6 degree. Those 57 bits are copied exactly, including
negative coordinates. Phone GPS accuracy bits57–63 remain stock because its
scale (0.5) differs from vehicle accuracy (0.2). No checksum/counter is defined
in these two supplied messages. Coordinates outside ±90/±180 degrees are rejected.

The cached fix expires after 3000 ms and must match the current CAN epoch,
vehicle profile and topology. Phone RX must be no older than 100 ms. Passive
mode, administrative hold, unavailable controllers and Disable EU/Summon
Injection prevent sends. This uses p4CanSendFrame, without a TEST/HardCore bypass;
existing Model YL CHASSIS TX restrictions remain. There is no additional AP/Park
gate. Identical coordinate payloads are echoed on each eligible received phone frame.

GET /api/r79/summon-test/stats returns enabled, sourceFresh, phoneFresh, blocked
and TX counters. POST /api/r79/summon-test/update?enabled=1 saves the toggle;
use enabled=0 to stop it. The features/sumGpsTest key is cleared by Reset Firmware
Settings. Readbacks and source caching do not depend on the page being open.
Host tests do not establish vehicle acceptance or physical GPS behavior.

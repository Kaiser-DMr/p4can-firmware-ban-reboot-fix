# Third-Party Notices

This repository ships modified firmware builds. Nothing here is original work from scratch.

## P4-CAN Universal Unlock

- Upstream: https://github.com/06066060606060/P4can-universal-unlock
- License: GNU GPL v3.0
- Baseline: **v3.35.3** (latest publicly available source at build time)
- The sources under `source/` are modified copies of this project. Local changes:
  - `headlight_strobe.h`, `rear_fog_strobe.h` — front headlight / rear fog strobe state machines,
    HTTP routes under `/api/headlight-strobe/*` and `/api/rear-fog-strobe/*`
  - `eap_norestart.h` — EAP/TLSSC `0x331` replay fix (`eapnr2`), documented in
    `docs/封禁重启修复-eapnr2.md`
  - Chinese builds regenerate `index_html.h` from the upstream `zh-CN/dashboard_source.zh-CN.html`
- The GPL v3.0 license of the upstream project applies to these builds and their sources.

## P4CAN Companion

- Related app: https://github.com/Kaiser-DMr/p4can-companion
- License: GPL v3.0
- Not bundled here; referenced only as the client for the HTTP endpoints.

## Trademarks

Tesla, Model 3, Model Y, Model S, Model X are trademarks of Tesla, Inc.
This project is not affiliated with, endorsed by, or sponsored by Tesla, Inc.

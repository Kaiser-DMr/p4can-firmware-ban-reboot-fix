# 构建可复现性记录（2026-12-25）

环境：arduino-cli 1.6.0，`esp32:esp32` 3.3.12。

按 README 的 FQBN 对 `source/p4can-3390-eapnr` 的副本做干净重编，两个变体都 exit 0，但产物和 `firmware/` 的发布包不是逐字节一致：

| 变体 | 本地重编 | 本地 SHA-256 | 发布包 | 发布包 SHA-256 |
|---|---|---|---|---|
| REV3 (`ChipVariant=postv3`) | 1,890,448 B | `f52ffd6e52c3ea5bd0f45716351d980bdf0ea383da26c6c6bb332274af0b49fa` | 1,890,464 B | `f650d02a6d6b660c8a30cf9b3d93c1cb9174b871ca47c48a56a68c4e17d7b192` |
| REV1 (`ChipVariant=prev3`) | 1,888,720 B | `c374b120cb7193cafcab675bf7a4dbded8bc954aea3a195cf6355d381e6b0dbe` | 1,888,736 B | `deb6f61399b0406a8b2eb0d917a0e261d1aeee7a39686c71ed86b446fe345919` |

两次都差 16 字节。`strings` 对比显示 `.bin` 里嵌入了编译时的绝对路径和日期时间：

- 发布包：`/tmp/fwbuild390final/P4-CAN-Universal-v3.39.0-eapnr/...`，`Dec 23 2026`，`01:14:50`
- 本地重编：`/private/tmp/P4-CAN-Universal-v3.39.0-eapnr/...`，`Dec 25 2026`，`18:05:10`

所以同一份源码在不同目录/时间编译会得到不同 SHA-256。建议二选一：

1. 在 CI 里固定路径、固定时间（`SOURCE_DATE_EPOCH`）再发布，并上传 build-evidence.json（命令、工具版本、路径、产物 SHA-256）。
2. 给 `compiler.cpp.extra_flags` / `compiler.c.extra_flags` 加 `-ffile-prefix-map=<绝对路径>=.` 等，去掉路径；日期时间由构建系统统一注入。

# Project Arcadia — Hardware Ports

Project Arcadia is a **shared handheld operating environment** (`src/`) with **per-device hardware ports** (`ports/`).
Authoritative device definitions live in [`more/devices.json`](../more/devices.json) — loaded directly by Project Arcadia Manager (`v2.2.3`).

> **Important:** A compiled CPU binary is **not** a completed port. Each hardware family has its own display panel drivers, input mappings, PMIC/battery drivers, audio codec, storage layout, and install method.

## Support Matrix

| Port | Target Hardware | SoC / Arch / RAM | Install Type | Vulkan | Status |
| :--- | :--- | :--- | :--- | :--- | :--- |
| [`r36s-hichip/`](r36s-hichip/PORT.md) | R36S V2.7 clone (`HC16E3100V20`) | HiChip E3100 · `mipsel` · 128 MB | Full OS image (`nzroot.img`) | None (no GPU) | **Latest `v2.2.3`** (`v2.1.5` HW-tested base pinned) |
| [`r36s-rk3326/`](r36s-rk3326/PORT.md) | R36S (`R36S-V12`, Panels 0–5), R36H | Rockchip RK3326 · `aarch64` · 1 GB | Userspace overlay only | Conditional (kernel 5.10+ / Panfrost / `libmali`) | **Experimental — hardware test pending** |
| [`r36s-a33/`](r36s-a33/PORT.md) | R36S clones (`GA36-MB`, `RD36_V1.2` `TFGPT001`) | Allwinner A33 · `armv7hf` · 512 MB–1 GB | Userspace overlay only (auto `TFGPT001` unlock/re-lock) | None (`Mali-400 MP2` is GLES 2.0 only) | **VM-verified (512 MB Cortex-A7) · physical test pending** |
| *Planned* | RK3566 handhelds | Rockchip RK3566 · `aarch64` · 1–2 GB | Not started | Conditional | **Planned (deferred until existing 3 targets are verified)** |

> **WARNING:** Rockchip RK3326, Allwinner A33, and HiChip E3100 are **NOT interchangeable**. Never flash an OS image or run HiChip disk/boot-sector tools (`Fix Card`, `Restore Stock OS`, `New Blank SD Card`) on a different SoC.

## What Ships in Each Port Folder

- **`r36s-hichip/`:** `PORT.md`, `console.conf`, `arcadia-moonlight.sh` (experimental `360p@30` helper). HiChip OS binaries live inside the `v2.2` release image (`v2.2.3`, with `v2.1.5` pinned); `nano_j2me_libretro.so` and `arcadia-j2me` standalone live in [`store/j2me/`](../store/j2me/).
- **`r36s-rk3326/`:** `PORT.md`, `console.conf`, `install-overlay.sh`, `arcadia-perf-tune.sh`, `arcadia-bt-pad.sh`, `arcadia-usbpad.sh`, `arcadia-usbmode.sh`, `arcadia-usbmtp.sh`, `arcadia-update-overlay.sh`, `arcadia-moonlight.sh` (`640×480@60` H.264, prefers `-platform rk`), and `bin/`:
  - `arcadia-home`, `arcadia-taskmgr`, `arcadia-xinput`, `arcadia-screen`, `arcadia-usbhid` (`aarch64`)
  - `nano_j2me_libretro.so` (`aarch64`, ARM64 JIT) + `.info` + MIT license
  - `native/*.arc` (10 cross-compiled `aarch64` C games)
  - *Note: `arcadia-j2me` standalone is HiChip MIPS-only and is not shipped in `r36s-rk3326/bin/`.*
- **`r36s-a33/`:** `PORT.md`, [`A33-COMPAT.md`](r36s-a33/A33-COMPAT.md), `console.conf`, `install-a33.bat`, `install-a33.ps1` (auto `TFGPT001` unlock/install/re-lock), `TfgptCard.psm1`, `tfgpt-card.bat`, `inspect-a33-img.bat`, `Project Arcadia.sh`, `install-overlay.sh`, `arcadia-perf-tune.sh`, `arcadia-bt-pad.sh`, `arcadia-usbpad.sh`, `arcadia-usbmode.sh`, `arcadia-usbmtp.sh`, `arcadia-update-overlay.sh`, `arcadia-moonlight.sh` (`640×480@30` H.264 CPU decode fallback), and `bin/`:
  - `arcadia-home`, `arcadia-taskmgr`, `arcadia-xinput`, `arcadia-screen`, `arcadia-usbhid` (`armv7hf` static musl)
  - `nano_j2me_libretro.so` (`armv7hf` + NEON interpreter) + `.info` + MIT license
  - `native/*.arc` (10 cross-compiled `armv7hf` static C games)
  - *Note: `arcadia-j2me` standalone is HiChip MIPS-only and is not shipped in `r36s-a33/bin/`.*

## Hardware Abstraction Layer (`src/platform/`)
New platform-specific hardware hooks (speaker amp sysfs, USB gadget/MTP/controller scripts, default games root, shoulder polarity) are isolated under [`src/platform/`](../src/platform/):
- `platform.h` — shared platform interface
- `hichip.c` — HiChip E3100 implementation (hardware-tested)
- `rk3326.c` — RK3326 stub (experimental)
- `a33.c` — Allwinner A33 stub (experimental)

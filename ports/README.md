# Project Arcadia — Hardware Ports

Project Arcadia is a **shared handheld operating environment** (`src/`) with **per-device hardware ports** (`ports/`).
Authoritative device definitions live in [`more/devices.json`](../more/devices.json) — loaded directly by Project Arcadia Manager.

> **Important:** A compiled CPU binary is **not** a completed port. Each hardware family has its own display panel drivers, input mappings, PMIC/battery drivers, audio codec, storage layout, and install method.

## Support Matrix

| Port | Target Hardware | SoC / Arch / RAM | Install Type | Status |
|---|---|---|---|---|
| [`r36s-hichip/`](r36s-hichip/PORT.md) | R36S V2.7 clone (`HC16E3100V20`) | HiChip E3100 · `mipsel` · 128 MB | Full OS image (`nzroot.img`) | **Hardware-tested (v2.1.5)** |
| [`r36s-rk3326/`](r36s-rk3326/PORT.md) | R36S (`R36S-V12`, Panels 0–5), R36H | Rockchip RK3326 · `aarch64` · 1 GB | Userspace overlay only | **Currently working on (experimental — untested on hardware)** |
| [`r36s-a33/`](r36s-a33/PORT.md) | R36S clone (`GA36-MB V1.0 / V1.2`) | Allwinner A33 · `armv7hf` · 512 MB | Userspace overlay only | **VM-verified (512 MB Cortex-A7) · physical test pending** |
| *Planned* | RK3566 handhelds | Rockchip RK3566 · `aarch64` · 1–2 GB | Not started | **Planned (deferred until existing 3 targets are verified)** |

> **WARNING:** Rockchip RK3326, Allwinner A33, and HiChip E3100 are **NOT interchangeable**. Never flash an OS image or run HiChip disk/boot-sector tools (`Fix Card`, `Open/Close Card`, `Restore Stock OS`) on a different SoC.

## What Ships in Each Port Folder

- **`r36s-hichip/`:** `PORT.md`, `console.conf` (HiChip binaries live inside the `v2.1.5` release image; `nano_j2me_libretro.so` and `arcadia-j2me` standalone live in [`store/j2me/`](../store/j2me/)).
- **`r36s-rk3326/`:** `PORT.md`, `console.conf`, `install-overlay.sh`, `arcadia-perf-tune.sh`, `arcadia-bt-pad.sh`, and `bin/`:
  - `arcadia-home` (`aarch64`), `arcadia-screen` (`aarch64`), `arcadia-usbhid` (`aarch64`)
  - `nano_j2me_libretro.so` (`aarch64`, ARM64 JIT) + `.info` + MIT license
  - `native/*.arc` (10 cross-compiled `aarch64` C games)
  - *Note: `arcadia-j2me` standalone is HiChip MIPS-only and is not shipped in `r36s-rk3326/bin/`.*
- **`r36s-a33/`:** `PORT.md`, [`A33-COMPAT.md`](r36s-a33/A33-COMPAT.md), `console.conf`, `install-overlay.sh`, `arcadia-perf-tune.sh`, `arcadia-bt-pad.sh`, and `bin/`:
  - `arcadia-home` (`armv7hf` static musl), `arcadia-screen` (`armv7hf` static), `arcadia-usbhid` (`armv7hf` static)
  - `nano_j2me_libretro.so` (`armv7hf` + NEON) + `.info` + MIT license
  - `native/*.arc` (10 cross-compiled `armv7hf` static C games)
  - *Note: `arcadia-j2me` standalone is HiChip MIPS-only and is not shipped in `r36s-a33/bin/`.*

## Hardware Abstraction Layer (`src/platform/`)
New platform-specific hardware hooks (speaker amp sysfs, USB gadget/MTP/controller scripts, default games root, shoulder polarity) are isolated under [`src/platform/`](../src/platform/):
- `platform.h` — shared platform interface
- `hichip.c` — HiChip E3100 implementation (hardware-tested)
- `rk3326.c` — RK3326 stub (experimental)
- `a33.c` — Allwinner A33 stub (experimental)

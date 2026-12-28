# Project Arcadia — Multi-SoC Ports

Arcadia OS is split into **shared frontend/apps** (`src/`) and **per-console hardware ports** (`ports/`).
At runtime, `arcadia-home` reads `/etc/arcadia/console.conf` (falling back to `/etc/nzeus/console.conf` and `/proc/device-tree/model`) and dynamically probes `/dev/fb0`, `/dev/input/event*`, `/sys/class/power_supply/*`, `/sys/class/backlight/*`, and ALSA mixer controls — so the exact same C codebase builds natively for all three major R36S / R36H hardware families.

## Supported & Planned Targets

| Port | Typical Boards / Models | SoC & CPU | RAM | GPU / Panel | Kernel / OS Base | J2ME (`nano_j2me`) Engine | Status |
|---|---|---|---|---|---|---|---|
| [`r36s-hichip/`](r36s-hichip/PORT.md) | R36S V2.7 clone (`HC16E3100V20`) | **HiChip E3100** (MIPS 74Kc, 1 core @ 900 MHz) | 128 MB | No GPU, 640×480 IPS | `nzeus-deck` (`linux-hichip` + Debian 12 `mipsel`) | **MIPS32 JIT** (`nj_jit_mips32.c`) | **Released (v2.1.5)** |
| [`r36s-rk3326/`](r36s-rk3326/PORT.md) | Genuine **R36S** (`R36S-V12`), **R36H**, Panels 0–5 | **Rockchip RK3326** (4× ARM Cortex-A35, `aarch64` @ 1.3–1.5 GHz) | 1 GB DDR3L | Mali-G31 MP2, 640×480 IPS DSI | `nzeus-deck` `v1.0-beta.5-rk3326` (Linux 7.2 + Debian 12 `arm64`) **or** ArkOS / dArkOS / ROCKNIX overlay | **ARM64 JIT** (`nj_jit_arm64.c`) | **PC-built binaries (`aarch64`) — awaiting hardware test** |
| [`r36s-a33/`](r36s-a33/PORT.md) | R36S clone (`GA36-MB V1.0 / V1.2`), K36/A33 variants | **Allwinner A33** (4× ARM Cortex-A7, `armv7hf` @ 1.2 GHz) | 512 MB DDR3 | Mali-400 MP2, 640×480 IPS DSI (JD9366 / NV3051D) | Overlay on stock EmuELEC 4.7 (`sunxi 3.4.39`) / `ga36-bsp` / `goodluckOS` | **ARMv7+NEON interpreter** | **PC-built binaries (`armv7hf`) — awaiting hardware test** |

## Most Popular R36S / R36H Hardware Configurations

### 1. Genuine R36S & R36H (Rockchip RK3326)
- **Boards:** `R36S-V12` (2023-08-18, dual-RAM `2× Samsung K4B4G1646E`), `R36H` (horizontal shell, same RK3326 + RK817 PCB lineage).
- **Display panels (same 640×480 4:3 IPS, different DSI init DTBs):**
  - **Panel 0** — Original 2023 stock panel (`rk3326-r35s-linux.dtb`)
  - **Panel 1 / 2 / 3** — Early 2024 supply revisions
  - **Panel 4** — Most common late-2024 / 2025–2026 revision (`Screen V4` / `mipi-panel.dtbo.r36s-panel4`)
  - **Panel 5** — Newer 2025–2026 revision used on late R36S & clone-adjacent Y3506/Soy Sauce batches
- **PMIC & Audio:** Rockchip **RK817** (`rk817-battery`, `rk817-charger`, `rk817-codec`, mixer control `Playback`).
- **Sticks & Buttons:** Independent dual analog sticks on SARADC channels 0–3 (`EV_ABS`), 19 GPIO buttons, standard L1/L2/R1/R2 polarity (`swap_lr_music=0`).
- **Popular OSes:** ArkOS (AeolusUX multipanel), dArkOS, ROCKNIX, AmberELEC, and **`nzeus-deck` `v1.0-beta.5-rk3326`** (mainline Linux 7.2 + Debian 12 `arm64`).

### 2. R36S Allwinner A33 Clones (`GA36-MB`)
- **Boards:** `GA36-MB V1.0` (20250730), `GA36-MB V1.2`, and A23/A33 Gaminja/K36 rebadges.
- **SoC & RAM:** Allwinner A33 (quad-core Cortex-A7, **32-bit `armv7hf`**), typically **512 MB DDR3** (cannot run 64-bit ArkOS!).
- **PMIC & Audio:** X-Powers **AXP223** (`axp20x-battery`, `axp20x-usb`) + sunxi audio codec (`DAC Playback Volume` / `Headphone`).
- **Display:** 640×480 IPS MIPI-DSI (`JD9366` / `NV3051D` family, driven by `script.bin` on stock sunxi 3.4.39 or mainline DRM on `ga36-bsp`).
- **Warning:** Never flash a Rockchip RK3326 ArkOS/ROCKNIX image onto an Allwinner A33 board — it will black-screen because both the CPU architecture (`armv7` vs `arm64`) and bootloader/DTB format are completely incompatible.

### 3. R36S V2.7 HiChip Clone (`HC16E3100V20`)
- Single-core **HiChip E3100 (MIPS 74Kc, 128 MB RAM)**, zero GPU, shared-trace analog sticks (digital mirror of D-Pad & ABXY), flipped L/R shoulder polarity in Music (`swap_lr_music=1`).
- Primary hardware-tested target of **Arcadia OS v2.1.5**.

## Cross-Compiled Binaries

Each port folder ships prebuilt binaries (when built) under `ports/<port>/bin/`:
- `arcadia-home` — Arcadia OS frontend (auto-reads `/etc/arcadia/console.conf` and `/proc/device-tree/model`)
- `arcadia-j2me` — standalone lightweight J2ME runner with `SELECT` touch cursor emulation
- `nano_j2me_libretro.so` — full CLDC 1.1 / MIDP 2.0 / M3G / Nokia / Samsung / Sony Ericsson J2ME Libretro core (MIT, `lucinhu/nano_j2me`) with native **ARM64 JIT** (RK3326), **ARMv7+NEON** (A33), and **MIPS32 JIT** (HiChip E3100)
- `native/` — native 640×480 `/dev/fb0` C games (`2048.arc`, `blocks.arc`, `breaker.arc`, `mines.arc`, `skyhop.arc`, `snake.arc`, etc.)

## Upstream Credits
- **RK3326 mainline Linux 7.2 base:** [`nzeuslab/nzeus-deck`](https://github.com/nzeuslab/nzeus-deck) (`ports/r36s-rk3326`, release `v1.0-beta.5-rk3326`)
- **J2ME runtime & JIT core:** [`lucinhu/nano_j2me`](https://github.com/lucinhu/nano_j2me) (MIT license)
- **Allwinner A33 GA36 research:** `ricardomeireles/ga36-bsp`, `phaseloop/R36S-console-clone---GA36-MB-V1.0-20250730`, `douglaspands/R36S-GA36-V1.2-MODS-FIX`

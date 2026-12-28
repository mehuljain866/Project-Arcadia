# Port: R36S Allwinner A33 Clones (`GA36-MB`, ARMv7-A)

| Field | Value |
|---|---|
| Models / Boards | `GA36-MB V1.0` (20250730), `GA36-MB V1.2`, A23/A33 K36/Gaminja rebadges |
| SoC | Allwinner **A33** (`sun8i-a33`, 4× ARM Cortex-A7, **32-bit `armv7hf`** @ 1.2 GHz) |
| GPU | Mali-400 MP2 |
| PMIC / Audio | X-Powers **AXP223** (`axp20x-battery`, `axp20x-usb`), sunxi codec (`DAC Playback Volume`) |
| RAM | **512 MB DDR3** (frequently mislabeled as 1 GB on box art) |
| Screen | 3.5" 640×480 IPS MIPI-DSI (`JD9366` / `NV3051D` family) |
| Base OS | Stock vendor EmuELEC 4.7 (`sunxi 3.4.39` + `script.bin`) **or** community `ga36-bsp` / `goodluckOS` |
| J2ME Core | `nano_j2me_libretro.so` (`armv7hf` + NEON hard-float) |
| Status | **PC cross-compiled (`armv7hf`) — awaiting physical A33 hardware test** |

> **CRITICAL WARNING:** Do **NOT** flash ArkOS, dArkOS, ROCKNIX, or `nzeus-deck rk3326` images onto an Allwinner A33 board. Both the CPU architecture (`armv7` 32-bit vs `arm64` 64-bit) and boot partition layout (`script.bin` / sunxi) are completely incompatible.

## Installing Arcadia OS Overlay on Allwinner A33

Because A33 clone boards ship with closed vendor `sunxi 3.4.39` bootloaders and varied LCD init blobs, this port ships as a **safe userspace overlay** that never touches your bootloader, kernel, `script.bin`, or DTBs:

1. Back up your stock SD card completely before changing anything.
2. Copy `ports/r36s-a33/` to your A33 Linux card (e.g., `/storage/arcadia-a33` on EmuELEC or `/opt/arcadia-a33` on `ga36-bsp` / `goodluckOS`).
3. Run:
   ```sh
   sh install-overlay.sh
   ```
   This installs:
   - `/etc/arcadia/console.conf` (Allwinner A33 profile: `swap_lr_music=0`, `shared_sticks=0`)
   - `/usr/local/bin/arcadia-home` (`armv7hf`)
   - `/usr/local/bin/arcadia-j2me` (`armv7hf`)
   - `nano_j2me_libretro.so` (`armv7hf` + NEON) into RetroArch cores directories
   - Native `armv7hf` Arcadia games (if present)

## Notes on `nano_j2me` on Allwinner A33
- `nano_j2me` ships native JITs for `RV32`, `ARM64`, `x86-64`, and `MIPS32` (no `ARM32` JIT yet).
- On Allwinner A33's **quad-core 1.2 GHz Cortex-A7**, the `armv7hf` + NEON C99 interpreter is still fast enough for classic 2D CLDC 1.1 / MIDP 2.0 `.jar` titles (much faster than a single-core MIPS32 interpreter).
- Use **`320×240` landscape** (Nokia E71/E72/C3-00) or **`240×320` portrait** (Nokia 6300/6270/N73) JARs for best framing on the 640×480 screen.

## Community References
- `ricardomeireles/ga36-bsp` — Mainline Linux 6.12 BSP work for GA36 (`JD9366` MIPI-DSI + gamepad)
- `phaseloop/R36S-console-clone---GA36-MB-V1.0-20250730` — Hardware & `script.bin` documentation
- `douglaspands/R36S-GA36-V1.2-MODS-FIX` — Safe userspace mods for stock EmuELEC 4.7 GA36-V1.2
- `CodeZombie/goodluckOS` — Community custom firmware for A23/A33 clones

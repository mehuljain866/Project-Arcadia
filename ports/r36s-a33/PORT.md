# Port: R36S Allwinner A33 Clones (`GA36-MB`, ARMv7-A)

> **Status: Currently working on (experimental — PC-cross-compiled only, NOT yet tested on physical Allwinner A33 hardware).**

| Field | Value |
|---|---|
| Models / Boards | `GA36-MB V1.0`, `GA36-MB V1.2`, A23/A33 K36/Gaminja rebadges |
| SoC | Allwinner **A33** (`sun8i-a33`, 4× ARM Cortex-A7, `armv7hf`) |
| GPU | Mali-400 MP2 (GLES 2.0 / Lima — **no hardware Vulkan**) |
| PMIC / Audio | X-Powers **AXP223** (`axp20x-battery`, `axp20x-usb`), sunxi audio codec |
| RAM | **512 MB DDR3** |
| Screen | 3.5" 640×480 IPS MIPI-DSI (`JD9366` / `NV3051D` family) |
| Install Type | **Non-destructive userspace overlay only** (not a full OS image) |
| Compatible Base OS | Stock EmuELEC 4.7 (`sunxi 3.4.39` + `script.bin`), `ga36-bsp` (WIP), `goodluckOS` (WIP) |
| J2ME Core | `bin/nano_j2me_libretro.so` (`armv7hf` + NEON hard-float interpreter; no ARM32 JIT upstream) |

> **CRITICAL WARNING:** Do **NOT** flash ArkOS, dArkOS, ROCKNIX, `nzeus-deck`, or any RK3326 image onto an Allwinner A33 board. Both CPU architecture (`armv7` vs `arm64`) and boot format (`script.bin` vs Rockchip GPT/extlinux) are completely incompatible.

## Known Limitations (Experimental)
- Physical hardware boot, input mapping, ALSA mixer control, and display output of `arcadia-home` on Allwinner A33 have **not** been tested yet.
- HiChip-specific USB gadget/MTP/controller scripts and speaker amp sysfs are not available on A33.
- `arcadia-j2me` standalone is HiChip MIPS-only; use `nano_j2me_libretro.so` on A33.
- Immutable/read-only root filesystems cannot accept `/usr/local/bin/` installs — `install-overlay.sh` now detects this and exits with an error instead of reporting false success.

## Installing the Experimental Overlay
1. Back up your stock SD card first.
2. In Project Arcadia Manager, select **`R36S Clone GA36-MB (Allwinner A33)`** and click **`Install Arcadia Port`**.
3. Copy `r36s-a33/` to your console and run:
   ```sh
   sh install-overlay.sh
   ```
4. Logs to `/tmp/arcadia-overlay-install.log`, backs up overwritten files, and generates `/usr/local/bin/arcadia-uninstall-overlay.sh`. Never touches bootloader, kernel, `script.bin`, or `.dtb` files.

## Global Runtime Tuner (Optional)
```sh
sh arcadia-perf-tune.sh game     # saves originals, sets performance governor + 256 MB LZ4 zram
sh arcadia-perf-tune.sh restore  # restores exact original settings
sh arcadia-perf-tune.sh status
```
*Note: global runtime toggle only, not yet automatic per-emulator tuning.*

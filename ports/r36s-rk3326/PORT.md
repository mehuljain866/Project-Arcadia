# Port: R36S / R36H (Rockchip RK3326, ARM64)

> **Status: Currently working on (experimental — PC-cross-compiled only, NOT yet tested on physical RK3326 hardware).**

| Field | Value |
|---|---|
| Models / Boards | Genuine **R36S** (`R36S-V12`), **R36H**, late **Panels 0–5** |
| SoC | Rockchip **RK3326**: 4× ARM Cortex-A35 (`aarch64`) |
| GPU | Mali-G31 MP2 (Panfrost / `libmali`; Vulkan availability depends on kernel & driver) |
| PMIC / Audio | Rockchip **RK817** (`rk817-battery`, `rk817-charger`, `rk817-codec`) |
| RAM | 1 GB DDR3L |
| Screen | 3.5" 640×480 IPS, 4-lane MIPI DSI (DTB varies by Panel 0–5) |
| Install Type | **Non-destructive userspace overlay only** (not a full OS image) |
| Compatible Base OS | `nzeus-deck v1.0-beta.5-rk3326`, `Zenith v0.3.0`, ArkOS / dArkOS, ROCKNIX |
| J2ME Core | `bin/nano_j2me_libretro.so` (`aarch64` with native ARM64 JIT `nj_jit_arm64.c`) |

## Boot File (`.dtb`) — Not Needed for the Overlay
You do **not** need to hunt down a panel `.dtb` file to try Arcadia's overlay. Keep your existing working ArkOS, AmberELEC, ROCKNIX, or Zenith SD card intact — `install-overlay.sh` never touches your bootloader, kernel, or `.dtb` files. *(A panel `.dtb` is only required if you ever flash a full RK3326 OS image from scratch.)*

## Included Binaries (`bin/`)
- `arcadia-home`, `arcadia-taskmgr` (hold `FN` 3s live monitor, 58 KB), `arcadia-xinput` (wired Xbox 360 XInput `045E:028E`), `arcadia-usbhid` (Stream Deck `FN+START` macros), `arcadia-screen` (TCP `:7474` PC 2nd monitor)
- `nano_j2me_libretro.so` (`aarch64` ARM64 JIT) + `.info` + MIT license
- `native/*.arc` (10 `aarch64` C games)
- Portable scripts: `arcadia-usbpad.sh` (XInput/Deck ConfigFS), `arcadia-usbmode.sh` (USB RNDIS/ECM networking), `arcadia-usbmtp.sh` (MTP via `umtprd`), `arcadia-update-overlay.sh` (safe SHA-256 overlay updater keeping ROMs/saves/media), `arcadia-bt-pad.sh`, `arcadia-perf-tune.sh`
- *Backlight off (`2×FN` in Controller mode) globs all `/sys/class/backlight/*` nodes automatically. USB gadget modes require `CONFIG_USB_CONFIGFS_F_FS` + UDC on the base OS kernel.*

## Known Limitations (Experimental)
- Physical hardware boot, input mapping, ALSA volume, and display output of `arcadia-home` on RK3326 have **not** been tested yet.
- HiChip-specific USB gadget/MTP/controller scripts and `1880a000.audio/headphones` speaker sysfs do **not** exist on RK3326.
- `arcadia-j2me` standalone is HiChip MIPS-only; use `nano_j2me_libretro.so` on RK3326.
- **Do NOT** run HiChip Manager disk tools (`Fix Card`, `Restore Stock OS`, `Open/Close Card`) on RK3326 SD cards.

## Display Panel Variants
Always back up your original SD card's boot `.dtb` before changing any OS. Popular 640×480 IPS revisions include **Panel 0** (original 2023), **Panels 1–3**, **Panel 4** (common 2024–2026), **Panel 5**, and **R36H**.

## Installing the Experimental Overlay
1. On Project Arcadia Manager, select **`R36S / R36H (Rockchip RK3326)`** and click **`Install Arcadia Port`** to download the overlay bundle.
2. Copy `r36s-rk3326/` to your console and run:
   ```sh
   sudo sh install-overlay.sh
   ```
3. The installer verifies `aarch64`, checks writable paths, backs up replaced files, logs to `/tmp/arcadia-overlay-install.log`, creates `/usr/local/bin/arcadia-uninstall-overlay.sh`, and **never touches your bootloader, kernel, or `.dtb` files**.

## Global Runtime Tuner (Optional)
`arcadia-perf-tune.sh` saves your original sysfs values to `/run/arcadia-perf-orig.env` before making changes, so `restore` cleanly reverts them:
```sh
sudo sh arcadia-perf-tune.sh game            # performance governor + 512 MB LZ4 zram
sudo sh arcadia-perf-tune.sh game --ddr786   # opt-in: pin 786 MHz DMC min_freq if supported
sudo sh arcadia-perf-tune.sh restore         # restore exact original settings
sudo sh arcadia-perf-tune.sh status
```
*Note: this is a global runtime toggle, not yet automatic per-emulator tuning.*

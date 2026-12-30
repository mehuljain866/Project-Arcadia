# Port: R36S Allwinner A33 Clones (`GA36-MB`, ARMv7-A)

> **Status: VM-verified in a 512 MB Cortex-A7 ARMv7 Linux VM (`qemu-system-arm`); physical `GA36-MB` hardware testing is pending.**
> See [`A33-COMPAT.md`](A33-COMPAT.md) for media fallback, gallery paths, USB 2nd monitor, `2×FN` Bluetooth/Wi-Fi, battery damper, and RTC auto-clock details.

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

## Boot File (`script.bin` / `.dtb`) — Not Needed
You do **not** need to find or replace a `script.bin` or `.dtb` file. Keep your stock working EmuELEC SD card as-is — Arcadia installs as a non-destructive userspace overlay and never touches your bootloader, kernel, `script.bin`, or `.dtb` files.

## Included Binaries (`bin/`, static musl zero-dependency standalone)
- `arcadia-home`, `arcadia-taskmgr` (hold `FN` 3s live monitor, 168 KB RSS, static), `arcadia-xinput` (wired Xbox 360 XInput `045E:028E`), `arcadia-usbhid` (Stream Deck `FN+START` macros), `arcadia-screen` (TCP `:7474` PC 2nd monitor)
- `nano_j2me_libretro.so` (`armv7hf` + NEON for RetroArch) + `.info` + MIT license
- `native/*.arc` (10 static ARMv7 C games)
- Portable scripts: `arcadia-usbpad.sh` (XInput/Deck ConfigFS), `arcadia-usbmode.sh` (USB RNDIS/ECM networking), `arcadia-usbmtp.sh` (MTP via `umtprd`), `arcadia-update-overlay.sh` (safe SHA-256 overlay updater keeping ROMs/saves/media), `arcadia-bt-pad.sh` (Bluetooth pairing helper — requires `bluez`/HID daemon), `arcadia-moonlight.sh` (640×480 H.264 Moonlight streaming launcher, CPU decode fallback), `arcadia-perf-tune.sh`
- *Backlight off (`2×FN` in Controller mode) globs all `/sys/class/backlight/*` nodes automatically. USB gadget modes require `CONFIG_USB_CONFIGFS_F_FS` + UDC on the base OS kernel. **Vulkan is not supported on Mali-400 MP2 hardware** (GLES 2.0 / Lima only). For heavier games (PSP 3D, PC indies, Silksong), stream from a host PC via `arcadia-moonlight.sh`.*

## Emulator & Streaming Scope (Honest Limits)
- **Bundled here:** `nano_j2me_libretro.so` (ARMv7+NEON interpreter) + 10 native `.arc` games. Other emulator cores come from your host OS (`goodluckOS` / EmuELEC / Batocera).
- **Comfortable:** NES, SNES, GB/GBC/GBA, Genesis/MD, SMS/GG, Arcade, PS1, 2D J2ME.
- **Playable with tweaks:** Nintendo DS (DraStic), light N64, very light Dreamcast / 2D PSP, lightweight LÖVE2D ports (e.g. Balatro) and ClassiCube / older MCPE.
- **Not viable natively:** Heavy 3D PSP/Dreamcast, PS2, Godot 4 games requiring Vulkan/GLES3. Use **Moonlight (`arcadia-moonlight.sh`)** over Wi-Fi/USB networking instead.

## Known Limitations (Experimental)
- Physical hardware boot, input mapping, ALSA mixer control, and display output of `arcadia-home` on Allwinner A33 have **not** been tested yet.
- HiChip-specific USB gadget/MTP/controller scripts and speaker amp sysfs are not available on A33.
- `arcadia-j2me` standalone is HiChip MIPS-only; use `nano_j2me_libretro.so` on A33.
- Immutable/read-only root filesystems cannot accept `/usr/local/bin/` installs — `install-overlay.sh` now detects this and exits with an error instead of reporting false success.

## Installing (One-Click Windows `.bat` — No SSH Needed)
1. Plug your working Allwinner A33 SD card (stock EmuELEC) into your Windows PC.
   *(Blank SD card? Clone/back up the original stock card `.img` onto it first — Arcadia does not redistribute vendor `sunxi` kernels or `script.bin` files.)*
2. Either extract `Project-Arcadia-A33-Overlay-v2.1.6.zip`, **or** in Project Arcadia Manager select **`R36S Clone GA36-MB (Allwinner A33)`** and click **`Install Arcadia Port`**.
3. Double-click **`install-a33.bat`** inside `r36s-a33\`. It lists **only removable SD card drives**, copies the overlay + 10 native `.arc` games + `nano_j2me_libretro.so`, and installs **`Project Arcadia.sh`** into `ports\` (or `roms\ports\`).
4. Safely eject the card, boot the console, and open **Ports → Project Arcadia**.
   - On read-only squashfs rootfs (stock EmuELEC 4.7), `install-overlay.sh` automatically falls back to `/storage/arcadia`.
   - Manual SSH alternative: `sh install-overlay.sh` (logs to `/tmp/arcadia-overlay-install.log`, creates `arcadia-uninstall-overlay.sh`).
   - Never touches your bootloader, kernel, `script.bin`, or `.dtb` files.

## Diagnosing an Unreadable Stock Card (`inspect-a33-img.bat`)
Stock `GA36-MB` SD cards often use Linux `ext4` partitions plus a raw Allwinner bootloader (`eGON.BT0` at 8 KB), so Windows may show them as unreadable/RAW (**never click Format**). Make a raw `.img` backup of the card first, then run **[`inspect-a33-img.bat`](inspect-a33-img.bat)** (100% read-only, zero admin rights, never modifies your `.img` or stock card). It writes `a33-report.txt` to your Desktop with the MBR signature (`plain` vs `XOR-DEADBEEF`), `eGON.BT0` boot magic, and every partition's offset, size, filesystem, and label.

## Upstream Open-Source A33 References (Standalone OS Roadmap)
- **`CodeZombie/goodluckOS` (`0.2.0`):** Mainline Linux `7.2` + Lima Mali-400 + ZRAM + USB MTP/Network + GPL-compliant MBR for `GA36-MB` A33/A23 boards (`Rhododendron`, `Gecko`, `Esisla`). Not yet compatible with `RD36_V1.2`.
- **`ricardomm7/ga36-bsp`:** Clean-room Linux `6.12.41` BSP for `GA36-MB V1.2` (JD9366 640×480 MIPI-DSI, AXP223 PMIC, PA enable `@ PH09`, `gpio-keys` on PE/PB, analog MCU on `UART1 @ 9600`).
- **`RD36_V1.2` (`TFGPT001`):** Batocera-style read-only `squashfs` (`emusystem` 1 GB zstd) + `128 MB` `BATOCERA` FAT32 + `14.4 GB` FAT32 data partition, hidden behind `TF` (`54 46`) and `TFGPT001` primary/backup GPT headers. `install-a33.bat` now auto-detects, unlocks, installs, and re-locks `TFGPT001` losslessly via `TfgptCard.psm1`.

## Global Runtime Tuner (Optional)
```sh
sh arcadia-perf-tune.sh game     # saves originals, sets performance governor + 256 MB LZ4 zram
sh arcadia-perf-tune.sh restore  # restores exact original settings
sh arcadia-perf-tune.sh status
```
*Note: global runtime toggle only, not yet automatic per-emulator tuning.*

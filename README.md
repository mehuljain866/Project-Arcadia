# Project Arcadia

**A shared operating environment for budget handheld gaming devices** — combining a pure-C Switch-inspired frontend, native games, emulation and J2ME (`nano_j2me`) integration, offline media/web apps, and a portable Windows companion (`Project Arcadia Manager`).

> **Start Here — Download the Companion App:** [**Project Arcadia Manager `v2.1.6.0`**](https://github.com/mehuljain866/Project-Arcadia/releases/latest) · Released HiChip E3100 OS image: [**`v2.1.5`**](https://github.com/mehuljain866/Project-Arcadia/releases/tag/v2.1.5) (`nzdata.img` in [**`v2.0`**](https://github.com/mehuljain866/Project-Arcadia/releases/tag/v2.0)).

## 01 — Hardware Compatibility

Project Arcadia separates its **shared platform (`src/`)** from **hardware-specific ports (`ports/`)**. Authoritative device definitions live in [`more/devices.json`](more/devices.json).

| Target | SoC / Arch / RAM | Install Type | Status |
| :--- | :--- | :--- | :--- |
| **R36S V2.7 clone** (`HC16E3100V20`) | HiChip E3100 · `mipsel` · 128 MB | Full OS image (`nzroot.img`) | **Hardware-tested (`v2.1.5`)** |
| **R36S / R36H** (`R36S-V12`, Panels 0–5) | Rockchip RK3326 · `aarch64` · 1 GB | Userspace overlay only | **Currently working on (experimental — untested on hardware)** |
| **R36S GA36-MB clone** | Allwinner A33 · `armv7hf` · 512 MB | Userspace overlay only (static musl) | **VM-verified (512 MB Cortex-A7) · physical test pending** |
| **RK3566 handhelds** | Rockchip RK3566 · `aarch64` · 1–2 GB | Not started | **Planned (deferred until existing 3 targets are verified)** |

### Do I Need a `.dtb` / Boot File?
- **HiChip E3100 (`R36S V2.7 clone`):**
  - **Updating an existing Arcadia card:** **No manual file needed** — click **`Update OS (Keep Data)`** inside the Manager (automatically downloads `nzroot.img.gz` from `v2.1.5` and verifies SHA-256).
  - **New blank SD card:** The Manager copies your console's **`cubegm\Bubbles.scr`** board file from the original SD card (read-only). Lost the original card? A built-in **`rescue-board.scr`** fallback is included.
- **Rockchip RK3326 (`R36S / R36H`):** **No `.dtb` hunting needed** for Arcadia's overlay — keep your working ArkOS / AmberELEC / ROCKNIX / Zenith card intact. The overlay **never touches your bootloader, kernel, or `.dtb`**. *(A panel `.dtb` is only needed if you flash a full RK3326 OS image from scratch.)*
- **Allwinner A33 (`GA36-MB` clone):** **No `script.bin` or `.dtb` needed** — keep your working stock EmuELEC SD card intact. The overlay **never touches your bootloader, kernel, or `script.bin`**.

> [!WARNING]
> **HiChip E3100, Rockchip RK3326, and Allwinner A33 are NOT interchangeable.** Never flash an RK3326 or HiChip OS image onto an Allwinner A33 board, and never run HiChip disk/boot-sector tools (`Fix Card`, `Open/Close Card`, `Restore Stock OS`) on non-HiChip cards. The Windows Manager disables those tools automatically when RK3326 or A33 is selected.

## 02 — Screenshots (HiChip E3100 Reference Target)

<p align="center">
  <img src="docs/screenshots/light.png" width="32%" alt="Arcadia OS HOME screen in Basic White theme">
  <img src="docs/screenshots/dark.png" width="32%" alt="Arcadia OS HOME screen in Basic Black theme">
  <img src="docs/screenshots/glow.png" width="32%" alt="Arcadia OS HOME screen in OLED Glow theme">
</p>
<p align="center">
  <img src="docs/screenshots/ipod-light.png" width="32%" alt="Music player in Light mode">
  <img src="docs/screenshots/ipod-dark.png" width="32%" alt="Music player in Dark mode with synced lyrics">
  <img src="docs/screenshots/settings.png" width="32%" alt="Display and Sound settings panel">
</p>
<p align="center">
  <img src="docs/screenshots/taskmgr-cpu.png" width="48%" alt="Arcadia Task Manager CPU performance graph (hold FN 3s)">
  <img src="docs/screenshots/taskmgr-tasks.png" width="48%" alt="Arcadia Task Manager live running tasks list (168 KB RSS)">
</p>

## 03 — Features

- **Frontend (`src/arcadia-home/`):** Pure-C 640×480 `/dev/fb0` UI with Basic White, Basic Black, and Glow themes, Fit/Fill wallpapers, Favorites, playtime tracking, quick resume (`Y`), 3 save-state slots, PNG screenshots, sleep, and slide-to-power-off.
- **Task Manager (`src/task-manager/`):** Hold **`FN` for 3 seconds** in **any game, app, or HOME screen** to open a dark Windows-11/K36-style live monitor (CPU, Memory, GPU, Battery, Heat 60s sparklines + live Tasks list to end frozen apps). Pauses running games via `SIGSTOP` and resumes seamlessly with `SIGCONT`. Includes `--daemon` mode for non-Arcadia RK3326/A33 hosts.
- **Media & Apps:** Music player (`.lrc` lyrics, album art, seek controls), Photo Album, ArcadiaFlix offline shows/movies viewer, and offline `.arcweb` Browser (`Aa` Reading Mode).
- **Games & Emulation:**
  - **Built-in on HiChip E3100:** GBA, GBC, GB, NES, SNES, MD, SMS, GG, PS1, plus Store Libretro cores (`pce`, `atari2600`, `atari7800`, `wonderswan`, `pico8`) and native C ports.
  - **Java ME (`.jar` / `.jad`):** Prebuilt **`nano_j2me_libretro.so`** cores (MIT, `lucinhu/nano_j2me`) for `mipsel` (MIPS32 JIT), `aarch64` (ARM64 JIT), and `armv7hf` (NEON).
- **Windows Companion (`src/arcadia-manager/`):** Single portable WinForms app loading `more/devices.json`, with device-gated actions, architecture-aware Store, Saves manager, USB 640×480 PC 2nd Screen, Video Converter, Wallpaper Maker, Stream Deck/Controller macro editor, Cinema grabber, and Offline Web Saver.
- **Hardware-specific (HiChip E3100 only today):** USB-C gadget/MTP switching, Xbox 360 XInput wired controller mode (`FN+START` Deck mode), `2xFN` backlight-off, and `1880a000.audio/headphones` speaker toggle.

## 04 — Installation

### First-Run Console Configurator (All Devices)
When you open **Project Arcadia Manager (`v2.1.6.0`)** for the first time (or click **`CONFIGURE CONSOLE`** anytime), pick your **Processor / Board** and enter your **RAM in MB** (`64`–`8192`). The Manager saves your spec locally and locks out incompatible scripts, tools, and Store cores so there is no risk of cross-contamination between HiChip E3100, Rockchip RK3326, Allwinner A33, and planned targets.

See [`TODO.md`](TODO.md) for the live checklist of what is done, currently being worked on, and planned.

### HiChip E3100 (Hardware-tested full OS)
1. Download [**`Project.Arcadia.Manager.exe` (`v2.1.6.0`)**](https://github.com/mehuljain866/Project-Arcadia/releases/latest) and select **`HiChip E3100`** on the first-run setup screen.
2. **Updating an existing card:** click **`Update OS (Keep Data)`** (automatically downloads `nzroot.img.gz` from `v2.1.5`, checks SHA-256, and preserves ROMs/saves/media).
3. **Fresh install / blank SD:** download `nzroot.img.gz` from [**`v2.1.5`**](https://github.com/mehuljain866/Project-Arcadia/releases/tag/v2.1.5) (extract to `nzroot.img`) and `nzdata.img` from [**`v2.0`**](https://github.com/mehuljain866/Project-Arcadia/releases/tag/v2.0) into `card\nzeus\`, then click **`Install / Reinstall OS`** or **`New Blank SD Card`**.
4. Manual `.bat` scripts are also available under `tools/`.

### Rockchip RK3326 & Allwinner A33 (Experimental overlays — currently working on)
See [`ports/r36s-rk3326/PORT.md`](ports/r36s-rk3326/PORT.md) and [`ports/r36s-a33/PORT.md`](ports/r36s-a33/PORT.md).
1. Select the matching device in Project Arcadia Manager and click **Install Arcadia Port**.
2. Copy the downloaded folder onto the console and run `install-overlay.sh`.
3. Overlays never overwrite your bootloader, kernel, `script.bin`, or `.dtb` files.

## 05 — Building from Source

Using [Zig](https://ziglang.org/) (`0.13.0+`) or matching GCC cross-toolchains:

```sh
# HiChip E3100 (MIPS32r2 O32)
zig cc -target mipsel-linux-gnueabihf.2.31 -mcpu=mips32r2 -O2 -s -Isrc/arcadia-home src/arcadia-home/arcadia_home.c -lm -lpthread -ldl -o arcadia-home

# Rockchip RK3326 (ARM64)
zig cc -target aarch64-linux-gnu.2.17 -mcpu=cortex_a35 -O2 -s -Isrc/arcadia-home src/arcadia-home/arcadia_home.c -lm -lpthread -ldl -o ports/r36s-rk3326/bin/arcadia-home

# Allwinner A33 (static zero-dependency ARMv7 hard-float + NEON — works on sunxi 3.4.39 & glibc 2.36+)
zig cc -target arm-linux-musleabihf -mcpu=cortex_a7 -mfpu=neon-vfpv4 -mfloat-abi=hard -static -O2 -s -Isrc/arcadia-home src/arcadia-home/arcadia_home.c -lm -lpthread -o ports/r36s-a33/bin/arcadia-home
```

Windows Manager (`csc.exe` from .NET Framework 4.x):
```bat
csc /nologo /target:winexe /optimize+ /out:"Project Arcadia Manager.exe" ^
  /r:System.dll,System.Drawing.dll,System.Windows.Forms.dll,System.Core.dll,System.Web.Extensions.dll,System.IO.Compression.dll,System.IO.Compression.FileSystem.dll ^
  src\arcadia-manager\ProjectArcadiaManager.cs
```

## 06 — Project Structure

```text
Project-Arcadia/
├── src/
│   ├── arcadia-home/       # Shared pure-C 640x480 frontend
│   ├── arcadia-manager/    # Portable Windows WinForms Manager (loads more/devices.json)
│   ├── arcadia-j2me/       # Lightweight HiChip standalone J2ME runner
│   ├── platform/           # Hardware abstraction layer (hichip, rk3326, a33)
│   ├── native-games/       # Pure-C /dev/fb0 native games
│   ├── usb-controller/     # HiChip wired XInput controller tools
│   ├── usb-display/        # USB PC 2nd Screen mirror client
│   └── system/             # HiChip system scripts & fast-forward shim
├── ports/                  # Per-device configs, overlays, installers & prebuilt ARM binaries
├── more/
│   ├── devices.json        # Single source of truth for device profiles
│   ├── version.json        # Release version/checksum manifest
│   └── installer/          # HiChip/NZEUS card & update scripts
├── store/                  # MIPS prebuilt cores, native games, J2ME runtime & covers
├── docs/                   # Screenshots and documentation
├── tools/                  # Manual Windows .bat helpers
├── SOURCE.txt              # Upstream sources and license provenance
└── LICENSE                 # GNU GPLv3
```

## 07 — Testing & Contributing

- **HiChip E3100** is the stable reference implementation (hardware-tested `v2.1.5`).
- **Allwinner A33** overlay binaries are **VM-verified** inside a 512 MB Cortex-A7 (`armv7l`) Linux VM (`install-overlay.sh`, all 7 preview modes, `arcadia-perf-tune.sh`, `arcadia-bt-pad.sh`); physical `GA36-MB` hardware testing is pending.
- **Rockchip RK3326** overlay binaries are PC-cross-compiled only; physical R36S / R36H testing is pending.
- Real hardware boot, input, audio, and overlay install reports are very welcome via GitHub Issues.
- Please do not submit copyrighted ROMs, `.jar` games, vendor firmware dumps, or disk images.

## 08 — Credits & License

Licensed under **GNU GPLv3** (see [`LICENSE`](LICENSE) and [`SOURCE.txt`](SOURCE.txt)).
Built on **`nzeuslab/nzeus-deck`**, **`SiarheiVolkau/linux-hichip`**, and **`lucinhu/nano_j2me`** (MIT, plus bundled OFL-1.1 font and Apache-2.0 AMR notices in `nano_j2me_LICENSE.txt`).

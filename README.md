<picture>
  <source media="(prefers-color-scheme: dark)" srcset="assets/readme/hero-dark.svg">
  <img src="assets/readme/hero-light.svg" alt="Project Arcadia v2.2.3: shared 640x480 handheld OS, overlays, and Windows Manager" width="100%">
</picture>

<p align="center">
  <a href="docs/INSTALL.md">
    <picture>
      <source media="(prefers-color-scheme: dark)" srcset="assets/readme/btn-guide-dark.svg">
      <img src="assets/readme/btn-guide-light.svg" alt="Install Guide - Pick your chip and download" width="32%">
    </picture>
  </a>
  <a href="ports/README.md">
    <picture>
      <source media="(prefers-color-scheme: dark)" srcset="assets/readme/btn-tools-dark.svg">
      <img src="assets/readme/btn-tools-light.svg" alt="Hardware Ports" width="32%">
    </picture>
  </a>
  <a href="https://mehuljain866.github.io/Project-Arcadia/">
    <picture>
      <source media="(prefers-color-scheme: dark)" srcset="assets/readme/btn-source-dark.svg">
      <img src="assets/readme/btn-source-light.svg" alt="Website - Features, simulator and docs" width="32%">
    </picture>
  </a>
</p>

<p align="center">
  Project Arcadia is an open-source 640x480 Linux OS for R36S V2.7 (HiChip E3100 / HC16xx) clones — same MIPS SoC family as the Data Frog SF3000 and GB350 — with Allwinner A33 and RK3326 overlays, a pure-C frontend, live USB mirror, a 168 KB Task Manager, and a portable Windows Manager.
</p>

## At a glance

| Target | Chip / Arch / RAM | How it installs | Status | Install |
| :--- | :--- | :--- | :--- | :--- |
| **R36S V2.7 clone** (`HC16E3100V20`) | HiChip E3100 (`HC16xx`), `mipsel`, 128 MB | Full OS image (`nzroot.img`) | **Latest `v2.2.3`** (`v2.1.5` HW-tested base pinned) | [Install →](docs/INSTALL.md#hichip-e3100) |
| **Data Frog SF3000 / GB350** | HiChip `HC16xx` / `E3100`/`C3100`, `mipsel`, 128 MB class | Same `linux-hichip` kernel family | **Not tested** (SF3000 is `854×480`; different board/bootloader) | [Notes →](ports/r36s-hichip/PORT.md#sf3000--gb350-compatibility-note) |
| **R36S `GA36-MB` clone** | Allwinner A33, `armv7hf`, 512 MB | Overlay (`install-a33.bat` or `.sh`) | **VM-verified (512 MB Cortex-A7)**, physical test pending | [Install →](docs/INSTALL.md#allwinner-a33) |
| **R36S / R36H** (`R36S-V12`, Panels 0–5) | Rockchip RK3326, `aarch64`, 1 GB | Overlay (`install-overlay.sh`) | Experimental, physical test pending | [Install →](docs/INSTALL.md#rockchip-rk3326) |
| **RK3566 handhelds** | Rockchip RK3566, `aarch64`, 1–2 GB | Not started | Planned | — |

> [!WARNING]
> **HiChip E3100, Allwinner A33, and Rockchip RK3326 are not interchangeable.** Never flash an image meant for a different chip, and never run HiChip boot-sector tools (`Fix Card`, `Open/Close Card`, `Restore Stock OS`) on non-HiChip SD cards. Project Arcadia Manager disables those buttons automatically when you pick A33, RK3326, or RK3566.

## How setup works

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="assets/readme/pipeline-dark.gif">
  <img src="assets/readme/pipeline-light.gif" alt="Setup flow across HiChip E3100, Allwinner A33, and Rockchip RK3326" width="100%">
</picture>

Pick your chip in the **[Install Guide](docs/INSTALL.md)**, or download **[`Project.Arcadia.Manager.exe` (`v2.2.3`)](https://github.com/mehuljain866/Project-Arcadia/releases/latest)** first. On first launch (or via **CONFIGURE CONSOLE**), select your processor and RAM in MB. The app reads its device catalog from [`more/devices.json`](more/devices.json), locks incompatible tools, offers a full read-only SD backup first, and auto-downloads the right files from GitHub.

### Quick install by device

**1. HiChip E3100 (`R36S V2.7 clone`) — full OS** ([full steps →](docs/INSTALL.md#hichip-e3100))
- Updating an existing Arcadia card: plug it in and click **Update OS (Keep Data)**. It downloads `nzroot.img.gz` from [`v2.2` (Latest, `v2.2.3`)](https://github.com/mehuljain866/Project-Arcadia/releases/latest), checks SHA-256, shows live progress bars throughout download/extract/copy/verify, and keeps ROMs, saves, music, and photos.
- First-time install / blank SD card: extract [`Arcadia-OS.zip`](https://github.com/mehuljain866/Project-Arcadia/releases/latest/download/Arcadia-OS.zip), place `nzroot.img` (extracted from [`v2.2` Latest](https://github.com/mehuljain866/Project-Arcadia/releases/latest) or pinned [`v2.1.5`](https://github.com/mehuljain866/Project-Arcadia/releases/tag/v2.1.5)) and `nzdata.img` (from [`v2.0`](https://github.com/mehuljain866/Project-Arcadia/releases/tag/v2.0)) inside `card\nzeus\`, then run `install-new-card.bat` or `install.bat`. It reads your original card's `cubegm\Bubbles.scr` (or uses the built-in `rescue-board.scr` if you lost the original V2.7 card).
- **R36SX V2.6 (unlocked bootloader, experimental — awaiting hardware test):** Same HiChip E3100 SoC, plain unwrapped [`vmlinux.uImage` + `avp.uImage` (`boot-v2.6-v2.1.5`)](https://github.com/mehuljain866/Project-Arcadia/releases/tag/boot-v2.6-v2.1.5), and an **open (unscrambled) FAT32 MBR**. Run [`ports/r36s-hichip/install-v26.bat`](ports/r36s-hichip/install-v26.bat) on a **spare blank FAT32 SD card** (reads `cubegm\Bubbles.scr` from your V2.6 stock card without modifying it). Do **not** scramble sector 0 or use V2.7's `advapi32.dll` on V2.6.

**2. Allwinner A33 (`GA36-MB` & `RD36_V1.2` `TFGPT001`) — one-click overlay (zero SSH)** ([full steps →](docs/INSTALL.md#allwinner-a33))
- Keep your working stock EmuELEC SD card (for a blank card, clone your stock backup `.img` first).
- Extract [`Project-Arcadia-A33-Overlay-v2.2.zip`](https://github.com/mehuljain866/Project-Arcadia/releases/latest/download/Project-Arcadia-A33-Overlay-v2.2.zip) or click **Install Arcadia Port** in the Manager.
- Double-click **`install-a33.bat`**. It lists only removable SD card drives, copies static ARMv7 binaries (`arcadia-home`, `arcadia-mirror`, `arcadia-screen`, `arcadia-taskmgr`) + `nano_j2me_libretro.so` + 10 native `.arc` games, and drops **`Project Arcadia.sh`** into `ports\`. On read-only squashfs rootfs (stock EmuELEC 4.7), it falls back to `/storage/arcadia`.
- Boot the handheld and open **Ports -> Project Arcadia**. Your `script.bin`, kernel, and bootloader stay untouched.
- Stock card unreadable on Windows? Back it up to an `.img` and run the read-only [`inspect-a33-img.bat`](ports/r36s-a33/inspect-a33-img.bat) to generate `a33-report.txt` (never click Format).

**3. Rockchip RK3326 (`R36S / R36H`) — overlay** ([full steps →](docs/INSTALL.md#rockchip-rk3326))
- Keep your existing ArkOS, AmberELEC, ROCKNIX, or Zenith SD card intact.
- Extract [`Project-Arcadia-RK3326-Overlay-v2.2.zip`](https://github.com/mehuljain866/Project-Arcadia/releases/latest/download/Project-Arcadia-RK3326-Overlay-v2.2.zip) (or click **Install Arcadia Port**), copy `r36s-rk3326/` to the console, and run `sudo sh install-overlay.sh`. Your panel `.dtb` stays untouched.

<details>
<summary><strong>Do I need a .dtb, script.bin, or old OS card?</strong></summary>

- **HiChip E3100:** Arcadia ships its own Linux kernel (`SiarheiVolkau/linux-hichip` + `nzeus-deck` patches). Updates need no extra file. Blank SD installs copy `cubegm\Bubbles.scr` from the original card, or fall back to built-in `rescue-board.scr`.
- **Allwinner A33:** Overlay only right now. It runs on top of your existing EmuELEC kernel and never touches `script.bin`.
- **Rockchip RK3326:** Overlay only right now. It runs on top of your existing kernel and never touches your panel `.dtb`.

</details>

## Task Manager (hold `FN` for 3 seconds)

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="assets/readme/lifecycle-dark.gif">
  <img src="assets/readme/lifecycle-light.gif" alt="Hold FN for 3 seconds anywhere to pause and inspect with Task Manager" width="100%">
</picture>

`arcadia-taskmgr` is a zero-dependency pure-C `/dev/fb0` monitor compiled for `mipsel` (132 KB), static `armv7hf` (132 KB, **168 KB RSS** measured in the Cortex-A7 VM), and `aarch64` (58 KB). Hold **`FN`** for 3 seconds from HOME, any built-in app, or any running game. Games pause via `SIGSTOP`, and resume at the same frame (`SIGCONT`) when you press `A` or `B`. Press **`X`** on a frozen app or game to terminate it. Non-Arcadia RK3326 and A33 hosts can run `arcadia-taskmgr --daemon`.

<p align="center">
  <img src="docs/screenshots/taskmgr-cpu.png" width="49%" alt="Arcadia Task Manager CPU 60-second graph">
  <img src="docs/screenshots/taskmgr-tasks.png" width="49%" alt="Arcadia Task Manager running tasks list showing 168 KB RSS">
</p>

## Handheld UI

<p align="center">
  <img src="docs/screenshots/light.png" width="32%" alt="Basic White theme on HOME">
  <img src="docs/screenshots/dark.png" width="32%" alt="Basic Black theme on HOME">
  <img src="docs/screenshots/glow.png" width="32%" alt="Glow theme on HOME">
</p>
<p align="center">
  <img src="docs/screenshots/ipod-light.png" width="32%" alt="Music player in Light mode">
  <img src="docs/screenshots/ipod-dark.png" width="32%" alt="Music player with synced LRC lyrics">
  <img src="docs/screenshots/arcadiaflix-home.png" width="32%" alt="ArcadiaFlix offline shows and movies library">
</p>
<p align="center">
  <img src="docs/screenshots/settings.png" width="32%" alt="Settings screen">
  <img src="docs/screenshots/album.png" width="32%" alt="Photo album browser">
  <img src="docs/screenshots/usb.png" width="32%" alt="USB mode and controller selector">
</p>
<p align="center">
  <img src="docs/screenshots/browser-list.png" width="32%" alt="Offline Browser saved pages list">
  <img src="docs/screenshots/browser-reader.png" width="32%" alt="Offline Browser Wikipedia page with logo image and infobox in Sepia Reading Mode">
  <img src="docs/screenshots/browser-format.png" width="32%" alt="Offline Browser bold, italic, underline, strikethrough, links, and headings">
</p>

## Windows Manager (`v2.2.3`)

Single portable WinForms executable built with .NET Framework 4.x. It checks for both App and OS updates (`Major.Minor.Patch`) without requiring an SD card plugged in. Includes live progress bars across inline Admin card ops (`open-card.ps1` / `close-card.ps1`), cover syncing, and every `.bat` / `.ps1` helper script.

<p align="center">
  <img src="docs/screenshots/manager-actions-light.png" width="49%" alt="Manager Actions tab in Light mode (HiChip E3100)">
  <img src="docs/screenshots/manager-actions-a33-light.png" width="49%" alt="Manager Actions tab with Allwinner A33 selected and HiChip tools locked">
</p>
<p align="center">
  <img src="docs/screenshots/manager-actions-dark.png" width="49%" alt="Manager Actions tab in Dark mode">
  <img src="docs/screenshots/manager-deck-dark.png" width="49%" alt="Manager visual R36S Stream Deck button mapper">
</p>
<p align="center">
  <img src="docs/screenshots/manager-store-dark.png" width="49%" alt="Manager Store tab">
  <img src="docs/screenshots/manager-cinema-dark.png" width="49%" alt="Manager Cinema offline video grabber">
</p>
<p align="center">
  <img src="docs/screenshots/manager-guide-light.png" width="49%" alt="Manager dynamic Guide tab">
  <img src="docs/screenshots/manager-screen-dark.png" width="49%" alt="Manager USB 640x480 secondary monitor tab">
</p>

## Features & systems

- **Frontend (`src/arcadia-home/`):** Basic White, Basic Black, and Glow themes, Fit/Fill wallpapers, Favorites, playtime tracking, quick resume (`Y`), 3 save-state slots, PNG screenshots (`SELECT+L1`), sleep, slide-to-power-off, **Search across all games** (magnifying glass beside USB; short-tap `SELECT`), and a toggleable **Loop Game Row (Wrap)** setting.
- **Media & apps:** Music player (`.lrc` lyrics, cover art, seek, synced MPlayer `Vol-`), Photo Album, ArcadiaFlix offline shows/movies viewer, **Continue Watching** (persisted to SD storage at `/data/arcadia/video-resume.txt`), deduplicated `.mp4` scanning, **`SD:\arcadia\videos\`** + lightweight C **`arcadia-video-ctl`** hold-to-FWD/REW (replaces Python bridge), and offline `.arcweb` Browser (`Aa` Reading Mode).
- **USB Live Mirror & 2nd Screen (`src/usb-display/`):** **`arcadia-mirror`** (`:7475`, toggle under Settings → USB) streams the live console screen at native resolution over USB using dirty-row RLE delta compression (`AMRF`/`AMRD`/`AMRU`, `0 B` when static) into the Manager's **`SCREEN`** tab with borderless **`FULLSCREEN` (`F11` / `Esc`)** and razor-sharp `NearestNeighbor` scaling — alongside **`arcadia-screen`** (`:7474`, PC → R36S 2nd screen + Stream Deck). *(Note: physical HDMI output on HiChip E3100 is not supported yet — no HDMI TX/PHY driver exists in `linux-hichip`.)*
- **Fast covers & scripts:** 8-thread `fetch-covers.ps1` + GitHub tree-API box-art indexing + fuzzy region matching in `fetch-covers.ps1` and `sync-covers-usb.ps1`, plus live `Write-Progress` bars across all `.ps1` / `.bat` workflows (`update.ps1`, `ArcadiaCard.psm1`, `backup-card.ps1`, `fix-card.ps1`, `collect-logs.ps1`, `uninstall.ps1`).
- **Emulators on HiChip E3100:** Built-in GBA, GBC, GB, NES, SNES, MD, SMS, GG, and PS1. Store adds PC Engine, Atari 2600/7800, WonderSwan, PICO-8, and 10 native C ports.
- **Java ME (`.jar` / `.jad`):** Prebuilt **`nano_j2me_libretro.so`** cores (MIT, `lucinhu/nano_j2me`) for `mipsel` (MIPS32 JIT), `aarch64` (ARM64 JIT), and `armv7hf` (NEON).
- **Shared PC & USB extras (HiChip E3100, Allwinner A33, RK3326):**
  - Wired **Xbox 360 (XInput `045E:028E`)** controller (`arcadia-xinput` + `arcadia-usbpad.sh`) with native `EV_ABS` analog stick support
  - Built-in **Stream Deck mode (`FN+START`)** with custom keyboard/mouse/media macros (`arcadia-usbhid`)
  - **Double-tap `FN`** inside Controller mode shuts off all `/sys/class/backlight/*` panels while inputs stay live; outside Controller mode opens Wireless & Bluetooth settings
  - Wired **640x480 secondary PC monitor** over USB (`arcadia-usbmode.sh` + `arcadia-screen` TCP `:7474`) and MTP file transfer (`arcadia-usbmtp.sh`)
  - **Safe SHA-256 updaters** preserving ROMs, saves, music, and photos (`Update OS` on HiChip, `arcadia-update-overlay.sh` on A33 and RK3326)
  - **Moonlight streaming helpers (`arcadia-moonlight.sh`, also in Manager Store)** — `640×480@60` on RK3326 (`-platform rk` VPU), `640×480@30` CPU decode on A33, and experimental `640×360@30` (`1000 kbps`) on HiChip E3100 (requires `moonlight-embedded` on base OS; wired USB `arcadia-screen` `:7474` recommended on E3100)
  - *Kernel note:* USB gadget modes require `CONFIG_USB_CONFIGFS_F_FS` + a UDC controller on A33/RK3326 base OS kernels; MTP uses `umtprd` if installed.
- **Multi-SoC extras:** Monotonic battery damper (`±1%` per 3 s tick), RTC auto-clock when `/dev/rtc0` is valid, and video playback fallback (`arcadia-video` -> `nzeus-video` -> `mpv` -> `ffplay` -> `mplayer`).

<details>
<summary><strong>Build from source (Zig 0.13.0+ and csc.exe)</strong></summary>

```sh
# HiChip E3100 (MIPS32r2 O32)
zig cc -target mipsel-linux-gnueabihf.2.31 -mcpu=mips32r2 -O2 -s -Isrc/arcadia-home src/arcadia-home/arcadia_home.c -lm -lpthread -ldl -o arcadia-home
zig cc -target mipsel-linux-gnueabihf.2.31 -mcpu=mips32r2 -O2 -s src/task-manager/arcadia_taskmgr.c -lm -o arcadia-taskmgr

# Rockchip RK3326 (ARM64)
zig cc -target aarch64-linux-gnu.2.17 -mcpu=cortex_a35 -O2 -s -Isrc/arcadia-home src/arcadia-home/arcadia_home.c -lm -lpthread -ldl -o ports/r36s-rk3326/bin/arcadia-home
zig cc -target aarch64-linux-gnu.2.17 -mcpu=cortex_a35 -O2 -s src/task-manager/arcadia_taskmgr.c -lm -o ports/r36s-rk3326/bin/arcadia-taskmgr

# Allwinner A33 (static musl ARMv7 hard-float + NEON)
zig cc -target arm-linux-musleabihf -mcpu=cortex_a7 -mfpu=neon-vfpv4 -mfloat-abi=hard -static -O2 -s -Isrc/arcadia-home src/arcadia-home/arcadia_home.c -lm -lpthread -o ports/r36s-a33/bin/arcadia-home
zig cc -target arm-linux-musleabihf -mcpu=cortex_a7 -mfpu=neon-vfpv4 -mfloat-abi=hard -static -O2 -s src/task-manager/arcadia_taskmgr.c -lm -o ports/r36s-a33/bin/arcadia-taskmgr
```

Windows Manager:
```bat
csc /nologo /target:winexe /optimize+ /out:"Project Arcadia Manager.exe" ^
  /resource:more\devices.json,ArcadiaDevices.json ^
  /r:System.dll,System.Drawing.dll,System.Windows.Forms.dll,System.Core.dll,System.Web.Extensions.dll,System.IO.Compression.dll,System.IO.Compression.FileSystem.dll ^
  src\arcadia-manager\ProjectArcadiaManager.cs
```

</details>

<details>
<summary><strong>Repository layout</strong></summary>

```text
Project-Arcadia/
├── src/
│   ├── arcadia-home/      # Shared 640x480 /dev/fb0 frontend
│   ├── arcadia-manager/   # Portable Windows Manager (loads more/devices.json)
│   ├── task-manager/      # Cross-platform Task Manager (hold FN 3s anywhere)
│   ├── arcadia-j2me/      # HiChip standalone J2ME runner
│   ├── platform/          # Hardware abstraction layer (hichip, rk3326, a33)
│   ├── native-games/      # 10 pure-C /dev/fb0 games
│   ├── usb-controller/    # Wired XInput / HID controller tools
│   ├── usb-display/       # TCP :7475 console->PC live mirror & :7474 PC->R36S 2nd screen
│   └── system/            # HiChip scripts and fast-forward shim
├── ports/                 # r36s-hichip, r36s-a33, r36s-rk3326 overlays & binaries
├── more/                  # devices.json, version.json, HiChip installer scripts
├── store/                 # MIPS prebuilt cores, native games, J2ME runtime, covers
├── assets/readme/         # Dual-theme SVGs and animated GIFs
├── docs/screenshots/      # OS, Task Manager, and Windows Manager captures
├── tools/                 # Manual Windows .bat scripts
├── SOURCE.txt             # Upstream sources and license provenance
├── TODO.md                # Done, in progress, and planned checklist
└── LICENSE                # GNU GPLv3
```

</details>

## Documentation

| File | What's inside |
| :--- | :--- |
| [`docs/INSTALL.md`](docs/INSTALL.md) | Processor chooser and step-by-step install guides for HiChip E3100, A33, and RK3326 |
| [`ports/README.md`](ports/README.md) | Support matrix and shipped binary list per SoC |
| [`ports/r36s-hichip/PORT.md`](ports/r36s-hichip/PORT.md) | HiChip E3100 hardware spec (`v2.1.5` reference target) |
| [`ports/r36s-a33/PORT.md`](ports/r36s-a33/PORT.md) | Allwinner A33 `install-a33.bat` guide and [`A33-COMPAT.md`](ports/r36s-a33/A33-COMPAT.md) |
| [`ports/r36s-rk3326/PORT.md`](ports/r36s-rk3326/PORT.md) | Rockchip RK3326 panel notes and overlay installer |
| [`TODO.md`](TODO.md) | Live status of completed, active, and deferred work |
| [`SOURCE.txt`](SOURCE.txt) | Upstream repositories and license notices |
| [`Arcadia-OS-Guide.pdf`](Arcadia-OS-Guide.pdf) | Printable two-page button layout and shortcut manual |

## Known limitations

- **Allwinner A33:** Verified in a 512 MB Cortex-A7 ARMv7 Linux VM; physical `GA36-MB` hardware testing (buttons, ALSA mixer, display, stock EmuELEC rootfs) is pending.
- **Rockchip RK3326:** Cross-compiled only; physical R36S / R36H testing is pending.
- **Blank-SD flashing:** Available today on HiChip E3100 only (via `rescue-board.scr`). A33 and RK3326 currently require a working base SD card until standalone open-source board images are built.
- **No ROMs or vendor firmware:** Do not open PRs containing copyrighted ROMs, `.jar` games, or proprietary disk images.

## Credits & license

Created and maintained by Mehul Jain ([@mehuljain866](https://github.com/mehuljain866)). GNU GPLv3 ([`LICENSE`](LICENSE)). Built on [`nzeuslab/nzeus-deck`](https://github.com/nzeuslab/nzeus-deck), [`SiarheiVolkau/linux-hichip`](https://github.com/SiarheiVolkau/linux-hichip), and [`lucinhu/nano_j2me`](https://github.com/lucinhu/nano_j2me) (MIT, with bundled OFL-1.1 font and Apache-2.0 AMR notices).

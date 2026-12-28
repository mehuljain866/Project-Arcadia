<p align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="assets/readme/hero-dark.svg">
    <img src="assets/readme/hero-light.svg" width="100%" alt="Project Arcadia hero banner showing a vertical R36S handheld running the Switch-style UI">
  </picture>
</p>

<p align="center">
  <a href="https://github.com/mehuljain866/Project-Arcadia/releases/latest/download/Project.Arcadia.Manager.exe"><picture><source media="(prefers-color-scheme: dark)" srcset="assets/readme/btn-guide-dark.svg"><img src="assets/readme/btn-guide-light.svg" width="32%" alt="Project Arcadia Manager EXE"></picture></a>&nbsp;
  <a href="https://github.com/mehuljain866/Project-Arcadia/releases/latest/download/Arcadia-OS-Guide.pdf"><picture><source media="(prefers-color-scheme: dark)" srcset="assets/readme/btn-tools-dark.svg"><img src="assets/readme/btn-tools-light.svg" width="32%" alt="Two-Page Manual PDF"></picture></a>&nbsp;
  <a href="src/arcadia-home"><picture><source media="(prefers-color-scheme: dark)" srcset="assets/readme/btn-source-dark.svg"><img src="assets/readme/btn-source-light.svg" width="32%" alt="Source Code"></picture></a>
</p>

<p align="center">
  An open-source operating system for the <b>R36S V2.7 clone (HiChip E3100)</b>, where standard RK3326 ArkOS will not boot.
</p>

<p align="center">
  <b>Project version: v2.1.5 &nbsp;|&nbsp; Operating system: Arcadia OS v2.1.5</b>
</p>

## What you get

| Area | What it does |
| :--- | :--- |
| **Hardware support** | Built for the R36S V2.7 clone (`HiChip E3100`, single-core `MIPS 74Kc`, `128 MB` RAM) |
| **Interface** | Switch-style Basic White, Basic Black, and **OLED Glow** themes, custom **Fit / Fill** blurred wallpapers, and Favorites tabs |
| **Safe updates** | `Project Arcadia Manager.exe` (with **in-app Check for Updates** & **one-click self-updater**, no SD needed!) and `update.bat` update the OS safely via SHA-256 while keeping your ROMs, saves, videos, and photos |
| **Games and box art** | Drag-and-drop transfer over USB-C OTG or SD card reader, with automatic cover art downloads |
| **Daily use** | Real sleep, slide to power off, PNG screenshots, **ArcadiaFlix** offline Shows & Movies app (IMDb posters, hidden from `Media > Videos`), **iPod Classic music player** (`L-Stick` / `L2/R2` seek, `.lrc` lyrics, `X` HP/Speaker toggle), **emulator fast-forward** (`FN+R2` / `FN+L2`: `1.5x–3x` + badge), playtime tracker, `Y` quick resume, **3 save-state slots**, **OLED Glow** theme, rich **`.arcweb` Browser** (`Aa` Reading Mode), **Xbox 360 XInput Controller** (profiles, layouts, turbo, `2xFN` screen-off) + **AutoHotkey Stream Deck**, and **auto-connecting PC 2nd Screen (`640×480`)** |
| **Systems** | GBA, GBC, GB, NES, SNES, MD, SMS, GG, PS1, plus Store cores (Atari 2600/7800, WonderSwan, PC Engine, PICO-8) and native C ports |
| **License** | GNU GPLv3 |

> [!NOTE]
> Disk images (`nzroot.img` and `nzdata.img`) live under **Releases** instead of Git because of GitHub's 100 MB file limit. No copyrighted ROMs or console backups are included.

## Screenshots

### Arcadia OS (R36S V2.7 Console)

<p align="center">
  <img src="docs/screenshots/light.png" width="32%" alt="Arcadia OS HOME screen in Basic White theme">
  <img src="docs/screenshots/dark.png" width="32%" alt="Arcadia OS HOME screen in Basic Black theme">
  <img src="docs/screenshots/glow.png" width="32%" alt="Arcadia OS HOME screen in OLED Glow theme with dynamic cover ambilight">
</p>
<p align="center">
  <img src="docs/screenshots/ipod-light.png" width="32%" alt="iPod Classic music player in Light mode with SPK badge and seek controls">
  <img src="docs/screenshots/ipod-dark.png" width="32%" alt="iPod Classic music player in Dark mode with synced lyrics">
  <img src="docs/screenshots/ipod-glow.png" width="32%" alt="iPod Classic music player in OLED Glow mode with album ambilight">
</p>
<p align="center">
  <img src="docs/screenshots/wallpaper.png" width="32%" alt="Custom blurred wallpaper with frosted empty game slots">
  <img src="docs/screenshots/settings.png" width="32%" alt="Display and Sound settings panel with brightness, volume, Audio Output, and wallpaper">
  <img src="docs/screenshots/slidepower.png" width="32%" alt="Slide to power off overlay">
</p>
<p align="center">
  <img src="docs/screenshots/arcadiaflix-home.png" width="49%" alt="ArcadiaFlix offline Netflix-style home feed with cover-cropped hero banner and IMDb posters">
  <img src="docs/screenshots/arcadiaflix-detail.png" width="49%" alt="ArcadiaFlix show detail view with season selector, cast, synopsis, and episode list">
</p>

### Project Arcadia Manager (Windows 10/11)

<p align="center">
  <img src="docs/screenshots/manager-actions-light.png" width="49%" alt="Project Arcadia Manager ACTIONS tab in Light Mode">
  <img src="docs/screenshots/manager-actions-dark.png" width="49%" alt="Project Arcadia Manager ACTIONS tab in Dark Mode">
</p>
<p align="center">
  <img src="docs/screenshots/manager-store-dark.png" width="49%" alt="Project Arcadia Manager STORE tab with native C MIPS games and Libretro cores">
  <img src="docs/screenshots/manager-saves-light.png" width="49%" alt="Project Arcadia Manager SAVES tab with playtime sync and 3 save-state slots">
</p>
<p align="center">
  <img src="docs/screenshots/manager-screen-dark.png" width="49%" alt="Project Arcadia Manager SCREEN tab for 640x480 USB PC 2nd Screen mirroring">
  <img src="docs/screenshots/manager-tools-light.png" width="49%" alt="Project Arcadia Manager TOOLS tab with 640x480 Video Converter and Wallpaper Maker">
</p>
<p align="center">
  <img src="docs/screenshots/manager-web-light.png" width="49%" alt="Project Arcadia Manager WEB tab for saving offline web pages">
  <img src="docs/screenshots/manager-guide-light.png" width="49%" alt="Project Arcadia Manager GUIDE tab with R36S layout, shortcuts, and ROM folder reference">
</p>

## Install and update

### Easiest: Project Arcadia Manager (Windows 10/11)

Download **[Project Arcadia Manager.exe](https://github.com/mehuljain866/Project-Arcadia/releases/latest)** (portable Windows 10/11 GUI). It includes light and dark mode, a **STORE** tab (native pure-C MIPS games and extra Libretro cores), a **SAVES** tab (view/edit playtime, Last Game Quick Resume, and 3 save-state slots with screenshots over SD or USB MTP), a **TOOLS** tab (640x480 Video Converter and live-preview Wallpaper Maker), a **WEB** tab (save web pages and guides for offline reading on the console's Browser app), a guide, button diagrams, and every card tool in one file:

- **Already running Arcadia OS:** click **Update OS (Keep Data)**. It checks your installed version, downloads `nzroot.img.gz`, checks SHA-256, and updates without touching ROMs, saves, save states, videos, or photos.
- **Fresh SD card:** download `nzroot.img.gz` and `nzdata.img` from [**Latest Release**](https://github.com/mehuljain866/Project-Arcadia/releases/latest) into `card\nzeus\` (extract `nzroot.img.gz` first for full installs), then click **New Blank SD Card** or **Install / Reinstall OS**.
- **Card not showing on Windows:** R36S clone cards use a scrambled boot sector. Click **Open Card** to mount it and **Close Card** before unplugging.

### Manual `.bat` scripts

1. Download this repository (**Code → Download ZIP** and extract, or `git clone https://github.com/mehuljain866/Project-Arcadia.git`).
2. Run **`tools\update.bat`** to upgrade an existing card safely (it downloads `nzroot.img.gz` automatically). For a full install, place `nzroot.img` and `nzdata.img` into `card\nzeus\`, then run **`tools\install.bat`** or **`tools\install-new-card.bat`**.

## Adding games and cover art

<p align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="assets/readme/pipeline-dark.gif">
    <img src="assets/readme/pipeline-light.gif" width="100%" alt="Animated workflow showing SD card reader and USB MTP ROM and cover art sync">
  </picture>
</p>

1. **Connect:** Either unlock the SD card with **Open Card** (`tools\OPEN-CARD.bat`), or plug the powered-on console's bottom **USB-C OTG** port into Windows to mount `This PC\Arcadia OS`.
2. **Copy ROMs:** Drop files into `nzeus\games\roms\<system>\`. For PlayStation 1, include the `.cue` sheet alongside its `.bin` file with matching filename case.
3. **Sync box art:** `tools\CLOSE-CARD.bat` (card reader) and `tools\sync-covers.bat` (USB or card reader) download missing 200x200 PNG covers from Libretro Thumbnails.
4. **Play:** Reboot or restart the UI from `Settings → Power Options`.

## Controls and shortcuts

<p align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="assets/readme/lifecycle-dark.gif">
    <img src="assets/readme/lifecycle-light.gif" width="100%" alt="Animated Arcadia OS runtime lifecycle from HOME launch to in-game controls and slide to power off">
  </picture>
</p>

| Context | Input | Action |
| :--- | :--- | :--- |
| **HOME** | `D-Pad` / `Stick` | Navigate games and dock (hold to repeat) |
| **HOME** | `A` / `Hold A` / `START` | Launch game / Software Options (`Play`, `Save States (3 Slots)`, `Favorite`, `Info` with playtime) |
| **HOME** | `Y` | Quick Resume last played game |
| **HOME** | `L1` / `R1` | Cycle active consoles and Favorites (hides empty systems) |
| **HOME** | `L1 + R1` | Jump directly to Favorites |
| **In-Game** | `SELECT + START` | Save and exit back to HOME |
| **Global** | `SELECT + L1` | Save PNG screenshot to `/sdcard/pictures/Screenshots/` |
| **Global** | `Vol+` / `Vol-` | Volume ±10% (hold to repeat) |
| **Global** | `Vol-` × 2 (quick) | Mute audio (`60–220 ms` deliberate double-tap, bounce-safe) |
| **Global** | `FN + Vol+` / `Vol-` | Screen brightness ±10% (hold to repeat) |
| **Power** | `Power` tap / `Hold 0.4s` | Real sleep / slide to power off |
| **Album / Media** | `Hold X` → `A` → `X` | Multi-select delete (`B` cancels) |
| **Media (Music)** | `L-Stick L/R` / `L2` / `R2` | Seek `-10s` / `+10s` (hold to repeat, or spin L-Stick click-wheel) |
| **Media (Music)** | `A` / `L1` / `R1` / `X` / `Y` / `B` | Play/Pause, prev/next track, toggle **Speaker / Headphones (`SPK`/`HP`)**, Lyrics view, back (`.mp3`/`.ogg`/`.wav`/`.flac`/`.m4a`/`.aac`/`.opus`/`.wma` in `Games\music\`) |
| **Browser (Offline)** | `Up/Down` / `L1/R1` / `A` / `B` | Scroll saved pages, page jump, follow cached `[LINK]`, back (save URLs with the Manager `WEB` tab) |
| **PC 2nd Screen** | `Settings → USB` / Manager **SCREEN** | Mirrors your PC monitor or custom chat/code region to `640×480` over USB TCP (`7474`, lossless RGB565 RLE) |
| **PC Controller / Deck** | Dock **Controller** / `FN+START` / `Hold SELECT+START` | Auto-switches USB-C OTG to composite HID Gamepad + Keyboard/Media Stream Deck (`12` shortcuts via `Games\deck.ini`), restores MTP on exit |

<p align="center">
  <img src="docs/screenshots/charging.png" width="32%" alt="One UI-style animated charging ring overlay">
  <img src="docs/screenshots/usb.png" width="32%" alt="USB and Transfer settings showing active MTP mode">
  <img src="docs/screenshots/volhud.png" width="32%" alt="On-screen volume pill HUD">
</p>

## Known limitations

- The R36S HiChip E3100 has **no hardware RTC/CMOS battery**, so the clock is hidden by default (toggle it in `Settings → Date & Time`).
- Wired headphone plug detection (`L15`) is unreliable on this clone, so switch manually between **Speaker** and **Headphones (Spk Off)** via **`X`** in the Music Player or **Settings → Display & Sound → Audio Output** (persists across sleep and reboots).
- Nintendo DS games do not run at playable frame rates yet on this single-core MIPS CPU (see Roadmap below).
- Bare PS1 `.bin` files do not show up without a matching `.cue` sheet.

## Roadmap & upcoming work

| Status | Planned feature | Notes |
| :--- | :--- | :--- |
| **In progress** | **Minecraft 3D voxel port** (`PocketCraft` / `ClassiCube SoftGPU`) | Pure-C half-res `320×240` → `640×480` RGB565 software rasterizer with frustum/face culling and Survival-lite mechanics (crafting, health, hunger, day/night, simple mobs) tuned for `128 MB` MIPS 74Kc. |
| **Paused (WIP)** | **Native C arcade pack + ALSA SFX** | `Jetpack Run`, `Hill Drive`, `Sky Bounce`, and `Slither Arena` — bare-metal pure-C sources drafted and MIPS compile-verified in [src/native-games/](src/native-games) (using zero-dependency kernel-ALSA [arc_audio.h](src/native-games/arc_audio.h)); Store deployment paused while focusing on OS refinements. |
| **Research** | **Nintendo DS emulation** | Investigating lightweight core builds, aggressive frameskip, and RAM optimization for the single-core `900 MHz` MIPS E3100 (`128 MB` RAM). Currently experimental / not yet playable. |

<details>
<summary><b>Supported systems and ROM extensions</b></summary>

| System | Folder (`<SD>\nzeus\games\roms\`) | Extensions | Core / Emulator |
| :--- | :--- | :--- | :--- |
| Game Boy Advance | `gba\` | `.gba` | gpSP (`libretro`, built-in) |
| Game Boy Color | `gbc\` | `.gbc`, `.gb` | Gambatte (`libretro`, built-in) |
| Game Boy | `gb\` | `.gb` | Gambatte (`libretro`, built-in) |
| Nintendo NES | `nes\` | `.nes`, `.unf`, `.unif` | FCEUmm (`libretro`, built-in) |
| Super Nintendo | `snes\` | `.sfc`, `.smc` | Snes9x 2005 (built-in) |
| Sega Mega Drive | `megadrive\` | `.md`, `.bin`, `.gen`, `.smd` | Genesis Plus GX (built-in) |
| Sega Master System | `mastersystem\` | `.sms`, `.sg` | Genesis Plus GX (built-in) |
| Sega Game Gear | `gamegear\` | `.gg` | Genesis Plus GX (built-in) |
| PlayStation 1 | `psx\` | `.cue` (+ `.bin`), `.chd`, `.pbp`, `.iso` | `nzeus-pcsx` (built-in) |
| PC Engine / TG-16 | `pce\` | `.pce`, `.cue`, `.chd` | `mednafen_pce_fast` (Store) |
| Atari 2600 | `atari2600\` | `.a26`, `.bin` | `stella2014` (Store) |
| Atari 7800 | `atari7800\` | `.a78`, `.bin` | `prosystem` (Store) |
| WonderSwan / Color | `wonderswan\` | `.ws`, `.wsc` | `mednafen_wswan` (Store) |
| Arcade / Neo Geo | `arcade\` | `.zip` | `mame2000` (Store) |
| PICO-8 / TIC-80 | `pico8\` | `.p8`, `.png`, `.tic` | `fake08` / `tic80` (Store) |
| Native C Ports | `native\` | `.arc`, `.sh`, `.elf` | Direct MIPS binary (Store) |
| Java ME (J2ME) | `java\` | `.jar`, `.jad` | Dedicated tab (128 MB RAM limit) |

Emulators launch with `-m int` (exact integer scaling on `640×480`) to keep CPU load low on the single-core MIPS chip.

</details>

<details>
<summary><b>Building <code>arcadia-home</code> from source</b></summary>

On Debian or Ubuntu with `gcc-mipsel-linux-gnu`:

```bash
cd src/arcadia-home
mipsel-linux-gnu-gcc -O2 -march=74kc -o arcadia-home-mips arcadia_home.c -lm
mipsel-linux-gnu-strip arcadia-home-mips
```

Copy the stripped binary to `/usr/local/bin/arcadia-home` inside `nzroot.img`.

</details>

## Changelog (v2.x)

- **v2.1.5** — Xbox/Nintendo/PlayStation layout swap, 4 saved controller profiles, per-button remapping & Turbo (`5/10/15/20 Hz`) via Hold-`FN` menu; `PC 2nd Screen` fixed default IP (`192.168.77.1`), auto-connects when Manager is open, and fires live `DECK` macros over the same TCP socket; **ArcadiaFlix** cover-cropped hero banner + darker readability scrim (`mplayer` & `nzeus-video` verified built-in inside `nzroot.img`).
- **v2.1.3** — Added **ArcadiaFlix** offline Netflix-style Shows & Movies app (isolated under `games\cinema\`, hidden from `Media > Videos`), Manager `CINEMA` tab (headless `yt-dlp`/`ffmpeg` link grabber, R36S compression, keyless IMDb/Cinemeta posters & metadata, offline PC queue + `SYNC` that clears PC copies after transfer).
- **v2.1.2** — Added in-app **Check for Updates** (works without plugging in an SD card for both App & OS firmware) and one-click **Project Arcadia Manager self-updater** via `more/version.json`.
- **v2.1.1** — Replaced generic HID gamepad with native **Xbox 360 Wired XInput (`045E:028E`)** for Rocket League & modern PC games, fixed physical `L2`/`R2` trigger swap, added **double-tap `FN` real backlight screen-off** in Controller mode, upgraded Stream Deck with **AutoHotkey-style macros + mouse control** (`DECK` tab in Manager), and added universal libretro **fast-forward (`FN+R2` / `FN+L2`: `1x / 1.5x / 1.75x / 2x / 3x`)** with a top-right corner badge.
- **v2.1** — Rich `.arcweb` v2 offline Browser with inline images & Edge-Mobile `Aa` Reading Mode, iPod Classic music UI + Cover Flow, battery ADC smoothing (`Full → 100%`), and resilient IPv4 `update.ps1`.
- **v2.0** — OLED Glow theme, PC 2nd Screen (`640×480` USB TCP mirror), USB HID Gamepad + Stream Deck, Playtime & 3 Save-State Slots sync, Store tab for native C MIPS ports & extra cores.

### Key Features (v2.x — Latest)

- **Native Xbox 360 Wired Controller (XInput `045E:028E`):** Plug-and-play `xusb22.sys` support on Windows 10/11 (Rocket League ready) with **Xbox / Nintendo / PlayStation** layout swap, **4 saved profiles**, **per-button remapping**, **Turbo (`5/10/15/20 Hz`)**, `FN+SELECT` D-Pad mode (`Stick / D-Pad / Both`), and **`2xFN` real backlight screen-off** while the controller keeps running.
- **AutoHotkey-Style Stream Deck (`DECK` tab):** 12 customizable macro tiles executing multi-step **keyboard combos, text typing, media keys, mouse clicks, relative moves, scroll, and delays** — works both standalone (`FN+START` in Controller mode) and **live while `PC 2nd Screen` is mirroring**.
- **Auto-Connecting PC 2nd Screen (`640×480`):** Open `PC 2nd Screen` on the R36S with Manager running and it connects automatically over USB (`192.168.77.1:7474`) using fast RGB565 RLE compression, with a custom capture region and `SYSTEM > DISPLAY` shortcut.
- **ArcadiaFlix Offline Shows & Movies (`CINEMA` tab):** Netflix Mobile iOS-inspired console app with **keyless IMDb/Cinemeta posters, backdrops, ratings, and multi-season episodes**. Headlessly grabs DRM-free video links via `yt-dlp`/`ffmpeg`, compresses to `640×480` H.264 baseline, stages in `cinema-queue\` when unplugged, deletes PC copies on **`SYNC`**, and stays completely hidden from `Media > Videos`.
- **Universal Emulator Fast-Forward:** `LD_PRELOAD` shim (`libarcadia_ff.so`) across all libretro cores — `FN+R2` steps up (`1.5x → 1.75x → 2x → 3x`), `FN+L2` steps down (never below `1x`), with a live top-right badge.
- **In-App Updates & Self-Updater:** Check both **Manager App** and **Arcadia OS firmware** versions with **no SD card plugged in**; update the `.exe` in place with one click and SHA-256 verification.
- **Rich Offline Web Reader (`.arcweb` v2):** Downloads articles with inline images from the `WEB` tab; Edge-Mobile `Aa` Reading Mode (`Paper / Sepia / Night / OS Theme`) on the console.
- **iPod Classic Music Player & Themes:** Cover Flow, synced `.lrc` lyrics, `L-Stick` / `L2/R2` seek, `X` Speaker/Headphone toggle, plus **Basic White**, **Basic Black**, and **OLED Glow** themes.

## Repository structure

```text
Project-Arcadia/
├── src/                    # All source code
│   ├── arcadia-home/       # Pure-C Switch-style OS frontend (MIPS 74Kc)
│   ├── arcadia-manager/    # C# WinForms Windows manager app
│   ├── native-games/       # Pure-C native .arc games + ALSA SFX synth
│   ├── usb-controller/     # Native Xbox 360 XInput + Composite HID Macro Deck
│   ├── usb-display/        # USB TCP 640×480 PC 2nd Screen + live Deck receiver
│   └── system/             # Device scripts, libarcadia_ff.so fast-forward shim, boot
├── tools/                  # Windows .bat card tools (install, update, mount, covers)
├── store/                  # Downloadable Store packages (native games & extra cores)
├── more/installer/         # PowerShell card scripts fetched by Manager & tools/*.bat
├── card/                   # SD card bootloader template used during full installs
├── docs/                   # Manual HTML source & console/Manager UI screenshots
├── site/                   # GitHub Pages showcase website
├── assets/readme/          # Animated README hero, buttons & workflow GIFs
├── Arcadia-OS-Guide.pdf    # Printable two-page manual
├── SOURCE.txt              # GPL upstream source links
└── LICENSE                 # GNU GPLv3
```

> Prebuilt binaries (`Project.Arcadia.Manager.exe`, `Arcadia-OS.zip`) and disk images (`nzroot.img.gz`, `nzdata.img`) are distributed on [**Releases**](https://github.com/mehuljain866/Project-Arcadia/releases/latest) instead of Git.

---

*Licensed under [GPLv3](LICENSE), based on [nzeuslab/nzeus-deck](https://github.com/nzeuslab/nzeus-deck) (installer/boot scripts, emulator packaging, and Debian 12 / [SiarheiVolkau/linux-hichip](https://github.com/SiarheiVolkau/linux-hichip) kernel base).*

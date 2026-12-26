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
  <b>Project version: v2.1 &nbsp;|&nbsp; Operating system: Arcadia OS v2.1</b>
</p>

## What you get

| Area | What it does |
| :--- | :--- |
| **Hardware support** | Built for the R36S V2.7 clone (`HiChip E3100`, single-core `MIPS 74Kc`, `128 MB` RAM) |
| **Interface** | Switch-style Basic White, Basic Black, and **OLED Glow** themes, custom **Fit / Fill** blurred wallpapers, and Favorites tabs |
| **Safe updates** | `Project Arcadia Manager.exe` (`116 KB`) and `update.bat` update the OS safely via SHA-256 while keeping your ROMs, saves, videos, and photos |
| **Games and box art** | Drag-and-drop transfer over USB-C OTG or SD card reader, with automatic cover art downloads |
| **Daily use** | Real sleep, slide to power off, PNG screenshots, video player, **iPod Classic music player** (`L-Stick` / `L2/R2` seek, `.lrc` lyrics, cover art, `X` HP/Speaker toggle), playtime tracker, `Y` quick resume, **3 save-state slots**, **OLED Glow** theme, offline **Browser**, **USB HID Controller / Stream Deck**, and **PC 2nd Screen (`640×480`)** |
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

## Repository structure

```text
Project-Arcadia/
├── src/                    # All source code
│   ├── arcadia-home/       # Pure-C Switch-style OS frontend (MIPS 74Kc)
│   ├── arcadia-manager/    # C# WinForms Windows manager app
│   ├── native-games/       # Pure-C native .arc games + ALSA SFX synth
│   ├── usb-controller/     # Composite USB HID Gamepad + Stream Deck
│   ├── usb-display/        # USB TCP 640×480 PC 2nd Screen receiver
│   └── system/             # Device scripts (MTP, USB pad, video, boot)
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

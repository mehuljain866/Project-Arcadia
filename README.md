<p align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="assets/readme/hero-dark.svg">
    <img src="assets/readme/hero-light.svg" width="100%" alt="Project Arcadia hero banner showing a vertical R36S handheld running the Switch-style UI">
  </picture>
</p>

<p align="center">
  <a href="Project%20Arcadia%20Manager.exe"><picture><source media="(prefers-color-scheme: dark)" srcset="assets/readme/btn-guide-dark.svg"><img src="assets/readme/btn-guide-light.svg" width="32%" alt="Project Arcadia Manager EXE"></picture></a>&nbsp;
  <a href="Arcadia-OS-Guide.pdf"><picture><source media="(prefers-color-scheme: dark)" srcset="assets/readme/btn-tools-dark.svg"><img src="assets/readme/btn-tools-light.svg" width="32%" alt="Two-Page Manual PDF"></picture></a>&nbsp;
  <a href="src/arcadia-home"><picture><source media="(prefers-color-scheme: dark)" srcset="assets/readme/btn-source-dark.svg"><img src="assets/readme/btn-source-light.svg" width="32%" alt="Frontend Source"></picture></a>
</p>

<p align="center">
  A pure-C Nintendo Switch-style frontend, power manager, and portable SD/USB toolchain for the <b>R36S V2.7 clone</b>.
</p>

## The details

| Item | Value |
| :--- | :--- |
| **Target hardware** | R36S V2.7 clone (`HiChip E3100`, single-core `MIPS 74Kc` @ 900 MHz, `128 MB` RAM) |
| **Display & frontend** | `640×480` IPS via `/dev/fb0`, pure C (`arcadia_home.c`), no desktop overhead |
| **Themes & UI** | Basic White & Basic Black, `MPLUSRounded1c-Bold`, blurred or solid wallpapers |
| **Sleep & power** | Real Linux `s2idle` sleep (backlight off), red-fill `slide to power off` (`0.4s` hold) |
| **File transfer** | Automatic USB-C OTG MTP (`This PC\Arcadia OS`) + SD card unlock/lock scripts |
| **Cover art** | Automated 200×200 PNG box art from Libretro Thumbnails (`CLOSE-CARD.bat` / `sync-covers.bat`) |
| **Portable tools** | `Arcadia OS Essential Files/` (`0.42 MB`, works on Windows 10/11) |
| **License** | GNU GPLv3 |

> [!NOTE]
> Large disk images (`nzroot.img` ~3.5 GB and `nzdata.img` ~1.0 GB) are not stored in Git due to GitHub's 100 MB file limit. Upload built images under **Releases** when sharing full OS updates. No copyrighted ROMs or console backups are included.

## Screenshots

<p align="center">
  <img src="docs/screenshots/light.png" width="49%" alt="Arcadia OS HOME screen in Basic White theme">
  <img src="docs/screenshots/dark.png" width="49%" alt="Arcadia OS HOME screen in Basic Black theme">
</p>
<p align="center">
  <img src="docs/screenshots/wallpaper.png" width="49%" alt="Custom blurred wallpaper with frosted empty game slots">
  <img src="docs/screenshots/sysinfo.png" width="49%" alt="System Info card showing Arcadia R36S hardware details">
</p>
<p align="center">
  <img src="docs/screenshots/options.png" width="32%" alt="Software Options modal with cover art and Favorite toggle">
  <img src="docs/screenshots/settings.png" width="32%" alt="Display and Sound settings panel with brightness, volume, sleep timers, and wallpaper">
  <img src="docs/screenshots/slidepower.png" width="32%" alt="iOS-style slide to power off overlay">
</p>

## How it works

<p align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="assets/readme/pipeline-dark.gif">
    <img src="assets/readme/pipeline-light.gif" width="100%" alt="Animated workflow showing SD card reader and USB MTP ROM and cover art sync">
  </picture>
</p>

1. **Mount or plug in:** Either unlock the SD card with `OPEN-CARD.bat` (Option A) or plug the powered-on console's bottom **USB-C OTG** port into a PC to mount `This PC\Arcadia OS` (Option B).
2. **Copy ROMs:** Place files under `nzeus\games\roms\<system>\` (for PlayStation 1, always include the `.cue` alongside `.bin` with matching filename case).
3. **Fetch box art:** `CLOSE-CARD.bat` (card reader) and `sync-covers.bat` (USB MTP or card reader) automatically download missing 200×200 PNG covers into `covers\<system>\`.
4. **Play:** Reboot (or restart UI from `Settings → Power Options`). Arcadia OS rescans ROMs and covers fresh on every start.

## Runtime & controls

<p align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="assets/readme/lifecycle-dark.gif">
    <img src="assets/readme/lifecycle-light.gif" width="100%" alt="Animated Arcadia OS runtime lifecycle from HOME launch to in-game controls and slide to power off">
  </picture>
</p>

| Context | Input | Action |
| :--- | :--- | :--- |
| **HOME** | `D-Pad` / `Stick` | Navigate games & dock (hold for auto-repeat) |
| **HOME** | `A` / `Hold A` / `START` | Launch game / Software Options (`Play`, `Favorite`, `Info`) |
| **HOME** | `L1` / `R1` | Cycle active consoles + **Favorites** (skips empty systems) |
| **HOME** | `L1 + R1` | Jump directly to **Favorites** from any tab |
| **Global** | `SELECT + L1` | Save lossless PNG screenshot to `/sdcard/pictures/Screenshots/` |
| **Global** | `Vol+` / `Vol-` | Volume ±10% (hold to repeat) |
| **Global** | `Vol-` × 2 (quick) | Mute audio immediately (0%) |
| **Global** | `FN + Vol+` / `Vol-` | Screen brightness ±10% (hold to repeat) |
| **In-Game** | `SELECT + START` | Save and exit back to HOME with fade |
| **Power** | `Power` tap / `Hold 0.4s` | Real `s2idle` sleep / red-fill `slide to power off` |
| **Album / Media** | `Hold X` → `A` → `X` | Multi-select batch delete (`B` cancels) |

<p align="center">
  <img src="docs/screenshots/charging.png" width="32%" alt="One UI-style animated charging ring overlay">
  <img src="docs/screenshots/usb.png" width="32%" alt="USB and Transfer settings showing active MTP mode">
  <img src="docs/screenshots/volhud.png" width="32%" alt="On-screen volume pill HUD">
</p>

## Install &amp; Update

### Easiest: Portable GUI App (`Project Arcadia Manager.exe`)
Download **[Project Arcadia Manager.exe](https://github.com/mehuljain866/Project-Arcadia/releases/latest)** (`34 KB`, zero dependencies, Windows 10/11). Built in a dual-mode **Neo-Brutalist UI (Light Cream + Dark Charcoal)**, it includes **all actions, built-in instructions, R36S button map, supported systems table, and live activity log** in one standalone file — just click **Update OS (Keep Data)** to automatically download, decompress `nzroot.img.gz`, verify SHA-256, and update while preserving all ROMs, saves, save states, videos, and photos.

### Manual / `.bat` Scripts (3 steps)

1. **Download this repository** (click **Code → Download ZIP** and extract it, or `git clone https://github.com/mehuljain866/Project-Arcadia.git`).
2. **Download the OS images** from the [**Latest Release**](https://github.com/mehuljain866/Project-Arcadia/releases/latest): extract `nzroot.img.gz` → `nzroot.img`, and drop `nzroot.img` + `nzdata.img` into `card\nzeus\` *(or skip manual extraction by using **`Project Arcadia Manager.exe`** / **`update.bat`**, which decompress `nzroot.img.gz` automatically)*.
3. **Double-click the script** in the main folder (Windows will ask for Administrator permission once):
   - **Updating an existing Arcadia OS card:** run **`update.bat`** *(works completely standalone — downloads `nzroot.img.gz` from GitHub Releases, decompresses it, and preserves all ROMs, covers, saves, save states, videos, photos, and screenshots).*
   - **Existing R36S / Arcadia card (full install):** run **`install.bat`** *(press **Enter** at the `nzdata.img` prompt to keep your existing saves and settings).*
   - **Brand-new blank microSD card:** run **`install-new-card.bat`** *(shows a live progress bar while copying and verifies every file with SHA-256).*

If you forget step 2, the installer will tell you the exact folder to drop the two files into.

> **Already installed and just adding games?** You only need **`Project Arcadia Manager.exe`** or the tiny **`Arcadia OS Essential Files/`** folder — no need to download the OS images again.

## Get started

1. Download or copy **`Arcadia OS Essential Files/`** (`0.42 MB`) onto any Windows 10/11 PC.
2. Open **[Arcadia-OS-Guide.pdf](Arcadia-OS-Guide.pdf)** for the vertical R36S layout diagram and full shortcut sheet.
3. Add games via `OPEN-CARD.bat` + `CLOSE-CARD.bat` (card reader) or USB-C OTG + `sync-covers.bat`.

<details>
<summary><b>Supported systems &amp; ROM extensions</b></summary>

| System | Folder (`<SD>\nzeus\games\roms\`) | Extensions | Core / Emulator |
| :--- | :--- | :--- | :--- |
| Game Boy Advance | `gba\` | `.gba` | gpSP (`libretro`) |
| Game Boy Color | `gbc\` | `.gbc`, `.gb` | Gambatte (`libretro`) |
| Game Boy | `gb\` | `.gb` | Gambatte (`libretro`) |
| Nintendo NES | `nes\` | `.nes` | FCEUmm (`libretro`) |
| Super Nintendo | `snes\` | `.sfc`, `.smc` | Snes9x 2005 |
| Sega Mega Drive | `megadrive\` | `.md`, `.bin`, `.gen` | Genesis Plus GX |
| PlayStation 1 | `psx\` | `.cue` (+ `.bin`), `.chd`, `.pbp`, `.iso` | `nzeus-pcsx` |

Emulators launch with `-m int` (exact integer scaling on `640×480`) and a 25 Hz background input poll in `arcadia-home` to preserve single-core MIPS CPU time.

</details>

<details>
<summary><b>Building <code>arcadia-home</code> from source</b></summary>

On a Debian/Ubuntu machine with `gcc-mipsel-linux-gnu`:

```bash
cd src/arcadia-home
mipsel-linux-gnu-gcc -O2 -march=74kc -o arcadia-home-mips arcadia_home.c -lm
mipsel-linux-gnu-strip arcadia-home-mips
```

Copy the stripped binary to `/usr/local/bin/arcadia-home` inside `nzroot.img`.

</details>

## Documentation & files

| Path | Purpose |
| :--- | :--- |
| [Project Arcadia Manager.exe](Project%20Arcadia%20Manager.exe) | Portable Neo-Brutalist Windows GUI (`34 KB`) with all tools, built-in manual, shortcuts & dark mode |
| [update.bat](update.bat) | Standalone safe OS-only updater (keeps ROMs, covers, saves, save states, videos, photos) |
| [Arcadia-OS-Guide.pdf](Arcadia-OS-Guide.pdf) | Two-page printable manual with R36S diagram and controls |
| [Arcadia-OS-Guide.html](Arcadia-OS-Guide.html) | Editable HTML source for the PDF guide |
| [Arcadia OS Essential Files/](Arcadia%20OS%20Essential%20Files) | Standalone user pack (`Project Arcadia Manager.exe`, `.bat` tools, `more/installer/`, PDF guide) |
| [src/arcadia-manager/](src/arcadia-manager) | C# WinForms source for `Project Arcadia Manager.exe` |
| [src/arcadia-home/](src/arcadia-home) | Pure-C frontend source, `stb_*.h`, rounded font, R36S sprite, console icons |
| [src/system/](src/system) | Patched `nzeus-video`, `usb-mtp.sh`, and `nzeus-usbnet-boot` scripts |
| [docs/screenshots/](docs/screenshots) | Rendered UI screenshots captured from `arcadia-home --preview-*` |
| [SOURCE.txt](SOURCE.txt) | Upstream source links and GPL correspondence |

## Known limitations

- The R36S HiChip E3100 has **no hardware RTC/CMOS battery**, so the clock is hidden by default (toggleable in `Settings → Date & Time`).
- Nintendo DS games are not currently playable at usable frame rates on this single-core MIPS chip.
- Bare PS1 `.bin` files do not appear without their matching `.cue` sheet.

---

*Licensed under [GPLv3](LICENSE); based on [nzeuslab/nzeus-deck](https://github.com/nzeuslab/nzeus-deck) (installer/boot scripts, emulator packaging, and Debian 12 / [SiarheiVolkau/linux-hichip](https://github.com/SiarheiVolkau/linux-hichip) kernel base).*

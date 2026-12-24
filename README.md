# Project Arcadia (Arcadia OS v1.67)

A custom Nintendo Switch-style frontend and portable SD/USB toolchain for the **R36S V2.7 clone** (HiChip E3100 / MIPS 74Kc, 128 MB RAM, 640×480 IPS).

Built in pure C (`arcadia-home`) directly on `/dev/fb0` with no desktop overhead, running on top of Debian 12 (`mipsel`).

## Features

- **Switch-style HOME Menu:** Basic White & Basic Black themes, rounded UI font (`MPLUSRounded1c-Bold`), pulsing cyan focus border, custom blurred/solid wallpapers with frosted empty slots, and `L1`/`R1` console cycling (skips empty systems).
- **Favorites Tab & Shortcuts:** Press `L1` from **All Games** or press `L1 + R1` together anytime on HOME to jump straight to Favorites.
- **Software Auto-Repeat & Analog Support:** Smooth long-press scrolling on both D-pad and analog sticks across every screen, plus repeating `Vol+`/`Vol-` and `FN + Vol±` brightness controls. Double-press `Vol-` to mute immediately (UI and in-game).
- **Real Sleep & Power Slider:** Short-tap `Power` enters Linux `s2idle` sleep with all backlights off and restores brightness on wake. Hold `Power` (`0.4s`) for the iOS-style red-fill `slide to power off` overlay.
- **Album & Media Multi-Select:** Samsung Gallery-style filmstrip viewer, lossless PNG screenshots (`SELECT + L1` → `/sdcard/pictures/Screenshots/`), and multi-select batch delete (`Hold X` → `A` toggle → `X` Delete / `B` Cancel) in both Album and Media.
- **USB MTP File Transfer:** Plug the console into a Windows PC via the bottom **OTG** port while powered on — it mounts automatically as `Arcadia OS` (*Games*, *Videos*, *SD card*).
- **Automated Box Art:** Fetches 200×200 PNG covers from Libretro Thumbnails via `CLOSE-CARD.bat` (SD card reader) or `sync-covers.bat` (USB MTP or SD card reader).
- **Fast Integer Scaling:** Launches libretro emulators with `-m int` and a low-overhead 25 Hz in-game input poll so single-core MIPS CPU time goes to the game.

## Repository Layout

```text
Project-Arcadia/
├── Arcadia OS Essential Files/   # Portable user package (0.42 MB): .bat tools + PowerShell helpers + PDF guide
├── src/arcadia-home/             # Pure-C frontend source, stb headers, font, R36S sprite & console icons
├── Arcadia-OS-Guide.pdf          # Two-page printable manual (vertical R36S diagram + all shortcuts)
├── Arcadia-OS-Guide.html         # Editable HTML source for the PDF manual
├── LICENSE                       # GNU GPL v3
└── SOURCE.txt                    # Upstream source references
```

> **Disk images (`nzroot.img`, `nzdata.img`):** Not committed to Git because they exceed GitHub's 100 MB file limit (~3.5 GB and ~1.0 GB). Upload built images under **GitHub Releases** when distributing updates. No copyrighted ROMs or personal backups are included.

## Controls Quick Reference

| Context | Input | Action |
|---|---|---|
| HOME | `D-Pad` / `Stick` | Navigate games & dock (hold to repeat) |
| HOME | `A` / `Hold A` / `START` | Launch game / Software Options |
| HOME | `L1` / `R1` (`L1 + R1`) | Cycle consoles + Favorites (jump to Favorites) |
| Global | `SELECT + L1` | Save PNG screenshot |
| Global | `Vol+` / `Vol-` (`Vol- × 2`) | Volume ±10% (quick double-press mutes) |
| Global | `FN + Vol+` / `Vol-` | Brightness ±10% (hold to repeat) |
| In-Game | `SELECT + START` | Save & exit back to HOME |
| Power | `Power` tap / `Hold 0.4s` | Real `s2idle` sleep / `slide to power off` |
| Album / Media | `Hold X` → `A` → `X` | Multi-select batch delete (`B` cancels) |

## Adding Games & Cover Art

- **Via SD Card Reader (`Arcadia OS Essential Files\`):** Run `OPEN-CARD.bat` → copy ROMs to `<SD>\nzeus\games\roms\<system>\` → run `CLOSE-CARD.bat` (auto-fetches missing covers and restores the boot sector).
- **Via USB Cable (OTG):** Plug in while powered on → copy ROMs to `This PC\Arcadia OS\Games\roms\<system>\` → run `sync-covers.bat`.
- **Supported systems:** `gba` (`.gba`), `gbc` (`.gbc`, `.gb`), `gb` (`.gb`), `nes` (`.nes`), `snes` (`.sfc`, `.smc`), `megadrive` (`.md`, `.bin`, `.gen`), `psx` (`.cue` alongside `.bin`, `.chd`, `.pbp`, `.iso`).

See [Arcadia-OS-Guide.pdf](Arcadia-OS-Guide.pdf) for the full visual two-page manual.

## Building `arcadia-home`

On a Debian/Ubuntu host with `gcc-mipsel-linux-gnu`:

```bash
cd src/arcadia-home
mipsel-linux-gnu-gcc -O2 -march=74kc -o arcadia-home-mips arcadia_home.c -lm
mipsel-linux-gnu-strip arcadia-home-mips
```

Install the stripped binary to `/usr/local/bin/arcadia-home` inside `nzroot.img`.

---

*Licensed under GPLv3; based on [nzeuslab/nzeus-deck](https://github.com/nzeuslab/nzeus-deck) (installer/boot scripts, emulator packaging, and Debian 12 / [SiarheiVolkau/linux-hichip](https://github.com/SiarheiVolkau/linux-hichip) kernel base).*

# Project Arcadia — To-Do & Roadmap

Clear separation between **what is done & verified**, **what is currently being worked on (awaiting physical hardware test)**, and **what is planned**.

## Done (HiChip E3100 V2.7 — Hardware-Tested OS `v2.1.5`)
- [x] Pure-C 640×480 `/dev/fb0` Switch-style frontend (`arcadia-home`)
- [x] Basic White, Basic Black, and Glow themes + Fit/Fill blurred wallpapers
- [x] Music player (`.lrc` lyrics, cover art, seek, speaker/headphone toggle)
- [x] Photo Album, ArcadiaFlix offline shows/movies viewer, offline `.arcweb` Browser (`Aa` Reading Mode)
- [x] USB-C gadget/MTP switching, wired Xbox 360 XInput controller mode (`FN+START` Deck mode), `2xFN` backlight off
- [x] USB 640×480 PC 2nd Screen mirror client
- [x] Safe fail-closed SHA-256 updater (`more/installer/update.ps1`, keeps ROMs, saves, videos, and photos)
- [x] Cross-platform Task Manager (`arcadia-taskmgr`, hold `FN` 3s)
- [x] Prebuilt `nano_j2me_libretro.so` (MIPS32 JIT) + Store cores (`stella2014`, `prosystem`, `mednafen_pce_fast`, `mednafen_wswan`, `fake08`)
- [x] Boot-time optimizations in `arcadia_home.c` (font glyph cache, wallpaper render cache, deferred USB status poll, lazy `r36s.png` load, tighter `nzeus-usbnet-boot` poll)
- [x] Windows Manager `v2.2.3`: Console Configurator (SoC + RAM), embedded `more/devices.json`, 3-part update checks (`Major.Minor.Patch`, skips 4th decimal), optional read-only SD backup (`backup-card.ps1`), one-click auto-download, Ports/Emulators/Apps Store with 32 pinned `cores-v1` + 3 extra ARMv7 GLES2 `cores-armhf-extra-v1` cores (N64/DC/PSP), `N64 LAB` (`320×240` default / `240×180` live toggle, dual-res textures, dynamic `24 FPS` cap, progress bar & live log), `TFGPT001` Open/Close for A33 `RD36_V1.2`, **`CONSOLE -> PC` Live Mirror (`:7475` + `SharpCanvas` fullscreen)**, inline Admin card ops, 8-thread indexed cover sync, and `Write-Progress` bars across all `.ps1`/`.bat` tools
- [x] Installer module renamed to `ArcadiaCard.psm1` (`*-Arcadia*`) with self-fetching `NzeusCard.psm1` compatibility shim
- [x] Live GitHub Releases published: `v2.2` (Latest: HiChip `nzroot.img.gz` `v2.2.3`, Manager `v2.2.3`, `Arcadia-OS.zip`, A33 & RK3326 `v2.2` overlays), `v2.1.6` (pinned previous), `v2.1.5` (pinned HW-tested base), `boot-v2.1.5` (pinned V2.7 boot files), `boot-v2.6-v2.1.5` (experimental plain V2.6 uImage), `cores-v1` (pinned 19 ARM64 + 13 ARMv7 Libretro cores), `cores-armhf-extra-v1` (pinned ARMv7 GLES2 N64/DC/PSP)
- [x] Security hardening in source + A33/RK3326 overlays: `fork()`/`execv()` video launch (fixes command injection), `arcadia-screen` bound to USB gadget interface / `127.0.0.1` + 3s `SO_RCVTIMEO`, full-path backup restoration in `install-overlay.sh` (incl. optional scripts/binaries/native `.arc` games), fail-closed SHA-256 in `update.ps1`
- [x] Automated CI workflow (`.github/workflows/ci.yml`: shell checks, ARMv7/ARM64 cross-compile + ELF checks, Windows PowerShell AST / `.bat` CRLF / Manager compile / `ArcadiaCard.psm1` regression tests) + hardware test checklist (`docs/TESTING.md`)
- [x] Allwinner A33 (`ports/r36s-a33`) static musl ARMv7 overlay verified in 512 MB Cortex-A7 Linux VM

## Currently Working On (NOT Yet Physically Hardware-Tested)
- [x] **HiChip E3100 (`v2.2` OS image):** CI-built & `e2fsck`-verified `nzroot.img.gz` (`v2.2.3`, `sha256:6a440aa2...` extracted) containing `arcadia-home` (with `n64`/`nds`/`dreamcast`/`psp`/`sega32x` in `CONSOLES[]`, Search, Loop toggle, Continue Watching, dedup `.mp4`, `Vol-` fix, `fork`/`execv` video launch), `arcadia-mirror` (`:7475` USB live mirror), USB-only `arcadia-screen` + `3s` timeout, `arcadia-video` + `arcadia-video-ctl`, `arcadia-taskmgr`, and `n64-watchdog` — **awaiting physical E3100 boot test**
- [ ] **R36SX V2.6 (HiChip E3100 unlocked bootloader, `boot-v2.6-v2.1.5`):** CI-built & CRC-verified plain `vmlinux.uImage` + `avp.uImage` + `install-v26.bat` — awaiting first physical V2.6 boot test (Issue #1)
- [ ] **Allwinner A33 (`ports/r36s-a33`, VM-verified overlay):** Test on physical `GA36-MB` / `RD36_V1.2` hardware (display, input mapping, ALSA mixer, Wi-Fi/BT dongle, `TFGPT001` round-trip, `cores-v1` glibc compatibility)
- [ ] **Rockchip RK3326 (`ports/r36s-rk3326`, cross-compiled overlay):** Test `arcadia-home`, `nano_j2me_libretro.so`, native `.arc` games, `cores-v1` cores, input mapping, ALSA volume, and `install-overlay.sh` install/uninstall restore on real R36S / R36H hardware
- [ ] **Platform HAL (`src/platform/`):** Extract remaining HiChip-specific USB/storage/speaker calls from `arcadia_home.c` into `hichip.c` / `rk3326.c` / `a33.c`
- [ ] **Global tuner → per-system tuning:** Upgrade `arcadia-perf-tune.sh` from a global toggle to per-core hooks after physical testing

## Planned (Deferred Until Existing Targets Are Verified)
- [ ] **Data Frog SF3000 / GB350 (`HC16xx` / `C3100`/`E3100`, experimental):** Dynamic aspect-fit scaling in `arcadia-home` is **done** (`854×480` centers cleanly at 1:1 with black sidebars), `.github/workflows/build-sf3000-kernel.yml` builds a plain `vmlinux.uImage` + `avp.uImage` from upstream `SiarheiVolkau/linux-hichip` (`sf3000_defconfig` + `sf3000.dts`, `4KB` pages, DRM fbdev, `fatroot`), and `ports/r36s-hichip/install-sf3000.bat` provides a safe open-MBR spare-card installer. **Awaiting first physical SF3000/GB350 hardware boot test.** *(Reference: `SiarheiVolkau/linux-hichip`, `tzubertowski/TreeFrogUI`.)*
- [ ] **Rockchip RK3566 handhelds** (`aarch64`, 1–2 GB RAM) — do not start until HiChip, RK3326, and Allwinner A33 are validated on real hardware
- [ ] Optional shared-token auth handshake between Manager and `arcadia_screen` (paired with `v2.2` HiChip rebuild)
- [ ] Dedicated non-HiChip card/ROM sync workflows in Manager once real RK3326/A33 filesystem layouts are verified

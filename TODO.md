# Project Arcadia — To-Do & Roadmap

Clear separation between **what is done & hardware-tested**, **what is currently being worked on**, and **what is planned**.

## Done (HiChip E3100 — Reference Target, v2.1.5)
- [x] Pure-C 640×480 `/dev/fb0` Switch-style frontend (`arcadia-home`)
- [x] Basic White, Basic Black, and Glow themes + Fit/Fill blurred wallpapers
- [x] Music player (`.lrc` lyrics, cover art, seek, speaker/headphone toggle)
- [x] Photo Album, ArcadiaFlix offline shows/movies viewer, offline `.arcweb` Browser (`Aa` Reading Mode)
- [x] USB-C gadget/MTP switching, wired Xbox 360 XInput controller mode (`FN+START` Deck mode), `2xFN` backlight off
- [x] USB 640×480 PC 2nd Screen mirror client
- [x] Safe SHA-256 updater (`nzroot.img.gz`) keeping ROMs, saves, videos, and photos
- [x] Prebuilt `nano_j2me_libretro.so` (MIPS32 JIT, verified 11/11 sample `.jar` games on desktop `nano_j2me`)
- [x] Boot-time optimizations in local `arcadia_home.c` (font glyph cache, wallpaper render cache, deferred USB status poll, lazy `r36s.png` load, tighter `nzeus-usbnet-boot` poll)
- [x] Windows Manager `v2.1.6.0` first-run Console Configurator (pick SoC + enter RAM in MB), single-source-of-truth embedded `more/devices.json`, strict cross-contamination locks, grayed disabled controls, and Dark Mode contrast fixes

## Currently Working On (NOT Yet Hardware-Tested)
- [ ] **HiChip E3100 (`v2.1.6` OS image):** Bake fast-boot `arcadia-home` + `nano_j2me_libretro.so` (MIPS32 JIT) into `nzroot.img.gz`, verify real boot time and game launch on physical R36S V2.7 clone
- [ ] **Release sync:** Publish Manager `v2.1.6.0` EXE to GitHub Releases and update `more/version.json` SHA-256/size
- [ ] **Rockchip RK3326 (`ports/r36s-rk3326`, experimental overlay):** Test `arcadia-home` (`aarch64`), `nano_j2me_libretro.so` (ARM64 JIT), native `.arc` games, input mapping, ALSA volume, and hardened `install-overlay.sh` on real R36S / R36H hardware
- [ ] **Allwinner A33 (`ports/r36s-a33`, experimental overlay):** Test `arcadia-home` (`armv7hf`), `nano_j2me_libretro.so` (ARMv7+NEON), native `.arc` games, ALSA mixer control, and hardened `install-overlay.sh` on real `GA36-MB` hardware
- [ ] **Platform HAL (`src/platform/`):** Gradually extract remaining HiChip-specific USB/storage/speaker calls from `arcadia_home.c` into `hichip.c` / `rk3326.c` / `a33.c`
- [ ] **Global tuner → per-system tuning:** Upgrade `arcadia-perf-tune.sh` from a global toggle to per-core/per-emulator hooks after physical testing

## Planned (Deferred Until Existing 3 Targets Are Verified)
- [ ] **Rockchip RK3566 handhelds** (`aarch64`, 1–2 GB RAM) — do not start until HiChip, RK3326, and Allwinner A33 are validated on real hardware
- [ ] Automated CI multi-architecture builds + hardware test matrix
- [ ] Dedicated non-HiChip card/ROM sync workflows in Manager once real RK3326/A33 filesystem layouts are verified

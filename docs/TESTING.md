# Project Arcadia — Hardware Validation Checklist

Use this checklist when reporting test results on physical hardware. Do **not** mark a board revision as hardware-tested until every applicable row is checked on real hardware.

## Device Info to Include
- **Board marking / revision:** (e.g., `HC16E3100V20` V2.7, `R36SX V2.6`, `GA36-MB V1.2`, `RD36_V1.2`, `R36S-V12` Panel 4)
- **SoC / RAM:**
- **Base OS (for overlays):** (e.g., stock EmuELEC 4.7, ArkOS, dArkOS, ROCKNIX, Zenith v0.3.0)
- **SD card size & brand:**
- **Arcadia release / commit:**

## Validation Matrix

| Check | Expected Result | Pass / Fail / Notes |
|---|---|---|
| **Boot & shutdown** | Boots cleanly from spare SD card; clean shutdown without corrupting FAT32/ext4 | |
| **Display panel** | Correct 640×480 orientation, colors, no tearing or black screen | |
| **Controls** | D-Pad, A/B/X/Y, L1/R1/L2/R2, Start/Select, FN, analog sticks match | |
| **Task Manager** | Holding `FN` for 3s opens overlay, live CPU/RAM updates, closes cleanly | |
| **Audio & speaker switch** | Sound works at boot, volume +/- works, headphone plug/unplug toggles speaker | |
| **Battery indicator** | Percentage is sane and does not jump wildly | |
| **Sleep / wake / backlight** | Screen dims/blanks and wakes cleanly; `2xFN` in Controller mode toggles backlight | |
| **USB modes** | MTP transfer, XInput controller, Stream Deck HID, USB 2nd Screen (`:7474` on USB interface only, unreachable over Wi-Fi) | |
| **Media & security** | Video playback works even with spaces/quotes/`$(...)` in filenames (no shell execution) | |
| **Overlay install / uninstall** | (A33/RK3326) `install-overlay.sh` succeeds cleanly; `arcadia-uninstall-overlay.sh` removes Arcadia files AND restores backed-up originals | |
| **SD card open / close** | (HiChip V2.7) Scrambled MBR opens & closes cleanly; (V2.6) `nzeus\v26-card` stays open; (A33 `RD36_V1.2`) `TFGPT001` round-trips losslessly | |
| **Emulators & J2ME** | Built-in / `cores-v1` cores and `nano_j2me` load games and exit back to HOME | |
| **Perf tuner** | `arcadia-perf-tune.sh game` boosts clocks; `restore` reverts all saved governors, VM values, and zram state | |

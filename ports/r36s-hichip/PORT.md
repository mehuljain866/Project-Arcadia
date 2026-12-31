# Port: R36S V2.7 Clone (HiChip E3100, MIPS)

| Field | Value |
|---|---|
| Board | `HC16E3100V20` |
| SoC | HiChip E3100 (`HC16xx`, single-core MIPS 74Kc @ 900 MHz, `mipsel`) |
| RAM | 128 MB |
| Screen | 3.5" 640×480 IPS (`/dev/fb0`) |
| Controls | Digital-mirrored sticks (shared PCB traces with D-Pad & ABXY), flipped Music L/R polarity |
| Audio | ALSA `/dev/snd/pcmC0D0p`, `Master Playback Volume`, speaker amp sysfs `1880a000.audio/headphones` |
| Battery | `/sys/class/power_supply/battery` + `stock_levels` ADC fallback |
| OS Base | `nzeus-deck` (`linux-hichip` `hc16xx-7.2` + Debian 12 Bookworm `mipsel`) |
| J2ME Core | `nano_j2me_libretro.so` (MIPS32r2 / 74Kc with native `nj_jit_mips32.c` JIT) |
| Status | **Primary hardware-tested release (v2.1.5 — V2.7 protected bootloader only)** |

## V2.7 Protected vs R36SX V2.6 Unlocked Bootloader
- **Same SoC:** Both V2.7 and R36SX V2.6 use the HiChip E3100 (`HC16E3100`, single-core MIPS 74Kc @ 900 MHz, 128 MB usable DDR3).
- **V2.7 ("protected", currently supported):**
  - `cubegm/advapi32.dll` (`7,010,647 B`) and `cubegm/ApplicationFrame.dll` (`112 B`) use a 16-byte ChaCha20 wrapper: `nonce(12) | length(4, LE) | ChaCha20(uImage)`.
  - Stock SD sector 0 is XOR-scrambled with repeating `EF BE AD DE`, with flag bytes `444-445` = `69 96` scrambled (`86 28` plain).
- **R36SX V2.6 ("unlocked", experimental — CI-built & CRC-verified, awaiting physical boot test):**
  - Expects **plain, unencrypted `uImage` files** (`cubegm/vmlinux.uImage` and `cubegm/avp.uImage`, magic `27 05 19 56`) — no ChaCha20 wrapper.
  - Uses an **open (unscrambled) FAT32 MBR**.
  - Plain `vmlinux.uImage` (`7,016,466 B`, `sha256:a062e190c84f579b6add3852d61a87b02559d7109cb8cf5c13cad24345deebf3`) and `avp.uImage` (`96 B`, `sha256:97e4c59f9a6969de4c7ee1fbe285af7ff3a247cfde1d0687e54c043f4e21ce50`) are built from open-source `SiarheiVolkau/linux-hichip` (`da5f1a22`) + `nzeus-deck` `fatroot` via `.github/workflows/build-hichip-v26-kernel.yml` and pinned on [`boot-v2.6-v2.1.5`](https://github.com/mehuljain866/Project-Arcadia/releases/tag/boot-v2.6-v2.1.5).
  - Install onto a **spare blank FAT32 SD card** using [`install-v26.bat`](install-v26.bat) / [`install-v26.ps1`](install-v26.ps1) (reads your V2.6 stock `cubegm/Bubbles.scr` read-only, leaves MBR unscrambled, writes `nzeus/v26-card` so `Close-R36sCard` never scrambles it).
  - `ArcadiaCard.psm1` still refuses to install V2.7's ChaCha20-wrapped `advapi32.dll` onto a plain V2.6 card. Do **not** mix `X7Game`'s `kernel.uImage` with Arcadia's `nzroot.img` (different root partition layout).

## SF3000 / GB350 Compatibility Note
- **Same SoC family:** The **Data Frog SF3000** (`HC16xx` / `C3100` / `E3100`, MIPS 74K-class) and **GB350** share the same HiChip `HC16xx` architecture — in fact, Project Arcadia's upstream kernel ([`SiarheiVolkau/linux-hichip`](https://github.com/SiarheiVolkau/linux-hichip)) originally targeted the SF3000.
- **Dynamic scaling in `arcadia-home`:** Added aspect-locked `4:3` fit/centering for non-`640×480` panels (so `854×480` SF3000 centers cleanly at 1:1 with black sidebars, zero overhead on native `640×480`).
- **Experimental SF3000 kernel & installer (NOT yet hardware-tested):**
  - `.github/workflows/build-sf3000-kernel.yml` builds a plain unwrapped `vmlinux.uImage` + `avp.uImage` directly from upstream `SiarheiVolkau/linux-hichip` (`sf3000_defconfig` + `sf3000.dts`, `gc9503x-dsi-480x854` `rotation=90`, `CONFIG_PAGE_SIZE_4KB=y`, `CONFIG_DRM_FBDEV_EMULATION=y`) with `nzeus-deck`'s `fatroot` initramfs.
  - Install onto a **spare blank FAT32 SD card** using [`install-sf3000.bat`](install-sf3000.bat) / [`install-sf3000.ps1`](install-sf3000.ps1) (reads your stock `cubegm/Bubbles.scr` read-only, leaves MBR unscrambled, writes `nzeus/sf3000-card`).
  - **Do not** flash R36S V2.7's ChaCha20-wrapped `advapi32.dll` or scramble sector 0 on SF3000/GB350 cards.
  - **GB350 note:** GB350 panel/button/bootloader wiring is not independently verified yet — treat SF3000 kernel as experimental and test on a spare card only.

## Vulkan & Streaming Notes (Honest Limits)
- **Vulkan:** Not supported (no GPU hardware on HiChip E3100; pure software `/dev/fb0` rendering).
- **Wired PC streaming:** Use Arcadia's built-in **PC 2nd Screen** (`arcadia-screen` TCP `:7474` via Project Arcadia Manager) — zero H.264 decode overhead over USB-C.
- **Moonlight (`arcadia-moonlight.sh`, experimental):** Targets `640×360` (`360p`) `@ 30 fps`, `1000 kbps` H.264. `moonlight-embedded` is **not** preinstalled on Debian 12 `mipsel`, E3100 has no onboard Wi-Fi or hardware H.264 VPU, and software H.264 decode on single-core 900 MHz MIPS is very heavy — treat it as experimental only.

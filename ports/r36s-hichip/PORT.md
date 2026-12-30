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
| Status | **Primary hardware-tested release (v2.1.5)** |

## Vulkan & Streaming Notes (Honest Limits)
- **Vulkan:** Not supported (no GPU hardware on HiChip E3100; pure software `/dev/fb0` rendering).
- **Wired PC streaming:** Use Arcadia's built-in **PC 2nd Screen** (`arcadia-screen` TCP `:7474` via Project Arcadia Manager) — zero H.264 decode overhead over USB-C.
- **Moonlight (`arcadia-moonlight.sh`, experimental):** Targets `640×360` (`360p`) `@ 30 fps`, `1000 kbps` H.264. `moonlight-embedded` is **not** preinstalled on Debian 12 `mipsel`, E3100 has no onboard Wi-Fi or hardware H.264 VPU, and software H.264 decode on single-core 900 MHz MIPS is very heavy — treat it as experimental only.

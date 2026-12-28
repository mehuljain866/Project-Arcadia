# Performance, Frame-Time & Vulkan Reality Check

Project Arcadia is designed around **one frontend, one Manager installer, and per-SoC headroom profiles** (`more/devices.json`).
This note separates **real hardware capabilities** from myths about Vulkan, N64, PSP, and Dreamcast on budget handhelds.

## Hardware & Headroom Matrix

| Profile | CPU / Arch | RAM | GPU | Vulkan? | Practical Ceiling |
|---|---|---|---|---|---|
| `r36s-hichip-128` | HiChip E3100 (`mipsel`, 1× 74Kc @ 900 MHz) | 128 MB | None (`/dev/fb0`) | **No** (no GPU) | 8/16-bit, **PS1 (selected)**, **J2ME (MIPS32 JIT)** |
| `r36s-a33-512` | Allwinner A33 (`armv7hf`, 4× A7 @ 1.2 GHz) | 512 MB | Mali-400 MP2 | **No** (Utgard = GLES 2.0 only) | 8/16-bit, **PS1**, **J2ME (ARMv7+NEON)**, light N64/DC |
| `r36s-rk3326-1024` | Rockchip RK3326 (`aarch64`, 4× A35 @ 1.3–1.5 GHz) | 1 GB | Mali-G31 MP2 | **Experimental** (kernel 5.10 + `libmali g29p1` or Mesa `panvk`) | **PS1**, **N64**, **Dreamcast**, **PSP (1×)**, **NDS**, **J2ME (ARM64 JIT)** |
| `future-rk3566-1024` | Rockchip RK3566 (`aarch64`, 4× A55 @ 1.8 GHz) | 1–2 GB | Mali-G52 MP2 | **Yes** (Panfrost / Vulkan 1.x) | Full PSP (1–2×), Dreamcast, N64, light Saturn, **J2ME (ARM64 JIT)** |

## Vulkan on RK3326 — Real Measured Evidence (`zenmode-adri/Zenith` v0.3.0)
Upstream **[Zenith (`zenmode-adri/Zenith`)](https://github.com/zenmode-adri/Zenith)** (an RK3326 fork of AURKNIX/ROCKNIX, Linux 6.12) **measured real Vulkan gains on an actual R36S** (640×480, 1× res, no frameskip, factory governors, R36S with fan):

| PSP Game | OpenGL (Arm) | Vulkan (Arm 1.3) | PanVK (Mesa 26.0.4) | Stalls ≥45 ms/min (GL / VK Arm / PanVK) |
|---|---|---|---|---|
| God of War: Chains of Olympus | 18.2 fps | **27.5 fps (+51%)** | **27.8 fps (+53%)** | 1089 / 75 / 42 |
| God of War: Ghost of Sparta | 25.8 fps | **30.3 fps (+17%)** | **30.3 fps (+17%)** | 179 / 23 / 33 |
| F1 2009 | 29.7 fps | 36.7 fps (+24%) | **39.5 fps (+33%)** | 15 / 6 / 3 |
| Tekken: Dark Resurrection (60) | 55.3 fps | **59.7 fps (+8%)** | **59.7 fps (+8%)** | 9 / 3 / 2 |
| FlatOut: Head On | 28.1 fps | **29.2 fps (+4%)** | 28.9 fps (+3%) | 63 / 27 / 26 |

*Credit: all measurements above are from [`zenmode-adri/Zenith/docs/PERFORMANCE.md`](https://github.com/zenmode-adri/Zenith/blob/main/docs/PERFORMANCE.md) (not measured on our PC).*

- **Legacy kernel 4.4 images** (stock ArkOS / older clones): **no Vulkan**.
- **Kernel 5.10 + `libmali g29p1` or Linux 6.12 (Zenith / ROCKNIX forks):** **Arm Vulkan 1.3** and patched **PanVK (Mesa 26.0.4)** both deliver massive PSP & stall reductions on Mali-G31 MP2. Patched **Panfrost** is also **+39%** faster than stock Panfrost.
- **Note:** **N64** stays mostly CPU-bound (use `Rice` over `GLideN64`), **Allwinner A33 (`Mali-400`)** has **no hardware Vulkan**, and **HiChip E3100** has **no GPU**.

## Why Zenith Boots in ~13 s (and How Arcadia Uses the Same Tricks)
From `zenmode-adri/Zenith` (measured on R36 Ultra vs AURKNIX base):

| Metric | AURKNIX / ES | Zenith (`zfront`) | Gain |
|---|---|---|---|
| Power-on to menu | 33 s | **12.8–13.4 s** | **-60%** |
| Large library first screen | 4.1 s | **1.0 s** | **-75%** |
| Game launch (ES) | 6.29 s | **3.85 s** | **-39%** |
| Suspend / Resume | 3.5 s / 8 s | **2.3 s / 4.3 s** | **-34% / -46%** |
| First button press after idle | 225–245 ms | **11 ms** | **-95%** |
| Frontend RAM (menu / in-game) | 143 MB / 90–100 MB | **36 MB / 10–11 MB** | **+32–48 MB free for games** |

Key engineering wins we **adopt or recommend** in Project Arcadia:
1. **Pure-C lightweight frontend (`arcadia-home`, 464 KB binary)** — skips EmulationStation's Qt/XML/asset bloat just like `zfront`!
2. **Parallel boot services** — start GPU/DRM, input, and frontend concurrently rather than serially.
3. **Direct PipeWire for SDL audio (`SDL_AUDIODRIVER=pipewire`)** — Zenith measured SDL audio daemon CPU dropping from **19–42%** to **1–4%** of one core!
4. **Per-system CPU/GPU/DMC governor + 786 MHz RAM step** (where supported by DTB) via `arcadia-perf-tune.sh game`.
5. **LZ4 ZRAM (50% of RAM)** — `512 MB` on RK3326, `256 MB` on A33, `vm.swappiness=100`, `vm.page-cluster=0`.
6. **Honest compiler study (`COMPILER-STUDY.md`):** Changing GCC flags on assembly-dynarec cores (`gpsp`, `pcsx_rearmed`) is mostly noise (`±1%`), while **`-O3 -flto` helps `gambatte` (-9% CPU)** and **PGO helps `snes9x` (-4%)**. Keep `-O3` (never `-O2`) on `gpsp`!
7. **PPSSPP best practices:** Keep shader cache enabled, disable legacy `FrameSkip` stutter bug, use **Vulkan backend** on Zenith/k5.10+ RK3326 images, and `1×` native resolution for heavy games.

## Why We Did Not Fake VM FPS Benchmarks
QEMU on an x86_64 PC does **not** emulate a Mali-G31 MP2, Mali-400 MP2, DDR3L bus timings, or RK3326/A33 thermal throttling. Any FPS or frame-time number measured inside QEMU would be misleading. Real frame-time comparisons against ArkOS/dArkOS must be captured on physical RK3326 / A33 hardware (e.g. RetroArch frame-time graph + `arcadia-perf-tune.sh status`).

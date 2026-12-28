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

## Vulkan on RK3326 (Honest Status)
- **Legacy kernel 4.4 images** (stock ArkOS / older clones): **no Vulkan** — locked to older proprietary GLES blobs.
- **Upgraded kernel 5.10 + `libmali g29p1` forks** (recent ArkOS4Clone / dArkOS community experiments): exposes **Vulkan 1.3**, which helps **PPSSPP** and **Flycast** lower CPU driver overhead on some titles.
- **Mainline Linux 7.2 (`nzeus-deck v1.0-beta.5-rk3326`)**: uses open-source **Panfrost** (`Mali-G31` Bifrost), where Mesa's **PanVK** Vulkan driver is evolving but still trails mature GLES/native paths on heavy emulators.
- **Important:** Vulkan does **not** magically double Mali-G31 fillrate or Cortex-A35 single-core speed. **N64** is still mostly CPU-bound (use `Rice` over `GLideN64`), and **PSP** still needs `1×` native resolution for heavy games.

## What Actually Improves Frame-Time Over Stock ArkOS / dArkOS Defaults
1. **Per-system CPU/DMC/GPU governor (`arcadia-perf-tune.sh game`)** — locks `performance` only for heavy cores (N64/PSP/DC/J2ME) to eliminate clock ramp-up micro-stutters; restores `ondemand` in HOME/2D to save battery.
2. **LZ4 ZRAM (50% of RAM)** — `512 MB` on RK3326, `256 MB` on A33, `vm.swappiness=100`, `vm.page-cluster=0` (single-page zero-readahead swap). Lowest CPU cost vs `zstd`/`lzo`.
3. **CPU-targeted cross-builds** — Arcadia binaries are compiled specifically with `-mcpu=cortex_a35` (RK3326), `-mcpu=cortex_a7 -mfpu=neon-vfpv4` (A33), and `-mcpu=mips32r2` (HiChip).
4. **Native JIT J2ME (`nano_j2me`)** — ARM64 JIT on RK3326 and MIPS32 JIT on HiChip instead of a slow interpreter.
5. **Recommended Emulator Settings (RK3326):**
   - **RetroArch:** `Vsync = ON`, `Hard GPU Sync = OFF`, `Run-Ahead = OFF`, `Audio Resampler = Nearest/Fast SINC`, `Audio Latency = 64–96 ms`.
   - **PSP:** Standalone **PPSSPP**, `1×` resolution, `Auto Frameskip = 1`, `Hardware Transform + Software Skinning + Lazy Texture Caching = ON`, `Disable Culling = ON`.
   - **N64:** Standalone **Mupen64Plus** with **`Rice`** video plugin (`GLideN64` only for broken titles).
   - **Dreamcast:** **Flycast**, native resolution, Vulkan backend only when on kernel 5.10 + `libmali g29p1` (otherwise GLES).

## Why We Did Not Fake VM FPS Benchmarks
QEMU on an x86_64 PC does **not** emulate a Mali-G31 MP2, Mali-400 MP2, DDR3L bus timings, or RK3326/A33 thermal throttling. Any FPS or frame-time number measured inside QEMU would be misleading. Real frame-time comparisons against ArkOS/dArkOS must be captured on physical RK3326 / A33 hardware (e.g. RetroArch frame-time graph + `arcadia-perf-tune.sh status`).

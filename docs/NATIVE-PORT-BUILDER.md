# Native Port / N64 ROM Builder Architecture (HiChip E3100)

Project Arcadia **never** bundles or distributes copyrighted ROMs, textures, audio, or prebuilt commercial game binaries. Instead, the **N64 LAB** tab in **Project Arcadia Manager (`v2.1.7.9`)** implements a **toggle-free 3-step client-side workflow** where the user supplies their own legally dumped ROM on Windows:
1. **Pick Local N64 ROM** (`.z64` / `.v64` / `.n64` / `.zip`, normalized & SHA-1/256 verified offline)
2. **Prepare + Cover** (automatically locks **maximum E3100 optimizations**, writes `.z64` + `arcadia-n64-profile.ini` + `build-e3100-sm64.sh` for SM64 US, and fetches `200×200` box art)
3. **Sync to SD Card** (copies cover to `covers\n64\` and prepared files to `roms\n64-lab\<slug>\`)

## What Is Live Today (`v2.1.7.9`)
- **Local ROM Inspector & Byte-Order Normalizer:** Opens `.z64`, `.v64`, `.n64`, or `.zip` locally (zero upload), converts byte order to canonical big-endian `.z64`, parses header title / game code / region / revision / CRC1-CRC2, and computes SHA-1 & SHA-256.
- **Verified Profile Check:** Matches `Super Mario 64 (USA)` (SHA-1 `9bef1128717f958171a4afac3ed78ee2bb4e86ce`) and reports any other ROM honestly as awaiting a per-game `N64Recomp` / decomp config.
- **Locked Maximum E3100 Optimizations (no user toggles):**
  - 3D internal resolution: **`320×240` RGB565 default** (`4.0×` fewer pixels, exact `2×` integer upscale to `640×480`), **toggleable on the fly** to **`240×180`** (`7.1×` fewer pixels)
  - **Split-Layer Text Rendering:** 3D world rendered low-res & upscaled; 2D HUD/dialogue drawn **directly at native `640×480`** with a **bold 1 px-outlined bitmap font** swap (faster and sharper than an extra non-integer `480×360 → 640×480` scaling pass)
  - PC-side **dual-resolution texture packing**: pre-shrinks **both** half-scale (`32×32`, for `320×240`) and quarter-scale (`16×16`, for `240×180`) RGB565 textures so switching resolution live requires zero reload or runtime decompression
  - Draw-only visual far-clip plane: **`50%`** (never skips collision/physics/triggers!)
  - Forced low-poly LOD meshes, disabled shadows/AA/bilinear/fog/perspective divide
  - Downscaled FMVs (`320×240` `15 fps`) + unused language/audio stripping
  - Pre-resampled mono audio: **`11 kHz` mono**
  - **Fixed-Timestep Auto-Frameskip (`auto:2`)** + **dynamic `24 FPS` cap** (default `24`, runtime-adjustable across `15 / 20 / 24 / 30 FPS`): decouples real-time game logic & audio ring buffer from rasterization so skipped frames never cause slow-motion or crackling audio.
- **Live RAM / Pixel Budget Estimator:** Checks estimated memory against the HiChip E3100's ~`68 MB` free RAM ceiling (and flags ROMs > `16 MB` for SD streaming).
- **Exports:** Normalized `<slug>.z64`, `arcadia-n64-profile.ini`, `build-e3100-sm64.sh` (for SM64 US), and **200×200 PNG box art** fetched from Libretro Thumbnails.

## Roadmap to Runnable `.arc` Output
1. **Phase 1 — `gfx_sw_fbdev.c` software Fast3D backend + `n64_watchdog.c` launcher:**
   - **Done (core rasterizer, unit-tested & cross-compiled):** Pure-C99 [`src/n64-lab/gfx_sw_fbdev.c`](../src/n64-lab/gfx_sw_fbdev.c) (`902.3 KB` context + `64.1 KB` aligned zero-malloc vertex arena, zero deps, `-std=c99 -Wall -Wextra -Werror -O3` clean on `mipsel-linux-musl`, `arm-linux-musleabihf`, and `aarch64-linux-musl`). Implements `320×240` default (`2×` fast upscale) + live toggle to `240×180`, dual-res texture pair selection, **default low-poly micro-tri culling (`min_tri_area=6` / `4`)**, **32-bit incremental span stepping + L1 `__builtin_prefetch`** (host benchmark dropped from `0.105` → **`0.052 ms/f`**, **`2.0×` faster**), state-change tracking cache, `AUDIO_OFF` / `8 kHz` / `11 kHz` mode switch, draw-only far-clip (`50%`), direct split-layer bold 1 px-outlined `640×480` bitmap text, dynamic `24 FPS` cap (`10–60` FPS adjustable) auto-frameskip (`max_skip=2`), and `/dev/fb0` output. Verified by [`src/n64-lab/test_gfx_sw.c`](../src/n64-lab/test_gfx_sw.c) in CI.
   - **Done (Fast3D adapter, unit-tested & cross-compiled):** [`src/n64-lab/gfx_sw_api.c`](../src/n64-lab/gfx_sw_api.c) implements `Emill/n64-fast3d-engine`'s exact `GfxRenderingAPI` + `GfxWindowManagerAPI` and `buf_vbo` stride layout (verified against upstream `gfx_rendering_api.h`, `gfx_window_manager_api.h`, and `gfx_opengl.c`). Pre-shrinks uploaded RGBA32 textures once into dual-res `32×32` + `16×16` RGB565 slots, skips fog/AA/linear filtering, disables double-culling (upstream `gfx_pc.c` already handles `G_CULL_FRONT/BACK`), honors `ARCADIA_N64_AUDIO_OFF`, and passes [`src/n64-lab/test_gfx_sw_api.c`](../src/n64-lab/test_gfx_sw_api.c) in CI.
   - **Done (N64-only `SELECT+START` watchdog):** [`src/n64-lab/n64_watchdog.c`](../src/n64-lab/n64_watchdog.c) — strictly for N64 sessions (leaves `arcadia-home` and other consoles untouched). Frees `arcadia-home`'s entire RSS while N64 runs, optionally drops Linux caches (`drop_caches=3`) and pauses/restores USB MTP, supports `--audio-off`, debounces `SELECT+START` (`120 ms` hold → `SIGTERM` `1.5s` grace → `SIGKILL`), and `execv()`s `arcadia-home` back on exit.
   - **Recommended E3100 MIPS 74Kc GCC flags:** `-O3 -march=74kc -mdspr2 -mno-check-zero-division -ffast-math -flto` (fallback `-march=mips32r2 -mtune=74kc` if toolchain lacks DSPR2).
   - **Pending:** Compile `gfx_sw_api.c` + `gfx_sw_fbdev.c` directly inside a local `sm64-port` checkout (with user's local ROM), wire ALSA + `/dev/input/event*` controller hooks, and benchmark on real E3100 hardware.
2. **Phase 2 — Automated one-click SM64 build in Manager** (only after Phase 1 proves playable FPS/RAM on real hardware).
3. **Phase 3 — `N64Recomp` + per-game symbol/overlay configs** linked against the same `gfx_sw_fbdev.c` backend (instead of RT64 GPU).

## Techniques Adopted & Expected Gain on E3100
| Technique | Source | Real Gain on E3100 |
|---|---|---|
| **32-bit incremental edge/Z/UV stepping** | `gfx_sw_fbdev.c` | **Measured `1.64×` faster** on host PC (`0.105` → `0.064 ms/f`); even bigger win on 32-bit MIPS32 (removes 64-bit multiplies from pixel loop) |
| **L1 texel/row `__builtin_prefetch`** | MIPS 74Kc optimization | Reduces L1 cache-miss stalls during texture sampling & `2×` upscale |
| **Cached zero-malloc vertex arena (`64 B` aligned)** | Low-end `sm64-port` (PSP/3DS) | Zero per-frame heap alloc/fragmentation, better L1 locality |
| **State-change tracking cache** | Low-end `sm64-port` forks | Skips redundant texture/cull state updates between triangles |
| **N64-only `n64_watchdog` + `drop_caches` + pause MTP** | Project Arcadia | Reclaims `arcadia-home`'s full RSS + page caches for N64 without touching other consoles or losing `SELECT+START` |
| **Async / approximate / `AUDIO_OFF` toggle** | `DaedalusX64` (PSP) & 3DS ports | Reclaims RSP audio CPU slice on heaviest scenes (`~10–25%` headroom) |
| **Static recomp / decomp (`sm64-port`, `N64Recomp`)** | Community N64 ports | Removes CPU emulator/interpreter decode overhead completely (biggest single jump vs emulation) |
| **MIPS 74Kc `-march=74kc -mdspr2`** | Hardware-specific GCC | Unlocks packed 16-bit SIMD + dual-issue scheduling (pending `cat /proc/cpuinfo` check on real E3100) |

> **Note:** On **Rockchip RK3326** (`1 GB`, ARM64) use `cores-v1` directly from the Manager **STORE**. On **Allwinner A33** (`512 MB`, Mali-400 GPU) use **`cores-v1`** + **`cores-armhf-extra-v1`** (`ParaLLEl N64`, `Flycast`, `PPSSPP Xtreme` — experimental GLES2, awaiting physical A33 test).

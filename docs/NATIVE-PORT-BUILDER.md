# Native Port / N64 ROM Builder Architecture (HiChip E3100)

Project Arcadia **never** bundles or distributes copyrighted ROMs, textures, audio, or prebuilt commercial game binaries. Instead, the **N64 LAB** tab in **Project Arcadia Manager (`v2.1.7.8`)** implements a **toggle-free 3-step client-side workflow** where the user supplies their own legally dumped ROM on Windows:
1. **Pick Local N64 ROM** (`.z64` / `.v64` / `.n64` / `.zip`, normalized & SHA-1/256 verified offline)
2. **Prepare + Cover** (automatically locks **maximum E3100 optimizations**, writes `.z64` + `arcadia-n64-profile.ini` + `build-e3100-sm64.sh` for SM64 US, and fetches `200×200` box art)
3. **Sync to SD Card** (copies cover to `covers\n64\` and prepared files to `roms\n64-lab\<slug>\`)

## What Is Live Today (`v2.1.7.8`)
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
1. **Phase 1 — `gfx_sw_fbdev.c` software Fast3D backend:**
   - **Done (core rasterizer, unit-tested & cross-compiled):** Pure-C99 [`src/n64-lab/gfx_sw_fbdev.c`](../src/n64-lab/gfx_sw_fbdev.c) (`771 KB` context, zero deps, `-std=c99 -Wall -Wextra -Werror -O3` clean on `mipsel-linux-musl`, `arm-linux-musleabihf`, and `aarch64-linux-musl`). Implements `320×240` default (`2×` fast upscale) + live toggle to `240×180`, dual-res texture pair selection, affine RGB565 triangle rasterization, 16-bit Z-buffer, draw-only far-clip (`50%`), direct split-layer bold 1 px-outlined `640×480` bitmap text, dynamic `24 FPS` cap (`10–60` FPS adjustable) auto-frameskip (`max_skip=2`), and `/dev/fb0` output. Verified by [`src/n64-lab/test_gfx_sw.c`](../src/n64-lab/test_gfx_sw.c) in CI.
   - **Pending:** Wire `gfx_sw_fbdev.c` into `Emill/n64-fast3d-engine` + `sm64-port` (`wm_api` / `audio_api` / `controller_api`), then build & benchmark **Super Mario 64 (US)** on real E3100 hardware.
2. **Phase 2 — Automated one-click SM64 build in Manager** (only after Phase 1 proves playable FPS/RAM on real hardware).
3. **Phase 3 — `N64Recomp` + per-game symbol/overlay configs** linked against the same `gfx_sw_fbdev.c` backend (instead of RT64 GPU).

> **Note:** On **Rockchip RK3326** (`1 GB`, ARM64) and **Allwinner A33** (`512 MB`, Mali-400 GPU), use the standard N64 cores directly from the Manager **STORE** (`cores-v1`) / host RetroArch instead.

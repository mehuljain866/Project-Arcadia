# Native Port / N64 ROM Builder Architecture (HiChip E3100)

Project Arcadia **never** bundles or distributes copyrighted ROMs, textures, audio, or prebuilt commercial game binaries. Instead, the **N64 LAB** tab in **Project Arcadia Manager (`v2.1.7.5`)** implements a **client-side local workflow** where the user supplies their own legally dumped ROM on Windows.

## What Is Live Today (`v2.1.7.5`)
- **Local ROM Inspector & Byte-Order Normalizer:** Opens `.z64`, `.v64`, `.n64`, or `.zip` locally (zero upload), converts byte order to canonical big-endian `.z64`, parses header title / game code / region / revision / CRC1-CRC2, and computes SHA-1 & SHA-256.
- **Verified Profile Check:** Matches `Super Mario 64 (USA)` (SHA-1 `9bef1128717f958171a4afac3ed78ee2bb4e86ce`) and reports any other ROM honestly as awaiting a per-game `N64Recomp` / decomp config.
- **E3100 Optimization Presets (`Quality` / `Balanced` / `Max Speed`):**
  - 3D internal resolution (`320×240`, `240×180`, `160×120` RGB565)
  - **Split-Layer Text Rendering:** 3D world rendered low-res & integer 2× upscaled; 2D HUD/dialogue drawn **directly at native `640×480`** with an optional **bold 1 px-outlined bitmap font** swap so text stays sharp instead of turning unreadable.
  - PC-side texture shrinking (`Full` / `Half 32×32` / `Quarter 16×16` RGB565 — zero runtime decompression!)
  - Draw-only visual far-clip plane (`100%` / `75%` / `50%` — never skips collision/physics/triggers!)
  - Forced low-poly LOD meshes, disabled shadows/AA/bilinear/fog/perspective divide
  - Downscaled FMVs (`320×240` `15 fps`) + unused language/audio stripping
  - Pre-resampled mono audio (`22 kHz` / `16 kHz` / `11 kHz` / `Mute`)
  - **Fixed-Timestep Auto-Frameskip:** decouples real-time game logic & audio ring buffer (`~60–100 ms`) from rasterization (`auto:1`, `auto:2`, `fixed:1`, `off`) so skipped frames never cause slow-motion or crackling audio.
- **Live RAM / Pixel Budget Estimator:** Checks estimated memory against the HiChip E3100's ~`68 MB` free RAM ceiling (and flags ROMs > `16 MB` for SD streaming).
- **Exports:** Normalized `<slug>.z64`, `arcadia-n64-profile.ini`, `build-e3100-sm64.sh` (for SM64 US), and **200×200 PNG box art** fetched from Libretro Thumbnails.

## Roadmap to Runnable `.arc` Output
1. **Phase 1 — `gfx_sw_fbdev.c` software Fast3D backend** (on top of `Emill/n64-fast3d-engine` + `sm64-port` `wm_api` / `audio_api` / `controller_api`):
   - Low-res `320×240` / `240×180` affine RGB565 rasterizer + 16-bit Z-buffer + nearest-neighbor sampling.
   - Native `640×480` ortho/HUD text pass on `/dev/fb0`.
   - Build & benchmark **Super Mario 64 (US)** on real E3100 hardware.
2. **Phase 2 — Automated one-click SM64 build in Manager** (only after Phase 1 proves playable FPS/RAM on real hardware).
3. **Phase 3 — `N64Recomp` + per-game symbol/overlay configs** linked against the same `gfx_sw_fbdev.c` backend (instead of RT64 GPU).

> **Note:** On **Rockchip RK3326** (`1 GB`, ARM64) and **Allwinner A33** (`512 MB`, Mali-400 GPU), use the standard N64 cores directly from the Manager **STORE** (`cores-v1`) / host RetroArch instead.

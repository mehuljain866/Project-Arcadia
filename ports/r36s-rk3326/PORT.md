# Port: R36S / R36H (Rockchip RK3326, ARM64)

| Field | Value |
|---|---|
| Models / Boards | Genuine **R36S** (`R36S-V12`, 2023-08-18), **R36H** (horizontal shell), late **Panels 0–5** |
| SoC | Rockchip **RK3326**: 4× ARM Cortex-A35 (`aarch64`, 1.3–1.5 GHz) |
| GPU | Mali-G31 MP2 (Panfrost on mainline Linux 7.2) |
| PMIC / Audio | Rockchip **RK817** (`rk817-battery`, `rk817-charger`, `rk817-codec`, mixer `Playback`) |
| RAM | 1 GB DDR3L (`2× Samsung K4B4G1646E` or equivalent) |
| Screen | 3.5" 640×480 IPS, 4-lane MIPI DSI (NV3051D family; DTB varies by Panel 0–5) |
| Controls | 19 GPIO buttons, **independent** dual analog sticks via SARADC ch 0–3 (`EV_ABS`), standard L/R polarity |
| Base OS | **[`zenmode-adri/Zenith` v0.3.0](https://github.com/zenmode-adri/Zenith)** (Linux 6.12, ~13 s boot, Arm Vulkan 1.3 + PanVK) **or** [`nzeus-deck` `v1.0-beta.5-rk3326`](https://github.com/nzeuslab/nzeus-deck/releases/tag/v1.0-beta.5-rk3326) (Linux 7.2 + Debian 12 `arm64`) **or** ArkOS / dArkOS / ROCKNIX |
| J2ME Core | `nano_j2me_libretro.so` (`aarch64` with **native ARM64 JIT** `nj_jit_arm64.c`) |
| Status | **PC cross-compiled (`aarch64`) — awaiting physical RK3326 hardware test** |

## Most Popular RK3326 Display Panel Variants

Always **back up the original SD card's boot `.dtb` file** before flashing any custom OS.
All panels are 640×480 4:3 IPS, but the MIPI-DSI init sequence differs:

- **Panel 0** — Original 2023 R36S (`rk3326-r35s-linux.dtb`)
- **Panel 1 / 2 / 3** — Early 2024 revisions
- **Panel 4** — Most popular late-2024 to 2026 revision (`Screen V4`, ROCKNIX `mipi-panel.dtbo.r36s-panel4`)
- **Panel 5** — Late 2025–2026 revision
- **R36H** — Same RK3326 + RK817 core as R36S in horizontal layout (uses matching R36H DTB in ArkOS/ROCKNIX)

## About `nano_j2me` & Rockchip Support

`lucinhu/nano_j2me` is a portable C99 J2ME runtime/libretro core (not a full OS image). It **natively supports `linux-aarch64` with an ARM64 JIT compiler (`nj_jit_arm64.c`)**, which runs directly at full speed on RK3326 handhelds (both inside RetroArch on ArkOS/ROCKNIX/dArkOS and inside Arcadia OS).

## Installing Arcadia OS Overlay on RK3326

This overlay **never touches your bootloader, kernel, or `.dtb` files** — so you cannot black-screen your panel:

1. **Recommended OS base (NZEUS Deck RK3326):**
   Download `NZEUS-Deck-v1.0-beta.5-rk3326-R36S-RK3326.zip` from
   [`nzeuslab/nzeus-deck` releases](https://github.com/nzeuslab/nzeus-deck/releases/tag/v1.0-beta.5-rk3326)
   and install it to a spare microSD card (16 GB+) using its `install-new-card.bat` (it reads your stock card's boot files safely without modifying it).
2. **Apply the Arcadia OS overlay:**
   Copy `ports/r36s-rk3326/` onto the card and run:
   ```sh
   sudo sh install-overlay.sh
   ```
   This installs:
   - `/etc/arcadia/console.conf` (RK3326 profile: `swap_lr_music=0`, `shared_sticks=0`)
   - `/usr/local/bin/arcadia-home` (`aarch64`)
   - `/usr/local/bin/arcadia-j2me` (`aarch64`)
   - `nano_j2me_libretro.so` (`aarch64` with ARM64 JIT) into RetroArch/NZEUS cores directories
   - Native `aarch64` Arcadia games into `/sdcard/nzeus/games/roms/native/` (if present)
3. **On ArkOS / dArkOS / ROCKNIX (J2ME-only quick install):**
   Copy `bin/nano_j2me_libretro.so` into your RetroArch `cores/` directory (`~/.config/retroarch/cores/` or `/roms/cores/`), load a `.jar` / `.jad`, and pick **Mobile - J2ME (nano_j2me)**.

## Honest Caveats (from `nzeus-deck v1.0-beta.5-rk3326`)
- Tested by upstream NZEUS Deck on `R36S-V12` (2023-08-18); other RK3326 panel batches need their matching stock `.dtb`.
- Upstream HiChip MIPS emulators (`nzeus-emulators`) are MIPS-only; on RK3326, `arcadia-home` falls back to `/usr/bin/retroarch -L <core> <rom>` automatically.
- Physical testing of Arcadia OS's `aarch64` frontend binary on an RK3326 unit is still pending.

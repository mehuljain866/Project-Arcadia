# Allwinner A33 (`GA36-MB`) — Compatibility & Hardware Notes

## Verified Hardware Specs (Common `GA36-MB V1.0 / V1.2` Clones)
- **CPU:** Allwinner A33 (`sun8i-a33`), 4× ARM Cortex-A7 (`armv7hf` hard-float + NEON) @ ~1.2 GHz
- **GPU:** Mali-400 MP2 (OpenGL ES 2.0 / Lima — **no hardware Vulkan**)
- **RAM:** 512 MB DDR3 (some listings incorrectly print 1 GB)
- **Display:** 3.5" 640×480 IPS MIPI-DSI (`JD9366` / `NV3051D` family)
- **PMIC / Battery:** X-Powers **AXP223** (`axp20x-battery` / `axp20x-usb`)

## Included Binaries (`ports/r36s-a33/bin/`)
| File | Role |
|---|---|
| `arcadia-home` | Pure-C 640×480 `/dev/fb0` frontend (RTC auto-clock, anti-freak-out battery damper, `2×FN` Wireless/BT shortcut, multi-player video fallback) |
| `nano_j2me_libretro.so` | Full CLDC 1.1 / MIDP 2.0 / M3G / Nokia J2ME core (`armv7hf` + NEON) |
| `arcadia-screen` | USB network (`TCP :7474`) 640×480 secondary wired monitor client |
| `arcadia-usbhid` | Wired USB HID controller/macro tool (requires Linux USB gadget/UDC support) |
| `arcadia-bt-pad.sh` | Bluetooth radio toggle + discoverable pairing helper (`bluez` / `rfkill`) |
| `arcadia-perf-tune.sh` | Reversible global `performance` governor + `256 MB LZ4 zram` tuner |
| `native/*.arc` | 10 pure-C `/dev/fb0` native games compiled for `armv7hf` |

## Media Playback
Unlike HiChip E3100 (which relies on `nzeus-video`), `arcadia-home` on Allwinner A33 automatically probes in order:
1. `nzeus-video` (if installed with `mplayer`)
2. **`mpv --vo=drm --ao=alsa`**
3. **`ffplay -fs -autoexit`**
4. **`mplayer -vo fbdev2 -zoom -xy 640`**

## Gallery & File Indexing Paths
`arcadia-home` now indexes:
- **Videos:** `/sdcard/videos`, `/sdcard/nzeus/videos`, `/storage/videos`, `/roms/videos`
- **Music:** `/sdcard/nzeus/games/music`, `/sdcard/music`, `/sdcard/nzeus/music`, `/storage/music`, `/roms/music`
- **Photos / Screenshots:** `/sdcard/pictures`, `/sdcard/nzeus/pictures`, `/sdcard/nzeus/screenshots`, `/storage/pictures`, `/storage/roms/media`, `/roms/screenshots`, `/home/ark/Pictures`

## USB Drivers, Secondary Wired Monitor & Bluetooth/Wi-Fi
- **Secondary Monitor (`PC 2nd Screen`):** Allwinner A33 micro-USB/USB-C ports do **not** wire native HDMI/DisplayPort Alt Mode. `arcadia-screen` streams a **640×480 wired monitor over USB networking (RNDIS/ECM, port `7474`)** from Project Arcadia Manager's `SCREEN` tab.
- **Bluetooth & Wi-Fi (`2×FN`):** Press `FN` **twice** outside the Controller app to jump straight to **Settings → USB / Wireless / BT**. Works with soldered or USB OTG adapters exposed as `/sys/class/bluetooth/hci0` and `/sys/class/net/wlan0` (common chipsets: `RTL8821CU`, `RTL8723BU`, `CSR8510`, subject to kernel drivers installed by your base OS).
- **Battery Smoothing:** `arcadia-home` applies a monotonic anti-freak-out damper (`±1%` max per 3 s tick, never drops while charging, never rises while discharging, holds `99%` until `Full`).
- **RTC Auto-Clock:** If `/dev/rtc0` is present **and** holds a valid clock (year ≥ 2024 or `has_rtc=1` in `console.conf`), the status bar clock turns **ON** automatically (unless you explicitly set `show_clock=0`).

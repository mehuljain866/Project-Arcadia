#!/bin/sh
# EXPERIMENTAL Moonlight Streaming helper for HiChip E3100 (R36S V2.7 clone, mipsel, 128 MB RAM).
# Default profile: 640x360 (360p) @ 30 fps, 1000 kbps H.264.
#
# Reality check:
#   - E3100 has a single-core MIPS 74Kc @ 900 MHz, NO GPU, NO hardware H.264 decoder,
#     and NO onboard Wi-Fi (requires a USB OTG Wi-Fi dongle or USB networking).
#   - Software H.264 decode at 360p 30fps can still drop frames on single-core MIPS.
#   - For wired PC streaming, use Arcadia's built-in USB 2nd Screen (arcadia-screen TCP :7474),
#     which needs zero H.264 decoding and runs smoothly over USB-C.
#
# Override FPS/bitrate with ARCADIA_ML_FPS (default 30) and ARCADIA_ML_KBPS (default 1000).
# Usage:
#   sh arcadia-moonlight.sh status
#   sh arcadia-moonlight.sh pair <HOST_IP>
#   sh arcadia-moonlight.sh list <HOST_IP>
#   sh arcadia-moonlight.sh stream <HOST_IP> [APP_NAME]
set -eu

CMD="${1:-status}"
HOST="${2:-}"
APP="${3:-Desktop}"
FPS="${ARCADIA_ML_FPS:-30}"
KBPS="${ARCADIA_ML_KBPS:-1000}"

has_net() {
    [ -d /sys/class/net/wlan0 ] || [ -d /sys/class/net/wlan1 ] || [ -d /sys/class/net/usb0 ]
}
find_ml() {
    if command -v moonlight >/dev/null 2>&1; then echo "moonlight"
    elif command -v moonlight-embedded >/dev/null 2>&1; then echo "moonlight-embedded"
    else echo ""
    fi
}

ML_BIN="$(find_ml)"

case "$CMD" in
    status)
        echo "net=$(has_net && echo 1 || echo 0)"
        echo "moonlight=${ML_BIN:-missing}"
        echo "decoder=software-cpu-only (no GPU/VPU on HiChip E3100)"
        echo "profile=640x360@${FPS} ${KBPS}kbps h264 (experimental)"
        echo "recommended_wired=arcadia-screen (TCP :7474 via Project Arcadia Manager)"
        ;;
    pair)
        [ -n "$HOST" ] || { echo "Usage: $0 pair <HOST_IP>" >&2; exit 2; }
        [ -n "$ML_BIN" ] || { echo "moonlight-embedded is not installed on Debian 12 mipsel. Use wired USB 2nd Screen (arcadia-screen :7474) instead." >&2; exit 1; }
        exec "$ML_BIN" pair "$HOST"
        ;;
    list)
        [ -n "$HOST" ] || { echo "Usage: $0 list <HOST_IP>" >&2; exit 2; }
        [ -n "$ML_BIN" ] || { echo "moonlight-embedded is not installed." >&2; exit 1; }
        exec "$ML_BIN" list "$HOST"
        ;;
    stream)
        [ -n "$HOST" ] || { echo "Usage: $0 stream <HOST_IP> [APP_NAME]" >&2; exit 2; }
        [ -n "$ML_BIN" ] || { echo "moonlight-embedded is not installed on Debian 12 mipsel. Use wired USB 2nd Screen (arcadia-screen :7474) instead." >&2; exit 1; }
        has_net || echo "WARN: No wlan0/wlan1/usb0 network interface found." >&2
        echo "WARN: Experimental 360p@${FPS} (${KBPS}kbps) software H.264 on single-core MIPS." >&2
        exec "$ML_BIN" stream -width 640 -height 360 -fps "$FPS" -bitrate "$KBPS" -codec h264 -app "$APP" "$HOST"
        ;;
    *)
        echo "Usage: $0 {status|pair|list|stream} [HOST_IP] [APP_NAME]" >&2
        exit 2
        ;;
esac

#!/bin/sh
# Project Arcadia Moonlight Streaming helper (Rockchip RK3326, aarch64, 640x480).
# Uses Rockchip VPU hardware H.264 decode (-platform rk) when supported by your base OS
# build of moonlight-embedded / ffmpeg-rk, falling back cleanly to SDL/software decode.
# Override FPS/bitrate with ARCADIA_ML_FPS and ARCADIA_ML_KBPS.
#
# Usage:
#   sh arcadia-moonlight.sh status
#   sh arcadia-moonlight.sh pair <HOST_IP>
#   sh arcadia-moonlight.sh list <HOST_IP>
#   sh arcadia-moonlight.sh stream <HOST_IP> [APP_NAME]
set -eu

CMD="${1:-status}"
HOST="${2:-}"
APP="${3:-Desktop}"
FPS="${ARCADIA_ML_FPS:-60}"
KBPS="${ARCADIA_ML_KBPS:-4000}"

has_wifi() { [ -d /sys/class/net/wlan0 ] || [ -d /sys/class/net/wlan1 ]; }
find_ml() {
    if command -v moonlight >/dev/null 2>&1; then echo "moonlight"
    elif command -v moonlight-embedded >/dev/null 2>&1; then echo "moonlight-embedded"
    elif command -v moonlight-qt >/dev/null 2>&1; then echo "moonlight-qt"
    else echo ""
    fi
}
has_rk_vpu() { [ -e /dev/mpp_service ] || [ -e /dev/vpu_service ] || [ -e /dev/video0 ]; }

ML_BIN="$(find_ml)"

case "$CMD" in
    status)
        echo "wifi=$(has_wifi && echo 1 || echo 0)"
        echo "moonlight=${ML_BIN:-missing}"
        echo "rkvpu=$(has_rk_vpu && echo 1 || echo 0)"
        echo "profile=640x480@${FPS} ${KBPS}kbps h264"
        ;;
    pair)
        [ -n "$HOST" ] || { echo "Usage: $0 pair <HOST_IP>" >&2; exit 2; }
        [ -n "$ML_BIN" ] || { echo "Moonlight is not installed. Install moonlight-embedded or PortMaster Moonlight on your base OS first." >&2; exit 1; }
        exec "$ML_BIN" pair "$HOST"
        ;;
    list)
        [ -n "$HOST" ] || { echo "Usage: $0 list <HOST_IP>" >&2; exit 2; }
        [ -n "$ML_BIN" ] || { echo "Moonlight is not installed." >&2; exit 1; }
        exec "$ML_BIN" list "$HOST"
        ;;
    stream)
        [ -n "$HOST" ] || { echo "Usage: $0 stream <HOST_IP> [APP_NAME]" >&2; exit 2; }
        [ -n "$ML_BIN" ] || { echo "Moonlight is not installed. Install moonlight-embedded or PortMaster Moonlight on your base OS first." >&2; exit 1; }
        has_wifi || echo "WARN: No wlan0/wlan1 detected (proceeding in case USB networking is active)." >&2
        if [ "$ML_BIN" = "moonlight-qt" ]; then
            exec "$ML_BIN" stream "$HOST" "$APP" --resolution 640x480 --fps "$FPS" --bitrate "$KBPS" --video-codec H.264 --video-decoder hardware
        fi
        if has_rk_vpu; then
            "$ML_BIN" stream -platform rk -width 640 -height 480 -fps "$FPS" -bitrate "$KBPS" -codec h264 -app "$APP" "$HOST" && exit 0
        fi
        exec "$ML_BIN" stream -width 640 -height 480 -fps "$FPS" -bitrate "$KBPS" -codec h264 -app "$APP" "$HOST"
        ;;
    *)
        echo "Usage: $0 {status|pair|list|stream} [HOST_IP] [APP_NAME]" >&2
        exit 2
        ;;
esac

#!/bin/sh
# Portable USB-C MTP file transfer helper (uses umtprd if present on host OS)
# Usage: arcadia-usbmtp.sh on|off|status
set -u

PIDF=/run/arcadia-umtprd.pid

start_mtp() {
    if ! command -v umtprd >/dev/null 2>&1; then
        echo "ERROR: umtprd not installed on this base OS (USB networking / SD reader still work)."
        return 1
    fi
    if [ -f "$PIDF" ] && kill -0 "$(cat "$PIDF" 2>/dev/null)" 2>/dev/null; then
        echo "MTP_ON"
        return 0
    fi
    umtprd >/tmp/arcadia-mtp.log 2>&1 &
    echo "$!" > "$PIDF"
    echo "MTP_ON"
}

stop_mtp() {
    if [ -f "$PIDF" ]; then
        pid="$(cat "$PIDF" 2>/dev/null || true)"
        [ -n "$pid" ] && kill "$pid" 2>/dev/null || true
        rm -f "$PIDF"
    fi
    echo "MTP_OFF"
}

case "${1:-status}" in
    on)  start_mtp ;;
    off) stop_mtp ;;
    status)
        if [ -f "$PIDF" ] && kill -0 "$(cat "$PIDF" 2>/dev/null)" 2>/dev/null; then echo "mtp=on"
        else echo "mtp=off has_umtprd=$(command -v umtprd >/dev/null 2>&1 && echo 1 || echo 0)"; fi
        ;;
    *) echo "Usage: $0 on|off|status"; exit 1 ;;
esac

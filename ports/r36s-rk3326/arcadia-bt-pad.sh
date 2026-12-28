#!/bin/sh
# Project Arcadia Bluetooth Controller & Wireless helper for Allwinner A33 & Rockchip RK3326.
# Works with soldered or USB OTG Bluetooth chips (e.g. RTL8821CU, RTL8723BU, CSR8510).
# Usage:
#   sh arcadia-bt-pad.sh status   # Check Wi-Fi and Bluetooth adapter presence
#   sh arcadia-bt-pad.sh toggle   # Toggle Bluetooth radio power via rfkill/bluetoothctl
#   sh arcadia-bt-pad.sh pair     # Make console discoverable/pairable as a Bluetooth controller
set -eu

CMD="${1:-status}"

has_bt() { [ -d /sys/class/bluetooth/hci0 ]; }
has_wifi() { [ -d /sys/class/net/wlan0 ] || [ -d /sys/class/net/wlan1 ]; }

case "$CMD" in
    status)
        echo "wifi=$(has_wifi && echo 1 || echo 0)"
        echo "bt=$(has_bt && echo 1 || echo 0)"
        if has_bt && command -v bluetoothctl >/dev/null 2>&1; then
            bluetoothctl show 2>/dev/null | grep -E "Powered:|Discoverable:|Name:" || true
        fi
        ;;
    toggle)
        if ! has_bt; then
            echo "No Bluetooth adapter detected (hci0 missing)." >&2
            exit 1
        fi
        if command -v rfkill >/dev/null 2>&1; then
            if rfkill list bluetooth 2>/dev/null | grep -q "Soft blocked: yes"; then
                rfkill unblock bluetooth
            else
                rfkill block bluetooth
            fi
        elif command -v bluetoothctl >/dev/null 2>&1; then
            if bluetoothctl show 2>/dev/null | grep -q "Powered: yes"; then
                bluetoothctl power off
            else
                bluetoothctl power on
            fi
        fi
        ;;
    pair)
        if ! has_bt; then
            echo "No Bluetooth adapter detected. Connect a USB BT dongle or enable onboard BT." >&2
            exit 1
        fi
        if ! command -v bluetoothctl >/dev/null 2>&1; then
            echo "bluetoothctl not installed (install bluez)." >&2
            exit 1
        fi
        command -v rfkill >/dev/null 2>&1 && rfkill unblock bluetooth 2>/dev/null || true
        printf 'power on\nagent on\ndefault-agent\ndiscoverable on\npairable on\n' | bluetoothctl >/dev/null 2>&1 || true
        echo "Bluetooth pairing active (discoverable + pairable). Pair from your PC/phone."
        ;;
    *)
        echo "Usage: $0 {status|toggle|pair}" >&2
        exit 2
        ;;
esac

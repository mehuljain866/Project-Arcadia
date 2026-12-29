#!/bin/sh
# Portable ConfigFS USB networking mode switcher (wired 640x480 arcadia-screen TCP :7474)
# Emits line-separated status matching arcadia_home.c refresh_usb_status().
# Pure POSIX shell (no head/dirname required).
# Usage: arcadia-usbmode.sh pc|host|status
set -u

CFG=/sys/kernel/config/usb_gadget
NETG=$CFG/arcadia_usbnet
PADG=$CFG/arcadia_pad
HOST_IP="10.42.0.2"

find_udc() {
    for u in /sys/class/udc/*; do
        [ -e "$u" ] || return 1
        echo "${u##*/}"
        return 0
    done
    return 1
}

ensure_configfs() {
    [ -d "$CFG" ] || mount -t configfs none /sys/kernel/config 2>/dev/null || true
    [ -d "$CFG" ] || { echo "ERROR: kernel lacks USB configfs"; return 1; }
}

net_off() {
    if [ -f "$NETG/UDC" ] && [ -n "$(cat "$NETG/UDC" 2>/dev/null)" ]; then
        echo "" > "$NETG/UDC" 2>/dev/null || true
    fi
    rm -f "$NETG/configs/c.1/rndis.usb0" "$NETG/configs/c.1/ecm.usb0" 2>/dev/null || true
    rmdir "$NETG/functions/rndis.usb0" "$NETG/functions/ecm.usb0" "$NETG/configs/c.1/strings/0x409" "$NETG/configs/c.1" "$NETG/strings/0x409" "$NETG" 2>/dev/null || true
}

net_on() {
    udc="$(find_udc || true)"
    [ -n "$udc" ] || { echo "ERROR: no USB device controller found"; return 1; }
    ensure_configfs || return 1
    # Unbind Controller/Deck gadget cleanly before taking the UDC
    if [ -f "$PADG/UDC" ] && [ -n "$(cat "$PADG/UDC" 2>/dev/null)" ]; then
        echo "" > "$PADG/UDC" 2>/dev/null || true
    fi
    net_off
    mkdir -p "$NETG/strings/0x409" "$NETG/configs/c.1/strings/0x409" || return 1
    echo 0x1D6B > "$NETG/idVendor"
    echo 0x0104 > "$NETG/idProduct"
    echo "Project Arcadia" > "$NETG/strings/0x409/manufacturer"
    echo "Arcadia USB Screen Net" > "$NETG/strings/0x409/product"
    echo "ARCADIA-NET-01" > "$NETG/strings/0x409/serialnumber"
    if mkdir -p "$NETG/functions/rndis.usb0" 2>/dev/null; then
        ln -sf "$NETG/functions/rndis.usb0" "$NETG/configs/c.1/rndis.usb0"
    elif mkdir -p "$NETG/functions/ecm.usb0" 2>/dev/null; then
        ln -sf "$NETG/functions/ecm.usb0" "$NETG/configs/c.1/ecm.usb0"
    else
        echo "ERROR: kernel lacks rndis/ecm USB gadget functions"
        net_off
        return 1
    fi
    echo "$udc" > "$NETG/UDC" || { echo "ERROR: failed to bind $udc"; net_off; return 1; }
    sleep 1
    ip addr add "$HOST_IP/24" dev usb0 2>/dev/null || ifconfig usb0 "$HOST_IP" netmask 255.255.255.0 up 2>/dev/null || true
    ip link set usb0 up 2>/dev/null || true
    echo "USB_PC_OK ip=$HOST_IP udc=$udc"
}

case "${1:-status}" in
    pc)   net_on ;;
    host) net_off; echo "USB_HOST_OK" ;;
    status)
        if [ -f "$NETG/UDC" ] && [ -n "$(cat "$NETG/UDC" 2>/dev/null)" ]; then
            echo "mode=pc"
            echo "pc=connected"
        elif [ -d /sys/class/net/usb0 ]; then
            echo "mode=pc"
            echo "pc=connected"
        else
            echo "mode=host"
        fi
        if [ -f /run/arcadia-umtprd.pid ] && kill -0 "$(cat /run/arcadia-umtprd.pid 2>/dev/null)" 2>/dev/null; then
            echo "mtp=on"
        else
            echo "mtp=off"
        fi
        ;;
    *) echo "Usage: $0 pc|host|status"; exit 2 ;;
esac

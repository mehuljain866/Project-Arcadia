#!/bin/sh
# Portable ConfigFS Xbox 360 XInput (045E:028E) + Stream Deck HID gadget controller
# Works on HiChip E3100, Allwinner A33 (GA36-MB), and Rockchip RK3326 (R36S/R36H)
# Usage: arcadia-usbpad.sh on|pad|deck|off|status
set -u

SELF_DIR="$(cd "$(dirname "$0")" && pwd)"
CFG=/sys/kernel/config/usb_gadget
STATE=/run/arcadia-pad
FFS_X=/dev/ffs-xinput
FFS_H=/dev/ffs-hid
PAD=$CFG/arcadia_pad

find_bin() {
    name="$1"
    for p in "/usr/local/bin/$name" "/usr/local/sbin/$name" "/storage/arcadia/bin/$name" "$SELF_DIR/bin/$name" "$SELF_DIR/$name"; do
        [ -x "$p" ] && { echo "$p"; return 0; }
    done
    return 1
}

find_udc() {
    ls /sys/class/udc 2>/dev/null | head -n 1
}

ensure_configfs() {
    if [ ! -d "$CFG" ]; then
        mount -t configfs none /sys/kernel/config 2>/dev/null || true
    fi
    [ -d "$CFG" ] || { echo "ERROR: kernel lacks USB configfs ($CFG)"; return 1; }
    return 0
}

pid_alive() {
    case "${1:-}" in ''|0|*[!0-9]*) return 1 ;; esac
    kill -0 "$1" 2>/dev/null
}

tear_down() {
    if [ -f "$PAD/UDC" ] && [ -n "$(cat "$PAD/UDC" 2>/dev/null)" ]; then
        echo "" > "$PAD/UDC" 2>/dev/null || true
    fi
    pid="$(cat "$STATE/pid" 2>/dev/null || true)"
    if pid_alive "$pid"; then
        kill "$pid" 2>/dev/null || true
        n=0
        while pid_alive "$pid" && [ "$n" -lt 10 ]; do
            sleep 0.1 2>/dev/null || sleep 1
            n=$((n + 1))
        done
        pid_alive "$pid" && kill -9 "$pid" 2>/dev/null || true
    fi
    rm -f "$STATE/pid" "$STATE/mode"
    [ -e "$FFS_X/ep0" ] && umount "$FFS_X" 2>/dev/null || true
    [ -e "$FFS_H/ep0" ] && umount "$FFS_H" 2>/dev/null || true
    rm -f "$PAD/configs/c.1/ffs.xinput" "$PAD/configs/c.1/ffs.hid" "$PAD/os_desc/c.1" 2>/dev/null || true
    rmdir "$PAD/functions/ffs.xinput/os_desc/interface.0" "$PAD/functions/ffs.xinput/os_desc" 2>/dev/null || true
    rmdir "$PAD/functions/ffs.xinput" "$PAD/functions/ffs.hid" "$PAD/configs/c.1/strings/0x409" "$PAD/configs/c.1" "$PAD/strings/0x409" "$PAD" 2>/dev/null || true
}

start_mode() {
    want="$1"
    mkdir -p "$STATE"
    udc="$(find_udc)"
    [ -n "$udc" ] || { echo "ERROR: no USB device controller (/sys/class/udc empty)"; return 1; }
    ensure_configfs || return 1

    BIN_X="$(find_bin arcadia-xinput || true)"
    BIN_H="$(find_bin arcadia-usbhid || true)"
    [ "$want" = "pad" ] && [ -z "$BIN_X" ] && want="deck"
    [ "$want" = "deck" ] && [ -z "$BIN_H" ] && { echo "ERROR: arcadia-usbhid missing"; return 1; }

    tear_down
    # Temporarily disable MTP or prior Arcadia gadgets
    for g in "$CFG/arcadia_usbnet" "$CFG/arcadia_mtp" "$CFG/nzeus_rndis" "$CFG/nzeus_ncm"; do
        [ -f "$g/UDC" ] && echo "" > "$g/UDC" 2>/dev/null || true
    done

    mkdir -p "$PAD/strings/0x409" "$PAD/configs/c.1/strings/0x409" || { echo "ERROR: cannot create configfs gadget"; return 1; }
    echo 0x0200 > "$PAD/bcdUSB"
    echo "ARCADIA-PAD-01" > "$PAD/strings/0x409/serialnumber"
    echo 500 > "$PAD/configs/c.1/MaxPower"

    if [ "$want" = "pad" ]; then
        mkdir -p "$PAD/functions/ffs.xinput" "$FFS_X" || return 1
        echo 0x045E > "$PAD/idVendor"
        echo 0x028E > "$PAD/idProduct"
        echo 0x0114 > "$PAD/bcdDevice"
        echo 0xFF > "$PAD/bDeviceClass"
        echo 0xFF > "$PAD/bDeviceSubClass"
        echo 0xFF > "$PAD/bDeviceProtocol"
        echo "Microsoft" > "$PAD/strings/0x409/manufacturer"
        echo "Xbox 360 Controller" > "$PAD/strings/0x409/product"
        ln -sf "$PAD/functions/ffs.xinput" "$PAD/configs/c.1/ffs.xinput"
        mount -t functionfs xinput "$FFS_X" || { echo "ERROR: kernel lacks FunctionFS (CONFIG_USB_CONFIGFS_F_FS)"; tear_down; return 1; }
        "$BIN_X" "$FFS_X" >/tmp/arcadia-xinput.log 2>&1 &
    else
        mkdir -p "$PAD/functions/ffs.hid" "$FFS_H" || return 1
        echo 0x1D6B > "$PAD/idVendor"
        echo 0x0104 > "$PAD/idProduct"
        echo "Project Arcadia" > "$PAD/strings/0x409/manufacturer"
        echo "Arcadia Stream Deck" > "$PAD/strings/0x409/product"
        ln -sf "$PAD/functions/ffs.hid" "$PAD/configs/c.1/ffs.hid"
        mount -t functionfs hid "$FFS_H" || { echo "ERROR: kernel lacks FunctionFS (CONFIG_USB_CONFIGFS_F_FS)"; tear_down; return 1; }
        "$BIN_H" "$FFS_H" >/tmp/arcadia-usbhid.log 2>&1 &
    fi

    echo "$!" > "$STATE/pid"
    echo "$want" > "$STATE/mode"
    sleep 1
    echo "$udc" > "$PAD/UDC" || { echo "ERROR: failed to bind UDC $udc"; tear_down; return 1; }
    echo "PAD_ON ($want) udc=$udc"
}

case "${1:-status}" in
    on|pad) start_mode pad ;;
    deck)   start_mode deck ;;
    off)    tear_down; echo "PAD_OFF" ;;
    status)
        udc="$(find_udc)"
        mode="$(cat "$STATE/mode" 2>/dev/null || echo off)"
        echo "mode=$mode udc=${udc:-none} configfs=$([ -d "$CFG" ] && echo 1 || echo 0)"
        ;;
    *) echo "Usage: $0 on|pad|deck|off|status"; exit 1 ;;
esac

#!/bin/sh
# Portable ConfigFS Xbox 360 XInput (045E:028E + MSFT100/XUSB10) + Stream Deck HID (1209:4153)
# Works on HiChip E3100, Allwinner A33 (GA36-MB), and Rockchip RK3326 (R36S/R36H).
# Pure POSIX shell (no dirname/head required on minimal BusyBox initramfs).
# Usage: arcadia-usbpad.sh on|pad|deck|off|status
set -u

case "$0" in
    */*) SELF_DIR="${0%/*}" ;;
    *)   SELF_DIR="." ;;
esac
SELF_DIR="$(cd "$SELF_DIR" 2>/dev/null && pwd || echo "$SELF_DIR")"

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
    for u in /sys/class/udc/*; do
        [ -e "$u" ] || return 1
        echo "${u##*/}"
        return 0
    done
    return 1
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
            usleep 100000 2>/dev/null || sleep 1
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

save_prev_and_unbind() {
    if [ ! -f "$STATE/prev_gadget" ]; then
        for g in "$CFG/arcadia_usbnet" "$CFG/nzeus_rndis" "$CFG/nzeus_ncm" "$CFG/nzeus_rescue"; do
            if [ -f "$g/UDC" ] && [ -n "$(cat "$g/UDC" 2>/dev/null)" ]; then
                echo "${g##*/}" > "$STATE/prev_gadget"
                break
            fi
        done
    fi
    MTP="$(find_bin arcadia-usbmtp.sh || true)"
    [ -n "$MTP" ] && sh "$MTP" off >/dev/null 2>&1 || true
    for g in "$CFG/arcadia_usbnet" "$CFG/arcadia_mtp" "$CFG/nzeus_rndis" "$CFG/nzeus_ncm" "$CFG/nzeus_rescue"; do
        if [ -f "$g/UDC" ] && [ -n "$(cat "$g/UDC" 2>/dev/null)" ]; then
            echo "" > "$g/UDC" 2>/dev/null || true
        fi
    done
    sleep 1
}

start_mode() {
    want="$1"
    mkdir -p "$STATE"
    chmod 700 "$STATE" 2>/dev/null || true
    udc="$(find_udc || true)"
    [ -n "$udc" ] || { echo "ERROR: no USB device controller (/sys/class/udc empty)"; return 1; }
    ensure_configfs || return 1

    BIN_X="$(find_bin arcadia-xinput || true)"
    BIN_H="$(find_bin arcadia-usbhid || true)"
    [ "$want" = "pad" ] && [ -z "$BIN_X" ] && want="deck"
    [ "$want" = "deck" ] && [ -z "$BIN_H" ] && { echo "ERROR: arcadia-usbhid missing"; return 1; }

    cur_mode="$(cat "$STATE/mode" 2>/dev/null || true)"
    if [ "$cur_mode" = "$want" ] && pid_alive "$(cat "$STATE/pid" 2>/dev/null || true)"; then
        echo "PAD_ON ($want)"
        return 0
    fi

    tear_down
    save_prev_and_unbind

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
        echo "XInput Controller" > "$PAD/configs/c.1/strings/0x409/configuration"
        # Enable Microsoft OS 1.0 Descriptor (MSFT100 / XUSB10) so Windows auto-binds xusb22.sys
        if [ -d "$PAD/os_desc" ]; then
            echo 1 > "$PAD/os_desc/use" 2>/dev/null || true
            echo 0x01 > "$PAD/os_desc/b_vendor_code" 2>/dev/null || true
            echo "MSFT100" > "$PAD/os_desc/qw_sign" 2>/dev/null || true
            ln -sf "$PAD/configs/c.1" "$PAD/os_desc/c.1" 2>/dev/null || true
            mkdir -p "$PAD/functions/ffs.xinput/os_desc/interface.0" 2>/dev/null || true
            echo "XUSB10" > "$PAD/functions/ffs.xinput/os_desc/interface.0/compatible_id" 2>/dev/null || true
        fi
        ln -sf "$PAD/functions/ffs.xinput" "$PAD/configs/c.1/ffs.xinput"
        [ -e "$FFS_X/ep0" ] || mount -t functionfs -o no_disconnect=1 xinput "$FFS_X" 2>/dev/null || mount -t functionfs xinput "$FFS_X" || { echo "ERROR: kernel lacks FunctionFS (CONFIG_USB_CONFIGFS_F_FS)"; tear_down; return 1; }
        rm -f "$STATE/hid.log"
        "$BIN_X" "$FFS_X" >"$STATE/hid.log" 2>&1 </dev/null &
        echo "$!" > "$STATE/pid"
        ep_wait="$FFS_X/ep1"
    else
        mkdir -p "$PAD/functions/ffs.hid" "$FFS_H" || return 1
        echo 0x1209 > "$PAD/idVendor"
        echo 0x4153 > "$PAD/idProduct"
        echo 0x0200 > "$PAD/bcdDevice"
        echo "Project Arcadia" > "$PAD/strings/0x409/manufacturer"
        echo "Arcadia Macro Deck" > "$PAD/strings/0x409/product"
        echo "HID Macro Deck" > "$PAD/configs/c.1/strings/0x409/configuration"
        ln -sf "$PAD/functions/ffs.hid" "$PAD/configs/c.1/ffs.hid"
        [ -e "$FFS_H/ep0" ] || mount -t functionfs -o no_disconnect=1 hid "$FFS_H" 2>/dev/null || mount -t functionfs hid "$FFS_H" || { echo "ERROR: kernel lacks FunctionFS (CONFIG_USB_CONFIGFS_F_FS)"; tear_down; return 1; }
        rm -f "$STATE/hid.log"
        "$BIN_H" "$FFS_H" >"$STATE/hid.log" 2>&1 </dev/null &
        echo "$!" > "$STATE/pid"
        ep_wait="$FFS_H/ep1"
    fi

    # Wait until FunctionFS daemon writes descriptors & creates ep1 before binding UDC
    n=0
    while [ ! -e "$ep_wait" ]; do
        n=$((n + 1))
        if [ "$n" -gt 40 ] || ! pid_alive "$(cat "$STATE/pid" 2>/dev/null || true)"; then
            echo "ERROR: USB daemon did not create ep1"
            [ -f "$STATE/hid.log" ] && cat "$STATE/hid.log"
            tear_down
            return 1
        fi
        usleep 100000 2>/dev/null || sleep 1
    done

    echo "$udc" > "$PAD/UDC" || { echo "ERROR: failed to bind UDC $udc"; tear_down; return 1; }
    echo "$udc" > "$STATE/udc"
    echo "$want" > "$STATE/mode"
    echo "PAD_ON ($want) udc=$udc"
}

do_off() {
    tear_down
    udc="$(cat "$STATE/udc" 2>/dev/null || find_udc || true)"
    prev="$(cat "$STATE/prev_gadget" 2>/dev/null || true)"
    rm -f "$STATE/prev_gadget"
    if [ -n "$prev" ] && [ -d "$CFG/$prev" ] && [ -n "$udc" ]; then
        echo "$udc" > "$CFG/$prev/UDC" 2>/dev/null || true
    fi
    echo "PAD_OFF"
}

do_status() {
    if [ -f "$PAD/UDC" ] && [ -n "$(cat "$PAD/UDC" 2>/dev/null)" ] && pid_alive "$(cat "$STATE/pid" 2>/dev/null || true)"; then
        if grep -q "USB ENABLED" "$STATE/hid.log" 2>/dev/null; then
            echo "pad=connected mode=$(cat "$STATE/mode" 2>/dev/null || echo pad)"
        else
            echo "pad=waiting mode=$(cat "$STATE/mode" 2>/dev/null || echo pad)"
        fi
    else
        echo "pad=off"
    fi
}

case "${1:-status}" in
    on|pad) start_mode pad ;;
    deck)   start_mode deck ;;
    off)    do_off ;;
    status) do_status ;;
    *)      echo "Usage: $0 on|pad|deck|off|status"; exit 2 ;;
esac

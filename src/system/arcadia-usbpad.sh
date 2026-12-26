#!/bin/sh
# arcadia-usbpad.sh on|off|status
# Automatically switches the R36S USB-C OTG port into native USB HID Gamepad mode
# (using built-in FunctionFS ffs.hid), and restores the previous USB gadget + MTP on exit.
CFG=/sys/kernel/config/usb_gadget
STATE=/run/arcadia-pad
FFS=/dev/ffs-hid
PAD=$CFG/arcadia_pad
BIN=/usr/local/sbin/arcadia-usbhid
MTP=/usr/local/lib/nzeus/usbmtp/usb-mtp.sh

mkdir -p "$STATE"
chmod 700 "$STATE"

pid_alive() {
    case "$1" in ''|0|*[!0-9]*) return 1 ;; esac
    kill -0 "$1" 2>/dev/null
}

find_udc() {
    ls /sys/class/udc 2>/dev/null | head -n 1
}

do_on() {
    test -x "$BIN" || { echo "ERROR: $BIN missing"; return 1; }
    udc=$(find_udc)
    test -n "$udc" || { echo "ERROR: no USB device controller found"; return 1; }

    # Already running?
    if test -L "$PAD/configs/c.1/ffs.hid" && pid_alive "$(cat "$STATE/pid" 2>/dev/null)"; then
        echo "PAD_ON"
        return 0
    fi

    # Save whichever gadget is currently bound so "off" restores it cleanly
    prev=""
    for g in "$CFG/nzeus_rndis" "$CFG/nzeus_ncm" "$CFG/nzeus_rescue"; do
        if test -f "$g/UDC" && test -n "$(cat "$g/UDC" 2>/dev/null)"; then
            prev="${g##*/}"
            break
        fi
    done
    test -n "$prev" && echo "$prev" > "$STATE/prev_gadget"

    # Turn MTP off cleanly before unbinding network gadget
    if test -f "$MTP"; then
        sh "$MTP" off >/dev/null 2>&1 || true
    fi
    for g in "$CFG/nzeus_rndis" "$CFG/nzeus_ncm" "$CFG/nzeus_rescue"; do
        if test -f "$g/UDC" && test -n "$(cat "$g/UDC" 2>/dev/null)"; then
            echo "" > "$g/UDC" 2>/dev/null || true
        fi
    done
    sleep 1

    # Create fresh ConfigFS HID gadget
    mkdir -p "$PAD/strings/0x409" "$PAD/configs/c.1/strings/0x409" "$PAD/functions/ffs.hid"
    echo 0x1209 > "$PAD/idVendor"
    echo 0x4152 > "$PAD/idProduct"
    echo 0x0100 > "$PAD/bcdDevice"
    echo 0x0200 > "$PAD/bcdUSB"
    echo "Project Arcadia" > "$PAD/strings/0x409/manufacturer"
    echo "Arcadia R36S Controller" > "$PAD/strings/0x409/product"
    echo "ARCADIA-PAD-01" > "$PAD/strings/0x409/serialnumber"
    echo "HID Gamepad" > "$PAD/configs/c.1/strings/0x409/configuration"
    echo 250 > "$PAD/configs/c.1/MaxPower"
    test -L "$PAD/configs/c.1/ffs.hid" || ln -s "$PAD/functions/ffs.hid" "$PAD/configs/c.1/ffs.hid"

    mkdir -p "$FFS"
    if ! test -e "$FFS/ep0"; then
        mount -t functionfs -o no_disconnect=1 hid "$FFS" || {
            echo "ERROR: could not mount FunctionFS hid"
            return 1
        }
    fi

    # Start FunctionFS HID daemon
    rm -f "$STATE/hid.log"
    setsid "$BIN" "$FFS" > "$STATE/hid.log" 2>&1 < /dev/null &
    echo "$!" > "$STATE/pid"

    n=0
    while ! test -e "$FFS/ep1"; do
        n=$((n + 1))
        if test "$n" -gt 40 || ! pid_alive "$(cat "$STATE/pid" 2>/dev/null)"; then
            echo "ERROR: arcadia-usbhid did not create ep1"
            cat "$STATE/hid.log" 2>/dev/null | tail -n 5
            do_off >/dev/null 2>&1 || true
            return 1
        fi
        usleep 100000 2>/dev/null || sleep 1
    done

    echo "$udc" > "$PAD/UDC" || {
        echo "ERROR: failed to bind $udc"
        do_off >/dev/null 2>&1 || true
        return 1
    }
    echo "$udc" > "$STATE/udc"
    echo "PAD_ON"
    return 0
}

do_off() {
    if test -f "$PAD/UDC" && test -n "$(cat "$PAD/UDC" 2>/dev/null)"; then
        echo "" > "$PAD/UDC" 2>/dev/null || true
    fi
    pid=$(cat "$STATE/pid" 2>/dev/null)
    if pid_alive "$pid"; then
        kill "$pid" 2>/dev/null || true
        n=0
        while pid_alive "$pid" && test "$n" -lt 10; do
            usleep 100000 2>/dev/null || sleep 1
            n=$((n + 1))
        done
        pid_alive "$pid" && kill -9 "$pid" 2>/dev/null || true
    fi
    rm -f "$STATE/pid"
    test -e "$FFS/ep0" && umount "$FFS" 2>/dev/null || true
    rm -f "$PAD/configs/c.1/ffs.hid" 2>/dev/null || true
    rmdir "$PAD/functions/ffs.hid" "$PAD/configs/c.1/strings/0x409" "$PAD/configs/c.1" "$PAD/strings/0x409" "$PAD" 2>/dev/null || true

    # Restore previous USB gadget + MTP automatically
    udc=$(cat "$STATE/udc" 2>/dev/null)
    test -n "$udc" || udc=$(find_udc)
    prev=$(cat "$STATE/prev_gadget" 2>/dev/null)
    if test -n "$prev" && test -d "$CFG/$prev" && test -n "$udc"; then
        echo "$udc" > "$CFG/$prev/UDC" 2>/dev/null || true
        sleep 1
        if test "$prev" != "nzeus_rescue" && test -f /etc/nzeus/mtp-at-boot && test -f "$MTP"; then
            sh "$MTP" on >/dev/null 2>&1 || true
        fi
    fi
    echo "PAD_OFF"
    return 0
}

do_status() {
    if test -f "$PAD/UDC" && test -n "$(cat "$PAD/UDC" 2>/dev/null)" && pid_alive "$(cat "$STATE/pid" 2>/dev/null)"; then
        if grep -q "USB ENABLED" "$STATE/hid.log" 2>/dev/null; then
            echo "pad=connected"
        else
            echo "pad=waiting"
        fi
    else
        echo "pad=off"
    fi
}

case "$1" in
    on)     do_on ;;
    off)    do_off ;;
    status) do_status ;;
    *)      echo "usage: arcadia-usbpad.sh on|off|status"; exit 2 ;;
esac

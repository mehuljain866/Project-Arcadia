#!/bin/sh
# arcadia-usbpad.sh on|pad|deck|off|status
#   on|pad -> True Xbox 360 Wired XInput (045E:028E, native Windows xusb22.sys for Rocket League & PC games!)
#   deck   -> Composite USB HID Keyboard + Mouse + Media (for custom AutoHotkey-style Deck macros!)
#   off    -> Tear down cleanly and restore previous USB gadget + MTP
CFG=/sys/kernel/config/usb_gadget
STATE=/run/arcadia-pad
FFS_X=/dev/ffs-xinput
FFS_H=/dev/ffs-hid
PAD=$CFG/arcadia_pad
BIN_X=/usr/local/sbin/arcadia-xinput
BIN_H=/usr/local/sbin/arcadia-usbhid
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

tear_down_pad() {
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
    rm -f "$STATE/pid" "$STATE/mode"
    test -e "$FFS_X/ep0" && umount "$FFS_X" 2>/dev/null || true
    test -e "$FFS_H/ep0" && umount "$FFS_H" 2>/dev/null || true
    rm -f "$PAD/configs/c.1/ffs.xinput" "$PAD/configs/c.1/ffs.hid" "$PAD/os_desc/c.1" 2>/dev/null || true
    rmdir "$PAD/functions/ffs.xinput/os_desc/interface.0" "$PAD/functions/ffs.xinput/os_desc" 2>/dev/null || true
    rmdir "$PAD/functions/ffs.xinput" "$PAD/functions/ffs.hid" "$PAD/configs/c.1/strings/0x409" "$PAD/configs/c.1" "$PAD/strings/0x409" "$PAD" 2>/dev/null || true
}

save_prev_and_unbind() {
    if ! test -f "$STATE/prev_gadget"; then
        for g in "$CFG/nzeus_rndis" "$CFG/nzeus_ncm" "$CFG/nzeus_rescue"; do
            if test -f "$g/UDC" && test -n "$(cat "$g/UDC" 2>/dev/null)"; then
                echo "${g##*/}" > "$STATE/prev_gadget"
                break
            fi
        done
    fi
    test -f "$MTP" && sh "$MTP" off >/dev/null 2>&1 || true
    for g in "$CFG/nzeus_rndis" "$CFG/nzeus_ncm" "$CFG/nzeus_rescue"; do
        if test -f "$g/UDC" && test -n "$(cat "$g/UDC" 2>/dev/null)"; then
            echo "" > "$g/UDC" 2>/dev/null || true
        fi
    done
    sleep 1
}

do_start_mode() {
    want="$1" # pad | deck
    udc=$(find_udc)
    test -n "$udc" || { echo "ERROR: no USB device controller found"; return 1; }

    cur_mode=$(cat "$STATE/mode" 2>/dev/null)
    if test "$cur_mode" = "$want" && pid_alive "$(cat "$STATE/pid" 2>/dev/null)"; then
        echo "PAD_ON ($want)"
        return 0
    fi

    # Fallback cleanly to HID if xinput binary isn't installed
    if test "$want" = "pad" && ! test -x "$BIN_X"; then
        want="deck"
    fi

    tear_down_pad
    save_prev_and_unbind

    mkdir -p "$PAD/strings/0x409" "$PAD/configs/c.1/strings/0x409"
    echo 0x0200 > "$PAD/bcdUSB"
    echo "ARCADIA-PAD-01" > "$PAD/strings/0x409/serialnumber"
    echo 500 > "$PAD/configs/c.1/MaxPower"

    if test "$want" = "pad"; then
        mkdir -p "$PAD/functions/ffs.xinput"
        echo 0x045E > "$PAD/idVendor"
        echo 0x028E > "$PAD/idProduct"
        echo 0x0114 > "$PAD/bcdDevice"
        echo 0xFF > "$PAD/bDeviceClass"
        echo 0xFF > "$PAD/bDeviceSubClass"
        echo 0xFF > "$PAD/bDeviceProtocol"
        echo "Microsoft" > "$PAD/strings/0x409/manufacturer"
        echo "Xbox 360 Controller" > "$PAD/strings/0x409/product"
        echo "XInput Controller" > "$PAD/configs/c.1/strings/0x409/configuration"
        # Enable Microsoft OS Descriptor (XUSB10) when kernel supports os_desc
        if test -d "$PAD/os_desc"; then
            echo 1 > "$PAD/os_desc/use" 2>/dev/null || true
            echo 0x01 > "$PAD/os_desc/b_vendor_code" 2>/dev/null || true
            echo "MSFT100" > "$PAD/os_desc/qw_sign" 2>/dev/null || true
            ln -s "$PAD/configs/c.1" "$PAD/os_desc/c.1" 2>/dev/null || true
            mkdir -p "$PAD/functions/ffs.xinput/os_desc/interface.0" 2>/dev/null || true
            echo "XUSB10" > "$PAD/functions/ffs.xinput/os_desc/interface.0/compatible_id" 2>/dev/null || true
        fi
        ln -s "$PAD/functions/ffs.xinput" "$PAD/configs/c.1/ffs.xinput"
        mkdir -p "$FFS_X"
        test -e "$FFS_X/ep0" || mount -t functionfs -o no_disconnect=1 xinput "$FFS_X" || { echo "ERROR: mount ffs xinput failed"; return 1; }
        rm -f "$STATE/hid.log"
        setsid "$BIN_X" "$FFS_X" > "$STATE/hid.log" 2>&1 < /dev/null &
        echo "$!" > "$STATE/pid"
        ep_wait="$FFS_X/ep1"
    else
        mkdir -p "$PAD/functions/ffs.hid"
        echo 0x1209 > "$PAD/idVendor"
        echo 0x4153 > "$PAD/idProduct"
        echo 0x0200 > "$PAD/bcdDevice"
        echo "Project Arcadia" > "$PAD/strings/0x409/manufacturer"
        echo "Arcadia Macro Deck" > "$PAD/strings/0x409/product"
        echo "HID Macro Deck" > "$PAD/configs/c.1/strings/0x409/configuration"
        ln -s "$PAD/functions/ffs.hid" "$PAD/configs/c.1/ffs.hid"
        mkdir -p "$FFS_H"
        test -e "$FFS_H/ep0" || mount -t functionfs -o no_disconnect=1 hid "$FFS_H" || { echo "ERROR: mount ffs hid failed"; return 1; }
        rm -f "$STATE/hid.log"
        setsid "$BIN_H" "$FFS_H" > "$STATE/hid.log" 2>&1 < /dev/null &
        echo "$!" > "$STATE/pid"
        ep_wait="$FFS_H/ep1"
    fi

    n=0
    while ! test -e "$ep_wait"; do
        n=$((n + 1))
        if test "$n" -gt 40 || ! pid_alive "$(cat "$STATE/pid" 2>/dev/null)"; then
            echo "ERROR: USB daemon did not create ep1"
            cat "$STATE/hid.log" 2>/dev/null | tail -n 5
            tear_down_pad
            return 1
        fi
        usleep 100000 2>/dev/null || sleep 1
    done

    echo "$udc" > "$PAD/UDC" || {
        echo "ERROR: failed to bind $udc"
        tear_down_pad
        return 1
    }
    echo "$udc" > "$STATE/udc"
    echo "$want" > "$STATE/mode"
    echo "PAD_ON ($want)"
    return 0
}

do_off() {
    tear_down_pad
    udc=$(cat "$STATE/udc" 2>/dev/null)
    test -n "$udc" || udc=$(find_udc)
    prev=$(cat "$STATE/prev_gadget" 2>/dev/null)
    rm -f "$STATE/prev_gadget"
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
            echo "pad=connected mode=$(cat "$STATE/mode" 2>/dev/null)"
        else
            echo "pad=waiting mode=$(cat "$STATE/mode" 2>/dev/null)"
        fi
    else
        echo "pad=off"
    fi
}

case "$1" in
    on|pad) do_start_mode pad ;;
    deck)   do_start_mode deck ;;
    off)    do_off ;;
    status) do_status ;;
    *)      echo "usage: arcadia-usbpad.sh on|pad|deck|off|status"; exit 2 ;;
esac

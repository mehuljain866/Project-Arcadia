#!/bin/sh
# Non-destructive Project Arcadia overlay installer for Allwinner A33 clones (GA36-MB, armv7hf).
# Never modifies bootloader, kernel, script.bin, or DTB files!
set -eu

DIR="$(cd "$(dirname "$0")" && pwd)"
ARCH="$(uname -m)"
case "$ARCH" in
    armv7*|armhf) ;;
    *) echo "Warning: expected armv7l/armv7hf host, got '$ARCH'. Aborting." >&2; exit 1 ;;
esac

echo "=== Installing Project Arcadia Allwinner A33 (armv7hf) overlay ==="
install -d /etc/arcadia /usr/local/bin /sdcard/nzeus/games/cores/retro-j2me /sdcard/nzeus/games/roms/native 2>/dev/null || true

[ -w /etc/arcadia ] && install -m 0644 "$DIR/console.conf" /etc/arcadia/console.conf || true
[ -f "$DIR/bin/arcadia-home" ] && [ -w /usr/local/bin ] && install -m 0755 "$DIR/bin/arcadia-home" /usr/local/bin/arcadia-home || true
[ -f "$DIR/bin/arcadia-j2me" ] && [ -w /usr/local/bin ] && install -m 0755 "$DIR/bin/arcadia-j2me" /usr/local/bin/arcadia-j2me || true

if [ -f "$DIR/bin/nano_j2me_libretro.so" ]; then
    for ra_dir in "$HOME/.config/retroarch/cores" "/storage/.config/retroarch/cores" "/tmp/cores" "/sdcard/nzeus/games/cores/retro-j2me"; do
        if [ -d "$ra_dir" ] && [ -w "$ra_dir" ]; then
            install -m 0755 "$DIR/bin/nano_j2me_libretro.so" "$ra_dir/nano_j2me_libretro.so"
            echo "Installed nano_j2me_libretro.so -> $ra_dir/"
        fi
    done
fi

if [ -d "$DIR/bin/native" ] && [ -w /sdcard/nzeus/games/roms/native ]; then
    for g in "$DIR/bin/native"/*.arc; do
        [ -f "$g" ] && install -m 0755 "$g" "/sdcard/nzeus/games/roms/native/$(basename "$g")"
    done
fi

echo "Done! Check your RetroArch cores folder for nano_j2me_libretro.so."

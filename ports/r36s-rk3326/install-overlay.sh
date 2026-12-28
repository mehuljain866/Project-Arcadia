#!/bin/sh
# Non-destructive Project Arcadia overlay installer for Rockchip RK3326 (R36S / R36H, arm64).
# Never modifies bootloader, kernel, or DTB files!
set -eu

DIR="$(cd "$(dirname "$0")" && pwd)"
ARCH="$(uname -m)"
if [ "$ARCH" != "aarch64" ] && [ "$ARCH" != "arm64" ]; then
    echo "Warning: expected aarch64/arm64 host, got '$ARCH'. Aborting." >&2
    exit 1
fi

echo "=== Installing Project Arcadia RK3326 (aarch64) overlay ==="
install -d /etc/arcadia /usr/local/bin /sdcard/nzeus/games/cores/retro-j2me /sdcard/nzeus/games/roms/native

install -m 0644 "$DIR/console.conf" /etc/arcadia/console.conf
[ -f "$DIR/bin/arcadia-home" ] && install -m 0755 "$DIR/bin/arcadia-home" /usr/local/bin/arcadia-home
[ -f "$DIR/bin/arcadia-j2me" ] && install -m 0755 "$DIR/bin/arcadia-j2me" /usr/local/bin/arcadia-j2me

if [ -f "$DIR/bin/nano_j2me_libretro.so" ]; then
    install -m 0755 "$DIR/bin/nano_j2me_libretro.so" /sdcard/nzeus/games/cores/retro-j2me/nano_j2me_libretro.so
    # Also drop into standard RetroArch cores folders if they exist (ArkOS / dArkOS / ROCKNIX)
    for ra_dir in "$HOME/.config/retroarch/cores" "/home/ark/.config/retroarch/cores" "/storage/.config/retroarch/cores"; do
        if [ -d "$ra_dir" ]; then
            install -m 0755 "$DIR/bin/nano_j2me_libretro.so" "$ra_dir/nano_j2me_libretro.so"
            echo "Installed nano_j2me_libretro.so -> $ra_dir/"
        fi
    done
fi

if [ -d "$DIR/bin/native" ]; then
    for g in "$DIR/bin/native"/*.arc; do
        [ -f "$g" ] && install -m 0755 "$g" "/sdcard/nzeus/games/roms/native/$(basename "$g")"
    done
fi

echo "Done! Launch with: /usr/local/bin/arcadia-home"
echo "Or load J2ME (.jar/.jad) directly in RetroArch using nano_j2me_libretro.so."

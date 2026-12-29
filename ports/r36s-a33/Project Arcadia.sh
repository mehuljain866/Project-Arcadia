#!/bin/sh
# EmulationStation / Ports launcher for Project Arcadia (Allwinner A33, GA36-MB).
# Drop this into /storage/roms/ports/ or /roms/ports/ — works with zero SSH.
set -eu

SELF_DIR="$(cd "$(dirname "$0")" && pwd)"

# 1. Run installed binary if present (writable rootfs OR /storage fallback)
for bin in /usr/local/bin/arcadia-home /storage/arcadia/bin/arcadia-home "$HOME/arcadia/bin/arcadia-home"; do
    if [ -x "$bin" ]; then
        exec "$bin"
    fi
done

# 2. Otherwise locate the copied arcadia-a33 overlay bundle beside this script or on storage
for pkg in "$SELF_DIR/arcadia-a33" "$SELF_DIR/r36s-a33" /storage/arcadia-a33 /storage/r36s-a33 /roms/arcadia-a33 /roms/r36s-a33 /sdcard/arcadia-a33; do
    if [ -f "$pkg/bin/arcadia-home" ]; then
        chmod +x "$pkg/bin/arcadia-home" "$pkg/install-overlay.sh" 2>/dev/null || true
        if [ -f "$pkg/install-overlay.sh" ]; then
            sh "$pkg/install-overlay.sh" >/tmp/arcadia-overlay-install.log 2>&1 || true
        fi
        for bin in /usr/local/bin/arcadia-home /storage/arcadia/bin/arcadia-home "$HOME/arcadia/bin/arcadia-home" "$pkg/bin/arcadia-home"; do
            if [ -x "$bin" ]; then
                exec "$bin"
            fi
        done
    fi
done

echo "Project Arcadia A33 overlay not found." >&2
echo "Run install-a33.bat on Windows to copy arcadia-a33/ onto this SD card." >&2
exit 1

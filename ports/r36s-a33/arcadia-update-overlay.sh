#!/bin/sh
# Safe SHA-256 overlay updater for Project Arcadia (Allwinner A33 / Rockchip RK3326).
# Updates ONLY Arcadia overlay binaries & scripts — keeps ALL ROMs, saves, music,
# photos, bootloader, kernel, script.bin, and .dtb files untouched.
set -eu

ARCH="$(uname -m)"
case "$ARCH" in
    armv7*|armhf) PORT_ZIP="Project-Arcadia-A33-Overlay-v2.1.6.zip"; PORT_DIR="r36s-a33" ;;
    aarch64|arm64) PORT_ZIP="Project-Arcadia-RK3326-Overlay-v2.1.6.zip"; PORT_DIR="r36s-rk3326" ;;
    *) echo "ERROR: unsupported arch '$ARCH'"; exit 1 ;;
esac

BASE_URL="https://github.com/mehuljain866/Project-Arcadia/releases/latest/download/$PORT_ZIP"
API_URL="https://api.github.com/repos/mehuljain866/Project-Arcadia/releases/latest"
TMP="$(mktemp -d /tmp/arcadia-upd.XXXXXX)"
trap 'rm -rf "$TMP"' EXIT

echo "=== Project Arcadia Safe Overlay Updater ($PORT_DIR) ==="

fetch() {
    if command -v curl >/dev/null 2>&1; then curl -fsSL "$1" -o "$2"
    elif command -v wget >/dev/null 2>&1; then wget -qO "$2" "$1"
    else echo "ERROR: curl or wget required"; exit 1; fi
}

EXPECTED_SHA=""
if fetch "$API_URL" "$TMP/rel.json" 2>/dev/null; then
    EXPECTED_SHA="$(tr ',' '\n' < "$TMP/rel.json" | grep -A4 "\"$PORT_ZIP\"" | sed -n 's/.*"sha256:\([0-9a-f]\{64\}\)".*/\1/p' | head -n 1 || true)"
fi

echo "Downloading $PORT_ZIP..."
fetch "$BASE_URL" "$TMP/$PORT_ZIP"

if [ -n "$EXPECTED_SHA" ] && command -v sha256sum >/dev/null 2>&1; then
    ACTUAL_SHA="$(sha256sum "$TMP/$PORT_ZIP" | awk '{print $1}')"
    [ "$ACTUAL_SHA" = "$EXPECTED_SHA" ] || { echo "ERROR: SHA-256 mismatch! expected=$EXPECTED_SHA actual=$ACTUAL_SHA"; exit 1; }
    echo "SHA-256 verified: $ACTUAL_SHA"
else
    echo "Note: SHA-256 digest unavailable; proceeding with downloaded archive."
fi

unzip -qo "$TMP/$PORT_ZIP" -d "$TMP/ext"
[ -f "$TMP/ext/$PORT_DIR/install-overlay.sh" ] || { echo "ERROR: missing install-overlay.sh in archive"; exit 1; }
sh "$TMP/ext/$PORT_DIR/install-overlay.sh"
echo "Update complete! ROMs, saves, music, and photos were preserved."

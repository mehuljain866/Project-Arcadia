#!/bin/sh
# Safe SHA-256 overlay updater for Project Arcadia (Allwinner A33 / Rockchip RK3326).
# Dynamically discovers the latest matching overlay zip from GitHub Releases API so
# future versions (v2.1.7+) work without editing this script.
# Preserves ALL ROMs, saves, music, photos, bootloader, kernel, script.bin, and .dtb files.
set -eu

ARCH="$(uname -m)"
case "$ARCH" in
    armv7*|armhf)  ZIP_PREFIX="Project-Arcadia-A33-Overlay-";    PORT_DIR="r36s-a33" ;;
    aarch64|arm64) ZIP_PREFIX="Project-Arcadia-RK3326-Overlay-"; PORT_DIR="r36s-rk3326" ;;
    *) echo "ERROR: unsupported arch '$ARCH'"; exit 1 ;;
esac

API_URL="https://api.github.com/repos/mehuljain866/Project-Arcadia/releases/latest"
TMP="$(mktemp -d /tmp/arcadia-upd.XXXXXX)"
trap 'rm -rf "$TMP"' EXIT

echo "=== Project Arcadia Safe Overlay Updater ($PORT_DIR) ==="

fetch() {
    if command -v curl >/dev/null 2>&1; then curl -fsSL -H "User-Agent: Arcadia-Updater" "$1" -o "$2"
    elif command -v wget >/dev/null 2>&1; then wget -qO "$2" "$1"
    else echo "ERROR: curl or wget required"; exit 1; fi
}

extract_zip() {
    zip_f="$1"
    dst_d="$2"
    mkdir -p "$dst_d"
    if command -v unzip >/dev/null 2>&1; then unzip -qo "$zip_f" -d "$dst_d"
    elif command -v busybox >/dev/null 2>&1 && busybox unzip -h >/dev/null 2>&1; then busybox unzip -qo "$zip_f" -d "$dst_d"
    elif command -v python3 >/dev/null 2>&1; then python3 -m zipfile -e "$zip_f" "$dst_d"
    else echo "ERROR: unzip or python3 required to extract $zip_f"; exit 1; fi
}

fetch "$API_URL" "$TMP/rel.json"

# Split strictly on each release-asset object start so nested uploader/{/gist_id} braces never break lines
ASSET_LINE="$(tr -d '\r\n' < "$TMP/rel.json" | sed 's/{"url"[[:space:]]*:[[:space:]]*"https:\/\/api\.github\.com\/repos\/[^"]*\/releases\/assets\//\n&/g' | grep "\"name\"[[:space:]]*:[[:space:]]*\"${ZIP_PREFIX}" | grep '\.zip"' | sed -n '1p' || true)"
ZIP_URL="$(echo "$ASSET_LINE" | sed -n "s/.*\"browser_download_url\"[[:space:]]*:[[:space:]]*\"\([^\"]*${ZIP_PREFIX}[^\"]*\.zip\)\".*/\1/p")"
[ -n "$ZIP_URL" ] || { echo "ERROR: could not find ${ZIP_PREFIX}*.zip on latest GitHub release"; exit 1; }

ZIP_NAME="${ZIP_URL##*/}"
EXPECTED_SHA="$(echo "$ASSET_LINE" | sed -n 's/.*"digest"[[:space:]]*:[[:space:]]*"sha256:\([0-9a-fA-F]\{64\}\)".*/\1/p')"

echo "Downloading $ZIP_NAME..."
fetch "$ZIP_URL" "$TMP/$ZIP_NAME"

if [ -n "$EXPECTED_SHA" ] && command -v sha256sum >/dev/null 2>&1; then
    ACTUAL_SHA="$(sha256sum "$TMP/$ZIP_NAME" | awk '{print $1}')"
    [ "$ACTUAL_SHA" = "$EXPECTED_SHA" ] || { echo "ERROR: SHA-256 mismatch! expected=$EXPECTED_SHA actual=$ACTUAL_SHA"; exit 1; }
    echo "SHA-256 verified: $ACTUAL_SHA"
else
    echo "Note: SHA-256 digest unavailable; proceeding with downloaded archive."
fi

extract_zip "$TMP/$ZIP_NAME" "$TMP/ext"
[ -f "$TMP/ext/$PORT_DIR/install-overlay.sh" ] || { echo "ERROR: missing $PORT_DIR/install-overlay.sh in archive"; exit 1; }
sh "$TMP/ext/$PORT_DIR/install-overlay.sh"
echo "Update complete! ROMs, saves, music, and photos were preserved."

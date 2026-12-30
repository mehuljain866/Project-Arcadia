#!/bin/sh
# Hardened non-destructive Project Arcadia overlay installer for Rockchip RK3326 (R36S / R36H, aarch64).
# NEVER modifies bootloader, kernel, or .dtb files.
# Fails loudly if any required component cannot be installed.
set -eu

DIR="$(cd "$(dirname "$0")" && pwd)"
LOG="/tmp/arcadia-overlay-install.log"
BACKUP_DIR="/etc/arcadia/backup-$(date +%Y%m%d-%H%M%S 2>/dev/null || echo orig)"
UNINSTALL="/usr/local/bin/arcadia-uninstall-overlay.sh"

log() { printf '%s\n' "$*" | tee -a "$LOG"; }
fail() { log "ERROR: $*"; exit 1; }

: > "$LOG"
log "=== Project Arcadia RK3326 Overlay Installer ==="
log "Source: $DIR"

ARCH="$(uname -m)"
if [ "$ARCH" != "aarch64" ] && [ "$ARCH" != "arm64" ]; then
    fail "Expected aarch64/arm64 host, got '$ARCH'."
fi

# Verify required files exist before touching the system
for req in console.conf bin/arcadia-home bin/nano_j2me_libretro.so; do
    [ -f "$DIR/$req" ] || fail "Missing required file: $DIR/$req"
done

# Detect writable cores directory (prefer existing RetroArch dir)
CORES_DIR=""
for cand in "$HOME/.config/retroarch/cores" "/home/ark/.config/retroarch/cores" "/storage/.config/retroarch/cores" "/roms/cores" "/sdcard/nzeus/games/cores/retro-j2me"; do
    parent="$(dirname "$cand")"
    if [ -d "$cand" ] && [ -w "$cand" ]; then
        CORES_DIR="$cand"
        break
    elif [ ! -d "$cand" ] && [ -d "$parent" ] && [ -w "$parent" ]; then
        if mkdir -p "$cand" 2>/dev/null; then
            CORES_DIR="$cand"
            break
        fi
    fi
done
[ -n "$CORES_DIR" ] || fail "No writable RetroArch cores directory found."

# Detect writable native games directory
NATIVE_DIR=""
for cand in "/roms/ports/arcadia-native" "/roms2/ports/arcadia-native" "/storage/roms/ports/arcadia-native" "/sdcard/nzeus/games/roms/native"; do
    parent="$(dirname "$cand")"
    if [ -d "$parent" ] && [ -w "$parent" ]; then
        mkdir -p "$cand" && NATIVE_DIR="$cand" && break
    fi
done

# Check required system directories are writable
install -d /etc/arcadia /usr/local/bin || fail "Cannot create /etc/arcadia or /usr/local/bin (run with sudo)."
[ -w /etc/arcadia ] && [ -w /usr/local/bin ] || fail "/etc/arcadia or /usr/local/bin is not writable (run with sudo)."

BACKUP_MANIFEST="$BACKUP_DIR/manifest.tsv"
INSTALLED_MANIFEST="/etc/arcadia/installed-files.txt"
: > "$INSTALLED_MANIFEST"

backup_if_exists() {
    target="$1"
    if [ -e "$target" ]; then
        mkdir -p "$BACKUP_DIR"
        rel="${target#/}"
        dest="$BACKUP_DIR/$rel"
        mkdir -p "$(dirname "$dest")"
        cp -a "$target" "$dest" || fail "Failed to back up $target"
        printf '%s\t%s\n' "$dest" "$target" >> "$BACKUP_MANIFEST"
        log "Backed up: $target -> $dest"
    fi
}

record() { printf '%s\n' "$1" >> "$INSTALLED_MANIFEST"; }

# Required installs (abort on any error)
backup_if_exists /etc/arcadia/console.conf
install -m 0644 "$DIR/console.conf" /etc/arcadia/console.conf || fail "Failed to install console.conf"
record /etc/arcadia/console.conf

backup_if_exists /usr/local/bin/arcadia-home
install -m 0755 "$DIR/bin/arcadia-home" /usr/local/bin/arcadia-home || fail "Failed to install arcadia-home"
record /usr/local/bin/arcadia-home

for opt_sh in arcadia-perf-tune.sh arcadia-bt-pad.sh arcadia-usbpad.sh arcadia-usbmode.sh arcadia-usbmtp.sh arcadia-update-overlay.sh arcadia-moonlight.sh; do
    if [ -f "$DIR/$opt_sh" ]; then
        backup_if_exists "/usr/local/bin/$opt_sh"
        install -m 0755 "$DIR/$opt_sh" "/usr/local/bin/$opt_sh" && record "/usr/local/bin/$opt_sh" || log "WARN: optional $opt_sh skipped"
    fi
done
for opt_bin in arcadia-taskmgr arcadia-xinput arcadia-screen arcadia-usbhid; do
    if [ -f "$DIR/bin/$opt_bin" ]; then
        backup_if_exists "/usr/local/bin/$opt_bin"
        install -m 0755 "$DIR/bin/$opt_bin" "/usr/local/bin/$opt_bin" && record "/usr/local/bin/$opt_bin" || log "WARN: optional $opt_bin skipped"
    fi
done

backup_if_exists "$CORES_DIR/nano_j2me_libretro.so"
install -m 0755 "$DIR/bin/nano_j2me_libretro.so" "$CORES_DIR/nano_j2me_libretro.so" || fail "Failed to install nano_j2me_libretro.so"
record "$CORES_DIR/nano_j2me_libretro.so"

if [ -f "$DIR/bin/nano_j2me_libretro.info" ]; then
    backup_if_exists "$CORES_DIR/nano_j2me_libretro.info"
    install -m 0644 "$DIR/bin/nano_j2me_libretro.info" "$CORES_DIR/nano_j2me_libretro.info" && record "$CORES_DIR/nano_j2me_libretro.info"
fi
if [ -f "$DIR/bin/nano_j2me_LICENSE.txt" ]; then
    backup_if_exists "$CORES_DIR/nano_j2me_LICENSE.txt"
    install -m 0644 "$DIR/bin/nano_j2me_LICENSE.txt" "$CORES_DIR/nano_j2me_LICENSE.txt" && record "$CORES_DIR/nano_j2me_LICENSE.txt"
fi

# Optional native C games
OPT_OK=0
OPT_FAIL=0
if [ -n "$NATIVE_DIR" ] && [ -d "$DIR/bin/native" ]; then
    for g in "$DIR/bin/native"/*.arc; do
        [ -f "$g" ] || continue
        dst="$NATIVE_DIR/$(basename "$g")"
        backup_if_exists "$dst"
        if install -m 0755 "$g" "$dst" 2>>"$LOG"; then
            record "$dst"
            OPT_OK=$((OPT_OK + 1))
        else
            log "WARN: could not install optional game $g -> $dst"
            OPT_FAIL=$((OPT_FAIL + 1))
        fi
    done
else
    log "WARN: no writable native games dir found; skipped optional .arc games."
fi

# Write uninstall script (removes installed files and restores backed-up originals)
cat > "$UNINSTALL" <<EOF
#!/bin/sh
set -eu
if [ -f "$INSTALLED_MANIFEST" ]; then
    while IFS= read -r f; do
        [ -n "\$f" ] && rm -f "\$f"
    done < "$INSTALLED_MANIFEST"
    rm -f "$INSTALLED_MANIFEST"
fi
if [ -f "$BACKUP_MANIFEST" ]; then
    while IFS="$(printf '\t')" read -r bak orig; do
        if [ -n "\$bak" ] && [ -n "\$orig" ] && [ -e "\$bak" ]; then
            mkdir -p "\$(dirname "\$orig")"
            cp -a "\$bak" "\$orig"
            echo "Restored: \$orig"
        fi
    done < "$BACKUP_MANIFEST"
fi
echo "Removed Project Arcadia RK3326 overlay files."
[ -d "$BACKUP_DIR" ] && echo "Backup archive kept in: $BACKUP_DIR"
EOF
chmod 0755 "$UNINSTALL"

log "=== INSTALLED OK ==="
log "  Frontend:   /usr/local/bin/arcadia-home"
log "  J2ME core:  $CORES_DIR/nano_j2me_libretro.so"
log "  Native:     $OPT_OK installed, $OPT_FAIL skipped"
log "  Log:        $LOG"
log "  Uninstall:  $UNINSTALL"

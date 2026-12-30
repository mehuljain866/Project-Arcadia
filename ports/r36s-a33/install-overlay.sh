#!/bin/sh
# Hardened non-destructive Project Arcadia overlay installer for Allwinner A33 clones (GA36-MB, armv7hf).
# NEVER modifies bootloader, kernel, script.bin, or .dtb files.
# Fails loudly if any required component cannot be installed.
set -eu

DIR="$(cd "$(dirname "$0")" && pwd)"
LOG="/tmp/arcadia-overlay-install.log"
BACKUP_DIR="/etc/arcadia/backup-$(date +%Y%m%d-%H%M%S 2>/dev/null || echo orig)"
UNINSTALL="/usr/local/bin/arcadia-uninstall-overlay.sh"

log() { printf '%s\n' "$*" | tee -a "$LOG"; }
fail() { log "ERROR: $*"; exit 1; }

: > "$LOG"
log "=== Project Arcadia Allwinner A33 Overlay Installer ==="
log "Source: $DIR"

ARCH="$(uname -m)"
case "$ARCH" in
    armv7*|armhf) ;;
    *) fail "Expected armv7l/armv7hf host, got '$ARCH'." ;;
esac

for req in console.conf bin/arcadia-home bin/nano_j2me_libretro.so; do
    [ -f "$DIR/$req" ] || fail "Missing required file: $DIR/$req"
done

CORES_DIR=""
for cand in "$HOME/.config/retroarch/cores" "/storage/.config/retroarch/cores" "/roms/cores" "/sdcard/nzeus/games/cores/retro-j2me"; do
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

NATIVE_DIR=""
for cand in "/storage/roms/ports/arcadia-native" "/roms/ports/arcadia-native" "/sdcard/nzeus/games/roms/native"; do
    parent="$(dirname "$cand")"
    if [ -d "$parent" ] && [ -w "$parent" ]; then
        mkdir -p "$cand" && NATIVE_DIR="$cand" && break
    fi
done

if install -d /etc/arcadia /usr/local/bin 2>/dev/null && [ -w /etc/arcadia ] && [ -w /usr/local/bin ]; then
    CFG_DIR="/etc/arcadia"
    BIN_DIR="/usr/local/bin"
    log "Install mode: system ($BIN_DIR, $CFG_DIR)"
else
    # Stock EmuELEC 4.7 uses a read-only squashfs rootfs — fall back to writable /storage/arcadia
    FALLBACK_ROOT=""
    for cand in "/storage/arcadia" "$HOME/arcadia"; do
        parent="$(dirname "$cand")"
        if [ -d "$parent" ] && [ -w "$parent" ] && mkdir -p "$cand/bin" "$cand/etc" 2>/dev/null; then
            FALLBACK_ROOT="$cand"
            break
        fi
    done
    [ -n "$FALLBACK_ROOT" ] || fail "Rootfs (/etc/arcadia, /usr/local/bin) is read-only and no writable /storage/arcadia fallback found."
    CFG_DIR="$FALLBACK_ROOT/etc"
    BIN_DIR="$FALLBACK_ROOT/bin"
    BACKUP_DIR="$CFG_DIR/backup-$(date +%Y%m%d-%H%M%S 2>/dev/null || echo orig)"
    UNINSTALL="$BIN_DIR/arcadia-uninstall-overlay.sh"
    log "Install mode: read-only rootfs fallback ($BIN_DIR, $CFG_DIR)"
fi

BACKUP_MANIFEST="$BACKUP_DIR/manifest.tsv"
INSTALLED_MANIFEST="$CFG_DIR/installed-files.txt"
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

backup_if_exists "$CFG_DIR/console.conf"
install -m 0644 "$DIR/console.conf" "$CFG_DIR/console.conf" || fail "Failed to install console.conf"
record "$CFG_DIR/console.conf"

backup_if_exists "$BIN_DIR/arcadia-home"
install -m 0755 "$DIR/bin/arcadia-home" "$BIN_DIR/arcadia-home" || fail "Failed to install arcadia-home"
record "$BIN_DIR/arcadia-home"

for opt_sh in arcadia-perf-tune.sh arcadia-bt-pad.sh arcadia-usbpad.sh arcadia-usbmode.sh arcadia-usbmtp.sh arcadia-update-overlay.sh arcadia-moonlight.sh; do
    if [ -f "$DIR/$opt_sh" ]; then
        backup_if_exists "$BIN_DIR/$opt_sh"
        install -m 0755 "$DIR/$opt_sh" "$BIN_DIR/$opt_sh" && record "$BIN_DIR/$opt_sh" || log "WARN: optional $opt_sh skipped"
    fi
done
for opt_bin in arcadia-taskmgr arcadia-xinput arcadia-screen arcadia-usbhid; do
    if [ -f "$DIR/bin/$opt_bin" ]; then
        backup_if_exists "$BIN_DIR/$opt_bin"
        install -m 0755 "$DIR/bin/$opt_bin" "$BIN_DIR/$opt_bin" && record "$BIN_DIR/$opt_bin" || log "WARN: optional $opt_bin skipped"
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
echo "Removed Project Arcadia Allwinner A33 overlay files."
[ -d "$BACKUP_DIR" ] && echo "Backup archive kept in: $BACKUP_DIR"
EOF
chmod 0755 "$UNINSTALL"

log "=== INSTALLED OK ==="
log "  Frontend:   $BIN_DIR/arcadia-home"
log "  J2ME core:  $CORES_DIR/nano_j2me_libretro.so"
log "  Native:     $OPT_OK installed, $OPT_FAIL skipped"
log "  Log:        $LOG"
log "  Uninstall:  $UNINSTALL"

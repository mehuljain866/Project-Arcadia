#!/bin/sh
# Global runtime performance tuner for Allwinner A33 (GA36-MB, 512 MB RAM).
# Saves original sysfs values before changing them so `restore` reverses every change.
# Usage:
#   sh arcadia-perf-tune.sh game     # Global performance governor + 256 MB LZ4 zram
#   sh arcadia-perf-tune.sh restore  # Restore exact original governor, VM, and zram values
#   sh arcadia-perf-tune.sh status   # Print current settings
set -eu

MODE="${1:-status}"
STATE="/run/arcadia-perf-orig.env"

save_orig() {
    [ -f "$STATE" ] && return 0
    : > "$STATE"
    for p in /sys/devices/system/cpu/cpu*/cpufreq/scaling_governor \
             /proc/sys/vm/swappiness /proc/sys/vm/page-cluster; do
        [ -r "$p" ] && printf '%s=%s\n' "$p" "$(cat "$p")" >> "$STATE"
    done
    if grep -q zram0 /proc/swaps 2>/dev/null; then
        echo "ZRAM_WAS_ON=1" >> "$STATE"
    else
        echo "ZRAM_WAS_ON=0" >> "$STATE"
    fi
}

restore_orig() {
    if [ ! -f "$STATE" ]; then
        echo "No saved original state at $STATE (nothing to restore)."
        return 0
    fi
    ZRAM_WAS_ON=0
    while IFS='=' read -r p v; do
        [ -n "$p" ] || continue
        if [ "$p" = "ZRAM_WAS_ON" ]; then
            ZRAM_WAS_ON="$v"
            continue
        fi
        [ -w "$p" ] && printf '%s\n' "$v" > "$p" 2>/dev/null || true
    done < "$STATE"
    if [ "$ZRAM_WAS_ON" = "0" ] && grep -q zram0 /proc/swaps 2>/dev/null; then
        swapoff /dev/zram0 2>/dev/null || true
        [ -w /sys/block/zram0/reset ] && echo 1 > /sys/block/zram0/reset 2>/dev/null || true
    fi
    rm -f "$STATE"
    echo "Restored all original Allwinner A33 governor, VM, and zram settings."
}

set_gov() {
    g="$1"
    for p in /sys/devices/system/cpu/cpu*/cpufreq/scaling_governor; do
        [ -w "$p" ] && echo "$g" > "$p" 2>/dev/null || true
    done
}

setup_zram_lz4() {
    [ -e /sys/block/zram0 ] || modprobe zram 2>/dev/null || return 0
    grep -q zram0 /proc/swaps 2>/dev/null && return 0
    [ -w /sys/block/zram0/comp_algorithm ] && echo lz4 > /sys/block/zram0/comp_algorithm 2>/dev/null || true
    if [ -w /sys/block/zram0/disksize ]; then
        echo 268435456 > /sys/block/zram0/disksize 2>/dev/null || return 0
        mkswap /dev/zram0 >/dev/null 2>&1 || return 0
        swapon -p 100 /dev/zram0 2>/dev/null || true
    fi
}

case "$MODE" in
    game)
        save_orig
        set_gov performance
        setup_zram_lz4
        [ -w /proc/sys/vm/swappiness ] && echo 100 > /proc/sys/vm/swappiness || true
        [ -w /proc/sys/vm/page-cluster ] && echo 0 > /proc/sys/vm/page-cluster || true
        echo "Allwinner A33 set to global game mode (performance + 256 MB LZ4 zram)."
        ;;
    restore|save)
        restore_orig
        ;;
    status)
        for p in /sys/devices/system/cpu/cpu0/cpufreq/scaling_governor /sys/devices/system/cpu/cpu0/cpufreq/scaling_cur_freq; do
            [ -r "$p" ] && echo "$(basename "$p"): $(cat "$p")"
        done
        echo "swappiness: $(cat /proc/sys/vm/swappiness 2>/dev/null || echo '?')"
        echo "saved orig state: $([ -f "$STATE" ] && echo "yes" || echo "no")"
        grep zram /proc/swaps 2>/dev/null || echo "zram: (none)"
        ;;
    *)
        echo "Usage: $0 {game|restore|status}" >&2
        exit 2
        ;;
esac

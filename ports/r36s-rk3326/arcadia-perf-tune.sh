#!/bin/sh
# Global runtime performance tuner for Rockchip RK3326 (R36S / R36H).
# Saves original sysfs values before changing them so `restore` reverses every change.
# Usage:
#   sudo sh arcadia-perf-tune.sh game            # Global performance governor + 512 MB LZ4 zram
#   sudo sh arcadia-perf-tune.sh game --ddr786   # Opt-in: also pin 786 MHz DDR min_freq if supported
#   sudo sh arcadia-perf-tune.sh restore         # Restore exact original governor, VM & DDR values
#   sudo sh arcadia-perf-tune.sh status          # Print current settings
set -eu

MODE="${1:-status}"
OPT="${2:-}"
STATE="/run/arcadia-perf-orig.env"

save_orig() {
    [ -f "$STATE" ] && return 0
    : > "$STATE"
    for p in /sys/devices/system/cpu/cpu*/cpufreq/scaling_governor \
             /sys/class/devfreq/*gpu*/governor /sys/class/devfreq/*mali*/governor \
             /sys/class/devfreq/*dmc*/governor /sys/class/devfreq/*dmc*/min_freq \
             /proc/sys/vm/swappiness /proc/sys/vm/page-cluster \
             /proc/sys/vm/dirty_ratio /proc/sys/vm/dirty_background_ratio; do
        if [ -r "$p" ]; then
            printf '%s=%s\n' "$p" "$(cat "$p")" >> "$STATE"
        fi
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
    echo "Restored all original RK3326 governor, VM, DMC, and zram settings."
}

set_gov() {
    g="$1"
    for p in /sys/devices/system/cpu/cpu*/cpufreq/scaling_governor \
             /sys/class/devfreq/*gpu*/governor /sys/class/devfreq/*mali*/governor /sys/class/devfreq/*dmc*/governor; do
        [ -w "$p" ] && echo "$g" > "$p" 2>/dev/null || true
    done
}

setup_zram_lz4() {
    [ -e /sys/block/zram0 ] || modprobe zram 2>/dev/null || return 0
    grep -q zram0 /proc/swaps 2>/dev/null && return 0
    [ -w /sys/block/zram0/comp_algorithm ] && echo lz4 > /sys/block/zram0/comp_algorithm 2>/dev/null || true
    if [ -w /sys/block/zram0/disksize ]; then
        echo 536870912 > /sys/block/zram0/disksize 2>/dev/null || return 0
        mkswap /dev/zram0 >/dev/null 2>&1 || return 0
        swapon -p 100 /dev/zram0 2>/dev/null || true
    fi
}

show_status() {
    echo "=== RK3326 Runtime Tuning Status ==="
    for p in /sys/devices/system/cpu/cpu0/cpufreq/scaling_governor \
             /sys/devices/system/cpu/cpu0/cpufreq/scaling_cur_freq \
             /sys/devices/system/cpu/cpu0/cpufreq/scaling_max_freq; do
        [ -r "$p" ] && printf "  %-24s %s\n" "$(basename "$p"):" "$(cat "$p")"
    done
    echo "  swappiness:              $(cat /proc/sys/vm/swappiness 2>/dev/null || echo '?')"
    echo "  page-cluster:            $(cat /proc/sys/vm/page-cluster 2>/dev/null || echo '?')"
    echo "  saved orig state:        $([ -f "$STATE" ] && echo "yes ($STATE)" || echo "no")"
    echo "  zram swaps:"
    grep zram /proc/swaps 2>/dev/null || echo "    (none)"
}

case "$MODE" in
    game)
        save_orig
        set_gov performance
        setup_zram_lz4
        [ -w /proc/sys/vm/swappiness ] && echo 100 > /proc/sys/vm/swappiness || true
        [ -w /proc/sys/vm/page-cluster ] && echo 0 > /proc/sys/vm/page-cluster || true
        [ -w /proc/sys/vm/dirty_ratio ] && echo 10 > /proc/sys/vm/dirty_ratio || true
        [ -w /proc/sys/vm/dirty_background_ratio ] && echo 5 > /proc/sys/vm/dirty_background_ratio || true
        if [ "$OPT" = "--ddr786" ]; then
            for dmc in /sys/class/devfreq/*dmc*; do
                if [ -r "$dmc/available_frequencies" ] && grep -qw 786000000 "$dmc/available_frequencies"; then
                    [ -w "$dmc/min_freq" ] && echo 786000000 > "$dmc/min_freq" 2>/dev/null || true
                fi
            done
        fi
        show_status
        ;;
    restore|save)
        restore_orig
        show_status
        ;;
    status)
        show_status
        ;;
    *)
        echo "Usage: $0 {game [--ddr786]|restore|status}" >&2
        exit 2
        ;;
esac

#!/bin/sh
# Project Arcadia runtime performance tuner for Rockchip RK3326 (R36S / R36H).
# Safe & reversible (RAM/sysfs only — resets on reboot, never overvolts or touches flash).
# Usage:
#   sudo sh arcadia-perf-tune.sh game    # Max frame-time stability for N64 / PSP / Dreamcast / J2ME
#   sudo sh arcadia-perf-tune.sh save    # Balanced/battery mode for 2D & HOME UI
#   sudo sh arcadia-perf-tune.sh status  # Print current governor, clocks, zram & VM values
set -eu

MODE="${1:-status}"

set_gov() {
    g="$1"
    for p in /sys/devices/system/cpu/cpu*/cpufreq/scaling_governor; do
        [ -w "$p" ] && echo "$g" > "$p" 2>/dev/null || true
    done
    for p in /sys/class/devfreq/*gpu*/governor /sys/class/devfreq/*mali*/governor /sys/class/devfreq/*dmc*/governor; do
        [ -w "$p" ] && echo "$g" > "$p" 2>/dev/null || true
    done
}

setup_zram_lz4() {
    # 512 MB LZ4 zram (50% of 1 GB RAM) — lowest CPU overhead for RK3326
    [ -e /sys/block/zram0 ] || modprobe zram 2>/dev/null || return 0
    if grep -q zram0 /proc/swaps 2>/dev/null; then
        return 0
    fi
    if [ -w /sys/block/zram0/comp_algorithm ]; then
        echo lz4 > /sys/block/zram0/comp_algorithm 2>/dev/null || true
    fi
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
    echo "  zram swaps:"
    grep zram /proc/swaps 2>/dev/null || echo "    (none)"
}

case "$MODE" in
    game)
        set_gov performance
        setup_zram_lz4
        # Optimal kernel VM flags for zero-stutter LZ4 zram
        [ -w /proc/sys/vm/swappiness ] && echo 100 > /proc/sys/vm/swappiness || true
        [ -w /proc/sys/vm/page-cluster ] && echo 0 > /proc/sys/vm/page-cluster || true
        [ -w /proc/sys/vm/dirty_ratio ] && echo 10 > /proc/sys/vm/dirty_ratio || true
        [ -w /proc/sys/vm/dirty_background_ratio ] && echo 5 > /proc/sys/vm/dirty_background_ratio || true
        # Unlock 786 MHz RAM step on RK3326 boards whose DTB exposes it (safe check only)
        for dmc in /sys/class/devfreq/*dmc*; do
            if [ -r "$dmc/available_frequencies" ] && grep -qw 786000000 "$dmc/available_frequencies"; then
                [ -w "$dmc/min_freq" ] && echo 786000000 > "$dmc/min_freq" 2>/dev/null || true
            fi
        done
        # Direct PipeWire audio cuts SDL audio daemon CPU from 19-42% to 1-4% (Zenith measurement)
        echo "Tip: export SDL_AUDIODRIVER=pipewire when PipeWire is running."
        show_status
        ;;
    save)
        set_gov ondemand
        [ -w /proc/sys/vm/swappiness ] && echo 60 > /proc/sys/vm/swappiness || true
        show_status
        ;;
    status)
        show_status
        ;;
    *)
        echo "Usage: $0 {game|save|status}" >&2
        exit 2
        ;;
esac

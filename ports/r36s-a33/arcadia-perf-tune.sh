#!/bin/sh
# Project Arcadia runtime performance tuner for Allwinner A33 (GA36-MB, 512 MB RAM).
# Safe & reversible (RAM/sysfs only — resets on reboot).
set -eu

MODE="${1:-status}"

set_gov() {
    g="$1"
    for p in /sys/devices/system/cpu/cpu*/cpufreq/scaling_governor; do
        [ -w "$p" ] && echo "$g" > "$p" 2>/dev/null || true
    done
}

setup_zram_lz4() {
    # 256 MB LZ4 zram (50% of 512 MB RAM) — critical headroom for PS1/light N64/DC
    [ -e /sys/block/zram0 ] || modprobe zram 2>/dev/null || return 0
    if grep -q zram0 /proc/swaps 2>/dev/null; then
        return 0
    fi
    if [ -w /sys/block/zram0/comp_algorithm ]; then
        echo lz4 > /sys/block/zram0/comp_algorithm 2>/dev/null || true
    fi
    if [ -w /sys/block/zram0/disksize ]; then
        echo 268435456 > /sys/block/zram0/disksize 2>/dev/null || return 0
        mkswap /dev/zram0 >/dev/null 2>&1 || return 0
        swapon -p 100 /dev/zram0 2>/dev/null || true
    fi
}

case "$MODE" in
    game)
        set_gov performance
        setup_zram_lz4
        [ -w /proc/sys/vm/swappiness ] && echo 100 > /proc/sys/vm/swappiness || true
        [ -w /proc/sys/vm/page-cluster ] && echo 0 > /proc/sys/vm/page-cluster || true
        echo "Allwinner A33 tuned for game mode (performance + 256 MB LZ4 zram)."
        ;;
    save)
        set_gov ondemand
        echo "Allwinner A33 set to battery-saving mode."
        ;;
    status)
        for p in /sys/devices/system/cpu/cpu0/cpufreq/scaling_governor /sys/devices/system/cpu/cpu0/cpufreq/scaling_cur_freq; do
            [ -r "$p" ] && echo "$(basename "$p"): $(cat "$p")"
        done
        grep zram /proc/swaps 2>/dev/null || echo "zram: (none)"
        ;;
    *)
        echo "Usage: $0 {game|save|status}" >&2
        exit 2
        ;;
esac

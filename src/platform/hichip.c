/* hichip.c - HiChip E3100 (R36S V2.7 clone, MIPS 74Kc) platform implementation */
#include "platform.h"
#include <stdio.h>

static const ArcadiaPlatform k_hichip = {
    .soc_id = "hichip",
    .default_name = "R36S V2.7",
    .default_chip = "HC16E3100",
    .games_root = "/sdcard/nzeus/games",
    .usbmode_sh = "/usr/local/lib/nzeus/deck-bin/nzeus-usbmode.sh",
    .usbmtp_sh = "/usr/local/lib/nzeus/usbmtp/usb-mtp.sh",
    .usbpad_sh = "/usr/local/lib/nzeus/usbpad/arcadia-usbpad.sh",
    .has_speaker_sysfs = 1,
    .default_swap_lr_music = 1,
    .default_shared_sticks = 1,
};

const ArcadiaPlatform *arcadia_platform_info(void) { return &k_hichip; }

int arcadia_platform_set_speaker(int on) {
    FILE *f = fopen("/sys/bus/platform/devices/1880a000.audio/headphones", "r");
    if (!f) return -1;
    char line[96] = "";
    int level = 1, plugged = 0, in = 0;
    int ok = fgets(line, sizeof line, f) &&
             sscanf(line, "level=%d plugged_level=%d in=%d", &level, &plugged, &in) == 3;
    fclose(f);
    if (!ok) return -1;
    FILE *w = fopen("/sys/bus/platform/devices/1880a000.audio/headphones", "w");
    if (!w) return -1;
    fputs(on ? "off\n" : (level ? "1\n" : "0\n"), w);
    fclose(w);
    return 0;
}

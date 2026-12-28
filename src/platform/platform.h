/* platform.h - Hardware Abstraction Layer for Project Arcadia multi-SoC ports.
 * Isolates SoC-specific speaker amp, USB gadget, and storage defaults from arcadia-home. */
#ifndef ARCADIA_PLATFORM_H
#define ARCADIA_PLATFORM_H

typedef struct {
    const char *soc_id;       /* "hichip" | "rk3326" | "a33" */
    const char *default_name; /* e.g. "R36S V2.7" */
    const char *default_chip; /* e.g. "HC16E3100" */
    const char *games_root;   /* e.g. "/sdcard/nzeus/games" */
    const char *usbmode_sh;   /* NULL if unsupported on target */
    const char *usbmtp_sh;    /* NULL if unsupported on target */
    const char *usbpad_sh;    /* NULL if unsupported on target */
    int has_speaker_sysfs;
    int default_swap_lr_music;
    int default_shared_sticks;
} ArcadiaPlatform;

const ArcadiaPlatform *arcadia_platform_info(void);
int arcadia_platform_set_speaker(int on);

#endif

/* a33.c - Allwinner A33 (GA36-MB clone, armv7hf) platform stub (experimental overlay) */
#include "platform.h"

static const ArcadiaPlatform k_a33 = {
    .soc_id = "a33",
    .default_name = "R36S (GA36-A33)",
    .default_chip = "Allwinner A33",
    .games_root = "/storage/roms",
    .usbmode_sh = 0,
    .usbmtp_sh = 0,
    .usbpad_sh = 0,
    .has_speaker_sysfs = 0,
    .default_swap_lr_music = 0,
    .default_shared_sticks = 0,
};

const ArcadiaPlatform *arcadia_platform_info(void) { return &k_a33; }

/* sunxi audio codec routing is managed via ALSA controls on Allwinner A33 (physical test pending). */
int arcadia_platform_set_speaker(int on) { (void)on; return 0; }

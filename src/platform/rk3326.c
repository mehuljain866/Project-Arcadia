/* rk3326.c - Rockchip RK3326 (R36S / R36H, aarch64) platform stub (experimental overlay) */
#include "platform.h"

static const ArcadiaPlatform k_rk3326 = {
    .soc_id = "rk3326",
    .default_name = "R36S / R36H",
    .default_chip = "RK3326",
    .games_root = "/roms",
    .usbmode_sh = 0,
    .usbmtp_sh = 0,
    .usbpad_sh = 0,
    .has_speaker_sysfs = 0,
    .default_swap_lr_music = 0,
    .default_shared_sticks = 0,
};

const ArcadiaPlatform *arcadia_platform_info(void) { return &k_rk3326; }

/* RK817 codec handles headphone jack detection automatically in kernel on RK3326. */
int arcadia_platform_set_speaker(int on) { (void)on; return 0; }

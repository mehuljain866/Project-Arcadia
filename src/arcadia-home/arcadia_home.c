/* arcadia_home.c v3 - Arcadia OS Nintendo Switch-style HOME Menu & System Apps (640x480)
 * Fast, cached, pure C frontend for HiChip E3100 (MIPS 74Kc, 128 MB RAM).
 *
 * Includes:
 *  - Switch HOME Menu (Basic White & Basic Black themes, pulsing cyan focus + inner gap)
 *  - Crisp anti-aliased SDF vector icons, re-cropped RGBA console avatars, USB trident icon
 *  - Rolling 16-sample smoothed battery % + charging bolt (with HiChip stock_levels fallback)
 *  - L1/R1 console cycling (skips empty consoles), single-tap A launch w/ zoom transition
 *  - Hold A / START -> Authentic Switch "+" Software Options (cover left, actions right)
 *  - Full-screen Split-Pane System Settings (real NZEUS hardware: r36s-avp/pwm backlight,
 *    ALSA controlC0 Master Playback Volume, speaker switch, Date/Time, nzeus-usbmode.sh +
 *    usb-mtp.sh, Storage/RAM/CardHealth/zram, System Info, Power)
 *  - Interactive Album (4-col thumbnail grid + fullscreen viewer), Files browser, Media browser
 *  - Power Menu translucent overlay
 */
#define _GNU_SOURCE
#include <ctype.h>
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <glob.h>
#include <linux/fb.h>
#include <linux/input.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <sys/reboot.h>
#include <sys/stat.h>
#include <sys/statvfs.h>
#include <sys/utsname.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>
#include <sound/asound.h>

#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_PNG
#define STBI_ONLY_JPEG
#define STBI_ONLY_BMP
#include "stb_image.h"

#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "stb_image_write.h"

#define STB_TRUETYPE_IMPLEMENTATION
#include "stb_truetype.h"

#define SCR_W 640
#define SCR_H 480

#define TILE_SZ 152
#define TILE_GAP 16
#define TILE_Y 130
#define DOCK_COUNT 9
#define DOCK_R 23
#define DOCK_CY 368
#define DOCK_GAP 10
#define MAX_GAMES 512
#define MAX_CONSOLES 23
#define ICON_SZ 64
#define MAX_MEDIA 512
#define MAX_FILES 160
#define MAX_ALBUM 96

#define CONFIG_PATH "/data/arcadia/config.ini"
#define FAVS_PATH "/data/arcadia/favorites.txt"
#define PLAYTIME_PATH "/data/arcadia/playtime.txt"
#define LASTGAME_PATH "/data/arcadia/last_game.txt"
#define STATS_SD_PATH "/sdcard/nzeus/games/arcadia_stats.txt"
#define STATES_SD_DIR "/sdcard/nzeus/games/states"
#define ZRAM_OFF_FILE "/data/nzeus/deck/nzeus/zram-off"

typedef struct { uint8_t r, g, b; } Color;

typedef struct {
    Color bg;
    Color card;
    Color card_ghost;
    Color circle;
    Color circle_shadow;
    Color text;
    Color muted;
    Color accent;
    Color accent_hi;
    Color divider;
    Color modal_bg;
    Color sidebar_bg;
    Color row_sel;
    Color chip_bg;
} Theme;

static const Theme THEME_LIGHT = {
    .bg            = {235, 235, 235}, /* #EBEBEB Switch Basic White */
    .card          = {246, 246, 246},
    .card_ghost    = {220, 220, 220},
    .circle        = {255, 255, 255},
    .circle_shadow = {196, 196, 196},
    .text          = {45,  45,  45},  /* #2D2D2D */
    .muted         = {110, 110, 110},
    .accent        = {0,   162, 210}, /* Deeper crisp cyan for Light BG readability */
    .accent_hi     = {10,  195, 240},
    .divider       = {200, 200, 200},
    .modal_bg      = {250, 250, 250},
    .sidebar_bg    = {224, 224, 224},
    .row_sel       = {232, 248, 253},
    .chip_bg       = {215, 215, 215},
};

static const Theme THEME_DARK = {
    .bg            = {45,  45,  45},  /* #2D2D2D Switch Basic Black */
    .card          = {56,  56,  56},
    .card_ghost    = {62,  62,  62},
    .circle        = {62,  62,  62},
    .circle_shadow = {26,  26,  26},
    .text          = {255, 255, 255},
    .muted         = {168, 168, 168},
    .accent        = {10,  185, 230}, /* #0AB9E6 */
    .accent_hi     = {108, 230, 255},
    .divider       = {78,  78,  78},
    .modal_bg      = {40,  40,  40},
    .sidebar_bg    = {52,  52,  52},
    .row_sel       = {32,  68,  80},
    .chip_bg       = {66,  66,  66},
};

static const Theme THEME_GLOW = {
    .bg            = {20,  21,  28},  /* Deep OLED charcoal-indigo so glows pop */
    .card          = {32,  34,  44},
    .card_ghost    = {34,  36,  48},
    .circle        = {72,  76,  88},
    .circle_shadow = {10,  11,  16},
    .text          = {255, 255, 255},
    .muted         = {182, 188, 204},
    .accent        = {110, 224, 255},
    .accent_hi     = {235, 248, 255},
    .divider       = {62,  66,  80},
    .modal_bg      = {28,  30,  40},
    .sidebar_bg    = {24,  26,  34},
    .row_sel       = {42,  54,  78},
    .chip_bg       = {48,  52,  66},
};

typedef struct {
    const char *id;
    const char *label;
    const char *full_name;
    const char *core_rel;
    Color badge;
} ConsoleDef;

static const ConsoleDef CONSOLES[MAX_CONSOLES] = {
    { "all",          "All Games", "All Games",           NULL,                                                    { 10, 185, 230} },
    { "gba",          "GBA",       "Game Boy Advance",    "retro-gpsp/gpsp_libretro.so",                           { 98,  84, 212} },
    { "gbc",          "GBC",       "Game Boy Color",      "retro-gambatte/gambatte_libretro.so",                   {232, 158,  28} },
    { "gb",           "GB",        "Game Boy",            "retro-gambatte/gambatte_libretro.so",                   {106, 120, 136} },
    { "nes",          "NES",       "Nintendo NES",        "retro-fceumm/fceumm_libretro.so",                       {220,  58,  64} },
    { "snes",         "SNES",      "Super Nintendo",      "retro-snes9x2005/snes9x2005_libretro.so",               {128,  88, 198} },
    { "megadrive",    "MD",        "Sega Mega Drive",     "retro-genesis-plus-gx/genesis_plus_gx_libretro.so",     { 42, 126, 220} },
    { "psx",          "PS1",       "PlayStation",         NULL,                                                    { 48, 162, 124} },
    { "mastersystem", "SMS",       "Sega Master System",  "retro-genesis-plus-gx/genesis_plus_gx_libretro.so",     { 28,  96, 196} },
    { "gamegear",     "GG",        "Sega Game Gear",      "retro-genesis-plus-gx/genesis_plus_gx_libretro.so",     { 64, 152, 224} },
    { "pce",          "PCE",       "PC Engine / TG-16",   "retro-mednafen-pce-fast/mednafen_pce_fast_libretro.so", {232, 112,  42} },
    { "atari2600",    "2600",      "Atari 2600",          "retro-stella2014/stella2014_libretro.so",               {208,  68,  48} },
    { "atari7800",    "7800",      "Atari 7800",          "retro-prosystem/prosystem_libretro.so",                 {190,  52,  68} },
    { "wonderswan",   "WS",        "WonderSwan",          "retro-mednafen-wswan/mednafen_wswan_libretro.so",       { 52, 168, 188} },
    { "arcade",       "ARC",       "Arcade / Neo Geo",    "retro-mame2000/mame2000_libretro.so",                   {228, 168,  28} },
    { "pico8",        "PICO-8",    "PICO-8 / TIC-80",     "retro-fake08/fake08_libretro.so",                       {255,  72, 118} },
    { "native",       "NATIVE",    "Native C Ports",      NULL,                                                    { 34, 184, 112} },
    { "java",         "JAVA",      "Java ME (J2ME)",      "retro-j2me/nano_j2me_libretro.so",                      {234, 128,  32} },
    { "n64",          "N64",       "Nintendo 64",         "retro-parallel-n64/parallel_n64_libretro.so",           { 44, 174,  92} },
    { "nds",          "NDS",       "Nintendo DS",         "retro-melonds/melonds_libretro.so",                     { 92, 118, 224} },
    { "dreamcast",    "DC",        "Sega Dreamcast",      "retro-flycast/flycast_libretro.so",                     {236, 126,  38} },
    { "psp",          "PSP",       "PlayStation Portable","retro-ppsspp/ppsspp_libretro.so",                       { 68, 134, 214} },
    { "sega32x",      "32X",       "Sega 32X / CD",       "retro-picodrive/picodrive_libretro.so",                 {182,  66, 148} },
};

/* ---------- Cached Rounded Font (Switch-like M PLUS Rounded 1c / Inter / DejaVu) ---------- */
#define FONT_SIZES 4
static const float FONT_PX[FONT_SIZES] = { 16.0f, 19.0f, 22.0f, 26.0f };
typedef struct {
    int w, h, xoff, yoff, adv;
    uint8_t *bmp;
} CachedGlyph;
static CachedGlyph g_glyphs[FONT_SIZES][96];
static int g_ascent[FONT_SIZES];
static int g_font_ok = 0;

#define FONT_CACHE_PATH "/data/arcadia/font_cache.bin"
static const uint32_t FONT_CACHE_MAGIC = 0x41524631u; /* ARF1 */

static int try_load_font_cache(uint32_t src_size, uint32_t src_mtime) {
    FILE *cf = fopen(FONT_CACHE_PATH, "rb");
    if (!cf) return 0;
    uint32_t hdr[4];
    if (fread(hdr, sizeof hdr, 1, cf) != 1 ||
        hdr[0] != FONT_CACHE_MAGIC || hdr[1] != FONT_SIZES ||
        hdr[2] != src_size || hdr[3] != src_mtime) {
        fclose(cf);
        return 0;
    }
    if (fread(g_ascent, sizeof g_ascent, 1, cf) != 1) { fclose(cf); return 0; }
    for (int s = 0; s < FONT_SIZES; s++) {
        for (int ch = 0; ch < 96; ch++) {
            int32_t meta[5];
            if (fread(meta, sizeof meta, 1, cf) != 1) { fclose(cf); return 0; }
            CachedGlyph *cg = &g_glyphs[s][ch];
            cg->w = meta[0]; cg->h = meta[1]; cg->xoff = meta[2]; cg->yoff = meta[3]; cg->adv = meta[4];
            int n = cg->w * cg->h;
            if (n > 0 && n < 65536) {
                cg->bmp = (uint8_t *)malloc((size_t)n);
                if (!cg->bmp || fread(cg->bmp, 1, (size_t)n, cf) != (size_t)n) { fclose(cf); return 0; }
            } else {
                cg->bmp = NULL;
            }
        }
    }
    fclose(cf);
    g_font_ok = 1;
    return 1;
}

static void save_font_cache(uint32_t src_size, uint32_t src_mtime) {
    mkdir("/data/arcadia", 0755);
    FILE *cf = fopen(FONT_CACHE_PATH, "wb");
    if (!cf) return;
    uint32_t hdr[4] = { FONT_CACHE_MAGIC, FONT_SIZES, src_size, src_mtime };
    fwrite(hdr, sizeof hdr, 1, cf);
    fwrite(g_ascent, sizeof g_ascent, 1, cf);
    for (int s = 0; s < FONT_SIZES; s++) {
        for (int ch = 0; ch < 96; ch++) {
            CachedGlyph *cg = &g_glyphs[s][ch];
            int32_t meta[5] = { cg->w, cg->h, cg->xoff, cg->yoff, cg->adv };
            fwrite(meta, sizeof meta, 1, cf);
            int n = cg->w * cg->h;
            if (n > 0 && cg->bmp) fwrite(cg->bmp, 1, (size_t)n, cf);
        }
    }
    fclose(cf);
}

static void load_font(void) {
    const char *candidates[] = {
        "/usr/local/share/arcadia/font.ttf",
        "/usr/local/share/arcadia/font.otf",
        "MPLUSRounded1c-Bold.ttf",
        "MPLUSRounded1c-Medium.ttf",
        "/usr/share/fonts/opentype/inter/Inter-SemiBold.otf",
        "/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf",
        NULL
    };
    for (int i = 0; candidates[i]; i++) {
        struct stat st;
        if (stat(candidates[i], &st) != 0 || st.st_size <= 1024 || st.st_size >= 12 * 1024 * 1024) continue;
        /* Fast path: single fread() skips hundreds of stbtt Bezier rasterizations on E3100 boot! */
        if (try_load_font_cache((uint32_t)st.st_size, (uint32_t)st.st_mtime)) return;
        FILE *f = fopen(candidates[i], "rb");
        if (!f) continue;
        long sz = (long)st.st_size;
        uint8_t *buf = (uint8_t *)malloc((size_t)sz);
        if (buf && fread(buf, 1, (size_t)sz, f) == (size_t)sz) {
            stbtt_fontinfo font;
            if (stbtt_InitFont(&font, buf, 0)) {
                for (int s = 0; s < FONT_SIZES; s++) {
                    float scale = stbtt_ScaleForPixelHeight(&font, FONT_PX[s]);
                    int asc, desc, gap;
                    stbtt_GetFontVMetrics(&font, &asc, &desc, &gap);
                    g_ascent[s] = (int)(asc * scale);
                    for (int ch = 32; ch < 128; ch++) {
                        CachedGlyph *cg = &g_glyphs[s][ch - 32];
                        int adv, lsb;
                        stbtt_GetCodepointHMetrics(&font, ch, &adv, &lsb);
                        cg->adv = (int)roundf(adv * scale);
                        cg->bmp = stbtt_GetCodepointBitmap(&font, 0, scale, ch, &cg->w, &cg->h, &cg->xoff, &cg->yoff);
                    }
                }
                g_font_ok = 1;
                save_font_cache((uint32_t)st.st_size, (uint32_t)st.st_mtime);
                free(buf); /* Free raw TTF immediately to save RAM on 128 MB R36S! */
                fclose(f);
                return;
            }
        }
        free(buf);
        fclose(f);
    }
}

/* ---------- Console icons (RGBA PNGs, bilinear-scaled) ---------- */
static uint8_t *g_console_icons[MAX_CONSOLES]; /* ICON_SZ*ICON_SZ*4 RGBA */

static uint8_t *resize_rgba_bilinear(const uint8_t *src, int sw, int sh, int dw, int dh) {
    uint8_t *dst = (uint8_t *)malloc((size_t)dw * (size_t)dh * 4);
    if (!dst) return NULL;
    for (int y = 0; y < dh; y++) {
        float gy = ((float)y + 0.5f) * (float)sh / (float)dh - 0.5f;
        int y0 = (int)floorf(gy); if (y0 < 0) y0 = 0;
        int y1 = y0 + 1; if (y1 >= sh) y1 = sh - 1;
        float fy = gy - (float)y0; if (fy < 0.0f) fy = 0.0f;
        for (int x = 0; x < dw; x++) {
            float gx = ((float)x + 0.5f) * (float)sw / (float)dw - 0.5f;
            int x0 = (int)floorf(gx); if (x0 < 0) x0 = 0;
            int x1 = x0 + 1; if (x1 >= sw) x1 = sw - 1;
            float fx = gx - (float)x0; if (fx < 0.0f) fx = 0.0f;
            const uint8_t *p00 = src + (y0 * sw + x0) * 4;
            const uint8_t *p10 = src + (y0 * sw + x1) * 4;
            const uint8_t *p01 = src + (y1 * sw + x0) * 4;
            const uint8_t *p11 = src + (y1 * sw + x1) * 4;
            uint8_t *dp = dst + (y * dw + x) * 4;
            for (int c = 0; c < 4; c++) {
                float top = p00[c] * (1.0f - fx) + p10[c] * fx;
                float bot = p01[c] * (1.0f - fx) + p11[c] * fx;
                dp[c] = (uint8_t)(top * (1.0f - fy) + bot * fy + 0.5f);
            }
        }
    }
    return dst;
}

static void load_console_icons(void) {
    const char *dirs[] = { "/usr/local/share/arcadia/icons", "icons", NULL };
    for (int c = 0; c < MAX_CONSOLES; c++) {
        for (int d = 0; dirs[d]; d++) {
            char path[160];
            snprintf(path, sizeof path, "%s/%s.png", dirs[d], CONSOLES[c].id);
            int w, h, ch;
            unsigned char *img = stbi_load(path, &w, &h, &ch, 4);
            if (!img) continue;
            g_console_icons[c] = resize_rgba_bilinear(img, w, h, ICON_SZ, ICON_SZ);
            stbi_image_free(img);
            break;
        }
    }
}

/* ---------- Console sprite (Samsung-style System Info) ---------- */
static uint8_t *g_r36s_img = NULL;
static int g_r36s_w = 0, g_r36s_h = 0;

static void load_r36s_sprite(void) {
    const char *paths[] = {
        "/sdcard/nzeus/r36s.png",
        "/usr/local/share/arcadia/r36s.png",
        "r36s.png",
        NULL
    };
    for (int i = 0; paths[i]; i++) {
        int w, h, ch;
        unsigned char *img = stbi_load(paths[i], &w, &h, &ch, 4);
        if (!img) continue;
        float sc = fminf(124.0f / (float)w, 168.0f / (float)h);
        int dw = (int)(w * sc + 0.5f), dh = (int)(h * sc + 0.5f);
        if (dw < 1) dw = 1;
        if (dh < 1) dh = 1;
        g_r36s_img = resize_rgba_bilinear(img, w, h, dw, dh);
        g_r36s_w = dw;
        g_r36s_h = dh;
        stbi_image_free(img);
        return;
    }
}

static inline void put_px(int x, int y, Color c, uint8_t a);

static void blit_rgba(int x, int y, const uint8_t *rgba, int w, int h) {
    if (!rgba) return;
    for (int j = 0; j < h; j++) {
        int py = y + j;
        if ((unsigned)py >= SCR_H) continue;
        const uint8_t *row = rgba + j * w * 4;
        for (int i = 0; i < w; i++) {
            uint8_t a = row[i * 4 + 3];
            if (a > 4) put_px(x + i, py, (Color){row[i*4], row[i*4+1], row[i*4+2]}, a);
        }
    }
}

/* ---------- Framebuffer & App State ---------- */
static uint8_t g_fb[SCR_W * SCR_H * 4];
static uint16_t g_fb16[SCR_W * SCR_H]; /* Fast native RGB565 copy for 16bpp /dev/fb0! */
static int g_need_full_redraw = 1;
static float g_fade_in_t = 0.0f;

typedef struct {
    char path[256];
    char title[96];
    char stem[128];
    int console_idx;
    int fav;
    uint32_t size_kb;
    uint32_t playtime_sec;
    uint8_t *cover; /* TILE_SZ*TILE_SZ*3 RGB */
    int cover_tried;
    Color glow[4]; /* TL, TR, BL, BR sampled ambilight colors */
    int glow_ready;
} GameEntry;

static char g_last_game_path[256] = "";
static pid_t g_music_pid = -1;
static int g_music_cmd_fd = -1;
static int g_music_out_fd = -1;
static int g_music_idx = -1;
static int g_music_paused = 0;
static int g_music_view = 0; /* 0 = list, 1 = iPod Classic Now Playing, 2 = Full Lyrics, 3 = Cover Flow */
static int g_swap_lr_music = 1; /* 1 = flip L1/R1 & L2/R2 in Music for R36S V2.7 clone shoulder polarity */
static char g_console_product[48] = "R36S V2.7";
static char g_console_model[48]   = "HC16E3100";
static char g_console_soc[32]     = "hichip";
static int g_console_has_shared_sticks = 1;
static int g_has_rtc = 0;
static int g_bat_adc_raw = -1, g_bat_ref_raw = -1, g_bat_chg_raw = -1;
static char g_bat_status_str[24] = "";

static void trim_nl(char *s) {
    char *p = strpbrk(s, "\r\n");
    if (p) *p = '\0';
}

static void load_console_conf(void) {
    /* 1. Try explicit per-console config (/etc/arcadia/console.conf or /etc/nzeus/console.conf) */
    const char *paths[2] = { "/etc/arcadia/console.conf", "/etc/nzeus/console.conf" };
    int loaded = 0;
    for (int i = 0; i < 2 && !loaded; i++) {
        FILE *f = fopen(paths[i], "r");
        if (!f) continue;
        loaded = 1;
        char ln[192];
        while (fgets(ln, sizeof ln, f)) {
            trim_nl(ln);
            if (!ln[0] || ln[0] == '#') continue;
            char *eq = strchr(ln, '=');
            if (!eq) continue;
            *eq = '\0';
            char *k = ln, *v = eq + 1;
            if (!strcmp(k, "product") || !strcmp(k, "NAME"))
                snprintf(g_console_product, sizeof g_console_product, "%s", v);
            else if (!strcmp(k, "model") || !strcmp(k, "SOC"))
                snprintf(g_console_model, sizeof g_console_model, "%s", v);
            else if (!strcmp(k, "soc_family") || !strcmp(k, "BOARD"))
                snprintf(g_console_soc, sizeof g_console_soc, "%s", v);
            else if (!strcmp(k, "swap_lr_music"))
                g_swap_lr_music = (atoi(v) != 0);
            else if (!strcmp(k, "shared_sticks"))
                g_console_has_shared_sticks = (atoi(v) != 0);
            else if (!strcmp(k, "has_rtc"))
                g_has_rtc = (atoi(v) != 0);
        }
        fclose(f);
    }
    if (loaded) return;

    /* 2. Auto-detect via /proc/device-tree/model when running without console.conf */
    FILE *mf = fopen("/proc/device-tree/model", "r");
    if (mf) {
        char md[128] = "";
        size_t n = fread(md, 1, sizeof md - 1, mf);
        fclose(mf);
        md[n] = '\0';
        trim_nl(md);
        if (strcasestr(md, "rk3326") || strcasestr(md, "r36s-v12") || strcasestr(md, "r36h") ||
            strcasestr(md, "rg351") || strcasestr(md, "r35s")) {
            snprintf(g_console_product, sizeof g_console_product, "%s",
                     strcasestr(md, "r36h") ? "R36H" : "R36S (RK3326)");
            snprintf(g_console_model, sizeof g_console_model, "RK3326");
            snprintf(g_console_soc, sizeof g_console_soc, "rk3326");
            g_swap_lr_music = 0;
            g_console_has_shared_sticks = 0;
        } else if (strcasestr(md, "a33") || strcasestr(md, "sun8i") || strcasestr(md, "ga36")) {
            snprintf(g_console_product, sizeof g_console_product, "R36S (GA36-A33)");
            snprintf(g_console_model, sizeof g_console_model, "Allwinner A33");
            snprintf(g_console_soc, sizeof g_console_soc, "a33");
            g_swap_lr_music = 0;
            g_console_has_shared_sticks = 0;
        } else if (md[0] && !strcasestr(md, "hc16") && !strcasestr(md, "hichip")) {
            snprintf(g_console_product, sizeof g_console_product, "%.40s", md);
            g_swap_lr_music = 0;
            g_console_has_shared_sticks = 0;
        }
    }
}

#define MAX_CF_CACHE 16
#define CF_SZ 128
typedef struct {
    int media_idx;
    uint8_t *rgb; /* CF_SZ x CF_SZ x 3 */
} CfThumb;
static CfThumb g_cf_cache[MAX_CF_CACHE];
static int g_cf_count = 0;
static float g_music_pos_sec = 0.0f;
static float g_music_dur_sec = 0.0f;
static uint64_t g_music_poll_ms = 0;
static char g_music_out_buf[512];
static int g_music_out_len = 0;
static char g_music_title[96] = "";
static char g_music_artist[64] = "";
static char g_music_album[64] = "";
static uint8_t *g_music_cover = NULL; /* 220x220 RGB */
static Color g_music_glow = { 62, 162, 245 };
#define MUSIC_COV_SZ 220
#define MAX_LRC_LINES 256
typedef struct { float time_sec; char text[96]; } LrcLine;
static LrcLine g_lrc[MAX_LRC_LINES];
static int g_lrc_count = 0;
static int g_music_seek_badge = 0;
static float g_music_seek_badge_t = 0.0f;
static float g_wheel_prev_ang = 0.0f;
static float g_wheel_accum = 0.0f;
static int g_wheel_active = 0;
static int g_music_tilt_dir = 0;
static uint64_t g_music_tilt_next_ms = 0;
static uint64_t g_music_seek_key_next_ms = 0;
static int g_music_seek_key_held = 0;

static GameEntry g_games[MAX_GAMES];
static int g_game_count = 0;
static int g_filtered[MAX_GAMES];
static int g_filtered_count = 0;
static int g_active_consoles[MAX_CONSOLES + 1];
static int g_active_count = 1;
static int g_l1_held_ui = 0;
static int g_r1_held_ui = 0;

static int g_active_pos = 0;
static int g_console_filter = 0;
static float g_filter_fade = 0.0f;
static int g_zone = 0; /* 0 = game row, 1 = circular dock */
static int g_sel_game = 0;
static int g_sel_dock = 0;
static float g_scroll_x = 0.0f;
static float g_pulse_t = 0.0f;
static float g_app_anim = 1.0f; /* 0..1 open transition */

enum ScreenMode {
    SCR_HOME = 0,
    SCR_OPTIONS,
    SCR_SETTINGS,
    SCR_POWER,
    SCR_SLIDE_POWER,
    SCR_ALBUM,
    SCR_FILES,
    SCR_CINEMA,
    SCR_BROWSER,
    SCR_CONTROLLER,
    SCR_MEDIA,
    SCR_CONFIRM,
    SCR_INFO,
    SCR_SLOTS,
    SCR_SEARCH,
};
static int g_loop_games = 0; /* Wrap after last game on Home (toggle in Settings -> Theme) */
static int g_sel_chord_used = 0;
static char g_search_query[48] = "";
static int g_search_row = 0;
static int g_search_col = 0;
static int g_screen = SCR_HOME;
static int g_prev_screen = SCR_HOME;
static int g_opt_sel = 0;
static int g_slot_sel = 0; /* 0..2 => Slot 1..3 */
static int g_active_slot = 1; /* 1..3 */
static int g_power_sel = 0;

typedef struct {
    int exists;
    uint32_t total_bytes;
    int has_thumb;
    uint8_t *thumb; /* 160x120 RGB */
    int thumb_tried;
    int imported;
} SlotInfo;
static SlotInfo g_slots[3];
static int g_slot_game_idx = -1;

/* Slide-to-Power-Off & Power button state */
static float g_slide_pos = 0.0f;
static int g_slide_right_key = 0;
static int g_slide_right_axis = 0;
static int g_pwr_held = 0;
static int g_pwr_long_fired = 0;
static uint64_t g_pwr_down_ms = 0;
static uint64_t g_last_wake_ms = 0;
static int g_abs_x_min = -32768, g_abs_x_max = 32767;
static int g_abs_y_min = -32768, g_abs_y_max = 32767;
static int g_stick_dir_x = 0, g_stick_dir_y = 0;
static int g_rep_key = 0;
static int g_rep_dirty_cfg = 0;
static uint64_t g_rep_next_ms = 0;
static uint64_t g_voldown_last_ms = 0;
static int g_fbfd = -1;

/* Switch-style Volume/Brightness HUD + Screenshot flash + One UI Charging overlay */
static float g_vol_hud_t = 0.0f;
static float g_bri_hud_t = 0.0f;
static int g_fn_held = 0;
static float g_flash_t = 0.0f;
static int g_sel_held_ui = 0;
static float g_charge_anim_t = 0.0f;
static int g_prev_charging = -1;
static int g_screen_off_sec = 120; /* 0=Off, 30, 60, 120, 300 */
static int g_sleep_off_min = 5;    /* 0=Off, 1, 5, 10, 30 */
static int g_show_clock = 0;       /* Auto-enabled when hardware RTC is detected (A33/RK3326), OFF on HiChip */
static int g_show_clock_user_set = 0;
static int g_has_bt = 0;
static int g_bat_damp_init = 0;
static uint64_t g_ui_fn_last_tap_ms = 0;
static uint64_t g_ui_fn_down_ms = 0;
static int g_ui_fn_chord_used = 0;
static int g_ui_fn_taskmgr_fired = 0;

static int launch_task_manager(pid_t game_pid) {
    const char *bins[3] = {
        "/usr/local/bin/arcadia-taskmgr",
        "/storage/arcadia/bin/arcadia-taskmgr",
        "./arcadia-taskmgr"
    };
    const char *bin = NULL;
    for (int i = 0; i < 3; i++) {
        if (access(bins[i], X_OK) == 0) { bin = bins[i]; break; }
    }
    if (!bin) return -1;
    pid_t tp = fork();
    if (tp == 0) {
        if (game_pid > 0) {
            char pbuf[24];
            snprintf(pbuf, sizeof pbuf, "%d", (int)game_pid);
            execl(bin, "arcadia-taskmgr", "--game-pid", pbuf, (char *)NULL);
        } else {
            execl(bin, "arcadia-taskmgr", (char *)NULL);
        }
        _exit(127);
    }
    if (tp < 0) return -1;
    int st = 0;
    waitpid(tp, &st, 0);
    g_fn_held = 0;
    g_ui_fn_down_ms = 0;
    g_ui_fn_last_tap_ms = 0;
    g_need_full_redraw = 1;
    return WIFEXITED(st) ? WEXITSTATUS(st) : 0;
}
static uint64_t g_last_input_ms = 0;
static int g_screen_dimmed = 0;
static char g_wallpaper_path[256] = "";
static int g_wallpaper_mode = 0; /* 0 = None, 1 = Solid Color, 2 = Image */
static int g_wallpaper_fit = 0;  /* 0 = Fit (full image + blurred fill), 1 = Fill (crop) */
static int g_wallpaper_color_idx = 0;
static uint8_t *g_wallpaper_img = NULL; /* 640x480 RGB pre-fitted & smoothly scaled once on load */
static int g_wp_menu_open = 0;
static int g_wp_menu_sel = 0;
static int g_album_pick_wp = 0; /* 1 = opened from Settings > Wallpaper > Pick Media */
static int g_album_menu = 0;
static int g_album_menu_sel = 0;

static const struct { const char *name; Color c; } WP_SOLIDS[6] = {
    { "Soft Blue",  {196, 222, 246} },
    { "Mint",       {196, 238, 220} },
    { "Lavender",   {220, 210, 242} },
    { "Peach",      {248, 220, 200} },
    { "Slate",      { 56,  66,  80} },
    { "Deep Teal",  { 26,  66,  76} },
};

/* Toast notification */
static char g_toast[96];
static float g_toast_t = 0.0f;

/* Info & Confirm dialogs */
static char g_info_title[64];
static char g_info_lines[5][96];
static int g_info_count = 0;
static char g_confirm_msg[128];
static int g_confirm_sel = 1; /* default No for safety */
static int g_confirm_action = 0; /* 1=usb_host, 2=reboot, 3=poweroff, 4=restart_ui, 5=desktop */

/* Settings state (real NZEUS hardware!) */
enum { SET_THEME = 0, SET_DISPLAY, SET_TIME, SET_USB, SET_STORAGE, SET_ABOUT, SET_POWER, SET_CAT_COUNT };
static int g_set_cat = 0;
static int g_set_row = 0;
static int g_set_in_pane = 0;
static int g_dark = 0; /* 0=Basic White, 1=Basic Black, 2=OLED Glow */
static int g_theme_glow = 0; /* 1=ambient cover & dock icon glows */

static const Theme *active_theme(void) {
    if (g_dark == 2) return &THEME_GLOW;
    if (g_dark == 1) return &THEME_DARK;
    return &THEME_LIGHT;
}
static int g_brightness = 80;
static int g_volume = 70;
static int g_speaker_on = 1;
static int g_usb_host_mode = 0;
static int g_usb_mtp_on = 1;
static int g_usb_pc_conn = 0;
static int g_usb_devices = 0;
static char g_usb_ip[24] = "none";
static int g_tz_offset = 0;
static char g_kernel_str[64] = "";

/* ---------- Offline Cinema / ArcadiaFlix (Netflix Mobile iOS-inspired UI) ---------- */
#define MAX_CIN_ITEMS 48
#define MAX_CIN_EPS 120
#define CIN_POSTER_CACHE 16
#define CINEMA_ROOT "/sdcard/nzeus/games/cinema"

typedef struct {
    int season;
    int episode;
    char title[80];
    char overview[220];
    char duration[24];
    char path[384];
} CinEp;

typedef struct {
    int is_show; /* 1=show, 0=movie */
    char dir[320];
    char title[80];
    char year[12];
    char rating[12];
    char genres[80];
    char cast[120];
    char overview[360];
    char imdb[20];
    char movie_path[384];
    int ep_count;
    int season_count;
    int seasons[12];
    int poster_idx;
} CinItem;

typedef struct {
    int item_idx;
    unsigned char *rgb;
    int w, h;
} CinTex;

static CinItem g_cin_items[MAX_CIN_ITEMS];
static int g_cin_count = 0;
static int g_cin_view_idx[MAX_CIN_ITEMS];
static int g_cin_view_count = 0;
static int g_cin_filter = 0; /* 0=All, 1=TV Shows, 2=Movies */
static int g_cin_sel = 0;
static int g_cin_scroll = 0;
static int g_cin_mode = 0;   /* 0=Home feed, 1=Detail/Episodes */
static int g_cin_season_sel = 0;
static CinEp g_cin_eps[MAX_CIN_EPS];
static int g_cin_ep_count = 0;
static int g_cin_ep_view[MAX_CIN_EPS];
static int g_cin_ep_view_count = 0;
static int g_cin_ep_sel = 0;
static int g_cin_ep_scroll = 0;
static CinTex g_cin_posters[CIN_POSTER_CACHE];
static int g_cin_poster_n = 0;
static unsigned char *g_cin_hero_rgb = NULL;
static int g_cin_hero_w = 0, g_cin_hero_h = 0, g_cin_hero_item = -1;

/* ---------- Offline Web Browser (Rich .arcweb v2 + Edge-Mobile Reading Mode) ---------- */
#define MAX_WEB_PAGES 64
#define MAX_WEB_LINES 1400
#define MAX_WEB_IMGS  12
typedef struct {
    char path[256];
    char fname[96];
    char title[96];
    char domain[64];
    char saved[24];
    char readtime[32];
} WebPage;
/* Inline rich-text style bitmask per rendered character */
#define WS_BOLD   0x01
#define WS_ITALIC 0x02
#define WS_UNDER  0x04
#define WS_STRIKE 0x08
#define WS_CODE   0x10
#define WS_LINK   0x20
#define WS_DIM    0x40

typedef struct {
    uint8_t kind; /* 0=body, 1=h1, 2=h2, 3=bullet, 4=quote, 5=link, 6=blank, 7=h3, 8=img, 9=kv, 10=hr, 11=codeblock */
    char text[140];
    uint8_t style[140];
    char target[128]; /* link file, image rel path, or kv label */
    int16_t y, h;
    int16_t img_idx;
} WebLine;
typedef struct {
    char rel[128];
    uint8_t *rgb;
    int w, h;
} WebImg;
typedef struct {
    uint8_t kind;
    char raw[720];
    char target[128];
} WebRawBlock;
#define MAX_WEB_RAW 320

static WebPage g_web_pages[MAX_WEB_PAGES];
static int g_web_count = 0;
static int g_web_sel = 0;
static int g_web_scroll = 0;
static int g_web_mode = 0; /* 0=list, 1=reader */
static char g_web_cur_path[256] = "";
static char g_web_cur_dir[256] = "";
static char g_web_cur_title[96] = "";
static char g_web_cur_site[64] = "";
static char g_web_cur_url[192] = "";
static char g_web_cur_readtime[32] = "";
static WebRawBlock g_web_raw[MAX_WEB_RAW];
static int g_web_raw_count = 0;
static WebLine g_web_lines[MAX_WEB_LINES];
static int g_web_line_count = 0;
static int g_web_scroll_y = 0;
static int g_web_total_h = 0;
static WebImg g_web_imgs[MAX_WEB_IMGS];
static int g_web_img_count = 0;
static int g_web_hist_idx = 0;
static char g_web_hist[8][256];
/* Edge-Mobile Reader Mode settings */
static int g_web_reader_theme = 1;   /* 0=Match OS, 1=Paper, 2=Sepia, 3=Night */
static int g_web_reader_size = 0;    /* 0=Small (16px), 1=Medium (19px), 2=Large (22px) */
static int g_web_reader_spacing = 1; /* 0=Compact, 1=Normal, 2=Relaxed */
static int g_web_reader_margin = 0;  /* 0=Wide, 1=Focus */
static int g_web_reader_images = 1;  /* 1=Show images, 0=Text only */
static int g_web_reader_full = 0;    /* 1=Fullscreen reading chrome hidden */
static int g_web_menu_open = 0;      /* 1=Aa Reader Mode sheet open */
static int g_web_menu_sel = 0;       /* 0..4 */

/* ---------- Wired PC Controller & Stream Deck App (Composite FunctionFS USB HID) ---------- */
#define DECK_COUNT 12
typedef struct {
    char label[20];
    char sub[20];
    int is_media; /* 0 = KEY mod code, 1 = MEDIA usage, 2 = MACRO sequence */
    unsigned int mod;
    unsigned int code;
    char macro[512];
} DeckKey;
static DeckKey g_deck_keys[DECK_COUNT];
static int g_pad_state = 0; /* 0=off, 1=waiting, 2=connected, -1=error */
static int g_pad_deck_mode = 0; /* 0=Gamepad, 1=Stream Deck */
static int g_deck_sel = 0;
static float g_deck_flash_t = 0.0f;
static char g_pad_msg[96] = "Switching USB mode...";
static int g_pad_btns[11]; /* 0:A 1:B 2:X 3:Y 4:L1 5:R1 6:L2 7:R2 8:SEL 9:ST 10:FN */
static int g_pad_up = 0, g_pad_dn = 0, g_pad_lt = 0, g_pad_rt = 0;
static float g_pad_lx = 0.0f, g_pad_ly = 0.0f, g_pad_rx = 0.0f, g_pad_ry = 0.0f;
static uint64_t g_pad_exit_ms = 0;
static uint64_t g_pad_poll_ms = 0;
static int g_pad_screen_off = 0;         /* 1 = real backlight off while USB controller/deck stays live */
static uint64_t g_pad_fn_last_tap_ms = 0;
static uint64_t g_pad_fn_down_ms = 0;
static int g_pad_fn_chord_used = 0;
static int g_pad_fn_long_fired = 0;

/* 4 Saved Controller Profiles (inspired by r36s-padlink, MIT):
 * Layout swap (Xbox/Nintendo/PlayStation), per-button remapping & Turbo (5/10/15/20 Hz) */
#define PAD_PROFILE_COUNT 4
#define PAD_PROFILES_SD   "/sdcard/nzeus/games/pad_profiles.ini"
#define PAD_PROFILES_DATA "/data/arcadia/pad_profiles.ini"
typedef struct {
    int layout;            /* 0=Xbox (position), 1=Nintendo (A<->B, X<->Y), 2=PlayStation */
    int dpad_mode;         /* 0=Left Stick, 1=D-Pad, 2=Both */
    int turbo_hz;          /* 0, 5, 10, 15, 20 */
    unsigned int turbo_mask;
    int map[11];           /* physical 0..10 -> output 0..10 */
} PadProfile;
static PadProfile g_pad_profs[PAD_PROFILE_COUNT];
static int g_pad_prof_idx = 0;
static int g_pad_menu_open = 0;
static int g_pad_menu_row = 0;    /* 0:Profile 1:Layout 2:DPad 3:TurboHz 4:TurboBtns 5:Remap 6:Reset */
static int g_pad_menu_btn = 0;    /* cursor inside TurboBtns (0..7) or Remap (0..10) */

/* Album state: game folders + Favorites + Delete + Samsung Gallery filmstrip */
#define MAX_ALBUM_FOLDERS 32
#define ALBUM_FAVS_PATH "/data/arcadia/album_favs.txt"
typedef struct {
    char path[256];
    char name[64];
    char folder[64];
    int fav;
    uint8_t *thumb; /* 132x104 RGB */
    int thumb_tried;
} AlbumItem;
typedef struct {
    char name[64];
    int count;
    int cover_idx; /* index into g_all_album, or -1 */
} AlbumFolder;
static AlbumItem g_all_album[MAX_ALBUM];
static int g_all_album_count = 0;
static int g_album_view_idx[MAX_ALBUM];
static int g_album_count = 0;
static AlbumFolder g_album_folders[MAX_ALBUM_FOLDERS];
static int g_album_folder_count = 0;
static int g_album_mode = 0; /* 0 = folder grid, 1 = photo grid, 2 = fullscreen w/ filmstrip */
static int g_album_folder_sel = 0;
static char g_album_active_folder[64] = "All Photos";
static int g_album_sel = 0;
static int g_album_full_hud = 1;
static int g_album_confirm_del = 0;
static int g_album_del_sel = 1; /* default Cancel */
static int g_album_select_mode = 0;
static uint8_t g_album_marked[MAX_ALBUM];
static uint8_t *g_album_full_img = NULL;
static int g_album_fw = 0, g_album_fh = 0;
static int g_album_loaded = 0;
static char g_active_game_title[64] = "Screenshots";

/* Files browser state */
typedef struct {
    char name[96];
    int is_dir;
    uint32_t size_kb;
} FileItem;
static char g_file_dir[256] = "/sdcard";
static FileItem g_files[MAX_FILES];
static int g_file_count = 0;
static int g_file_sel = 0;
static int g_file_scroll = 0;

/* Media browser state */
static int g_media_tab = 0; /* 0 = Videos, 1 = Music */
static char g_media_paths[MAX_MEDIA][256];
static dev_t g_media_devs[MAX_MEDIA];
static ino_t g_media_inos[MAX_MEDIA];
static char g_media_real[MAX_MEDIA][256];
static int g_media_count = 0;
static int g_media_sel = 0;
static int g_media_scroll = 0;
static int g_media_select_mode = 0;
static uint8_t g_media_marked[MAX_MEDIA];
static int g_media_confirm_del = 0;
static int g_media_del_sel = 1;
static int g_has_mplayer = 0;

/* Input */
static int g_ev_fds[8];
static int g_ev_n = 0;
static int g_a_held = 0;
static int g_a_long_fired = 0;
static uint64_t g_a_down_ms = 0;
static int g_x_held = 0;
static int g_x_long_fired = 0;
static uint64_t g_x_down_ms = 0;

/* Smoothed battery & status */
static int g_bat_samples[16];
static int g_bat_idx = 0;
static int g_bat_filled = 0;
static int g_bat_smooth = 85;
static int g_charging = 0;
static int g_has_wifi = 0;
static int g_usb_configured = 0;
static uint64_t g_status_last_ms = 0;
static int g_fb_ready = 0;
static uint8_t *g_fb_map = NULL;
static int g_fb_bpp = 16, g_fb_stride = 1280, g_fb_w = 640, g_fb_h = 480;

static uint64_t now_ms(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000ULL + (uint64_t)(ts.tv_nsec / 1000000ULL);
}

static void show_toast(const char *msg) {
    snprintf(g_toast, sizeof g_toast, "%s", msg);
    g_toast_t = 2.6f;
}

static void set_screen(int scr) {
    g_prev_screen = g_screen;
    g_screen = scr;
    g_app_anim = 0.0f;
}

/* ---------- Fast 2D Software Rasterizer ---------- */
static inline void put_px(int x, int y, Color c, uint8_t a) {
    if ((unsigned)x >= SCR_W || (unsigned)y >= SCR_H || a == 0) return;
    uint8_t *p = g_fb + (y * SCR_W + x) * 4;
    if (a == 255) {
        p[0] = c.r; p[1] = c.g; p[2] = c.b; p[3] = 255;
    } else {
        int ia = 255 - a;
        p[0] = (uint8_t)((c.r * a + p[0] * ia) >> 8);
        p[1] = (uint8_t)((c.g * a + p[1] * ia) >> 8);
        p[2] = (uint8_t)((c.b * a + p[2] * ia) >> 8);
        p[3] = 255;
    }
}

static void fill_screen(Color c) {
    uint32_t pix = (uint32_t)c.r | ((uint32_t)c.g << 8) | ((uint32_t)c.b << 16) | 0xFF000000u;
    uint32_t *p = (uint32_t *)g_fb;
    for (int i = 0; i < SCR_W * SCR_H; i++) p[i] = pix;
}

static void fill_rect(int x, int y, int w, int h, Color c, uint8_t a) {
    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    if (x + w > SCR_W) w = SCR_W - x;
    if (y + h > SCR_H) h = SCR_H - y;
    if (w <= 0 || h <= 0) return;
    if (a == 255) {
        uint32_t pix = (uint32_t)c.r | ((uint32_t)c.g << 8) | ((uint32_t)c.b << 16) | 0xFF000000u;
        for (int j = 0; j < h; j++) {
            uint32_t *row = (uint32_t *)(g_fb + (y + j) * SCR_W * 4) + x;
            for (int i = 0; i < w; i++) row[i] = pix;
        }
    } else {
        for (int j = 0; j < h; j++)
            for (int i = 0; i < w; i++)
                put_px(x + i, y + j, c, a);
    }
}

static void fill_rrect(int x, int y, int w, int h, int r, Color c, uint8_t a) {
    if (w <= 0 || h <= 0) return;
    if (r < 0) r = 0;
    if (r * 2 > w) r = w / 2;
    if (r * 2 > h) r = h / 2;
    /* Fast solid interior band */
    if (r == 0) { fill_rect(x, y, w, h, c, a); return; }
    fill_rect(x + r, y, w - 2 * r, h, c, a);
    fill_rect(x, y + r, r, h - 2 * r, c, a);
    fill_rect(x + w - r, y + r, r, h - 2 * r, c, a);
    /* Anti-aliased 4 corners only */
    for (int j = 0; j < r; j++) {
        float dy = (float)(r - 1 - j) + 0.5f;
        for (int i = 0; i < r; i++) {
            float dx = (float)(r - 1 - i) + 0.5f;
            float d = sqrtf(dx * dx + dy * dy);
            if (d <= (float)r + 0.5f) {
                float cov = d <= (float)r - 0.5f ? 1.0f : ((float)r + 0.5f - d);
                uint8_t aa = (uint8_t)(cov * (float)a);
                put_px(x + i,         y + j,         c, aa);
                put_px(x + w - 1 - i, y + j,         c, aa);
                put_px(x + i,         y + h - 1 - j, c, aa);
                put_px(x + w - 1 - i, y + h - 1 - j, c, aa);
            }
        }
    }
}

static void stroke_rrect(int x, int y, int w, int h, int r, int t, Color c, uint8_t a) {
    if (w <= 0 || h <= 0 || t <= 0) return;
    int inner_r = r > t ? r - t : 0;
    for (int j = 0; j < h; j++) {
        int in_y = (j >= t && j < h - t);
        if (in_y && j >= r && j < h - r) {
            /* Fast side bars */
            fill_rect(x, y + j, t, 1, c, a);
            fill_rect(x + w - t, y + j, t, 1, c, a);
            continue;
        }
        for (int i = 0; i < w; i++) {
            if (in_y && i >= t && i < w - t) {
                if (inner_r <= 0) continue;
                int ii = i - t, jj = j - t, iw = w - 2 * t, ih = h - 2 * t;
                if (ii >= inner_r && ii < iw - inner_r) continue;
                if (jj >= inner_r && jj < ih - inner_r) continue;
                float idx = (ii < inner_r) ? (float)(inner_r - 1 - ii) + 0.5f : (float)(ii - (iw - inner_r)) + 0.5f;
                float idy = (jj < inner_r) ? (float)(inner_r - 1 - jj) + 0.5f : (float)(jj - (ih - inner_r)) + 0.5f;
                if (idx * idx + idy * idy <= (float)(inner_r * inner_r)) continue;
            }
            if ((i >= r && i < w - r) || (j >= r && j < h - r)) { put_px(x + i, y + j, c, a); continue; }
            float dx = (i < r) ? (float)(r - 1 - i) + 0.5f : (float)(i - (w - r)) + 0.5f;
            float dy = (j < r) ? (float)(r - 1 - j) + 0.5f : (float)(j - (h - r)) + 0.5f;
            float d = sqrtf(dx * dx + dy * dy);
            if (d <= (float)r + 0.5f) {
                float cov = (d <= (float)r - 0.5f) ? 1.0f : ((float)r + 0.5f - d);
                put_px(x + i, y + j, c, (uint8_t)(cov * (float)a));
            }
        }
    }
}

static void fill_circle(int cx, int cy, int r, Color c, uint8_t a) {
    float fr = (float)r;
    for (int dy = -r - 1; dy <= r + 1; dy++) {
        for (int dx = -r - 1; dx <= r + 1; dx++) {
            float d = sqrtf((float)(dx * dx + dy * dy));
            if (d <= fr + 0.5f) {
                float cov = (d <= fr - 0.5f) ? 1.0f : (fr + 0.5f - d);
                put_px(cx + dx, cy + dy, c, (uint8_t)(cov * (float)a));
            }
        }
    }
}

static void stroke_circle(int cx, int cy, int r, float t, Color c, uint8_t a) {
    float r_out = (float)r + t * 0.5f;
    float r_in = (float)r - t * 0.5f;
    int lim = (int)ceilf(r_out) + 1;
    for (int dy = -lim; dy <= lim; dy++) {
        for (int dx = -lim; dx <= lim; dx++) {
            float d = sqrtf((float)(dx * dx + dy * dy));
            float cov_out = d <= r_out - 0.5f ? 1.0f : (d >= r_out + 0.5f ? 0.0f : (r_out + 0.5f - d));
            float cov_in = d >= r_in + 0.5f ? 1.0f : (d <= r_in - 0.5f ? 0.0f : (d - (r_in - 0.5f)));
            float cov = cov_out * cov_in;
            if (cov > 0.01f) put_px(cx + dx, cy + dy, c, (uint8_t)(cov * (float)a));
        }
    }
}

static void draw_line_aa(float x0, float y0, float x1, float y1, float half_w, Color c, uint8_t a) {
    float minx = fminf(x0, x1) - half_w - 2.0f, maxx = fmaxf(x0, x1) + half_w + 2.0f;
    float miny = fminf(y0, y1) - half_w - 2.0f, maxy = fmaxf(y0, y1) + half_w + 2.0f;
    float vx = x1 - x0, vy = y1 - y0;
    float len2 = vx * vx + vy * vy;
    for (int y = (int)miny; y <= (int)maxy; y++) {
        for (int x = (int)minx; x <= (int)maxx; x++) {
            float t = len2 > 0.001f ? ((x - x0) * vx + (y - y0) * vy) / len2 : 0.0f;
            if (t < 0.0f) t = 0.0f;
            if (t > 1.0f) t = 1.0f;
            float px = x0 + t * vx, py = y0 + t * vy;
            float d = sqrtf((x - px) * (x - px) + (y - py) * (y - py));
            if (d <= half_w + 0.6f) {
                float cov = d <= half_w - 0.4f ? 1.0f : (half_w + 0.6f - d);
                put_px(x, y, c, (uint8_t)(cov * (float)a));
            }
        }
    }
}

static void blit_rgb_rrect(int x, int y, int w, int h, int r, const uint8_t *rgb, int sw, int sh) {
    if (!rgb || w <= 0 || h <= 0) return;
    int x_start = x < 0 ? -x : 0;
    int x_end = (x + w > SCR_W) ? (SCR_W - x) : w;
    if (x_start >= x_end) return;
    for (int j = 0; j < h; j++) {
        int py = y + j;
        if ((unsigned)py >= SCR_H) continue;
        int sy = (sh == h) ? j : (j * sh) / h;
        const uint8_t *srow = rgb + sy * sw * 3;
        int corner_row = (r > 0) && (j < r || j >= h - r);
        if (!corner_row && sw == w) {
            /* Fast direct 32-bit scanline blit (no per-pixel put_px/bounds/alpha!) */
            uint32_t *drow = (uint32_t *)(g_fb + (py * SCR_W + x + x_start) * 4);
            const uint8_t *sp = srow + x_start * 3;
            int cnt = x_end - x_start;
            for (int i = 0; i < cnt; i++) {
                drow[i] = (uint32_t)sp[0] | ((uint32_t)sp[1] << 8) | ((uint32_t)sp[2] << 16) | 0xFF000000u;
                sp += 3;
            }
            continue;
        }
        for (int i = x_start; i < x_end; i++) {
            int px = x + i;
            uint8_t a = 255;
            if (corner_row && (i < r || i >= w - r)) {
                float dx = (i < r) ? (float)(r - 1 - i) + 0.5f : (float)(i - (w - r)) + 0.5f;
                float dy = (j < r) ? (float)(r - 1 - j) + 0.5f : (float)(j - (h - r)) + 0.5f;
                float d = sqrtf(dx * dx + dy * dy);
                if (d > (float)r + 0.5f) continue;
                if (d > (float)r - 0.5f) a = (uint8_t)(((float)r + 0.5f - d) * 255.0f);
            }
            int sx = (sw == w) ? i : (i * sw) / w;
            const uint8_t *sp = srow + sx * 3;
            put_px(px, py, (Color){sp[0], sp[1], sp[2]}, a);
        }
    }
}

static void draw_circle_rgba_icon(int cx, int cy, int r, const uint8_t *rgba) {
    if (!rgba) return;
    int diam = r * 2;
    for (int dy = -r; dy < r; dy++) {
        int sy = ((dy + r) * ICON_SZ) / diam;
        for (int dx = -r; dx < r; dx++) {
            if (dx * dx + dy * dy > r * r) continue;
            int sx = ((dx + r) * ICON_SZ) / diam;
            const uint8_t *p = rgba + (sy * ICON_SZ + sx) * 4;
            if (p[3] > 8) put_px(cx + dx, cy + dy, (Color){p[0], p[1], p[2]}, p[3]);
        }
    }
}

/* ---------- Text Rendering ---------- */
static int text_width_sz(const char *s, int sidx) {
    if (!g_font_ok || !s) return 0;
    int w = 0;
    for (const char *p = s; *p; p++) {
        unsigned char ch = (unsigned char)*p;
        if (ch >= 32 && ch < 128) w += g_glyphs[sidx][ch - 32].adv;
    }
    return w;
}

static void draw_text_sz(int x, int y, const char *s, int sidx, Color c, uint8_t alpha) {
    if (!g_font_ok || !s || alpha == 0) return;
    int baseline = y + g_ascent[sidx];
    int cx = x;
    for (const char *p = s; *p; p++) {
        unsigned char ch = (unsigned char)*p;
        if (ch < 32 || ch >= 128) continue;
        const CachedGlyph *cg = &g_glyphs[sidx][ch - 32];
        if (cg->bmp) {
            for (int j = 0; j < cg->h; j++) {
                int py = baseline + cg->yoff + j;
                const uint8_t *row = cg->bmp + j * cg->w;
                for (int i = 0; i < cg->w; i++) {
                    uint8_t v = (uint8_t)((row[i] * alpha) >> 8);
                    if (v) put_px(cx + cg->xoff + i, py, c, v);
                }
            }
        }
        cx += cg->adv;
    }
}

static void draw_text_clipped(int x, int y, const char *s, int sidx, Color c, uint8_t alpha, int max_w) {
    char buf[160];
    snprintf(buf, sizeof buf, "%s", s ? s : "");
    size_t n = strlen(buf);
    while (n > 4 && text_width_sz(buf, sidx) > max_w) {
        buf[--n] = '\0';
        if (n >= 3) { buf[n - 1] = '.'; buf[n - 2] = '.'; }
    }
    draw_text_sz(x, y, buf, sidx, c, alpha);
}

static void draw_text_centered_sz(int cx, int y, const char *s, int sidx, Color c, uint8_t alpha, int max_w) {
    char buf[160];
    snprintf(buf, sizeof buf, "%s", s ? s : "");
    size_t n = strlen(buf);
    while (n > 4 && text_width_sz(buf, sidx) > max_w) {
        buf[--n] = '\0';
        if (n >= 3) { buf[n - 1] = '.'; buf[n - 2] = '.'; }
    }
    draw_text_sz(cx - text_width_sz(buf, sidx) / 2, y, buf, sidx, c, alpha);
}

/* ---------- Hardware Helpers (verified against NZEUS hw_modern.c!) ---------- */
static int read_int_file(const char *path) {
    FILE *f = fopen(path, "r");
    if (!f) return -1;
    int v = -1;
    if (fscanf(f, "%d", &v) != 1) v = -1;
    fclose(f);
    return v;
}

static int write_str_file(const char *path, const char *s) {
    int fd = open(path, O_WRONLY);
    if (fd < 0) return -1;
    size_t n = strlen(s);
    ssize_t wr = write(fd, s, n);
    close(fd);
    return wr == (ssize_t)n ? 0 : -1;
}

static int stock_level_val(const char *name) {
    FILE *f = fopen("/sys/bus/platform/devices/188184d0.power/stock_levels", "r");
    if (!f) return -1;
    char text[128] = "", key[32];
    if (!fgets(text, sizeof text, f)) text[0] = 0;
    fclose(f);
    snprintf(key, sizeof key, "%s=", name);
    size_t k = strlen(key);
    for (const char *p = text; *p; p++) {
        if ((p == text || p[-1] == ' ') && !strncmp(p, key, k)) {
            int v;
            return sscanf(p + k, "%d", &v) == 1 ? v : -1;
        }
    }
    return -1;
}

/* Exact NZEUS backlight curve (r36s-pwm scaled first, else r36s-avp 0..255) */
static int apply_brightness(int pct) {
    if (pct < 10) pct = 10;
    if (pct > 100) pct = 100;
    g_brightness = pct;
    int level = 23 + (pct * (255 - 23)) / 100;
    char num[16];
    snprintf(num, sizeof num, "%d\n", level);

    glob_t g;
    if (glob("/sys/class/backlight/*", 0, NULL, &g) == 0) {
        for (size_t i = 0; i < g.gl_pathc; i++) {
            char bp[160], mp[160];
            snprintf(bp, sizeof bp, "%s/brightness", g.gl_pathv[i]);
            if (!strcmp(bp, "/sys/class/backlight/r36s-avp/brightness")) continue;
            snprintf(mp, sizeof mp, "%s/max_brightness", g.gl_pathv[i]);
            int maxb = read_int_file(mp);
            if (maxb > 0) {
                snprintf(num, sizeof num, "%d\n", (level * maxb) / 255);
                int rc = write_str_file(bp, num);
                globfree(&g);
                return rc;
            }
        }
        globfree(&g);
    }
    snprintf(num, sizeof num, "%d\n", level);
    return write_str_file("/sys/class/backlight/r36s-avp/brightness", num);
}

static void sanitize_folder_name(const char *src, char *dst, int sz) {
    int j = 0;
    for (int i = 0; src && src[i] && j < sz - 1; i++) {
        char c = src[i];
        if (c == '/' || c == '\\' || c == ':' || c == '*' || c == '?' || c == '"' || c == '<' || c == '>' || c == '|') c = '-';
        dst[j++] = c;
    }
    while (j > 0 && (dst[j - 1] == ' ' || dst[j - 1] == '.')) j--;
    dst[j] = '\0';
    if (!dst[0]) snprintf(dst, (size_t)sz, "Screenshots");
}

/* Live framebuffer PNG screenshot (queries active bpp/stride/yoffset so 32bpp games never garble!) */
static void save_fb_screenshot(void) {
    if (!g_fb_ready || !g_fb_map || g_fbfd < 0) return;
    struct fb_fix_screeninfo fi;
    struct fb_var_screeninfo vi;
    if (ioctl(g_fbfd, FBIOGET_FSCREENINFO, &fi) != 0 || ioctl(g_fbfd, FBIOGET_VSCREENINFO, &vi) != 0) {
        show_toast("Screenshot failed");
        return;
    }
    int w = (int)vi.xres, h = (int)vi.yres, bpp = (int)vi.bits_per_pixel;
    if (w <= 0 || h <= 0 || w > 1920 || h > 1080) { show_toast("Screenshot failed"); return; }

    uint8_t *rgb = (uint8_t *)malloc((size_t)w * (size_t)h * 3);
    if (!rgb) { show_toast("Screenshot out of RAM"); return; }

    const uint8_t *base = g_fb_map + (size_t)vi.yoffset * (size_t)fi.line_length;
    for (int y = 0; y < h; y++) {
        const uint8_t *srow = base + (size_t)y * (size_t)fi.line_length;
        uint8_t *drow = rgb + (size_t)y * (size_t)w * 3;
        if (bpp == 16) {
            const uint16_t *p16 = (const uint16_t *)srow;
            int ro = (int)vi.red.offset, go = (int)vi.green.offset, bo = (int)vi.blue.offset;
            int rl = (int)vi.red.length, gl = (int)vi.green.length, bl = (int)vi.blue.length;
            if (rl == 0) { ro = 11; rl = 5; go = 5; gl = 6; bo = 0; bl = 5; }
            for (int x = 0; x < w; x++) {
                uint16_t p = p16[x];
                drow[x*3+0] = (uint8_t)(((p >> ro) & ((1u << rl) - 1)) << (8 - rl));
                drow[x*3+1] = (uint8_t)(((p >> go) & ((1u << gl) - 1)) << (8 - gl));
                drow[x*3+2] = (uint8_t)(((p >> bo) & ((1u << bl) - 1)) << (8 - bl));
            }
        } else if (bpp == 32) {
            const uint32_t *p32 = (const uint32_t *)srow;
            int ro = (int)vi.red.offset, go = (int)vi.green.offset, bo = (int)vi.blue.offset;
            if (vi.red.length == 0) { ro = 16; go = 8; bo = 0; }
            for (int x = 0; x < w; x++) {
                uint32_t p = p32[x];
                drow[x*3+0] = (uint8_t)((p >> ro) & 0xFFu);
                drow[x*3+1] = (uint8_t)((p >> go) & 0xFFu);
                drow[x*3+2] = (uint8_t)((p >> bo) & 0xFFu);
            }
        } else {
            memset(drow, 0, (size_t)w * 3);
        }
    }

    mkdir("/sdcard/pictures", 0755);
    char dir[140];
    snprintf(dir, sizeof dir, "/sdcard/pictures/Screenshots");
    mkdir(dir, 0755);

    time_t t = time(NULL);
    struct tm *tmv = localtime(&t);
    char path[220];
    snprintf(path, sizeof path, "%s/shot_%04d%02d%02d_%02d%02d%02d.png",
             dir,
             tmv ? tmv->tm_year + 1900 : 2026, tmv ? tmv->tm_mon + 1 : 1,
             tmv ? tmv->tm_mday : 1, tmv ? tmv->tm_hour : 0,
             tmv ? tmv->tm_min : 0, tmv ? tmv->tm_sec : 0);
    int ok = stbi_write_png(path, w, h, 3, rgb, w * 3);
    free(rgb);
    if (!ok) { show_toast("Screenshot save failed"); return; }
    g_album_loaded = 0;
    g_flash_t = 1.0f;
}

static int capture_fb_thumb_png(const char *dst_path, int tw, int th) {
    if (!g_fb_ready || !g_fb_map || g_fbfd < 0 || tw <= 0 || th <= 0) return 0;
    struct fb_fix_screeninfo fi;
    struct fb_var_screeninfo vi;
    if (ioctl(g_fbfd, FBIOGET_FSCREENINFO, &fi) != 0 || ioctl(g_fbfd, FBIOGET_VSCREENINFO, &vi) != 0) return 0;
    int w = (int)vi.xres, h = (int)vi.yres, bpp = (int)vi.bits_per_pixel;
    if (w <= 0 || h <= 0 || w > 1920 || h > 1080) return 0;
    uint8_t *rgb = (uint8_t *)malloc((size_t)tw * (size_t)th * 3);
    if (!rgb) return 0;
    const uint8_t *base = g_fb_map + (size_t)vi.yoffset * (size_t)fi.line_length;
    int ro = (int)vi.red.offset, go = (int)vi.green.offset, bo = (int)vi.blue.offset;
    int rl = (int)vi.red.length, gl = (int)vi.green.length, bl = (int)vi.blue.length;
    if (bpp == 16 && rl == 0) { ro = 11; rl = 5; go = 5; gl = 6; bo = 0; bl = 5; }
    if (bpp == 32 && rl == 0) { ro = 16; go = 8; bo = 0; }
    for (int dy = 0; dy < th; dy++) {
        int sy = (dy * h) / th;
        const uint8_t *srow = base + (size_t)sy * (size_t)fi.line_length;
        uint8_t *drow = rgb + (size_t)dy * (size_t)tw * 3;
        for (int dx = 0; dx < tw; dx++) {
            int sx = (dx * w) / tw;
            if (bpp == 16) {
                uint16_t p = ((const uint16_t *)srow)[sx];
                drow[dx*3+0] = (uint8_t)(((p >> ro) & ((1u << rl) - 1)) << (8 - rl));
                drow[dx*3+1] = (uint8_t)(((p >> go) & ((1u << gl) - 1)) << (8 - gl));
                drow[dx*3+2] = (uint8_t)(((p >> bo) & ((1u << bl) - 1)) << (8 - bl));
            } else if (bpp == 32) {
                uint32_t p = ((const uint32_t *)srow)[sx];
                drow[dx*3+0] = (uint8_t)((p >> ro) & 0xFFu);
                drow[dx*3+1] = (uint8_t)((p >> go) & 0xFFu);
                drow[dx*3+2] = (uint8_t)((p >> bo) & 0xFFu);
            } else {
                drow[dx*3+0] = drow[dx*3+1] = drow[dx*3+2] = 0;
            }
        }
    }
    int ok = stbi_write_png(dst_path, tw, th, 3, rgb, tw * 3);
    free(rgb);
    return ok;
}

static void drain_input_events(void) {
    struct input_event ev;
    for (int i = 0; i < g_ev_n; i++) {
        while (read(g_ev_fds[i], &ev, sizeof ev) == (ssize_t)sizeof ev) {}
    }
}

/* Exact NZEUS ALSA ioctl volume control (zero alsa-lib dependency!) */
static int hw_read_volume(void) {
    int fd = open("/dev/snd/controlC0", O_RDWR | O_CLOEXEC);
    if (fd < 0) return -1;
    struct snd_ctl_elem_value v;
    memset(&v, 0, sizeof v);
    v.id.iface = SNDRV_CTL_ELEM_IFACE_MIXER;
    snprintf((char *)v.id.name, sizeof v.id.name, "Master Playback Volume");
    int r = ioctl(fd, SNDRV_CTL_IOCTL_ELEM_READ, &v);
    close(fd);
    if (r < 0) return -1;
    int byte = (int)v.value.integer.value[0];
    int p = 0;
    while (p < 100 && ((p + 1) * (p + 1) * 255 + 5000) / 10000 <= byte) p++;
    return p;
}

static void music_sync_volume(int pct);

static int hw_apply_volume(int pct) {
    if (pct < 0) pct = 0;
    if (pct > 100) pct = 100;
    g_volume = pct;
    music_sync_volume(pct); /* Guarantees live Vol+/Vol- inside Music Player even if ALSA mixer ignores it */
    int fd = open("/dev/snd/controlC0", O_RDWR | O_CLOEXEC);
    if (fd < 0) return -1;
    static const char *const k_mixers[] = {
        "Master Playback Volume", /* HiChip E3100 */
        "Playback",               /* Rockchip RK817 (R36S/R36H RK3326) */
        "Playback Volume",
        "DAC Playback Volume",    /* Allwinner A33 sunxi codec */
        "Headphone Playback Volume",
        "Speaker Playback Volume"
    };
    int r = -1;
    for (size_t m = 0; m < sizeof k_mixers / sizeof k_mixers[0]; m++) {
        struct snd_ctl_elem_info info;
        memset(&info, 0, sizeof info);
        info.id.iface = SNDRV_CTL_ELEM_IFACE_MIXER;
        snprintf((char *)info.id.name, sizeof info.id.name, "%s", k_mixers[m]);
        if (ioctl(fd, SNDRV_CTL_IOCTL_ELEM_INFO, &info) < 0) continue;
        long lo = info.value.integer.min;
        long hi = info.value.integer.max;
        if (hi <= lo) continue;
        long val = lo + ((long)(pct * pct) * (hi - lo) + 5000L) / 10000L;
        if (val < lo) val = lo;
        if (val > hi) val = hi;
        struct snd_ctl_elem_value v;
        memset(&v, 0, sizeof v);
        v.id.iface = SNDRV_CTL_ELEM_IFACE_MIXER;
        snprintf((char *)v.id.name, sizeof v.id.name, "%s", k_mixers[m]);
        unsigned cnt = info.count ? info.count : 2;
        if (cnt > 8) cnt = 8;
        for (unsigned i = 0; i < cnt; i++)
            v.value.integer.value[i] = val;
        if (ioctl(fd, SNDRV_CTL_IOCTL_ELEM_WRITE, &v) == 0) { r = 0; break; }
    }
    close(fd);
    return r;
}

static int hw_apply_speaker(int on) {
    g_speaker_on = on ? 1 : 0;
    FILE *f = fopen("/sys/bus/platform/devices/1880a000.audio/headphones", "r");
    if (!f) return -1;
    char line[96] = "";
    int level = 1, plugged = 0, in = 0;
    int ok = fgets(line, sizeof line, f) && sscanf(line, "level=%d plugged_level=%d in=%d", &level, &plugged, &in) == 3;
    fclose(f);
    if (!ok) return -1;
    /* Write "off" to force speaker amp ON; write current L15 level to mute amp (DAC still drives 3.5mm jack). */
    return write_str_file("/sys/bus/platform/devices/1880a000.audio/headphones", on ? "off\n" : (level ? "1\n" : "0\n"));
}

static int fn_physically_held(void) {
    unsigned char key_bits[(KEY_MAX + 8) / 8];
    int queried = 0;
    for (int i = 0; i < g_ev_n; i++) {
        memset(key_bits, 0, sizeof key_bits);
        if (ioctl(g_ev_fds[i], EVIOCGKEY(sizeof key_bits), key_bits) >= 0) {
            queried = 1;
            if ((key_bits[KEY_MENU >> 3] & (1u << (KEY_MENU & 7))) ||
                (key_bits[BTN_MODE >> 3] & (1u << (BTN_MODE & 7)))) {
                g_fn_held = 1;
                return 1;
            }
        }
    }
    if (queried) { g_fn_held = 0; return 0; }
    return g_fn_held;
}

static void hw_apply_tz(int tz) {
    if (tz < -12) tz = -12;
    if (tz > 14) tz = 14;
    g_tz_offset = tz;
    char buf[32];
    snprintf(buf, sizeof buf, "UTC%+d", -tz); /* POSIX sign is reversed */
    setenv("TZ", buf, 1);
    tzset();
}

static int card_is_readonly(void) {
    FILE *f = fopen("/proc/mounts", "r");
    if (!f) return 0;
    char line[256];
    int ro = 0;
    while (fgets(line, sizeof line, f)) {
        char dev[64], mnt[128], type[16], opts[96];
        if (sscanf(line, "%63s %127s %15s %95s", dev, mnt, type, opts) == 4 &&
            (!strcmp(mnt, "/") || !strcmp(mnt, "/data")) && strcmp(dev, "rootfs") &&
            (!strcmp(opts, "ro") || !strncmp(opts, "ro,", 3))) ro = 1;
    }
    fclose(f);
    return ro;
}

static const char *find_arcadia_script(const char *portable_name, const char *legacy_path) {
    static char p1[128], p2[128], p3[128];
    snprintf(p1, sizeof p1, "/usr/local/bin/%s", portable_name);
    if (access(p1, F_OK) == 0) return p1;
    snprintf(p2, sizeof p2, "/storage/arcadia/bin/%s", portable_name);
    if (access(p2, F_OK) == 0) return p2;
    snprintf(p3, sizeof p3, "./%s", portable_name);
    if (access(p3, F_OK) == 0) return p3;
    return legacy_path;
}

static void refresh_usb_status(void) {
    char cmd[220];
    snprintf(cmd, sizeof cmd, "sh %s status 2>/dev/null", find_arcadia_script("arcadia-usbmode.sh", "/usr/local/lib/nzeus/deck-bin/nzeus-usbmode.sh"));
    FILE *p = popen(cmd, "r");
    if (!p) return;
    char line[128];
    g_usb_host_mode = 0;
    g_usb_pc_conn = 0;
    g_usb_devices = 0;
    while (fgets(line, sizeof line, p)) {
        char *nl = strchr(line, '\n'); if (nl) *nl = '\0';
        if (!strcmp(line, "mode=host")) g_usb_host_mode = 1;
        else if (!strcmp(line, "mode=pc")) g_usb_host_mode = 0;
        else if (!strcmp(line, "pc=connected")) g_usb_pc_conn = 1;
        else if (!strcmp(line, "mtp=on")) g_usb_mtp_on = 1;
        else if (!strcmp(line, "mtp=off")) g_usb_mtp_on = 0;
        else if (!strncmp(line, "devices=", 8)) g_usb_devices = atoi(line + 8);
        else if (!strncmp(line, "ip=", 3)) snprintf(g_usb_ip, sizeof g_usb_ip, "%s", line + 3);
    }
    pclose(p);
}

static void run_usb_cmd_async(const char *cmd, const char *msg) {
    show_toast(msg);
    if (system(cmd) != 0) {}
}

/* ---------- Config & Favorites ---------- */
static void load_config(void) {
    FILE *f = fopen(CONFIG_PATH, "r");
    if (!f) return;
    char line[128];
    while (fgets(line, sizeof line, f)) {
        if (!strncmp(line, "dark=", 5)) { g_dark = atoi(line + 5); if (g_dark < 0 || g_dark > 2) g_dark = 0; }
        else if (!strncmp(line, "glow=", 5)) g_theme_glow = atoi(line + 5) ? 1 : 0;
        else if (!strncmp(line, "brightness=", 11)) g_brightness = atoi(line + 11);
        else if (!strncmp(line, "volume=", 7)) g_volume = atoi(line + 7);
        else if (!strncmp(line, "speaker=", 8)) g_speaker_on = atoi(line + 8);
        else if (!strncmp(line, "swap_lr_music=", 14)) g_swap_lr_music = atoi(line + 14) ? 1 : 0;
        else if (!strncmp(line, "loop_games=", 11)) g_loop_games = atoi(line + 11) ? 1 : 0;
        else if (!strncmp(line, "tz=", 3)) g_tz_offset = atoi(line + 3);
        else if (!strncmp(line, "screen_off=", 11)) g_screen_off_sec = atoi(line + 11);
        else if (!strncmp(line, "sleep_off=", 10)) g_sleep_off_min = atoi(line + 10);
        else if (!strncmp(line, "show_clock=", 11)) { g_show_clock = atoi(line + 11); g_show_clock_user_set = 1; }
        else if (!strncmp(line, "wp_mode=", 8)) g_wallpaper_mode = atoi(line + 8);
        else if (!strncmp(line, "wp_fit=", 7)) g_wallpaper_fit = atoi(line + 7) ? 1 : 0;
        else if (!strncmp(line, "wp_col=", 7)) g_wallpaper_color_idx = atoi(line + 7);
        else if (!strncmp(line, "wallpaper=", 10)) {
            snprintf(g_wallpaper_path, sizeof g_wallpaper_path, "%s", line + 10);
            char *nl = strpbrk(g_wallpaper_path, "\r\n");
            if (nl) *nl = '\0';
        }
    }
    fclose(f);
    hw_apply_tz(g_tz_offset);
    /* Auto-enable clock on A33/RK3326 boards with a real hardware RTC when user hasn't explicitly turned it off */
    if (!g_show_clock_user_set) {
        int rtc_ok = (access("/dev/rtc0", F_OK) == 0);
        if (rtc_ok && (g_has_rtc || !strcmp(g_console_soc, "a33") || !strcmp(g_console_soc, "rk3326") || time(NULL) >= 1704067200L)) {
            g_has_rtc = 1;
            g_show_clock = 1;
        }
    }
}

static void save_config(void) {
    mkdir("/data/arcadia", 0755);
    FILE *f = fopen(CONFIG_PATH, "w");
    if (!f) return;
    fprintf(f, "dark=%d\nglow=%d\nbrightness=%d\nvolume=%d\nspeaker=%d\nswap_lr_music=%d\nloop_games=%d\ntz=%d\nscreen_off=%d\nsleep_off=%d\nshow_clock=%d\nwp_mode=%d\nwp_fit=%d\nwp_col=%d\nwallpaper=%s\n",
            g_dark, g_theme_glow, g_brightness, g_volume, g_speaker_on, g_swap_lr_music, g_loop_games, g_tz_offset, g_screen_off_sec, g_sleep_off_min, g_show_clock, g_wallpaper_mode, g_wallpaper_fit, g_wallpaper_color_idx, g_wallpaper_path);
    fclose(f);
}

static void sample_rgb_bilinear(const uint8_t *src, int sw, int sh, float fx, float fy, uint8_t out[3]) {
    if (fx < 0.0f) fx = 0.0f;
    if (fy < 0.0f) fy = 0.0f;
    if (fx > (float)(sw - 1)) fx = (float)(sw - 1);
    if (fy > (float)(sh - 1)) fy = (float)(sh - 1);
    int x0 = (int)fx, y0 = (int)fy;
    int x1 = x0 + 1 < sw ? x0 + 1 : x0;
    int y1 = y0 + 1 < sh ? y0 + 1 : y0;
    float tx = fx - (float)x0, ty = fy - (float)y0;
    float itx = 1.0f - tx, ity = 1.0f - ty;
    const uint8_t *p00 = src + (y0 * sw + x0) * 3;
    const uint8_t *p10 = src + (y0 * sw + x1) * 3;
    const uint8_t *p01 = src + (y1 * sw + x0) * 3;
    const uint8_t *p11 = src + (y1 * sw + x1) * 3;
    float w00 = itx * ity, w10 = tx * ity, w01 = itx * ty, w11 = tx * ty;
    for (int c = 0; c < 3; c++) {
        float v = p00[c] * w00 + p10[c] * w10 + p01[c] * w01 + p11[c] * w11;
        out[c] = (uint8_t)(v < 0.0f ? 0.0f : (v > 255.0f ? 255.0f : v + 0.5f));
    }
}

static void box_blur_rgb_2pass(uint8_t *buf, uint8_t *tmp, int bw, int bh) {
    for (int pass = 0; pass < 2; pass++) {
        for (int y = 0; y < bh; y++) {
            for (int x = 0; x < bw; x++) {
                int r = 0, g = 0, b = 0, cnt = 0;
                for (int dy = -2; dy <= 2; dy++) {
                    int yy = y + dy; if (yy < 0 || yy >= bh) continue;
                    for (int dx = -2; dx <= 2; dx++) {
                        int xx = x + dx; if (xx < 0 || xx >= bw) continue;
                        const uint8_t *p = buf + (yy * bw + xx) * 3;
                        r += p[0]; g += p[1]; b += p[2]; cnt++;
                    }
                }
                uint8_t *dp = tmp + (y * bw + x) * 3;
                dp[0] = (uint8_t)(r / cnt); dp[1] = (uint8_t)(g / cnt); dp[2] = (uint8_t)(b / cnt);
            }
        }
        memcpy(buf, tmp, (size_t)bw * (size_t)bh * 3);
    }
}

#define WP_CACHE_PATH "/data/arcadia/wp_cache.raw"
static const uint32_t WP_CACHE_MAGIC = 0x41575031u; /* AWP1 */

static void load_wallpaper(const char *path) {
    free(g_wallpaper_img);
    g_wallpaper_img = NULL;
    if (!path || !path[0]) return;
    struct stat wst;
    if (stat(path, &wst) != 0) return;

    /* Fast path: read pre-blurred/scaled 640x480x3 buffer directly (<15 ms vs PNG decode + 2-pass blur on MIPS!) */
    {
        FILE *cf = fopen(WP_CACHE_PATH, "rb");
        if (cf) {
            uint32_t hdr[4];
            char cpath[256] = "";
            if (fread(hdr, sizeof hdr, 1, cf) == 1 &&
                fread(cpath, 1, sizeof cpath, cf) == sizeof cpath &&
                hdr[0] == WP_CACHE_MAGIC &&
                hdr[1] == (uint32_t)g_wallpaper_fit &&
                hdr[2] == (uint32_t)wst.st_size &&
                hdr[3] == (uint32_t)wst.st_mtime &&
                !strncmp(cpath, path, sizeof cpath - 1)) {
                size_t raw_sz = (size_t)SCR_W * (size_t)SCR_H * 3;
                uint8_t *cached = (uint8_t *)malloc(raw_sz);
                if (cached && fread(cached, 1, raw_sz, cf) == raw_sz) {
                    g_wallpaper_img = cached;
                    fclose(cf);
                    return;
                }
                free(cached);
            }
            fclose(cf);
        }
    }

    int w, h, ch;
    unsigned char *img = stbi_load(path, &w, &h, &ch, 3);
    if (!img || w <= 0 || h <= 0) { if (img) stbi_image_free(img); return; }

    /* Build softly blurred full-bleed backdrop first (smooth bilinear upscale, zero blockiness) */
    const int bw = 160, bh = 120;
    uint8_t *small = (uint8_t *)malloc((size_t)bw * (size_t)bh * 3);
    uint8_t *tmp = (uint8_t *)malloc((size_t)bw * (size_t)bh * 3);
    uint8_t *out = (uint8_t *)malloc((size_t)SCR_W * (size_t)SCR_H * 3);
    if (small && tmp && out) {
        float sa = (float)w / (float)h, da = (float)SCR_W / (float)SCR_H;
        float cw = (float)w, chh = (float)h, ox = 0.0f, oy = 0.0f;
        if (sa > da) { cw = (float)h * da; ox = ((float)w - cw) * 0.5f; }
        else { chh = (float)w / da; oy = ((float)h - chh) * 0.5f; }
        for (int y = 0; y < bh; y++) {
            float fy = oy + ((float)y + 0.5f) * chh / (float)bh - 0.5f;
            for (int x = 0; x < bw; x++) {
                float fx = ox + ((float)x + 0.5f) * cw / (float)bw - 0.5f;
                sample_rgb_bilinear(img, w, h, fx, fy, small + (y * bw + x) * 3);
            }
        }
        box_blur_rgb_2pass(small, tmp, bw, bh);
        for (int y = 0; y < SCR_H; y++) {
            float fy = ((float)y + 0.5f) * (float)bh / (float)SCR_H - 0.5f;
            for (int x = 0; x < SCR_W; x++) {
                float fx = ((float)x + 0.5f) * (float)bw / (float)SCR_W - 0.5f;
                sample_rgb_bilinear(small, bw, bh, fx, fy, out + (y * SCR_W + x) * 3);
            }
        }
        if (g_wallpaper_fit == 0) {
            /* Fit mode: darken blurred backdrop slightly, then center FULL aspect-preserved image cleanly */
            for (int i = 0; i < SCR_W * SCR_H * 3; i++)
                out[i] = (uint8_t)((out[i] * 175) >> 8);
            int dw = SCR_W, dh = SCR_H;
            if (sa > da) { dh = (int)((float)SCR_W / sa + 0.5f); }
            else { dw = (int)((float)SCR_H * sa + 0.5f); }
            if (dw < 1) dw = 1; if (dh < 1) dh = 1;
            int dx0 = (SCR_W - dw) / 2, dy0 = (SCR_H - dh) / 2;
            for (int y = 0; y < dh; y++) {
                int py = dy0 + y;
                if ((unsigned)py >= SCR_H) continue;
                float fy = ((float)y + 0.5f) * (float)h / (float)dh - 0.5f;
                for (int x = 0; x < dw; x++) {
                    int px = dx0 + x;
                    if ((unsigned)px >= SCR_W) continue;
                    float fx = ((float)x + 0.5f) * (float)w / (float)dw - 0.5f;
                    sample_rgb_bilinear(img, w, h, fx, fy, out + (py * SCR_W + px) * 3);
                }
            }
        } else {
            /* Fill mode: crisp full-bleed 4:3 cover crop with subtle bilinear scaling */
            for (int y = 0; y < SCR_H; y++) {
                float fy = oy + ((float)y + 0.5f) * chh / (float)SCR_H - 0.5f;
                for (int x = 0; x < SCR_W; x++) {
                    float fx = ox + ((float)x + 0.5f) * cw / (float)SCR_W - 0.5f;
                    sample_rgb_bilinear(img, w, h, fx, fy, out + (y * SCR_W + x) * 3);
                }
            }
        }
        g_wallpaper_img = out;
        out = NULL;
        /* Persist rendered wallpaper cache for instant subsequent boots */
        {
            mkdir("/data/arcadia", 0755);
            FILE *cf = fopen(WP_CACHE_PATH, "wb");
            if (cf) {
                uint32_t hdr[4] = { WP_CACHE_MAGIC, (uint32_t)g_wallpaper_fit, (uint32_t)wst.st_size, (uint32_t)wst.st_mtime };
                char cpath[256] = "";
                snprintf(cpath, sizeof cpath, "%s", path);
                fwrite(hdr, sizeof hdr, 1, cf);
                fwrite(cpath, 1, sizeof cpath, cf);
                fwrite(g_wallpaper_img, 1, (size_t)SCR_W * (size_t)SCR_H * 3, cf);
                fclose(cf);
            }
        }
    }
    free(small); free(tmp); free(out);
    stbi_image_free(img);
}

static void load_favorites(void) {
    FILE *f = fopen(FAVS_PATH, "r");
    if (!f) return;
    char line[260];
    while (fgets(line, sizeof line, f)) {
        char *nl = strpbrk(line, "\r\n"); if (nl) *nl = '\0';
        if (!line[0]) continue;
        for (int i = 0; i < g_game_count; i++) {
            if (!strcmp(g_games[i].path, line)) g_games[i].fav = 1;
        }
    }
    fclose(f);
}

static void save_favorites(void) {
    mkdir("/data/arcadia", 0755);
    FILE *f = fopen(FAVS_PATH, "w");
    if (!f) return;
    for (int i = 0; i < g_game_count; i++) {
        if (g_games[i].fav && g_games[i].path[0]) fprintf(f, "%s\n", g_games[i].path);
    }
    fclose(f);
}

/* ---------- Game Scanning & Covers ---------- */
static void clean_title(const char *filename, char *out, int out_sz, char *stem, int stem_sz) {
    snprintf(stem, (size_t)stem_sz, "%s", filename);
    char *dot = strrchr(stem, '.');
    if (dot) *dot = '\0';
    int j = 0, skip = 0;
    for (int i = 0; stem[i] && j < out_sz - 1; i++) {
        if (stem[i] == '(' || stem[i] == '[') { skip++; continue; }
        if (stem[i] == ')' || stem[i] == ']') { if (skip > 0) skip--; continue; }
        if (skip) continue;
        char c = stem[i];
        if (c == '_') c = ' ';
        if (j == 0 && c == ' ') continue;
        if (c == ' ' && out[j - 1] == ' ') continue;
        out[j++] = c;
    }
    while (j > 0 && out[j - 1] == ' ') j--;
    out[j] = '\0';
    /* Strip leading dump prefix like "1636 - " */
    char *dash = strstr(out, " - ");
    if (dash && (dash - out) <= 5) {
        int digits = 1;
        for (char *p = out; p < dash; p++) if (!isdigit((unsigned char)*p)) digits = 0;
        if (digits) memmove(out, dash + 3, strlen(dash + 3) + 1);
    }
    if (!out[0]) snprintf(out, (size_t)out_sz, "%s", stem);
}

static int valid_rom_ext(const char *name, int cidx) {
    const char *dot = strrchr(name, '.');
    if (!dot) return 0;
    char ext[16];
    snprintf(ext, sizeof ext, "%s", dot + 1);
    for (int i = 0; ext[i]; i++) ext[i] = (char)tolower((unsigned char)ext[i]);
    const char *cid = CONSOLES[cidx].id;
    if (!strcmp(cid, "native")) return !strcmp(ext, "arc") || !strcmp(ext, "sh") || !strcmp(ext, "elf");
    if (!strcmp(cid, "java"))   return !strcmp(ext, "jar") || !strcmp(ext, "jad");
    if (!strcmp(cid, "pico8"))  return !strcmp(ext, "p8") || !strcmp(ext, "png") || !strcmp(ext, "tic");
    if (!strcmp(ext, "zip")) return 1;
    if (!strcmp(cid, "gba"))          return !strcmp(ext, "gba");
    if (!strcmp(cid, "gbc"))          return !strcmp(ext, "gbc") || !strcmp(ext, "gb");
    if (!strcmp(cid, "gb"))           return !strcmp(ext, "gb");
    if (!strcmp(cid, "nes"))          return !strcmp(ext, "nes") || !strcmp(ext, "unf") || !strcmp(ext, "unif");
    if (!strcmp(cid, "snes"))         return !strcmp(ext, "sfc") || !strcmp(ext, "smc");
    if (!strcmp(cid, "megadrive"))    return !strcmp(ext, "md") || !strcmp(ext, "bin") || !strcmp(ext, "gen") || !strcmp(ext, "smd");
    if (!strcmp(cid, "psx"))          return !strcmp(ext, "chd") || !strcmp(ext, "pbp") || !strcmp(ext, "cue") || !strcmp(ext, "iso");
    if (!strcmp(cid, "mastersystem")) return !strcmp(ext, "sms") || !strcmp(ext, "sg");
    if (!strcmp(cid, "gamegear"))     return !strcmp(ext, "gg");
    if (!strcmp(cid, "pce"))          return !strcmp(ext, "pce") || !strcmp(ext, "cue") || !strcmp(ext, "chd");
    if (!strcmp(cid, "atari2600"))    return !strcmp(ext, "a26") || !strcmp(ext, "bin");
    if (!strcmp(cid, "atari7800"))    return !strcmp(ext, "a78") || !strcmp(ext, "bin");
    if (!strcmp(cid, "wonderswan"))   return !strcmp(ext, "ws") || !strcmp(ext, "wsc");
    if (!strcmp(cid, "arcade"))       return !strcmp(ext, "zip");
    if (!strcmp(cid, "n64"))          return !strcmp(ext, "z64") || !strcmp(ext, "n64") || !strcmp(ext, "v64");
    if (!strcmp(cid, "nds"))          return !strcmp(ext, "nds");
    if (!strcmp(cid, "dreamcast"))    return !strcmp(ext, "chd") || !strcmp(ext, "cdi") || !strcmp(ext, "gdi") || !strcmp(ext, "cue");
    if (!strcmp(cid, "psp"))          return !strcmp(ext, "iso") || !strcmp(ext, "cso") || !strcmp(ext, "chd") || !strcmp(ext, "pbp");
    if (!strcmp(cid, "sega32x"))      return !strcmp(ext, "32x") || !strcmp(ext, "md") || !strcmp(ext, "bin") || !strcmp(ext, "gen") || !strcmp(ext, "smd") || !strcmp(ext, "chd") || !strcmp(ext, "cue");
    return 0;
}

static int is_image_ext(const char *name) {
    const char *dot = strrchr(name, '.');
    if (!dot) return 0;
    return !strcasecmp(dot, ".png") || !strcasecmp(dot, ".jpg") || !strcasecmp(dot, ".jpeg") || !strcasecmp(dot, ".bmp");
}

static int is_video_ext(const char *name) {
    const char *dot = strrchr(name, '.');
    if (!dot) return 0;
    return !strcasecmp(dot, ".mp4") || !strcasecmp(dot, ".mkv") || !strcasecmp(dot, ".avi") || !strcasecmp(dot, ".webm") || !strcasecmp(dot, ".mov");
}

static void format_playtime(uint32_t sec, char *out, size_t sz) {
    if (sec == 0) snprintf(out, sz, "Not played yet");
    else if (sec < 60) snprintf(out, sz, "< 1 min played");
    else if (sec < 3600) snprintf(out, sz, "%um played", (unsigned)(sec / 60));
    else snprintf(out, sz, "%uh %um played", (unsigned)(sec / 3600), (unsigned)((sec % 3600) / 60));
}

static void mkdir_p_path(const char *path) {
    char tmp[320];
    snprintf(tmp, sizeof tmp, "%s", path);
    for (char *p = tmp + 1; *p; p++) {
        if (*p == '/') { *p = '\0'; mkdir(tmp, 0755); *p = '/'; }
    }
    mkdir(tmp, 0755);
}

static void get_rom_stem(const char *path, char *out, size_t sz) {
    const char *base = strrchr(path, '/');
    base = base ? base + 1 : path;
    snprintf(out, sz, "%s", base);
    char *dot = strrchr(out, '.');
    if (dot) *dot = '\0';
}

static int copy_file_raw(const char *src, const char *dst) {
    FILE *fi = fopen(src, "rb");
    if (!fi) return -1;
    FILE *fo = fopen(dst, "wb");
    if (!fo) { fclose(fi); return -1; }
    uint8_t buf[8192];
    size_t n;
    int err = 0;
    while ((n = fread(buf, 1, sizeof buf, fi)) > 0) {
        if (fwrite(buf, 1, n, fo) != n) { err = -1; break; }
    }
    fclose(fi);
    if (fclose(fo) != 0) err = -1;
    return err;
}

static void slot_dir_path(const char *cid, const char *stem, int slot, char *out, size_t sz) {
    snprintf(out, sz, "%s/%s/%s/slot%d", STATES_SD_DIR, cid, stem, slot);
}

static void slot_clear_files(const char *dir) {
    DIR *d = opendir(dir);
    if (!d) return;
    struct dirent *de;
    char fp[384];
    while ((de = readdir(d)) != NULL) {
        if (!strcmp(de->d_name, ".") || !strcmp(de->d_name, "..")) continue;
        snprintf(fp, sizeof fp, "%s/%s", dir, de->d_name);
        unlink(fp);
    }
    closedir(d);
    rmdir(dir);
}

static int slot_save_from_savedir(const char *cid, const char *rom_path, int slot, int capture_thumb) {
    char stem[160], sdir[320], save_dir[256];
    get_rom_stem(rom_path, stem, sizeof stem);
    slot_dir_path(cid, stem, slot, sdir, sizeof sdir);
    mkdir_p_path(sdir);
    snprintf(save_dir, sizeof save_dir, "/data/nzeus/deck/nzeus/games/saves/%s", cid);

    int copied = 0;
    size_t slen = strlen(stem);
    DIR *d = opendir(save_dir);
    if (d) {
        struct dirent *de;
        char sp[384], dp[420];
        while ((de = readdir(d)) != NULL) {
            if (!strcmp(de->d_name, ".") || !strcmp(de->d_name, "..")) continue;
            if (slen > 0 && strncmp(de->d_name, stem, slen) == 0 && (de->d_name[slen] == '.' || de->d_name[slen] == '\0')) {
                snprintf(sp, sizeof sp, "%s/%s", save_dir, de->d_name);
                snprintf(dp, sizeof dp, "%s/%s", sdir, de->d_name);
                if (copy_file_raw(sp, dp) == 0) copied++;
            }
        }
        closedir(d);
    }
    /* Clear any IMPORTED marker after saving active state */
    char imp[384]; snprintf(imp, sizeof imp, "%s/IMPORTED", sdir); unlink(imp);
    if (capture_thumb) {
        char tp[384]; snprintf(tp, sizeof tp, "%s/thumb.png", sdir);
        capture_fb_thumb_png(tp, 160, 120);
    }
    return copied;
}

static int slot_load_to_savedir(const char *cid, const char *rom_path, int slot) {
    char stem[160], sdir[320], save_dir[256];
    get_rom_stem(rom_path, stem, sizeof stem);
    slot_dir_path(cid, stem, slot, sdir, sizeof sdir);
    snprintf(save_dir, sizeof save_dir, "/data/nzeus/deck/nzeus/games/saves/%s", cid);
    mkdir_p_path(save_dir);

    DIR *d = opendir(sdir);
    if (!d) return 0;
    int copied = 0;
    struct dirent *de;
    char sp[384], dp[420];
    while ((de = readdir(d)) != NULL) {
        if (!strcmp(de->d_name, ".") || !strcmp(de->d_name, "..")) continue;
        if (!strcmp(de->d_name, "thumb.png") || !strcmp(de->d_name, "IMPORTED")) continue;
        snprintf(sp, sizeof sp, "%s/%s", sdir, de->d_name);
        snprintf(dp, sizeof dp, "%s/%s", save_dir, de->d_name);
        struct stat st;
        if (stat(sp, &st) == 0 && S_ISREG(st.st_mode)) {
            if (copy_file_raw(sp, dp) == 0) copied++;
        }
    }
    closedir(d);
    char imp[384]; snprintf(imp, sizeof imp, "%s/IMPORTED", sdir); unlink(imp);
    return copied;
}

static void slot_stat_dir(const char *cid, const char *rom_path, int slot, int *exists, uint32_t *bytes, int *has_thumb, int *imported) {
    *exists = 0; *bytes = 0; *has_thumb = 0; *imported = 0;
    char stem[160], sdir[320];
    get_rom_stem(rom_path, stem, sizeof stem);
    slot_dir_path(cid, stem, slot, sdir, sizeof sdir);
    DIR *d = opendir(sdir);
    if (!d) return;
    struct dirent *de;
    char fp[384];
    while ((de = readdir(d)) != NULL) {
        if (!strcmp(de->d_name, ".") || !strcmp(de->d_name, "..")) continue;
        if (!strcmp(de->d_name, "thumb.png")) { *has_thumb = 1; continue; }
        if (!strcmp(de->d_name, "IMPORTED")) { *imported = 1; continue; }
        snprintf(fp, sizeof fp, "%s/%s", sdir, de->d_name);
        struct stat st;
        if (stat(fp, &st) == 0 && S_ISREG(st.st_mode)) {
            *exists = 1;
            *bytes += (uint32_t)st.st_size;
        }
    }
    closedir(d);
}

static void free_slot_thumbs(void) {
    for (int i = 0; i < 3; i++) {
        if (g_slots[i].thumb) { free(g_slots[i].thumb); g_slots[i].thumb = NULL; }
        g_slots[i].thumb_tried = 0;
    }
}

static void open_slots_modal(int game_idx) {
    if (game_idx < 0 || game_idx >= g_game_count) return;
    free_slot_thumbs();
    g_slot_game_idx = game_idx;
    g_slot_sel = g_active_slot - 1;
    if (g_slot_sel < 0 || g_slot_sel > 2) g_slot_sel = 0;
    GameEntry *g = &g_games[game_idx];
    const char *cid = CONSOLES[g->console_idx].id;
    char stem[160], sdir[320], tp[384];
    get_rom_stem(g->path, stem, sizeof stem);
    for (int i = 0; i < 3; i++) {
        memset(&g_slots[i], 0, sizeof g_slots[i]);
        slot_stat_dir(cid, g->path, i + 1, &g_slots[i].exists, &g_slots[i].total_bytes, &g_slots[i].has_thumb, &g_slots[i].imported);
        if (g_slots[i].has_thumb) {
            slot_dir_path(cid, stem, i + 1, sdir, sizeof sdir);
            snprintf(tp, sizeof tp, "%s/thumb.png", sdir);
            int w, h, ch;
            unsigned char *px = stbi_load(tp, &w, &h, &ch, 3);
            if (px) {
                g_slots[i].thumb = (uint8_t *)malloc(160 * 120 * 3);
                if (g_slots[i].thumb) {
                    for (int dy = 0; dy < 120; dy++) {
                        int sy = (dy * h) / 120;
                        for (int dx = 0; dx < 160; dx++) {
                            int sx = (dx * w) / 160;
                            memcpy(g_slots[i].thumb + (dy * 160 + dx) * 3, px + (sy * w + sx) * 3, 3);
                        }
                    }
                }
                stbi_image_free(px);
            }
        }
    }
    set_screen(SCR_SLOTS);
}

static void save_playtime(void);

static void write_stats_mirror(void) {
    mkdir_p_path(STATES_SD_DIR);
    FILE *f = fopen(STATS_SD_PATH, "w");
    if (!f) return;
    fprintf(f, "# Project Arcadia Stats & Save Slots (synced with Manager app)\n");
    fprintf(f, "UPDATED_BY|CONSOLE\n");
    fprintf(f, "ACTIVE_SLOT|%d\n", g_active_slot);
    if (g_last_game_path[0]) fprintf(f, "LAST_GAME|%s\n", g_last_game_path);
    for (int i = 0; i < g_game_count; i++) {
        GameEntry *g = &g_games[i];
        const char *cid = CONSOLES[g->console_idx].id;
        char stem[160];
        get_rom_stem(g->path, stem, sizeof stem);
        fprintf(f, "TIME|%s|%s|%u|%s\n", cid, stem, (unsigned)g->playtime_sec, g->path);
        for (int s = 1; s <= 3; s++) {
            int ex = 0, ht = 0, imp = 0; uint32_t by = 0;
            slot_stat_dir(cid, g->path, s, &ex, &by, &ht, &imp);
            if (ex || ht) {
                fprintf(f, "SLOT|%s|%s|%d|%u|%d\n", cid, stem, s, (unsigned)by, ht);
            }
        }
    }
    fclose(f);
}

static void load_playtime(void) {
    FILE *f = fopen(PLAYTIME_PATH, "r");
    if (f) {
        char line[320];
        while (fgets(line, sizeof line, f)) {
            char *nl = strpbrk(line, "\r\n"); if (nl) *nl = '\0';
            char *bar = strrchr(line, '|');
            if (!bar) continue;
            *bar = '\0';
            uint32_t sec = (uint32_t)strtoul(bar + 1, NULL, 10);
            for (int i = 0; i < g_game_count; i++)
                if (!strcmp(g_games[i].path, line)) { g_games[i].playtime_sec = sec; break; }
        }
        fclose(f);
    }
    f = fopen(LASTGAME_PATH, "r");
    if (f) {
        if (fgets(g_last_game_path, sizeof g_last_game_path, f)) {
            char *nl = strpbrk(g_last_game_path, "\r\n"); if (nl) *nl = '\0';
        }
        fclose(f);
    }
    /* Two-way sync: if Manager updated Games\arcadia_stats.txt via SD or USB MTP, import it (immune to missing RTC!) */
    int from_mgr = 0;
    f = fopen(STATS_SD_PATH, "r");
    if (f) {
        char line[512];
        while (fgets(line, sizeof line, f)) {
            char *nl = strpbrk(line, "\r\n"); if (nl) *nl = '\0';
            if (!strcmp(line, "UPDATED_BY|MANAGER")) { from_mgr = 1; break; }
        }
        if (from_mgr) {
            rewind(f);
            for (int i = 0; i < g_game_count; i++) g_games[i].playtime_sec = 0;
            g_last_game_path[0] = '\0';
            while (fgets(line, sizeof line, f)) {
                char *nl = strpbrk(line, "\r\n"); if (nl) *nl = '\0';
                if (!strncmp(line, "ACTIVE_SLOT|", 12)) {
                    int sl = atoi(line + 12);
                    if (sl >= 1 && sl <= 3) g_active_slot = sl;
                } else if (!strncmp(line, "LAST_GAME|", 10)) {
                    snprintf(g_last_game_path, sizeof g_last_game_path, "%s", line + 10);
                } else if (!strncmp(line, "TIME|", 5)) {
                    char *p = line + 5;
                    char *c1 = strchr(p, '|'); if (!c1) continue; *c1++ = '\0';
                    char *c2 = strchr(c1, '|'); if (!c2) continue; *c2++ = '\0';
                    char *c3 = strchr(c2, '|'); if (!c3) continue; *c3++ = '\0';
                    uint32_t sec = (uint32_t)strtoul(c2, NULL, 10);
                    for (int i = 0; i < g_game_count; i++)
                        if (!strcmp(g_games[i].path, c3)) { g_games[i].playtime_sec = sec; break; }
                }
            }
        }
        fclose(f);
    }
    if (from_mgr) save_playtime();
    else write_stats_mirror();
}

static void save_playtime(void) {
    mkdir("/data/arcadia", 0755);
    FILE *f = fopen(PLAYTIME_PATH, "w");
    if (f) {
        for (int i = 0; i < g_game_count; i++)
            if (g_games[i].playtime_sec > 0)
                fprintf(f, "%s|%u\n", g_games[i].path, (unsigned)g_games[i].playtime_sec);
        fclose(f);
    }
    if (g_last_game_path[0]) {
        f = fopen(LASTGAME_PATH, "w");
        if (f) { fprintf(f, "%s\n", g_last_game_path); fclose(f); }
    } else {
        unlink(LASTGAME_PATH);
    }
    write_stats_mirror();
}

static uint32_t id3_syncsafe(const uint8_t *b) {
    return ((uint32_t)(b[0] & 0x7F) << 21) | ((uint32_t)(b[1] & 0x7F) << 14) |
           ((uint32_t)(b[2] & 0x7F) << 7)  |  (uint32_t)(b[3] & 0x7F);
}

static uint32_t id3_be32(const uint8_t *b) {
    return ((uint32_t)b[0] << 24) | ((uint32_t)b[1] << 16) | ((uint32_t)b[2] << 8) | (uint32_t)b[3];
}

static void id3_copy_text(const uint8_t *data, size_t len, char *out, size_t out_sz) {
    if (len < 1 || out_sz < 2) { out[0] = '\0'; return; }
    uint8_t enc = data[0];
    const uint8_t *p = data + 1;
    size_t rem = len - 1, o = 0;
    if (enc == 1 || enc == 2) {
        /* UTF-16: skip BOM if present, keep printable ASCII cleanly */
        int le = 0;
        if (rem >= 2 && p[0] == 0xFF && p[1] == 0xFE) { le = 1; p += 2; rem -= 2; }
        else if (rem >= 2 && p[0] == 0xFE && p[1] == 0xFF) { p += 2; rem -= 2; }
        for (size_t i = 0; i + 1 < rem && o + 1 < out_sz; i += 2) {
            uint16_t ch = le ? (p[i] | ((uint16_t)p[i+1] << 8)) : (((uint16_t)p[i] << 8) | p[i+1]);
            if (ch == 0) break;
            out[o++] = (ch >= 32 && ch < 127) ? (char)ch : ' ';
        }
    } else {
        for (size_t i = 0; i < rem && o + 1 < out_sz; i++) {
            if (p[i] == 0) break;
            out[o++] = (p[i] >= 32 && p[i] < 127) ? (char)p[i] : (p[i] >= 128 ? ' ' : ' ');
        }
    }
    while (o > 0 && out[o - 1] == ' ') o--;
    out[o] = '\0';
}

static Color boost_glow_col(int r, int g, int b);
static void music_set_cover_from_rgb(const uint8_t *px, int w, int h) {
    if (!px || w <= 0 || h <= 0) return;
    free(g_music_cover);
    g_music_cover = (uint8_t *)malloc(MUSIC_COV_SZ * MUSIC_COV_SZ * 3);
    if (!g_music_cover) return;
    int sr = 0, sg = 0, sb = 0, cnt = 0;
    for (int dy = 0; dy < MUSIC_COV_SZ; dy++) {
        int sy = (dy * h) / MUSIC_COV_SZ;
        for (int dx = 0; dx < MUSIC_COV_SZ; dx++) {
            int sx = (dx * w) / MUSIC_COV_SZ;
            const uint8_t *s = px + (sy * w + sx) * 3;
            uint8_t *d = g_music_cover + (dy * MUSIC_COV_SZ + dx) * 3;
            d[0] = s[0]; d[1] = s[1]; d[2] = s[2];
            if ((dx % 12 == 0) && (dy % 12 == 0)) { sr += s[0]; sg += s[1]; sb += s[2]; cnt++; }
        }
    }
    if (cnt > 0) g_music_glow = boost_glow_col(sr / cnt, sg / cnt, sb / cnt);
}

static void music_try_load_cover_file(const char *path) {
    if (g_music_cover || !path || !path[0]) return;
    int w = 0, h = 0, ch = 0;
    unsigned char *px = stbi_load(path, &w, &h, &ch, 3);
    if (px) { music_set_cover_from_rgb(px, w, h); stbi_image_free(px); }
}

static void music_load_lrc(const char *audio_path) {
    g_lrc_count = 0;
    char dir[256], stem[160], lrc_path[384];
    snprintf(dir, sizeof dir, "%s", audio_path);
    char *sl = strrchr(dir, '/');
    const char *base = sl ? sl + 1 : audio_path;
    if (sl) *sl = '\0'; else strcpy(dir, ".");
    snprintf(stem, sizeof stem, "%s", base);
    char *dot = strrchr(stem, '.'); if (dot) *dot = '\0';

    const char *exts[3] = { ".lrc", ".LRC", ".txt" };
    FILE *f = NULL;
    for (int e = 0; e < 3 && !f; e++) {
        snprintf(lrc_path, sizeof lrc_path, "%s/%s%s", dir, stem, exts[e]);
        f = fopen(lrc_path, "r");
    }
    if (!f) return;

    char line[320];
    int unsynced_idx = 0;
    while (fgets(line, sizeof line, f) && g_lrc_count < MAX_LRC_LINES) {
        char *p = line;
        if ((unsigned char)p[0] == 0xEF && (unsigned char)p[1] == 0xBB && (unsigned char)p[2] == 0xBF) p += 3;
        size_t ln = strlen(p);
        while (ln > 0 && (p[ln - 1] == '\r' || p[ln - 1] == '\n')) p[--ln] = '\0';
        if (!p[0]) continue;

        /* Collect up to 4 timestamps on a single line (e.g. [00:12.00][01:05.50]Chorus) */
        float ts[4]; int nt = 0;
        while (*p == '[') {
            char *cl = strchr(p, ']');
            if (!cl) break;
            if (!strncmp(p, "[ar:", 4) && !g_music_artist[0]) {
                int k = (int)(cl - (p + 4)); if (k > 63) k = 63;
                memcpy(g_music_artist, p + 4, (size_t)k); g_music_artist[k] = '\0';
            } else if (!strncmp(p, "[al:", 4) && !g_music_album[0]) {
                int k = (int)(cl - (p + 4)); if (k > 63) k = 63;
                memcpy(g_music_album, p + 4, (size_t)k); g_music_album[k] = '\0';
            } else if (!strncmp(p, "[ti:", 4)) {
                int k = (int)(cl - (p + 4)); if (k > 95) k = 95;
                if (k > 0) { memcpy(g_music_title, p + 4, (size_t)k); g_music_title[k] = '\0'; }
            } else {
                int mm = 0; float ss = 0.0f;
                if (sscanf(p + 1, "%d:%f", &mm, &ss) == 2 && nt < 4 && mm >= 0 && ss >= 0.0f) {
                    ts[nt++] = (float)mm * 60.0f + ss;
                }
            }
            p = cl + 1;
        }
        while (*p == ' ' || *p == '\t') p++;
        if (nt > 0) {
            for (int i = 0; i < nt && g_lrc_count < MAX_LRC_LINES; i++) {
                g_lrc[g_lrc_count].time_sec = ts[i];
                snprintf(g_lrc[g_lrc_count].text, sizeof g_lrc[0].text, "%s", p[0] ? p : "...");
                g_lrc_count++;
            }
        } else if (unsynced_idx < MAX_LRC_LINES && p[0] != '[' && p[0] != '\0') {
            /* Plain .txt fallback spaced cleanly */
            g_lrc[g_lrc_count].time_sec = (float)unsynced_idx * 4.0f;
            snprintf(g_lrc[g_lrc_count].text, sizeof g_lrc[0].text, "%s", p);
            g_lrc_count++;
            unsynced_idx++;
        }
    }
    fclose(f);
    /* Insertion sort by timestamp */
    for (int i = 1; i < g_lrc_count; i++) {
        LrcLine key = g_lrc[i];
        int j = i - 1;
        while (j >= 0 && g_lrc[j].time_sec > key.time_sec) { g_lrc[j + 1] = g_lrc[j]; j--; }
        g_lrc[j + 1] = key;
    }
}

static void music_load_metadata_and_art(const char *path) {
    free(g_music_cover); g_music_cover = NULL;
    g_music_glow = (Color){ 62, 162, 245 };
    g_music_title[0] = g_music_artist[0] = g_music_album[0] = '\0';

    char dir[256], stem[160];
    snprintf(dir, sizeof dir, "%s", path);
    char *sl = strrchr(dir, '/');
    const char *base = sl ? sl + 1 : path;
    if (sl) *sl = '\0'; else strcpy(dir, ".");
    snprintf(stem, sizeof stem, "%s", base);
    char *dot = strrchr(stem, '.'); if (dot) *dot = '\0';

    /* Fallback title/artist from filename ("Artist - Title") */
    const char *dash = strstr(stem, " - ");
    if (dash) {
        int al = (int)(dash - stem); if (al > 63) al = 63;
        memcpy(g_music_artist, stem, (size_t)al); g_music_artist[al] = '\0';
        snprintf(g_music_title, sizeof g_music_title, "%s", dash + 3);
    } else {
        snprintf(g_music_title, sizeof g_music_title, "%s", stem);
    }

    /* Try parsing ID3v2 header (TIT2, TPE1, TALB, APIC embedded cover art) */
    FILE *f = fopen(path, "rb");
    if (f) {
        uint8_t hdr[10];
        if (fread(hdr, 1, 10, f) == 10 && !memcmp(hdr, "ID3", 3)) {
            uint8_t ver = hdr[3];
            uint32_t tag_sz = id3_syncsafe(hdr + 6);
            if (tag_sz > 0 && tag_sz <= 2 * 1024 * 1024) {
                uint8_t *buf = (uint8_t *)malloc(tag_sz);
                if (buf && fread(buf, 1, tag_sz, f) == tag_sz) {
                    size_t pos = 0;
                    while (pos + 10 <= tag_sz) {
                        if (buf[pos] == 0) break;
                        char fid[5] = { (char)buf[pos], (char)buf[pos+1], (char)buf[pos+2], (char)buf[pos+3], 0 };
                        uint32_t fsz = (ver == 4) ? id3_syncsafe(buf + pos + 4) : id3_be32(buf + pos + 4);
                        pos += 10;
                        if (fsz == 0 || pos + fsz > tag_sz) break;
                        const uint8_t *fd = buf + pos;
                        if (!strcmp(fid, "TIT2")) id3_copy_text(fd, fsz, g_music_title, sizeof g_music_title);
                        else if (!strcmp(fid, "TPE1")) id3_copy_text(fd, fsz, g_music_artist, sizeof g_music_artist);
                        else if (!strcmp(fid, "TALB")) id3_copy_text(fd, fsz, g_music_album, sizeof g_music_album);
                        else if (!strcmp(fid, "APIC") && !g_music_cover && fsz > 16) {
                            size_t k = 1; /* skip encoding byte */
                            while (k < fsz && fd[k] != 0) k++; /* MIME */
                            k++; /* null */
                            if (k + 1 < fsz) {
                                k++; /* picture type */
                                if (fd[0] == 1 || fd[0] == 2) {
                                    while (k + 1 < fsz && !(fd[k] == 0 && fd[k+1] == 0)) k += 2;
                                    k += 2;
                                } else {
                                    while (k < fsz && fd[k] != 0) k++;
                                    k++;
                                }
                                if (k + 8 < fsz) {
                                    int w = 0, h = 0, ch = 0;
                                    unsigned char *px = stbi_load_from_memory(fd + k, (int)(fsz - k), &w, &h, &ch, 3);
                                    if (px) { music_set_cover_from_rgb(px, w, h); stbi_image_free(px); }
                                }
                            }
                        }
                        pos += fsz;
                    }
                }
                free(buf);
            }
        }
        fclose(f);
    }

    /* Sidecar cover art fallbacks */
    char cp[384];
    const char *cands[6] = { ".png", ".jpg", ".jpeg", NULL, NULL, NULL };
    for (int i = 0; i < 3 && !g_music_cover; i++) {
        snprintf(cp, sizeof cp, "%s/%s%s", dir, stem, cands[i]);
        music_try_load_cover_file(cp);
    }
    const char *folder_names[4] = { "cover.png", "cover.jpg", "folder.jpg", "folder.png" };
    for (int i = 0; i < 4 && !g_music_cover; i++) {
        snprintf(cp, sizeof cp, "%s/%s", dir, folder_names[i]);
        music_try_load_cover_file(cp);
    }
    snprintf(cp, sizeof cp, "/sdcard/nzeus/games/music/covers/%s.png", stem);
    music_try_load_cover_file(cp);

    music_load_lrc(path);
}

static void music_send_cmd(const char *cmd) {
    if (g_music_cmd_fd < 0) return;
    if (write(g_music_cmd_fd, cmd, strlen(cmd)) < 0) {}
}

static void music_seek_rel(int delta_sec) {
    if (g_music_pid <= 0 || delta_sec == 0) return;
    char cmd[48];
    snprintf(cmd, sizeof cmd, "seek %d 0\n", delta_sec);
    music_send_cmd(cmd);
    g_music_pos_sec += (float)delta_sec;
    if (g_music_pos_sec < 0.0f) g_music_pos_sec = 0.0f;
    if (g_music_dur_sec > 0.0f && g_music_pos_sec > g_music_dur_sec) g_music_pos_sec = g_music_dur_sec;
    g_music_seek_badge = delta_sec;
    g_music_seek_badge_t = 0.85f;
}

static void music_toggle_pause(void) {
    if (g_music_pid <= 0) return;
    g_music_paused = !g_music_paused;
    music_send_cmd("pause\n");
}

static void music_stop(void) {
    int was_running = 0;
    if (g_music_pid > 0) {
        was_running = 1;
        music_send_cmd("quit\n");
        int reaped = 0;
        for (int i = 0; i < 8; i++) {
            if (waitpid(g_music_pid, NULL, WNOHANG) > 0) { reaped = 1; break; }
            usleep(25000);
        }
        if (!reaped) {
            kill(g_music_pid, SIGTERM);
            for (int i = 0; i < 8; i++) {
                if (waitpid(g_music_pid, NULL, WNOHANG) > 0) { reaped = 1; break; }
                usleep(25000);
            }
        }
        if (!reaped) {
            kill(g_music_pid, SIGKILL);
            for (int i = 0; i < 20; i++) {
                if (waitpid(g_music_pid, NULL, WNOHANG) > 0) { reaped = 1; break; }
                usleep(25000);
            }
        }
    }
    if (g_music_cmd_fd >= 0) { close(g_music_cmd_fd); g_music_cmd_fd = -1; }
    if (g_music_out_fd >= 0) { close(g_music_out_fd); g_music_out_fd = -1; }
    g_music_pid = -1;
    g_music_idx = -1;
    g_music_paused = 0;
    g_music_pos_sec = 0.0f;
    g_music_dur_sec = 0.0f;
    g_music_out_len = 0;
    g_music_view = 0;
    g_wheel_active = 0;
    g_wheel_accum = 0.0f;
    g_music_tilt_dir = 0;
    g_music_seek_key_held = 0;
    if (was_running) usleep(50000); /* Ensure /dev/snd/pcmC0D0p is fully released before next player opens ALSA */
}

static void media_sync_scroll(void) {
    int vis = (g_media_tab == 1 && g_music_pid > 0) ? 6 : 7;
    if (g_media_sel < 0) g_media_sel = 0;
    if (g_media_count > 0 && g_media_sel >= g_media_count) g_media_sel = g_media_count - 1;
    if (g_media_sel < g_media_scroll) g_media_scroll = g_media_sel;
    if (g_media_sel >= g_media_scroll + vis) g_media_scroll = g_media_sel - vis + 1;
    if (g_media_scroll < 0) g_media_scroll = 0;
}

static void cf_free_cache(void) {
    for (int i = 0; i < g_cf_count; i++) {
        free(g_cf_cache[i].rgb);
        g_cf_cache[i].rgb = NULL;
        g_cf_cache[i].media_idx = -1;
    }
    g_cf_count = 0;
}

static void cf_make_procedural(uint8_t *rgb, const char *name) {
    uint32_t h = 2166136261u;
    for (const char *p = name ? name : "A"; *p; p++) { h ^= (uint8_t)*p; h *= 16777619u; }
    static const uint8_t pals[6][2][3] = {
        { { 24,  74, 162 }, { 245, 166,  35 } },
        { { 18,  42,  66 }, { 232,  96, 108 } },
        { { 30,  96,  88 }, { 142, 224, 178 } },
        { { 72,  42, 128 }, { 255, 122, 186 } },
        { { 156, 48,  42 }, { 248, 210,  92 } },
        { { 34,  40,  54 }, {  68, 174, 248 } },
    };
    const uint8_t *c0 = pals[h % 6][0];
    const uint8_t *c1 = pals[h % 6][1];
    for (int y = 0; y < CF_SZ; y++) {
        float t = (float)y / (float)(CF_SZ - 1);
        for (int x = 0; x < CF_SZ; x++) {
            float dx = (float)(x - CF_SZ / 2) / (float)(CF_SZ / 2);
            float dy = (float)(y - CF_SZ / 2) / (float)(CF_SZ / 2);
            float d = sqrtf(dx * dx + dy * dy);
            float m = t * 0.65f + (float)x / (float)CF_SZ * 0.35f;
            if (d < 0.56f && d > 0.22f) m = 1.0f - m;
            uint8_t *px = rgb + (y * CF_SZ + x) * 3;
            px[0] = (uint8_t)(c0[0] + (c1[0] - c0[0]) * m);
            px[1] = (uint8_t)(c0[1] + (c1[1] - c0[1]) * m);
            px[2] = (uint8_t)(c0[2] + (c1[2] - c0[2]) * m);
            if (d < 0.14f) { px[0] = 242; px[1] = 244; px[2] = 248; }
            else if (x < 4 || x >= CF_SZ - 4 || y < 4 || y >= CF_SZ - 4) { px[0] = 246; px[1] = 242; px[2] = 232; }
        }
    }
}

static const uint8_t *cf_get_thumb(int idx) {
    if (idx < 0 || idx >= g_media_count) return NULL;
    for (int i = 0; i < g_cf_count; i++) {
        if (g_cf_cache[i].media_idx == idx) return g_cf_cache[i].rgb;
    }
    int slot = g_cf_count < MAX_CF_CACHE ? g_cf_count++ : (idx % MAX_CF_CACHE);
    free(g_cf_cache[slot].rgb);
    uint8_t *rgb = (uint8_t *)malloc(CF_SZ * CF_SZ * 3);
    if (!rgb) return NULL;
    g_cf_cache[slot].media_idx = idx;
    g_cf_cache[slot].rgb = rgb;

    /* Fast folder art check: cover.jpg / folder.jpg / <stem>.jpg */
    char dir[256], stem[160], cp[384];
    snprintf(dir, sizeof dir, "%s", g_media_paths[idx]);
    char *sl = strrchr(dir, '/');
    const char *base = sl ? sl + 1 : g_media_paths[idx];
    if (sl) *sl = '\0'; else strcpy(dir, ".");
    snprintf(stem, sizeof stem, "%s", base);
    char *dot = strrchr(stem, '.'); if (dot) *dot = '\0';
    int loaded = 0;
    const char *cands[4] = { "jpg", "png", "jpeg", NULL };
    for (int k = 0; cands[k] && !loaded; k++) {
        snprintf(cp, sizeof cp, "%s/%s.%s", dir, stem, cands[k]);
        int w = 0, h = 0, ch = 0;
        unsigned char *src = stbi_load(cp, &w, &h, &ch, 3);
        if (src && w > 0 && h > 0) {
            for (int y = 0; y < CF_SZ; y++) {
                int sy = (y * h) / CF_SZ;
                for (int x = 0; x < CF_SZ; x++) {
                    int sx = (x * w) / CF_SZ;
                    memcpy(rgb + (y * CF_SZ + x) * 3, src + (sy * w + sx) * 3, 3);
                }
            }
            stbi_image_free(src);
            loaded = 1;
        }
    }
    if (!loaded) {
        const char *fnames[3] = { "cover.jpg", "folder.jpg", "cover.png" };
        for (int k = 0; k < 3 && !loaded; k++) {
            snprintf(cp, sizeof cp, "%s/%s", dir, fnames[k]);
            int w = 0, h = 0, ch = 0;
            unsigned char *src = stbi_load(cp, &w, &h, &ch, 3);
            if (src && w > 0 && h > 0) {
                for (int y = 0; y < CF_SZ; y++) {
                    int sy = (y * h) / CF_SZ;
                    for (int x = 0; x < CF_SZ; x++) {
                        int sx = (x * w) / CF_SZ;
                        memcpy(rgb + (y * CF_SZ + x) * 3, src + (sy * w + sx) * 3, 3);
                    }
                }
                stbi_image_free(src);
                loaded = 1;
            }
        }
    }
    if (!loaded && idx == g_music_idx && g_music_cover) {
        for (int y = 0; y < CF_SZ; y++) {
            int sy = (y * MUSIC_COV_SZ) / CF_SZ;
            for (int x = 0; x < CF_SZ; x++) {
                int sx = (x * MUSIC_COV_SZ) / CF_SZ;
                memcpy(rgb + (y * CF_SZ + x) * 3, g_music_cover + (sy * MUSIC_COV_SZ + sx) * 3, 3);
            }
        }
        loaded = 1;
    }
    if (!loaded) cf_make_procedural(rgb, stem);
    return rgb;
}

static void music_play_idx(int idx) {
    if (idx < 0 || idx >= g_media_count) return;
    g_media_sel = idx;
    media_sync_scroll();
    music_stop();
    hw_apply_speaker(g_speaker_on);
    hw_apply_volume(g_volume);
    music_load_metadata_and_art(g_media_paths[idx]);
    if (access("/usr/bin/mplayer", X_OK) != 0) {
        show_toast("MPlayer not installed");
        return;
    }
    int in_p[2], out_p[2];
    if (pipe(in_p) != 0) return;
    if (pipe(out_p) != 0) { close(in_p[0]); close(in_p[1]); return; }
    pid_t pid = fork();
    if (pid == 0) {
        dup2(in_p[0], 0); dup2(out_p[1], 1);
        int devnull = open("/dev/null", O_WRONLY);
        if (devnull >= 0) { dup2(devnull, 2); close(devnull); }
        close(in_p[0]); close(in_p[1]); close(out_p[0]); close(out_p[1]);
        execl("/usr/bin/mplayer", "mplayer", "-slave", "-quiet", "-novideo", "-ao", "alsa", g_media_paths[idx], (char *)NULL);
        _exit(127);
    }
    close(in_p[0]); close(out_p[1]);
    if (pid > 0) {
        fcntl(in_p[1], F_SETFL, O_NONBLOCK);
        fcntl(out_p[0], F_SETFL, O_NONBLOCK);
        g_music_cmd_fd = in_p[1];
        g_music_out_fd = out_p[0];
        g_music_pid = pid;
        g_music_idx = idx;
        g_music_paused = 0;
        g_music_pos_sec = 0.0f;
        g_music_dur_sec = 0.0f;
        g_music_poll_ms = 0;
        g_music_view = 1; /* Open authentic horizontal iPod Classic UI! */
        g_pad_lx = g_pad_ly = 0.0f;
        g_wheel_active = 0;
        g_wheel_accum = 0.0f;
        music_send_cmd("get_time_length\n");
    } else {
        close(in_p[1]); close(out_p[0]);
    }
}

static void music_poll_auto_next(void) {
    if (g_music_pid <= 0) return;
    /* Read slave responses (ANS_LENGTH / ANS_TIME_POSITION) */
    if (g_music_out_fd >= 0) {
        ssize_t n = read(g_music_out_fd, g_music_out_buf + g_music_out_len, sizeof(g_music_out_buf) - 1 - (size_t)g_music_out_len);
        if (n > 0) {
            g_music_out_len += (int)n;
            g_music_out_buf[g_music_out_len] = '\0';
            char *ln = g_music_out_buf, *nl;
            while ((nl = strchr(ln, '\n')) != NULL) {
                *nl = '\0';
                if (!strncmp(ln, "ANS_LENGTH=", 11)) g_music_dur_sec = (float)atof(ln + 11);
                else if (!strncmp(ln, "ANS_TIME_POSITION=", 18)) g_music_pos_sec = (float)atof(ln + 18);
                ln = nl + 1;
            }
            g_music_out_len = (int)strlen(ln);
            if (g_music_out_len > 0 && ln != g_music_out_buf) memmove(g_music_out_buf, ln, (size_t)g_music_out_len + 1);
        }
    }
    uint64_t now = now_ms();
    if (!g_music_paused && now - g_music_poll_ms >= 350) {
        g_music_poll_ms = now;
        if (g_music_dur_sec <= 0.1f) music_send_cmd("get_time_length\n");
        music_send_cmd("get_time_pos\n");
    }
    if (g_music_paused) return;
    int st = 0;
    if (waitpid(g_music_pid, &st, WNOHANG) == g_music_pid) {
        int nxt = g_music_idx + 1;
        int keep_view = g_music_view;
        if (g_music_cmd_fd >= 0) { close(g_music_cmd_fd); g_music_cmd_fd = -1; }
        if (g_music_out_fd >= 0) { close(g_music_out_fd); g_music_out_fd = -1; }
        g_music_pid = -1;
        if (g_screen == SCR_MEDIA && g_media_tab == 1 && g_media_count > 0) {
            if (nxt >= g_media_count) nxt = 0;
            g_media_sel = nxt;
            music_play_idx(nxt);
            if (keep_view > 0) g_music_view = keep_view;
        } else {
            g_music_idx = -1;
            g_music_view = 0;
        }
    }
}

static int lrc_current_index(void) {
    if (g_lrc_count == 0) return -1;
    int cur = 0;
    for (int i = 0; i < g_lrc_count; i++) {
        if (g_lrc[i].time_sec <= g_music_pos_sec + 0.25f) cur = i;
        else break;
    }
    return cur;
}

static void music_sync_volume(int pct) {
    if (g_music_pid <= 0 || g_music_cmd_fd < 0) return;
    char vcmd[32];
    int n = snprintf(vcmd, sizeof vcmd, "volume %d 1\n", pct);
    if (n > 0) { ssize_t w = write(g_music_cmd_fd, vcmd, (size_t)n); (void)w; }
}

static int str_contains_ci(const char *hay, const char *needle) {
    if (!needle || !needle[0]) return 1;
    if (!hay) return 0;
    size_t nlen = strlen(needle);
    for (const char *p = hay; *p; p++) {
        size_t k = 0;
        while (k < nlen && p[k] && tolower((unsigned char)p[k]) == tolower((unsigned char)needle[k])) k++;
        if (k == nlen) return 1;
    }
    return 0;
}

static void fmt_mmss(float sec, char *out, size_t sz) {
    if (sec < 0.0f) sec = 0.0f;
    int s = (int)(sec + 0.5f);
    snprintf(out, sz, "%d:%02d", s / 60, s % 60);
}

static int is_audio_ext(const char *name) {
    const char *dot = strrchr(name, '.');
    if (!dot) return 0;
    return !strcasecmp(dot, ".mp3") || !strcasecmp(dot, ".ogg") || !strcasecmp(dot, ".wav") ||
           !strcasecmp(dot, ".flac") || !strcasecmp(dot, ".m4a") || !strcasecmp(dot, ".aac") ||
           !strcasecmp(dot, ".opus") || !strcasecmp(dot, ".wma");
}

static void rebuild_filter(void) {
    g_filtered_count = 0;
    int searching = (g_search_query[0] != '\0');
    for (int pass = 0; pass < 3; pass++) {
        for (int i = 0; i < g_game_count; i++) {
            if (searching) {
                if (!str_contains_ci(g_games[i].title, g_search_query) &&
                    !str_contains_ci(g_games[i].stem, g_search_query) &&
                    !str_contains_ci(CONSOLES[g_games[i].console_idx].label, g_search_query))
                    continue;
            } else {
                if (g_console_filter == -1 && !g_games[i].fav) continue;
                if (g_console_filter > 0 && g_games[i].console_idx != g_console_filter) continue;
            }
            int is_last = (g_last_game_path[0] && !strcmp(g_games[i].path, g_last_game_path));
            if (pass == 0 && !g_games[i].fav) continue;
            if (pass == 1 && (g_games[i].fav || !is_last)) continue;
            if (pass == 2 && (g_games[i].fav || is_last)) continue;
            g_filtered[g_filtered_count++] = i;
        }
    }
    if (g_sel_game >= g_filtered_count) g_sel_game = g_filtered_count > 0 ? g_filtered_count - 1 : 0;
    if (g_sel_game < 0) g_sel_game = 0;
}

static void rebuild_active_consoles(void) {
    g_active_count = 0;
    g_active_consoles[g_active_count++] = 0; /* All Games */
    for (int c = 1; c < MAX_CONSOLES; c++) {
        for (int i = 0; i < g_game_count; i++) {
            if (g_games[i].console_idx == c) {
                g_active_consoles[g_active_count++] = c;
                break;
            }
        }
    }
    g_active_consoles[g_active_count++] = -1; /* Favorites (L1 from All Games, or L1+R1 anytime) */
    g_active_pos = 0;
    g_console_filter = 0;
}

static void scan_games(void) {
    g_game_count = 0;
    const char *bases[] = { "/sdcard/nzeus/games/roms", "/data/nzeus/games/roms", NULL };
    for (int c = 1; c < MAX_CONSOLES; c++) {
        for (int b = 0; bases[b]; b++) {
            char dir_path[256];
            snprintf(dir_path, sizeof dir_path, "%s/%s", bases[b], CONSOLES[c].id);
            DIR *d = opendir(dir_path);
            if (!d) continue;
            struct dirent *de;
            while ((de = readdir(d)) && g_game_count < MAX_GAMES) {
                if (de->d_name[0] == '.') continue;
                if (!valid_rom_ext(de->d_name, c)) continue;
                GameEntry *g = &g_games[g_game_count++];
                memset(g, 0, sizeof *g);
                snprintf(g->path, sizeof g->path, "%s/%s", dir_path, de->d_name);
                clean_title(de->d_name, g->title, sizeof g->title, g->stem, sizeof g->stem);
                g->console_idx = c;
                struct stat st;
                if (stat(g->path, &st) == 0) g->size_kb = (uint32_t)(st.st_size / 1024);
            }
            closedir(d);
            break;
        }
    }
    load_favorites();
    load_playtime();
    rebuild_active_consoles();
    rebuild_filter();
}

static uint8_t *load_cover_scaled(const char *path, int dst_w, int dst_h) {
    int w, h, ch;
    unsigned char *img = stbi_load(path, &w, &h, &ch, 3);
    if (!img) return NULL;
    uint8_t *dst = (uint8_t *)malloc((size_t)dst_w * (size_t)dst_h * 3);
    if (dst) {
        for (int y = 0; y < dst_h; y++) {
            int sy = (y * h) / dst_h;
            for (int x = 0; x < dst_w; x++) {
                int sx = (x * w) / dst_w;
                const uint8_t *sp = img + (sy * w + sx) * 3;
                uint8_t *dp = dst + (y * dst_w + x) * 3;
                dp[0] = sp[0]; dp[1] = sp[1]; dp[2] = sp[2];
            }
        }
    }
    stbi_image_free(img);
    return dst;
}

static Color boost_glow_col(int r, int g, int b) {
    int avg = (r + g + b) / 3;
    /* Boost saturation slightly so glows stay vivid on dark/OLED backgrounds */
    r = avg + ((r - avg) * 18) / 10;
    g = avg + ((g - avg) * 18) / 10;
    b = avg + ((b - avg) * 18) / 10;
    if (r < 0) r = 0; if (r > 255) r = 255;
    if (g < 0) g = 0; if (g > 255) g = 255;
    if (b < 0) b = 0; if (b > 255) b = 255;
    int mx = r > g ? (r > b ? r : b) : (g > b ? g : b);
    if (mx < 90) {
        int lift = 90 - mx;
        r += lift; g += lift; b += lift;
        if (r > 255) r = 255; if (g > 255) g = 255; if (b > 255) b = 255;
    }
    return (Color){ (uint8_t)r, (uint8_t)g, (uint8_t)b };
}

static void compute_cover_glow(GameEntry *g) {
    g->glow_ready = 1;
    if (!g->cover) {
        Color bc = CONSOLES[g->console_idx].badge;
        for (int q = 0; q < 4; q++) g->glow[q] = bc;
        return;
    }
    /* Sample 4 quadrants (TL, TR, BL, BR), favoring vivid non-white/non-black pixels */
    int half = TILE_SZ / 2;
    for (int q = 0; q < 4; q++) {
        int x0 = (q & 1) ? half : 0;
        int y0 = (q & 2) ? half : 0;
        int sr = 0, sg = 0, sb = 0, wsum = 0;
        int ar = 0, ag = 0, ab = 0, acnt = 0;
        for (int y = y0 + 4; y < y0 + half - 2; y += 6) {
            for (int x = x0 + 4; x < x0 + half - 2; x += 6) {
                const uint8_t *px = g->cover + (y * TILE_SZ + x) * 3;
                int r = px[0], gg = px[1], b = px[2];
                ar += r; ag += gg; ab += b; acnt++;
                int mx = r > gg ? (r > b ? r : b) : (gg > b ? gg : b);
                int mn = r < gg ? (r < b ? r : b) : (gg < b ? gg : b);
                int sat = mx - mn;
                if (sat > 28 && mx > 45 && mn < 225) {
                    int w = 1 + sat / 32;
                    sr += r * w; sg += gg * w; sb += b * w; wsum += w;
                }
            }
        }
        if (wsum > 0) g->glow[q] = boost_glow_col(sr / wsum, sg / wsum, sb / wsum);
        else if (acnt > 0) g->glow[q] = boost_glow_col(ar / acnt, ag / acnt, ab / acnt);
        else g->glow[q] = CONSOLES[g->console_idx].badge;
    }
}

static void draw_tile_ambilight(int x, int y, int sz, const Color glow[4], int focused) {
    /* Smooth bilinear 4-corner ambilight bloom using squared-distance (zero sqrtf = fast 60 FPS on MIPS!) */
    int pad = focused ? 22 : 17;
    int pad2 = pad * pad;
    int peak = g_dark ? (focused ? 138 : 106) : (focused ? 92 : 68);
    int x0 = x - pad, y0 = y - pad, x1 = x + sz + pad, y1 = y + sz + pad;
    if (x0 < 0) x0 = 0; if (y0 < 0) y0 = 0;
    if (x1 > SCR_W) x1 = SCR_W; if (y1 > SCR_H) y1 = SCR_H;
    float inv_pad2 = 1.0f / (float)pad2;
    float inv_sz = 1.0f / (float)sz;
    for (int py = y0; py < y1; py++) {
        int dy = 0;
        if (py < y) dy = y - py;
        else if (py >= y + sz) dy = py - (y + sz - 1);
        int dy2 = dy * dy;
        float v = (float)(py - y) * inv_sz;
        if (v < 0.0f) v = 0.0f; else if (v > 1.0f) v = 1.0f;
        for (int px = x0; px < x1; px++) {
            int dx = 0;
            if (px < x) dx = x - px;
            else if (px >= x + sz) dx = px - (x + sz - 1);
            if (dx == 0 && dy == 0) continue; /* inside solid cover tile */
            int d2 = dx * dx + dy2;
            if (d2 >= pad2) continue;
            float t = 1.0f - (float)d2 * inv_pad2;
            uint8_t a = (uint8_t)(peak * t * t);
            if (a < 2) continue;
            float u = (float)(px - x) * inv_sz;
            if (u < 0.0f) u = 0.0f; else if (u > 1.0f) u = 1.0f;
            float r0 = glow[0].r * (1.0f - u) + glow[1].r * u;
            float g0 = glow[0].g * (1.0f - u) + glow[1].g * u;
            float b0 = glow[0].b * (1.0f - u) + glow[1].b * u;
            float r1 = glow[2].r * (1.0f - u) + glow[3].r * u;
            float g1 = glow[2].g * (1.0f - u) + glow[3].g * u;
            float b1 = glow[2].b * (1.0f - u) + glow[3].b * u;
            Color c = {
                (uint8_t)(r0 * (1.0f - v) + r1 * v),
                (uint8_t)(g0 * (1.0f - v) + g1 * v),
                (uint8_t)(b0 * (1.0f - v) + b1 * v),
            };
            put_px(px, py, c, a);
        }
    }
}

static void draw_dock_glow_halo(int cx, int cy, int r, Color gc, int focused) {
    /* Silky-smooth radial LED halo using squared-distance (zero sqrtf, zero banding!) */
    int pad = focused ? 22 : 18;
    int maxr = r + pad;
    int peak = g_dark ? (focused ? 132 : 108) : (focused ? 88 : 66);
    int x0 = cx - maxr, y0 = cy - maxr, x1 = cx + maxr, y1 = cy + maxr;
    if (x0 < 0) x0 = 0; if (y0 < 0) y0 = 0;
    if (x1 > SCR_W) x1 = SCR_W; if (y1 > SCR_H) y1 = SCR_H;
    int r2_in = (r - 2) * (r - 2);
    int r2_out = maxr * maxr;
    float inv_span = 1.0f / (float)(r2_out - r2_in);
    for (int py = y0; py < y1; py++) {
        int dy = py - cy;
        int dy2 = dy * dy;
        for (int px = x0; px < x1; px++) {
            int dx = px - cx;
            int d2 = dx * dx + dy2;
            if (d2 <= r2_in || d2 >= r2_out) continue;
            float t = 1.0f - (float)(d2 - r2_in) * inv_span;
            uint8_t a = (uint8_t)(peak * t * t);
            if (a >= 2) put_px(px, py, gc, a);
        }
    }
}

static void ensure_cover(GameEntry *g) {
    if (g->cover_tried) return;
    g->cover_tried = 1;
    char path[320];
    snprintf(path, sizeof path, "/sdcard/nzeus/games/covers/%s/%s.png", CONSOLES[g->console_idx].id, g->stem);
    g->cover = load_cover_scaled(path, TILE_SZ, TILE_SZ);
    compute_cover_glow(g);
}

static void add_demo_games(const char *cover_base) {
    static const struct { const char *t; const char *stem; int c; int fav; } demos[] = {
        { "Pokemon - Emerald Version",           "Pokemon - Emerald Version (USA, Europe)", 1, 1 },
        { "Pokemon Fire Red",                    "1636 - Pokemon Fire Red (U)(Squirrels)", 1, 0 },
        { "Pokemon - Leaf Green Version",        "Pokemon - Leaf Green Version (U) (V1.1)", 1, 0 },
        { "Mario Kart - Super Circuit",          "Mario Kart - Super Circuit (USA)", 1, 0 },
        { "Super Mario Advance 2 - Super Mario World", "Super Mario Advance 2 - Super Mario World (USA, Australia)", 1, 0 },
        { "Pokemon - Yellow Version",            "Pokemon - Yellow Version - Special Pikachu Edition (USA, Europe) (GBC,SGB Enhanced)", 3, 0 },
    };
    g_game_count = (int)(sizeof demos / sizeof demos[0]);
    for (int i = 0; i < g_game_count; i++) {
        memset(&g_games[i], 0, sizeof g_games[i]);
        snprintf(g_games[i].title, sizeof g_games[i].title, "%s", demos[i].t);
        snprintf(g_games[i].stem, sizeof g_games[i].stem, "%s", demos[i].stem);
        g_games[i].console_idx = demos[i].c;
        g_games[i].fav = demos[i].fav;
        g_games[i].size_kb = 16384;
        if (cover_base && cover_base[0]) {
            char cp[360];
            snprintf(cp, sizeof cp, "%s/%s/%s.png", cover_base, CONSOLES[demos[i].c].id, demos[i].stem);
            g_games[i].cover = load_cover_scaled(cp, TILE_SZ, TILE_SZ);
            g_games[i].cover_tried = 1;
            compute_cover_glow(&g_games[i]);
        }
    }
    rebuild_active_consoles();
    rebuild_filter();
}

/* ---------- Album / Files / Media Scanners ---------- */
static void load_album_favs(void) {
    FILE *f = fopen(ALBUM_FAVS_PATH, "r");
    if (!f) return;
    char line[260];
    while (fgets(line, sizeof line, f)) {
        char *nl = strpbrk(line, "\r\n"); if (nl) *nl = '\0';
        if (!line[0]) continue;
        for (int i = 0; i < g_all_album_count; i++) {
            if (!strcmp(g_all_album[i].path, line)) g_all_album[i].fav = 1;
        }
    }
    fclose(f);
}

static void save_album_favs(void) {
    mkdir("/data/arcadia", 0755);
    FILE *f = fopen(ALBUM_FAVS_PATH, "w");
    if (!f) return;
    for (int i = 0; i < g_all_album_count; i++) {
        if (g_all_album[i].fav && g_all_album[i].path[0]) fprintf(f, "%s\n", g_all_album[i].path);
    }
    fclose(f);
}

static void scan_album_recursive(const char *dir, const char *folder_label, int depth) {
    DIR *d = opendir(dir);
    if (!d) return;
    struct dirent *de;
    while ((de = readdir(d)) && g_all_album_count < MAX_ALBUM) {
        if (de->d_name[0] == '.') continue;
        char full[384];
        snprintf(full, sizeof full, "%s/%s", dir, de->d_name);
        struct stat st;
        if (stat(full, &st) != 0) continue;
        if (S_ISDIR(st.st_mode)) {
            if (depth > 0) scan_album_recursive(full, de->d_name, depth - 1);
            continue;
        }
        if (!is_image_ext(de->d_name)) continue;
        AlbumItem *a = &g_all_album[g_all_album_count++];
        memset(a, 0, sizeof *a);
        snprintf(a->path, sizeof a->path, "%s", full);
        snprintf(a->name, sizeof a->name, "%s", de->d_name);
        snprintf(a->folder, sizeof a->folder, "%s", folder_label);
    }
    closedir(d);
}

static void rebuild_album_folders(void) {
    g_album_folder_count = 0;
    /* Slot 0: All Photos */
    snprintf(g_album_folders[g_album_folder_count].name, 64, "All Photos");
    g_album_folders[g_album_folder_count].count = g_all_album_count;
    g_album_folders[g_album_folder_count].cover_idx = g_all_album_count > 0 ? 0 : -1;
    g_album_folder_count++;
    /* Slot 1: Favorites */
    int fav_cnt = 0, fav_cov = -1;
    for (int i = 0; i < g_all_album_count; i++) {
        if (g_all_album[i].fav) { if (fav_cov < 0) fav_cov = i; fav_cnt++; }
    }
    snprintf(g_album_folders[g_album_folder_count].name, 64, "Favorites");
    g_album_folders[g_album_folder_count].count = fav_cnt;
    g_album_folders[g_album_folder_count].cover_idx = fav_cov;
    g_album_folder_count++;
    /* One folder per unique game / System subfolder */
    for (int i = 0; i < g_all_album_count; i++) {
        const char *fn = g_all_album[i].folder;
        int found = -1;
        for (int k = 2; k < g_album_folder_count; k++) {
            if (!strcmp(g_album_folders[k].name, fn)) { found = k; break; }
        }
        if (found >= 0) {
            g_album_folders[found].count++;
        } else if (g_album_folder_count < MAX_ALBUM_FOLDERS) {
            AlbumFolder *af = &g_album_folders[g_album_folder_count++];
            snprintf(af->name, 64, "%s", fn);
            af->count = 1;
            af->cover_idx = i;
        }
    }
    if (g_album_folder_sel >= g_album_folder_count) g_album_folder_sel = 0;
}

static void rebuild_album_view(const char *folder_name) {
    snprintf(g_album_active_folder, sizeof g_album_active_folder, "%s", folder_name);
    g_album_count = 0;
    for (int i = 0; i < g_all_album_count; i++) {
        if (!strcmp(folder_name, "All Photos") ||
            (!strcmp(folder_name, "Favorites") && g_all_album[i].fav) ||
            !strcmp(g_all_album[i].folder, folder_name)) {
            g_album_view_idx[g_album_count++] = i;
        }
    }
    if (g_album_sel >= g_album_count) g_album_sel = g_album_count > 0 ? g_album_count - 1 : 0;
    if (g_album_sel < 0) g_album_sel = 0;
}

static void load_album(void) {
    for (int i = 0; i < g_all_album_count; i++) { free(g_all_album[i].thumb); g_all_album[i].thumb = NULL; }
    g_all_album_count = 0;
    g_album_sel = 0;
    g_album_folder_sel = 0;
    g_album_mode = 0;
    g_album_confirm_del = 0;
    scan_album_recursive("/sdcard/pictures", "Screenshots", 1);
    scan_album_recursive("/sdcard/nzeus/pictures", "Screenshots", 1);
    scan_album_recursive("/sdcard/nzeus/screenshots", "Screenshots", 1);
    /* Allwinner A33 (EmuELEC/ga36-bsp) & RK3326 (ArkOS/ROCKNIX/Zenith) picture & screenshot dirs */
    scan_album_recursive("/storage/pictures", "Screenshots", 1);
    scan_album_recursive("/storage/roms/media", "Screenshots", 1);
    scan_album_recursive("/roms/screenshots", "Screenshots", 1);
    scan_album_recursive("/home/ark/Pictures", "Screenshots", 1);
    load_album_favs();
    rebuild_album_folders();
    rebuild_album_view("All Photos");
    g_album_loaded = 1;
}

static void open_album_fullscreen(const char *path) {
    free(g_album_full_img);
    g_album_full_img = NULL;
    int w, h, ch;
    unsigned char *img = stbi_load(path, &w, &h, &ch, 3);
    if (!img) return;
    float sc = fminf((float)SCR_W / (float)w, (float)SCR_H / (float)h);
    int nw = (int)(w * sc), nh = (int)(h * sc);
    if (nw < 1) nw = 1;
    if (nh < 1) nh = 1;
    g_album_full_img = (uint8_t *)malloc((size_t)nw * (size_t)nh * 3);
    if (g_album_full_img) {
        for (int y = 0; y < nh; y++) {
            int sy = (y * h) / nh;
            for (int x = 0; x < nw; x++) {
                int sx = (x * w) / nw;
                const uint8_t *sp = img + (sy * w + sx) * 3;
                uint8_t *dp = g_album_full_img + (y * nw + x) * 3;
                dp[0] = sp[0]; dp[1] = sp[1]; dp[2] = sp[2];
            }
        }
        g_album_fw = nw; g_album_fh = nh;
        g_album_mode = 2;
        g_album_full_hud = 1;
    }
    stbi_image_free(img);
}

static int album_marked_count(void) {
    int cnt = 0;
    for (int i = 0; i < g_album_count; i++) if (g_album_marked[i]) cnt++;
    return cnt;
}

static void delete_selected_album_photos(void) {
    if (g_album_count <= 0) return;
    int prev_mode = g_album_mode;
    int prev_sel = g_album_sel;
    char keep_folder[64];
    snprintf(keep_folder, sizeof keep_folder, "%s", g_album_active_folder);

    uint8_t del_raw[MAX_ALBUM];
    memset(del_raw, 0, sizeof del_raw);
    int deleted = 0;
    for (int i = 0; i < g_album_count; i++) {
        if (g_album_marked[i]) {
            int raw_idx = g_album_view_idx[i];
            del_raw[raw_idx] = 1;
            deleted++;
        }
    }
    if (deleted == 0) {
        g_album_confirm_del = 0;
        g_album_select_mode = 0;
        return;
    }
    int write_i = 0;
    for (int i = 0; i < g_all_album_count; i++) {
        if (del_raw[i]) {
            unlink(g_all_album[i].path);
            free(g_all_album[i].thumb);
            g_all_album[i].thumb = NULL;
        } else {
            g_all_album[write_i++] = g_all_album[i];
        }
    }
    g_all_album_count = write_i;
    memset(g_album_marked, 0, sizeof g_album_marked);
    g_album_select_mode = 0;
    g_album_confirm_del = 0;
    save_album_favs();
    rebuild_album_folders();
    rebuild_album_view(keep_folder);
    char msg[48];
    snprintf(msg, sizeof msg, "Deleted %d item%s", deleted, deleted == 1 ? "" : "s");
    show_toast(msg);
    if (g_album_count == 0) {
        g_album_mode = 0;
        free(g_album_full_img);
        g_album_full_img = NULL;
    } else {
        g_album_sel = prev_sel < g_album_count ? prev_sel : g_album_count - 1;
        g_album_mode = prev_mode;
    }
}

static int media_marked_count(void) {
    int cnt = 0;
    for (int i = 0; i < g_media_count; i++) if (g_media_marked[i]) cnt++;
    return cnt;
}

static void delete_selected_media(void) {
    int deleted = 0;
    int prev_sel = g_media_sel;
    int write_i = 0;
    for (int i = 0; i < g_media_count; i++) {
        if (g_media_marked[i]) {
            unlink(g_media_paths[i]);
            deleted++;
        } else {
            if (write_i != i) memcpy(g_media_paths[write_i], g_media_paths[i], sizeof g_media_paths[0]);
            write_i++;
        }
    }
    g_media_count = write_i;
    memset(g_media_marked, 0, sizeof g_media_marked);
    g_media_select_mode = 0;
    g_media_confirm_del = 0;
    if (g_media_count == 0) g_media_sel = 0;
    else if (prev_sel >= g_media_count) g_media_sel = g_media_count - 1;
    else g_media_sel = prev_sel;
    char msg[48];
    snprintf(msg, sizeof msg, "Deleted %d file%s", deleted, deleted == 1 ? "" : "s");
    show_toast(msg);
}

static void delete_current_album_photo(void) {
    if (g_album_count <= 0) return;
    int prev_mode = g_album_mode;
    int prev_sel = g_album_sel;
    char keep_folder[64];
    snprintf(keep_folder, sizeof keep_folder, "%s", g_album_active_folder);

    int raw_idx = g_album_view_idx[g_album_sel];
    AlbumItem *it = &g_all_album[raw_idx];
    unlink(it->path);
    free(it->thumb);
    it->thumb = NULL;
    for (int i = raw_idx; i + 1 < g_all_album_count; i++) g_all_album[i] = g_all_album[i + 1];
    g_all_album_count--;
    save_album_favs();
    rebuild_album_folders();
    rebuild_album_view(keep_folder);
    g_album_confirm_del = 0;
    show_toast("Deleted screenshot");
    if (g_album_count == 0) {
        g_album_mode = 0;
        free(g_album_full_img);
        g_album_full_img = NULL;
    } else {
        g_album_sel = prev_sel < g_album_count ? prev_sel : g_album_count - 1;
        g_album_mode = prev_mode;
        if (prev_mode == 2) open_album_fullscreen(g_all_album[g_album_view_idx[g_album_sel]].path);
    }
}

static void toggle_fav_current_album_photo(void) {
    if (g_album_count <= 0) return;
    int raw_idx = g_album_view_idx[g_album_sel];
    g_all_album[raw_idx].fav = !g_all_album[raw_idx].fav;
    save_album_favs();
    rebuild_album_folders();
    show_toast(g_all_album[raw_idx].fav ? "Added to Favorites" : "Removed from Favorites");
    if (!strcmp(g_album_active_folder, "Favorites")) {
        rebuild_album_view("Favorites");
        if (g_album_count == 0) g_album_mode = 0;
        else if (g_album_mode == 2) open_album_fullscreen(g_all_album[g_album_view_idx[g_album_sel]].path);
    }
}

static int cmp_file_item(const void *a, const void *b) {
    const FileItem *fa = (const FileItem *)a, *fb = (const FileItem *)b;
    if (fa->is_dir != fb->is_dir) return fb->is_dir - fa->is_dir;
    return strcasecmp(fa->name, fb->name);
}

static void load_files_dir(const char *dir) {
    snprintf(g_file_dir, sizeof g_file_dir, "%s", dir);
    g_file_count = 0;
    g_file_sel = 0;
    g_file_scroll = 0;
    DIR *d = opendir(g_file_dir);
    if (!d) return;
    if (strcmp(g_file_dir, "/") != 0) {
        snprintf(g_files[g_file_count].name, 96, "..");
        g_files[g_file_count].is_dir = 1;
        g_files[g_file_count].size_kb = 0;
        g_file_count++;
    }
    struct dirent *de;
    while ((de = readdir(d)) && g_file_count < MAX_FILES) {
        if (de->d_name[0] == '.') continue;
        char full[384];
        snprintf(full, sizeof full, "%s/%s", strcmp(g_file_dir, "/") == 0 ? "" : g_file_dir, de->d_name);
        struct stat st;
        if (stat(full, &st) != 0) continue;
        FileItem *fi = &g_files[g_file_count++];
        snprintf(fi->name, sizeof fi->name, "%s", de->d_name);
        fi->is_dir = S_ISDIR(st.st_mode);
        fi->size_kb = fi->is_dir ? 0 : (uint32_t)(st.st_size / 1024);
    }
    closedir(d);
    if (g_file_count > 1) qsort(g_files + (strcmp(g_file_dir, "/") == 0 ? 0 : 1),
                                (size_t)(g_file_count - (strcmp(g_file_dir, "/") == 0 ? 0 : 1)),
                                sizeof(FileItem), cmp_file_item);
}

static int media_path_exists(const char *path, const struct stat *st, const char *resolved) {
    for (int i = 0; i < g_media_count; i++) {
        if (!strcasecmp(g_media_paths[i], path)) return 1;
        if (resolved && resolved[0] && g_media_real[i][0] && !strcmp(g_media_real[i], resolved)) return 1;
        if (st && st->st_ino != 0 && g_media_inos[i] == st->st_ino && g_media_devs[i] == st->st_dev) return 1;
    }
    return 0;
}

static const char *vid_resume_db_path(void) {
    if (access("/data/arcadia", W_OK) == 0) return "/data/arcadia/video-resume.txt";
    if (access("/data/nzeus/deck/nzeus", W_OK) == 0) return "/data/nzeus/deck/nzeus/video-resume.txt";
    if (access("/sdcard/arcadia", W_OK) == 0) return "/sdcard/arcadia/video-resume.txt";
    return "/tmp/arcadia-video-resume.txt";
}

static int vid_resume_get(const char *path) {
    if (!path || !path[0]) return 0;
    FILE *f = fopen(vid_resume_db_path(), "r");
    if (!f) return 0;
    char line[384];
    int sec = 0;
    while (fgets(line, sizeof line, f)) {
        char *tab = strchr(line, '\t');
        if (!tab) continue;
        *tab = '\0';
        char *p = tab + 1;
        char *nl = strpbrk(p, "\r\n");
        if (nl) *nl = '\0';
        if (!strcmp(p, path)) { sec = atoi(line); break; }
    }
    fclose(f);
    return sec > 5 ? sec : 0;
}

static void vid_resume_set(const char *path, int sec) {
    if (!path || !path[0]) return;
    const char *db = vid_resume_db_path();
    char tmp[128];
    snprintf(tmp, sizeof tmp, "%s.tmp", db);
    FILE *in = fopen(db, "r");
    FILE *out = fopen(tmp, "w");
    if (!out) { if (in) fclose(in); return; }
    if (in) {
        char line[384];
        while (fgets(line, sizeof line, in)) {
            char *tab = strchr(line, '\t');
            if (!tab) continue;
            char *p = tab + 1;
            char *nl = strpbrk(p, "\r\n");
            if (nl) *nl = '\0';
            if (!strcmp(p, path)) continue;
            *tab = '\0';
            fprintf(out, "%s\t%s\n", line, p);
        }
        fclose(in);
    }
    if (sec > 5) fprintf(out, "%d\t%s\n", sec, path);
    fclose(out);
    rename(tmp, db);
}

static int cmp_media_path(const void *a, const void *b) {
    const char *pa = (const char *)a, *pb = (const char *)b;
    const char *ba = strrchr(pa, '/'), *bb = strrchr(pb, '/');
    return strcasecmp(ba ? ba + 1 : pa, bb ? bb + 1 : pb);
}

static void scan_media_dir_depth(const char *dir, int want_video, int depth) {
    DIR *d = opendir(dir);
    if (!d) return;
    struct dirent *de;
    while ((de = readdir(d)) && g_media_count < MAX_MEDIA) {
        if (de->d_name[0] == '.') continue;
        char full[256];
        snprintf(full, sizeof full, "%s/%s", dir, de->d_name);
        struct stat st;
        int has_st = (stat(full, &st) == 0);
        if (depth > 0 && has_st && S_ISDIR(st.st_mode)) {
            scan_media_dir_depth(full, want_video, depth - 1);
            continue;
        }
        if (want_video ? !is_video_ext(de->d_name) : !is_audio_ext(de->d_name)) continue;
        char resolved[256] = "";
        if (!realpath(full, resolved)) resolved[0] = '\0';
        if (!media_path_exists(full, has_st ? &st : NULL, resolved) && g_media_count < MAX_MEDIA) {
            int k = g_media_count++;
            snprintf(g_media_paths[k], 256, "%s", full);
            g_media_devs[k] = has_st ? st.st_dev : 0;
            g_media_inos[k] = has_st ? st.st_ino : 0;
            snprintf(g_media_real[k], 256, "%s", resolved);
        }
    }
    closedir(d);
}

static void scan_media_dir(const char *dir, int want_video) {
    scan_media_dir_depth(dir, want_video, 0);
}

static int play_video_file(const char *path) {
    if (!path || !path[0]) return 0;
    const char *pos_file = "/tmp/arcadia-video-pos.txt";
    unlink(pos_file);
    int resume_sec = vid_resume_get(path);
    char resume_str[24];
    snprintf(resume_str, sizeof resume_str, "%d", resume_sec);

    char *argv_arc[] = { "/usr/local/bin/arcadia-video", (char *)path, NULL };
    char *argv_nz[] = { "/usr/local/lib/nzeus/deck-bin/nzeus-video", (char *)path, NULL };
    char *argv_mpv[] = { "/usr/bin/mpv", "--vo=drm", "--ao=alsa", "--really-quiet", "--", (char *)path, NULL };
    char *argv_ffp[] = { "/usr/bin/ffplay", "-fs", "-autoexit", "-loglevel", "quiet", (char *)path, NULL };
    char *argv_mpl[] = { "/usr/bin/mplayer", "-nocache", "-vo", "fbdev2", "-zoom", "-xy", "640", "-sws", "4", "-framedrop", "-autosync", "10", "-mc", "0.2", "-lavdopts", "skiploopfilter=all:fast:threads=1", "-really-quiet", (char *)path, NULL };
    char **argv = NULL;

    if (access("/usr/local/bin/arcadia-video", X_OK) == 0 && access("/usr/bin/mplayer", X_OK) == 0) {
        argv = argv_arc;
    } else if (access("/usr/local/lib/nzeus/deck-bin/nzeus-video", X_OK) == 0 && access("/usr/bin/mplayer", X_OK) == 0) {
        argv = argv_nz;
    } else if (access("/usr/bin/mpv", X_OK) == 0) {
        argv = argv_mpv;
    } else if (access("/usr/bin/ffplay", X_OK) == 0) {
        argv = argv_ffp;
    } else if (access("/usr/bin/mplayer", X_OK) == 0) {
        argv = argv_mpl;
    } else {
        return 0;
    }

    pid_t pid = fork();
    if (pid < 0) return 0;
    if (pid == 0) {
        setenv("ARCADIA_VIDEO_RESUME", resume_str, 1);
        setenv("ARCADIA_VIDEO_POS_FILE", pos_file, 1);
        execv(argv[0], argv);
        _exit(127);
    }
    int status = 0;
    while (waitpid(pid, &status, 0) < 0 && errno == EINTR) {}

    FILE *pf = fopen(pos_file, "r");
    if (pf) {
        char pbuf[32] = "";
        if (fgets(pbuf, sizeof pbuf, pf)) {
            vid_resume_set(path, atoi(pbuf));
        }
        fclose(pf);
        unlink(pos_file);
    }
    return 1;
}

static void load_media_tab(int tab) {
    g_media_tab = tab;
    g_media_count = 0;
    g_media_sel = 0;
    g_media_scroll = 0;
    g_has_mplayer = (access("/usr/bin/mplayer", X_OK) == 0 ||
                     access("/usr/bin/mpv", X_OK) == 0 ||
                     access("/usr/bin/ffplay", X_OK) == 0);
    if (tab == 0) {
        scan_media_dir_depth("/sdcard/arcadia/videos", 1, 1);
        scan_media_dir_depth("/sdcard/videos", 1, 1);
        scan_media_dir_depth("/sdcard/nzeus/videos", 1, 1);
        scan_media_dir_depth("/storage/videos", 1, 1);
        scan_media_dir_depth("/roms/videos", 1, 1);
        scan_media_dir("/sdcard", 1);
    } else {
        scan_media_dir_depth("/sdcard/nzeus/games/music", 0, 1);
        scan_media_dir_depth("/sdcard/music", 0, 1);
        scan_media_dir_depth("/sdcard/nzeus/music", 0, 1);
        scan_media_dir_depth("/storage/music", 0, 1);
        scan_media_dir_depth("/roms/music", 0, 1);
        scan_media_dir("/sdcard", 0);
    }
    if (g_media_count > 1) qsort(g_media_paths, (size_t)g_media_count, sizeof g_media_paths[0], cmp_media_path);
}

/* ---------- Battery / Charger / USB / Wi-Fi Polling ---------- */
static void update_status(uint64_t cur_ms) {
    if (g_status_last_ms != 0 && cur_ms - g_status_last_ms < 3000) return;
    g_status_last_ms = cur_ms;

    /* Read raw HiChip stock_levels if available for live diagnostics in About screen */
    {
        DIR *pd = opendir("/sys/bus/platform/devices");
        if (pd) {
            struct dirent *de;
            while ((de = readdir(pd))) {
                if (!strstr(de->d_name, ".power")) continue;
                char sp[256], ln[128] = "";
                snprintf(sp, sizeof sp, "/sys/bus/platform/devices/%s/stock_levels", de->d_name);
                FILE *sf = fopen(sp, "r");
                if (sf && fgets(ln, sizeof ln, sf)) {
                    int rv = -1, bv = -1, cv = -1;
                    if (sscanf(ln, "ref=%d battery=%d charger=%d", &rv, &bv, &cv) >= 2) {
                        g_bat_ref_raw = rv; g_bat_adc_raw = bv; g_bat_chg_raw = cv;
                    }
                }
                if (sf) fclose(sf);
                break;
            }
            closedir(pd);
        }
    }
    int raw = -1;
    int chg = -1;
    g_bat_status_str[0] = '\0';
    {
        /* Generic multi-SoC scan: works on HiChip (battery/charger), RK3326 (rk817-battery/rk817-charger),
         * and Allwinner A33 (axp20x-battery/axp20x-usb) */
        DIR *ps = opendir("/sys/class/power_supply");
        if (ps) {
            struct dirent *de;
            while ((de = readdir(ps))) {
                if (de->d_name[0] == '.') continue;
                char tp[256], tstr[32] = "";
                snprintf(tp, sizeof tp, "/sys/class/power_supply/%s/type", de->d_name);
                FILE *tf = fopen(tp, "r");
                if (tf) {
                    if (fgets(tstr, sizeof tstr, tf)) trim_nl(tstr);
                    fclose(tf);
                }
                if (!strcasecmp(tstr, "Battery") && raw < 0) {
                    char cp[256], sp[256];
                    snprintf(cp, sizeof cp, "/sys/class/power_supply/%s/capacity", de->d_name);
                    int c = read_int_file(cp);
                    if (c >= 0 && c <= 100) raw = c;
                    snprintf(sp, sizeof sp, "/sys/class/power_supply/%s/status", de->d_name);
                    FILE *sf = fopen(sp, "r");
                    if (sf) {
                        if (fgets(g_bat_status_str, sizeof g_bat_status_str, sf)) trim_nl(g_bat_status_str);
                        fclose(sf);
                    }
                } else if (!strcasecmp(tstr, "USB") || !strcasecmp(tstr, "Mains")) {
                    char op[256];
                    snprintf(op, sizeof op, "/sys/class/power_supply/%s/online", de->d_name);
                    int o = read_int_file(op);
                    if (o == 1) chg = 1;
                    else if (o == 0 && chg < 0) chg = 0;
                }
            }
            closedir(ps);
        }
    }
    if (raw < 0) raw = read_int_file("/sys/class/power_supply/battery/capacity");
    if (raw < 0) raw = read_int_file("/sys/class/power_supply/BAT0/capacity");
    if (raw < 0) {
        /* HiChip fallback: stock_levels (~128 empty .. ~175 full) */
        int adc = (g_bat_adc_raw >= 100) ? g_bat_adc_raw : stock_level_val("battery");
        if (adc >= 100 && adc <= 255) {
            raw = ((adc - 128) * 100) / (175 - 128);
            if (raw < 0) raw = 0;
            if (raw > 100) raw = 100;
        }
    }
    if (!strcasecmp(g_bat_status_str, "Full")) raw = 100;
    if (raw >= 0 && raw <= 100) {
        /* 4-sample smoothing (12s window instead of 48s lag so 100% displays promptly!) */
        g_bat_samples[g_bat_idx] = raw;
        g_bat_idx = (g_bat_idx + 1) % 4;
        if (g_bat_filled < 4) g_bat_filled++;
        int sum = 0;
        for (int i = 0; i < g_bat_filled; i++) sum += g_bat_samples[i];
        g_bat_smooth = sum / g_bat_filled;
    }

    if (chg < 0) chg = read_int_file("/sys/class/power_supply/charger/online");
    int new_chg = (chg >= 0) ? (chg == 1) : (stock_level_val("charger") >= 64);
    if (!strcasecmp(g_bat_status_str, "Charging")) new_chg = 1;
    if (g_prev_charging == 0 && new_chg == 1) g_charge_anim_t = 2.6f;
    g_prev_charging = new_chg;
    g_charging = new_chg;

    /* Anti-freak-out monotonic damper (prevents AXP223/RK817 voltage-sag percentage jumps!):
     * moves at most +/-1% per 3s tick after boot, never opposes charge direction,
     * and holds 99% until kernel reports Full. */
    if (raw >= 0 && raw <= 100) {
        if (!strcasecmp(g_bat_status_str, "Full")) {
            g_bat_smooth = 100;
            g_bat_damp_init = 1;
        } else {
            if (raw == 100 && g_charging) raw = 99;
            if (!g_bat_damp_init) {
                g_bat_smooth = raw;
                g_bat_damp_init = 1;
            } else {
                if (g_charging && raw < g_bat_smooth) raw = g_bat_smooth;
                if (!g_charging && raw > g_bat_smooth) raw = g_bat_smooth;
                if (raw > g_bat_smooth) g_bat_smooth++;
                else if (raw < g_bat_smooth) g_bat_smooth--;
            }
        }
    }

    g_has_wifi = (access("/sys/class/net/wlan0", F_OK) == 0 || access("/sys/class/net/wlan1", F_OK) == 0);
    g_has_bt   = (access("/sys/class/bluetooth/hci0", F_OK) == 0);
    g_usb_configured = 0;
    DIR *d = opendir("/sys/class/udc");
    if (d) {
        struct dirent *de;
        while ((de = readdir(d))) {
            if (de->d_name[0] == '.') continue;
            char sp[128], st[32] = "";
            snprintf(sp, sizeof sp, "/sys/class/udc/%s/state", de->d_name);
            FILE *f = fopen(sp, "r");
            if (f) {
                if (fgets(st, sizeof st, f) && !strncmp(st, "configured", 10)) g_usb_configured = 1;
                fclose(f);
            }
        }
        closedir(d);
    }
}

/* ---------- Crisp Switch Vector Icons ---------- */
static void draw_usb_icon(int cx, int cy, Color c) {
    /* Crisp USB trident symbol */
    draw_line_aa((float)cx, (float)(cy + 7), (float)cx, (float)(cy - 7), 1.0f, c, 255);
    fill_circle(cx, cy + 7, 2, c, 255);
    /* Top arrowhead */
    draw_line_aa((float)cx, (float)(cy - 9), (float)(cx - 3), (float)(cy - 5), 0.9f, c, 255);
    draw_line_aa((float)cx, (float)(cy - 9), (float)(cx + 3), (float)(cy - 5), 0.9f, c, 255);
    /* Left branch -> circle */
    draw_line_aa((float)cx, (float)(cy + 2), (float)(cx - 5), (float)(cy - 2), 0.9f, c, 255);
    draw_line_aa((float)(cx - 5), (float)(cy - 2), (float)(cx - 5), (float)(cy - 4), 0.9f, c, 255);
    fill_circle(cx - 5, cy - 5, 2, c, 255);
    /* Right branch -> square */
    draw_line_aa((float)cx, (float)(cy), (float)(cx + 5), (float)(cy - 3), 0.9f, c, 255);
    draw_line_aa((float)(cx + 5), (float)(cy - 3), (float)(cx + 5), (float)(cy - 5), 0.9f, c, 255);
    fill_rect(cx + 3, cy - 7, 4, 4, c, 255);
}

static void draw_handheld_icon(int x, int y, Color c) {
    /* Authentic Switch handheld silhouette: Joy-Con L + Screen + Joy-Con R */
    fill_rrect(x, y, 8, 16, 3, c, 255);
    fill_circle(x + 4, y + 5, 1, (Color){g_dark ? 45 : 235, g_dark ? 45 : 235, g_dark ? 45 : 235}, 255);
    stroke_rrect(x + 9, y, 18, 16, 1, 2, c, 255);
    fill_rrect(x + 28, y, 8, 16, 3, c, 255);
    fill_circle(x + 32, y + 10, 1, (Color){g_dark ? 45 : 235, g_dark ? 45 : 235, g_dark ? 45 : 235}, 255);
}

static void draw_gear_icon(int cx, int cy, int outer_r, Color c, Color bg) {
    /* SDF 8-tooth precision gear - razor sharp, no jagged dots! */
    float ro = (float)outer_r;
    float ri = ro * 0.74f;
    float hole = ro * 0.34f;
    int lim = outer_r + 2;
    for (int dy = -lim; dy <= lim; dy++) {
        for (int dx = -lim; dx <= lim; dx++) {
            float d = sqrtf((float)(dx * dx + dy * dy));
            float ang = atan2f((float)dy, (float)dx);
            float tooth = cosf(ang * 8.0f);
            float target = ri + (ro - ri) * (tooth > 0.25f ? 1.0f : (tooth < -0.25f ? 0.0f : (tooth + 0.25f) * 2.0f));
            float cov_o = d <= target - 0.5f ? 1.0f : (d >= target + 0.5f ? 0.0f : target + 0.5f - d);
            float cov_i = d >= hole + 0.5f ? 1.0f : (d <= hole - 0.5f ? 0.0f : d - (hole - 0.5f));
            float cov = cov_o * cov_i;
            if (cov > 0.01f) put_px(cx + dx, cy + dy, c, (uint8_t)(cov * 255.0f));
        }
    }
    (void)bg;
}

static void draw_power_icon(int cx, int cy, int r, Color c) {
    float fr = (float)r;
    int lim = r + 3;
    for (int dy = -lim; dy <= lim; dy++) {
        for (int dx = -lim; dx <= lim; dx++) {
            float d = sqrtf((float)(dx * dx + dy * dy));
            if (fabsf(d - fr) <= 1.7f) {
                float ang = atan2f((float)dx, (float)-dy); /* 0 = straight up */
                if (fabsf(ang) > 0.58f) {
                    float cov = 1.7f - fabsf(d - fr);
                    if (cov > 1.0f) cov = 1.0f;
                    put_px(cx + dx, cy + dy, c, (uint8_t)(cov * 255.0f));
                }
            }
        }
    }
    draw_line_aa((float)cx, (float)(cy - r - 2), (float)cx, (float)(cy - 1), 1.3f, c, 255);
}

static void draw_dock_icon(int idx, int cx, int cy, Color c, Color bg) {
    switch (idx) {
        case 0: { /* Files - warm amber folder */
            Color fc = {245, 166, 35};
            fill_rrect(cx - 10, cy - 9, 9, 5, 2, fc, 255);
            fill_rrect(cx - 11, cy - 6, 22, 15, 2, fc, 255);
            fill_rect(cx - 11, cy - 3, 22, 2, (Color){255, 212, 110}, 180);
            break;
        }
        case 1: { /* Album - Switch vibrant blue photo frame */
            Color bc = {31, 140, 235};
            stroke_rrect(cx - 11, cy - 8, 22, 16, 2, 2, bc, 255);
            fill_circle(cx - 5, cy - 3, 2, bc, 255);
            draw_line_aa((float)(cx - 7), (float)(cy + 5), (float)(cx - 2), (float)(cy - 1), 1.1f, bc, 255);
            draw_line_aa((float)(cx - 2), (float)(cy - 1), (float)(cx + 2), (float)(cy + 3), 1.1f, bc, 255);
            draw_line_aa((float)(cx + 2), (float)(cy + 3), (float)(cx + 5), (float)(cy), 1.1f, bc, 255);
            draw_line_aa((float)(cx + 5), (float)(cy), (float)(cx + 8), (float)(cy + 5), 1.1f, bc, 255);
            break;
        }
        case 2: { /* Media - Switch Red play triangle */
            Color rc = {230, 0, 18};
            stroke_rrect(cx - 11, cy - 8, 22, 16, 4, 2, rc, 255);
            for (int dy = -5; dy <= 5; dy++) {
                int w = 9 - (int)(fabsf((float)dy) * 1.6f);
                if (w > 0) fill_rect(cx - 3, cy + dy, w, 1, rc, 255);
            }
            break;
        }
        case 3: { /* Cinema / ArcadiaFlix - Netflix-red film frame + white play */
            Color nr = {229, 9, 20};
            fill_rrect(cx - 11, cy - 8, 22, 16, 4, nr, 255);
            for (int dy = -4; dy <= 4; dy++) {
                int w = 8 - (int)(fabsf((float)dy) * 1.8f);
                if (w > 0) fill_rect(cx - 3, cy + dy, w, 1, (Color){255, 255, 255}, 255);
            }
            break;
        }
        case 4: { /* Browser - crisp teal globe */
            Color gc = {10, 185, 210};
            stroke_circle(cx, cy, 10, 1.9f, gc, 255);
            draw_line_aa((float)(cx - 10), (float)cy, (float)(cx + 10), (float)cy, 1.2f, gc, 255);
            draw_line_aa((float)cx, (float)(cy - 10), (float)cx, (float)(cy + 10), 1.2f, gc, 255);
            draw_line_aa((float)(cx - 7), (float)(cy - 5), (float)(cx + 7), (float)(cy - 5), 1.0f, gc, 200);
            draw_line_aa((float)(cx - 7), (float)(cy + 5), (float)(cx + 7), (float)(cy + 5), 1.0f, gc, 200);
            break;
        }
        case 5: { /* Controller - crisp Switch-style gamepad */
            Color pc = {124, 92, 240};
            stroke_rrect(cx - 12, cy - 7, 24, 15, 6, 2, pc, 255);
            draw_line_aa((float)(cx - 7), (float)cy, (float)(cx - 3), (float)cy, 1.5f, pc, 255);
            draw_line_aa((float)(cx - 5), (float)(cy - 2), (float)(cx - 5), (float)(cy + 2), 1.5f, pc, 255);
            fill_circle(cx + 4, cy - 1, 1, pc, 255);
            fill_circle(cx + 7, cy + 1, 1, pc, 255);
            break;
        }
        case 6: /* Theme: crescent moon on Light, crisp sun on Dark */
            if (!g_dark) {
                fill_circle(cx - 1, cy + 1, 9, c, 255);
                fill_circle(cx + 4, cy - 3, 8, bg, 255);
            } else {
                Color sc = {250, 206, 68};
                fill_circle(cx, cy, 5, sc, 255);
                for (int k = 0; k < 8; k++) {
                    float a = (float)k * 3.1415926f / 4.0f;
                    draw_line_aa(cx + cosf(a) * 8.0f, cy + sinf(a) * 8.0f,
                                 cx + cosf(a) * 11.2f, cy + sinf(a) * 11.2f, 1.1f, sc, 255);
                }
            }
            break;
        case 7: /* Settings gear */
            draw_gear_icon(cx, cy, 11, c, bg);
            break;
        case 8: /* Power symbol */
            draw_power_icon(cx, cy, 9, c);
            break;
    }
}

static void draw_star_icon(int cx, int cy, int r, Color c) {
    float vx[10], vy[10];
    for (int i = 0; i < 10; i++) {
        float a = -1.5707963f + (float)i * 0.6283185f;
        float rr = (i % 2 == 0) ? (float)r : (float)r * 0.45f;
        vx[i] = (float)cx + cosf(a) * rr;
        vy[i] = (float)cy + sinf(a) * rr;
    }
    for (int y = cy - r; y <= cy + r; y++) {
        for (int x = cx - r; x <= cx + r; x++) {
            int inside = 0;
            for (int i = 0, j = 9; i < 10; j = i++) {
                if (((vy[i] > (float)y) != (vy[j] > (float)y)) &&
                    ((float)x < (vx[j] - vx[i]) * ((float)y - vy[i]) / (vy[j] - vy[i]) + vx[i])) {
                    inside = !inside;
                }
            }
            if (inside) put_px(x, y, c, 255);
        }
    }
}

/* ---------- Screen Header / Status Bar ---------- */
static void draw_top_bar(const Theme *th) {
    const int top_cy = 32;
    if (g_console_filter == 0) {
        fill_circle(36, top_cy + 1, 20, th->circle_shadow, 150);
        fill_circle(36, top_cy, 20, (Color){255, 255, 255}, 255);
        if (g_console_icons[0]) draw_circle_rgba_icon(36, top_cy, 17, g_console_icons[0]);
        else fill_circle(36, top_cy, 14, th->accent, 255);
        draw_text_sz(66, top_cy - 10, "All Games", 2, th->text, 255);
    } else if (g_console_filter == -1) {
        Color gold = {250, 196, 48};
        fill_circle(36, top_cy + 1, 20, th->circle_shadow, 150);
        fill_circle(36, top_cy, 20, gold, 255);
        fill_circle(36, top_cy, 17, (Color){255, 255, 255}, 255);
        draw_star_icon(36, top_cy, 10, gold);
        draw_text_sz(66, top_cy - 10, "Favorites", 2, th->text, 255);
    } else {
        fill_circle(36, top_cy + 1, 20, th->circle_shadow, 150);
        fill_circle(36, top_cy, 20, th->accent, 255);
        fill_circle(36, top_cy, 17, (Color){255, 255, 255}, 255);
        if (g_console_icons[g_console_filter]) draw_circle_rgba_icon(36, top_cy, 15, g_console_icons[g_console_filter]);
        else fill_circle(36, top_cy, 12, CONSOLES[g_console_filter].badge, 255);
        draw_text_clipped(66, top_cy - 10, CONSOLES[g_console_filter].full_name, 2, th->text, 255, 360);
    }

    /* Right status cluster: Optional Clock (hidden by default - no CMOS) + USB/Wi-Fi + Battery % + Switch Battery */
    if (g_show_clock) {
        time_t now = time(NULL);
        struct tm *tmv = localtime(&now);
        char clk[16];
        snprintf(clk, sizeof clk, "%02d:%02d", tmv ? tmv->tm_hour : 12, tmv ? tmv->tm_min : 0);
        draw_text_sz(448, top_cy - 8, clk, 1, th->text, 255);
    }

    /* Search magnifying glass beside USB/Wi-Fi icon (tap SELECT on Home to search all games) */
    {
        int sx = 486, sy = top_cy;
        Color sc = g_search_query[0] ? th->accent : th->muted;
        stroke_rrect(sx - 7, sy - 8, 12, 12, 6, 2, sc, 255);
        draw_line_aa((float)(sx + 3), (float)(sy + 2), (float)(sx + 8), (float)(sy + 7), 2.0f, sc, 255);
    }

    if (g_has_wifi) {
        int wx = 516;
        fill_circle(wx, top_cy + 5, 2, th->text, 255);
        draw_line_aa((float)(wx - 6), (float)(top_cy - 1), (float)(wx + 6), (float)(top_cy - 1), 1.0f, th->text, 255);
        draw_line_aa((float)(wx - 4), (float)(top_cy + 2), (float)(wx + 4), (float)(top_cy + 2), 1.0f, th->text, 255);
    } else {
        draw_usb_icon(516, top_cy, g_usb_configured ? th->accent : th->muted);
    }

    char btxt[16];
    snprintf(btxt, sizeof btxt, "%d%%", g_bat_smooth);
    draw_text_sz(538, top_cy - 8, btxt, 1, th->text, 255);
    stroke_rrect(584, top_cy - 7, 26, 15, 2, 2, th->text, 255);
    fill_rect(610, top_cy - 3, 3, 7, th->text, 255);
    int bw = (20 * g_bat_smooth) / 100;
    Color bcol = g_charging ? (Color){46, 204, 113} : (g_bat_smooth < 20 ? (Color){230, 56, 56} : th->text);
    fill_rect(587, top_cy - 4, bw, 9, bcol, 255);
    if (g_charging) {
        draw_line_aa(598, top_cy - 5, 595, top_cy, 1.0f, (Color){255,255,255}, 255);
        draw_line_aa(595, top_cy, 599, top_cy, 1.0f, (Color){255,255,255}, 255);
        draw_line_aa(599, top_cy, 596, top_cy + 5, 1.0f, (Color){255,255,255}, 255);
    }
}

static void draw_footer(const Theme *th, const char *hints) {
    fill_rect(22, 434, SCR_W - 44, 1, th->divider, 255);
    draw_handheld_icon(28, 449, th->text);
    draw_text_sz(72, 447, "Arcadia", 0, th->muted, 255);
    int hw = text_width_sz(hints, 0);
    draw_text_sz(SCR_W - 26 - hw, 449, hints, 0, th->text, 255);
}

static Color get_pulse_color(const Theme *th) {
    float p = 0.5f + 0.5f * sinf(g_pulse_t * 5.0f);
    return (Color){
        (uint8_t)(th->accent.r + (th->accent_hi.r - th->accent.r) * p),
        (uint8_t)(th->accent.g + (th->accent_hi.g - th->accent.g) * p),
        (uint8_t)(th->accent.b + (th->accent_hi.b - th->accent.b) * p),
    };
}

/* ---------- HOME Menu Renderer ---------- */
static void render_home(const Theme *th) {
    if (g_wallpaper_mode == 2 && g_wallpaper_img) {
        blit_rgb_rrect(0, 0, SCR_W, SCR_H, 0, g_wallpaper_img, SCR_W, SCR_H);
        fill_rect(0, 0, SCR_W, SCR_H, g_dark ? (Color){18, 20, 24} : (Color){245, 245, 248}, g_dark ? 118 : 108);
    } else if (g_wallpaper_mode == 1) {
        int ci = g_wallpaper_color_idx % 6;
        if (ci < 0) ci = 0;
        fill_screen(WP_SOLIDS[ci].c);
    } else {
        fill_screen(th->bg);
    }
    draw_top_bar(th);
    Color pulse = get_pulse_color(th);

    float target_x = (float)(g_sel_game * (TILE_SZ + TILE_GAP));
    if (target_x < 0) target_x = 0;
    float diff = target_x - g_scroll_x;
    if (fabsf(diff) < 1.0f) g_scroll_x = target_x;
    else g_scroll_x += diff * 0.40f;

    int start_x = 38 - (int)g_scroll_x;
    if (g_filtered_count == 0) {
        fill_rrect(38, TILE_Y, TILE_SZ, TILE_SZ, 4, th->card_ghost, 255);
        draw_text_centered_sz(38 + TILE_SZ / 2, TILE_Y + 66, "No Games", 1, th->muted, 255, TILE_SZ - 16);
    } else {
        for (int i = 0; i < g_filtered_count; i++) {
            int x = start_x + i * (TILE_SZ + TILE_GAP);
            if (x + TILE_SZ < -16 || x > SCR_W + 16) continue;
            GameEntry *g = &g_games[g_filtered[i]];
            ensure_cover(g);

            int focused = (g_zone == 0 && i == g_sel_game && g_screen == SCR_HOME);
            int y = focused ? TILE_Y - 5 : TILE_Y;

            /* Multi-color cover ambilight glow (enabled on OLED Glow or Ambient Glow toggle) */
            if (g_theme_glow || g_dark == 2) {
                if (!g->glow_ready) compute_cover_glow(g);
                draw_tile_ambilight(x, y, TILE_SZ, g->glow, focused);
            }

            /* Subtle Switch card drop shadow */
            fill_rrect(x + 1, y + 3, TILE_SZ, TILE_SZ, 4, th->circle_shadow, focused ? 190 : 120);

            if (g->cover) {
                blit_rgb_rrect(x, y, TILE_SZ, TILE_SZ, 3, g->cover, TILE_SZ, TILE_SZ);
            } else {
                Color bc = CONSOLES[g->console_idx].badge;
                fill_rrect(x, y, TILE_SZ, TILE_SZ, 3, th->card, 255);
                fill_rect(x, y, TILE_SZ, 34, bc, 255);
                draw_text_centered_sz(x + TILE_SZ / 2, y + 8, CONSOLES[g->console_idx].label, 1, (Color){255,255,255}, 255, 110);
                if (g_console_icons[g->console_idx])
                    draw_circle_rgba_icon(x + TILE_SZ / 2, y + 72, 24, g_console_icons[g->console_idx]);
                draw_text_centered_sz(x + TILE_SZ / 2, y + 114, g->title, 0, th->text, 255, TILE_SZ - 16);
            }

            if (g->fav) {
                fill_circle(x + TILE_SZ - 15, y + 15, 10, (Color){255,255,255}, 240);
                fill_circle(x + TILE_SZ - 15, y + 15, 8, th->accent, 255);
                draw_text_centered_sz(x + TILE_SZ - 15, y + 10, "*", 1, (Color){255,255,255}, 255, 14);
            }

            if (focused) {
                if (g_dark == 2) {
                    /* Crisp white Switch-style ring on OLED Glow so ambilight shines through */
                    stroke_rrect(x - 3, y - 3, TILE_SZ + 6, TILE_SZ + 6, 5, 3, (Color){245, 248, 255}, 255);
                } else {
                    /* Authentic Switch focus border: 3px inner bg gap + 4px pulsing cyan ring */
                    stroke_rrect(x - 3, y - 3, TILE_SZ + 6, TILE_SZ + 6, 4, 3, th->bg, 255);
                    stroke_rrect(x - 7, y - 7, TILE_SZ + 14, TILE_SZ + 14, 6, 4, pulse, 255);
                }
                draw_text_clipped(x - 2 < 24 ? 24 : x - 2, y - 34, g->title, 2, g_dark == 2 ? (Color){245, 248, 255} : th->accent, 255, 360);
                if (g->playtime_sec > 0 || (g_last_game_path[0] && !strcmp(g->path, g_last_game_path))) {
                    char pt[48];
                    if (g->playtime_sec > 0) format_playtime(g->playtime_sec, pt, sizeof pt);
                    else snprintf(pt, sizeof pt, "Last played");
                    draw_text_clipped(x - 2 < 24 ? 24 : x - 2, y + TILE_SZ + 12, pt, 0, th->muted, 255, 220);
                }
            }
        }
    }

    /* Empty trailing Switch wireframe ghost squares (translucent frosted over wallpaper!) */
    for (int k = 0; k < 3; k++) {
        int gx = start_x + (g_filtered_count + k) * (TILE_SZ + TILE_GAP);
        if (gx > SCR_W) break;
        if (gx + TILE_SZ < 0) continue;
        if (g_wallpaper_img) {
            fill_rrect(gx, TILE_Y, TILE_SZ, TILE_SZ, 4, g_dark ? (Color){28, 32, 38} : (Color){255, 255, 255}, 72);
            stroke_rrect(gx, TILE_Y, TILE_SZ, TILE_SZ, 4, 1, (Color){255, 255, 255}, 120);
        } else {
            fill_rrect(gx, TILE_Y, TILE_SZ, TILE_SZ, 3, th->card_ghost, 140);
        }
    }

    /* Bottom circular Switch dock */
    static const char *dock_labels[DOCK_COUNT] = { "Files", "Album", "Media", "Cinema", "Browser", "Controller", "Theme", "Settings", "Power" };
    static const Color dock_glows[DOCK_COUNT] = {
        { 245, 176, 42  }, /* Files - amber */
        { 62,  162, 245 }, /* Album - blue */
        { 242, 92,  54  }, /* Media - coral */
        { 229, 9,   20  }, /* Cinema - Netflix red */
        { 32,  206, 196 }, /* Browser - teal */
        { 82,  132, 252 }, /* Controller - cobalt */
        { 248, 212, 48  }, /* Theme - gold */
        { 152, 92,  246 }, /* Settings - violet */
        { 74,  192, 244 }, /* Power - ice cyan */
    };
    int total_dw = DOCK_COUNT * (DOCK_R * 2) + (DOCK_COUNT - 1) * DOCK_GAP;
    int dx0 = (SCR_W - total_dw) / 2 + DOCK_R;
    for (int i = 0; i < DOCK_COUNT; i++) {
        int cx = dx0 + i * (DOCK_R * 2 + DOCK_GAP);
        int is_foc = (g_zone == 1 && i == g_sel_dock && g_screen == SCR_HOME);
        if (g_theme_glow || g_dark == 2) {
            draw_dock_glow_halo(cx, DOCK_CY, DOCK_R, dock_glows[i], is_foc);
        }
        fill_circle(cx, DOCK_CY + 2, DOCK_R, th->circle_shadow, 170);
        fill_circle(cx, DOCK_CY, DOCK_R, th->circle, 255);
        draw_dock_icon(i, cx, DOCK_CY, th->text, th->circle);
        if (is_foc) {
            if (g_dark == 2) {
                stroke_circle(cx, DOCK_CY, DOCK_R + 2, 3.0f, (Color){245, 248, 255}, 255);
                draw_text_centered_sz(cx, DOCK_CY + DOCK_R + 11, dock_labels[i], 0, (Color){245, 248, 255}, 255, 96);
            } else {
                stroke_circle(cx, DOCK_CY, DOCK_R + 4, 3.0f, th->bg, 255);
                stroke_circle(cx, DOCK_CY, DOCK_R + 6, 3.2f, pulse, 255);
                draw_text_centered_sz(cx, DOCK_CY + DOCK_R + 11, dock_labels[i], 0, pulse, 255, 96);
            }
        }
    }

    draw_footer(th, g_last_game_path[0] ? "L1/R1 Console   Y Resume   Hold A Options   A Start" : "L1/R1 Console     Hold A Options     A Start");
}

/* ---------- Switch Software Options Modal (Hold A / Start) ---------- */
static void render_options_modal(const Theme *th) {
    render_home(th);
    float ease = 1.0f - (1.0f - g_app_anim) * (1.0f - g_app_anim);
    fill_rect(0, 0, SCR_W, SCR_H, (Color){0, 0, 0}, (uint8_t)(145 * ease));
    if (g_filtered_count == 0) return;

    GameEntry *g = &g_games[g_filtered[g_sel_game]];
    Color pulse = get_pulse_color(th);
    int mw = 520, mh = 290;
    int mx = (SCR_W - mw) / 2;
    int my = (SCR_H - mh) / 2 + (int)((1.0f - ease) * 20.0f);

    fill_rrect(mx, my, mw, mh, 10, th->modal_bg, 255);
    stroke_rrect(mx, my, mw, mh, 10, 1, th->divider, 255);

    /* Left side: Cover art + Title + Console pill (exact Switch "+" layout!) */
    int lx = mx + 24, ly = my + 24;
    if (g->cover) {
        blit_rgb_rrect(lx, ly, 160, 160, 4, g->cover, TILE_SZ, TILE_SZ);
    } else {
        fill_rrect(lx, ly, 160, 160, 4, CONSOLES[g->console_idx].badge, 255);
        if (g_console_icons[g->console_idx])
            draw_circle_rgba_icon(lx + 80, ly + 80, 34, g_console_icons[g->console_idx]);
    }
    draw_text_clipped(lx, ly + 174, g->title, 1, th->text, 255, 175);
    char meta[64];
    snprintf(meta, sizeof meta, "%s  |  %u.%u MB", CONSOLES[g->console_idx].label, g->size_kb / 1024, (g->size_kb % 1024) / 103);
    fill_rrect(lx, ly + 202, 160, 24, 12, th->chip_bg, 255);
    draw_text_centered_sz(lx + 80, ly + 205, meta, 0, th->text, 255, 148);
    char pt[48];
    format_playtime(g->playtime_sec, pt, sizeof pt);
    draw_text_clipped(lx, ly + 232, pt, 0, th->muted, 255, 175);

    /* Vertical divider */
    fill_rect(mx + 208, my + 20, 1, mh - 40, th->divider, 255);

    /* Right side: Action menu */
    draw_text_sz(mx + 228, my + 20, "Options", 2, th->text, 255);
    const char *opts[5] = {
        "Play Game",
        "Save States (3 Slots)",
        g->fav ? "Remove from Favorites" : "Add to Favorites",
        "Game Information",
        "Close"
    };
    for (int i = 0; i < 5; i++) {
        int ry = my + 58 + i * 42;
        if (i == g_opt_sel) {
            fill_rrect(mx + 224, ry, mw - 246, 35, 6, th->row_sel, 255);
            stroke_rrect(mx + 224, ry, mw - 246, 35, 6, 3, pulse, 255);
        }
        draw_text_sz(mx + 240, ry + 8, opts[i], 1, i == g_opt_sel ? th->accent : th->text, 255);
    }
}

static void render_slots_modal(const Theme *th) {
    render_home(th);
    fill_rect(0, 0, SCR_W, SCR_H, (Color){0, 0, 0}, 165);
    if (g_slot_game_idx < 0 || g_slot_game_idx >= g_game_count) return;
    GameEntry *g = &g_games[g_slot_game_idx];
    Color pulse = get_pulse_color(th);
    int mw = 588, mh = 326;
    int mx = (SCR_W - mw) / 2, my = (SCR_H - mh) / 2;
    fill_rrect(mx, my, mw, mh, 12, th->modal_bg, 255);
    stroke_rrect(mx, my, mw, mh, 12, 2, th->divider, 255);

    draw_text_sz(mx + 24, my + 18, "Save States", 2, th->text, 255);
    draw_text_clipped(mx + 168, my + 24, g->title, 0, th->muted, 255, 390);
    fill_rect(mx + 20, my + 52, mw - 40, 1, th->divider, 255);

    int cw = 172, ch = 212, gap = 14;
    int sx0 = mx + (mw - (3 * cw + 2 * gap)) / 2;
    int sy0 = my + 66;
    for (int i = 0; i < 3; i++) {
        int cx = sx0 + i * (cw + gap);
        int sel = (i == g_slot_sel);
        fill_rrect(cx, sy0, cw, ch, 10, th->chip_bg, 255);
        stroke_rrect(cx, sy0, cw, ch, 10, sel ? 3 : 1, sel ? pulse : th->divider, 255);
        char lbl[32];
        snprintf(lbl, sizeof lbl, (i + 1 == g_active_slot) ? "Slot %d (Active)" : "Slot %d", i + 1);
        draw_text_centered_sz(cx + cw / 2, sy0 + 10, lbl, 0, sel ? th->accent : th->text, 255, cw - 12);

        int tx = cx + 8, ty = sy0 + 36, tw = 156, thm = 117;
        if (g_slots[i].thumb) {
            blit_rgb_rrect(tx, ty, tw, thm, 6, g_slots[i].thumb, 160, 120);
        } else {
            fill_rrect(tx, ty, tw, thm, 6, g_dark ? (Color){32, 34, 42} : (Color){222, 226, 234}, 255);
            draw_text_centered_sz(tx + tw / 2, ty + 48, g_slots[i].exists ? "SAVED" : "EMPTY", 1, th->muted, 255, tw - 12);
        }

        char info[48];
        if (g_slots[i].imported) snprintf(info, sizeof info, "Imported (%u KB)", g_slots[i].total_bytes / 1024 + 1);
        else if (g_slots[i].exists) snprintf(info, sizeof info, "Saved (%u KB)", g_slots[i].total_bytes / 1024 + 1);
        else snprintf(info, sizeof info, "Empty slot");
        draw_text_centered_sz(cx + cw / 2, sy0 + 164, info, 0, g_slots[i].exists ? th->text : th->muted, 255, cw - 12);
        draw_text_centered_sz(cx + cw / 2, sy0 + 186, g_slots[i].exists ? "A Load & Play" : "Y Save Current", 0, th->muted, 255, cw - 12);
    }
    draw_text_centered_sz(SCR_W / 2, my + mh - 32, "Left/Right Slot   A Load & Play   Y Save Here   X Clear   B Back", 0, th->muted, 255, mw - 24);
}

/* ---------- Full-Screen Split-Pane Switch System Settings ---------- */
static int settings_row_count(int cat) {
    switch (cat) {
        case SET_THEME:   return 5; /* Basic White, Basic Black, OLED Glow, Ambient Glow, Loop Game Row */
        case SET_DISPLAY: return 6; /* Brightness, Volume, Speaker, Screen Off, Sleep Auto-Off, Wallpaper */
        case SET_TIME:    return 7; /* Day, Month, Year, Hour, Min, TZ, Show Clock */
        case SET_USB:     return 5; /* MTP, USB Host/PC, PC 2nd Screen, Bluetooth Controller, Mirror to PC */
        case SET_STORAGE: return 1; /* zram toggle */
        case SET_ABOUT:   return 1; /* Launch Desktop */
        case SET_POWER:   return 3; /* Restart UI, Reboot, Power Off */
        default:          return 1;
    }
}

static void render_settings(const Theme *th) {
    fill_screen(th->bg);
    Color pulse = get_pulse_color(th);
    float ease = 1.0f - (1.0f - g_app_anim) * (1.0f - g_app_anim);
    int off_x = (int)((1.0f - ease) * 40.0f);

    /* Top header matching Switch System Settings */
    draw_gear_icon(36, 32, 12, th->text, th->bg);
    draw_text_sz(58, 20, "System Settings", 3, th->text, 255);
    fill_rect(18, 56, SCR_W - 36, 1, th->divider, 255);

    /* Left sidebar (196px) */
    static const char *cats[SET_CAT_COUNT] = {
        "Theme", "Display & Sound", "Date & Time", "USB & Transfer",
        "Storage & Memory", "System Info", "Power Options"
    };
    fill_rect(0, 57, 198, SCR_H - 103, th->sidebar_bg, 255);
    for (int i = 0; i < SET_CAT_COUNT; i++) {
        int ry = 70 + i * 48;
        if (i == g_set_cat) {
            fill_rect(8, ry, 182, 40, th->circle, 255);
            if (!g_set_in_pane) stroke_rrect(8, ry, 182, 40, 4, 3, pulse, 255);
            fill_rect(12, ry + 10, 4, 20, th->accent, 255);
        }
        draw_text_sz(24, ry + 11, cats[i], 1, i == g_set_cat ? th->accent : th->text, 255);
    }

    /* Right detail pane */
    int px = 220 + off_x;
    int pw = SCR_W - 242;
    draw_text_sz(px, 72, cats[g_set_cat], 2, th->text, 255);
    fill_rect(px, 102, pw, 1, th->divider, 255);

    if (g_set_cat == SET_THEME) {
        const char *t_names[3] = { "Basic White", "Basic Black", "OLED Glow" };
        for (int i = 0; i < 3; i++) {
            int ry = 114 + i * 68;
            int sel = (g_set_in_pane && g_set_row == i);
            int active = (g_dark == i);
            fill_rrect(px, ry, pw, 58, 6, th->circle, 255);
            if (sel) stroke_rrect(px - 2, ry - 2, pw + 4, 62, 7, 3, pulse, 255);
            /* Color swatch preview */
            if (i == 2) {
                fill_rrect(px + 12, ry + 10, 48, 38, 4, (Color){20, 21, 28}, 255);
                fill_circle(px + 26, ry + 29, 10, (Color){242, 92, 54}, 140);
                fill_circle(px + 42, ry + 29, 10, (Color){62, 162, 245}, 140);
                fill_circle(px + 34, ry + 24, 9,  (Color){248, 212, 48}, 120);
            } else {
                fill_rrect(px + 12, ry + 10, 48, 38, 4, i == 0 ? (Color){235,235,235} : (Color){45,45,45}, 255);
            }
            stroke_rrect(px + 12, ry + 10, 48, 38, 4, 1, th->divider, 255);
            draw_text_sz(px + 76, ry + 19, t_names[i], 1, th->text, 255);
            if (active) {
                fill_circle(px + pw - 26, ry + 29, 10, th->accent, 255);
                draw_line_aa((float)(px + pw - 30), (float)(ry + 29), (float)(px + pw - 27), (float)(ry + 33), 1.2f, (Color){255,255,255}, 255);
                draw_line_aa((float)(px + pw - 27), (float)(ry + 33), (float)(px + pw - 21), (float)(ry + 25), 1.2f, (Color){255,255,255}, 255);
            }
        }
        int ry = 320;
        int sel = (g_set_in_pane && g_set_row == 3);
        fill_rrect(px, ry, pw, 44, 6, th->circle, 255);
        if (sel) stroke_rrect(px - 2, ry - 2, pw + 4, 48, 7, 3, pulse, 255);
        draw_text_sz(px + 16, ry + 13, "Cover & Dock Ambient Glow", 1, th->text, 255);
        const char *gst = (g_theme_glow || g_dark == 2) ? "ON" : "OFF";
        draw_text_sz(px + pw - 18 - text_width_sz(gst, 1), ry + 13, gst, 1, (g_theme_glow || g_dark == 2) ? th->accent : th->muted, 255);

        int ry2 = 372;
        int sel2 = (g_set_in_pane && g_set_row == 4);
        fill_rrect(px, ry2, pw, 44, 6, th->circle, 255);
        if (sel2) stroke_rrect(px - 2, ry2 - 2, pw + 4, 48, 7, 3, pulse, 255);
        draw_text_sz(px + 16, ry2 + 13, "Loop Game Row (Wrap)", 1, th->text, 255);
        const char *lst = g_loop_games ? "ON" : "OFF";
        draw_text_sz(px + pw - 18 - text_width_sz(lst, 1), ry2 + 13, lst, 1, g_loop_games ? th->accent : th->muted, 255);
    } else if (g_set_cat == SET_DISPLAY) {
        char buf[64];
        for (int i = 0; i < 6; i++) {
            int ry = 110 + i * 50;
            int sel = (g_set_in_pane && g_set_row == i);
            fill_rrect(px, ry, pw, 42, 6, th->circle, 255);
            if (sel) stroke_rrect(px - 2, ry - 2, pw + 4, 46, 7, 3, pulse, 255);
            if (i == 0) {
                snprintf(buf, sizeof buf, "Brightness  (%d%%)", g_brightness);
                draw_text_sz(px + 14, ry + 5, buf, 0, th->text, 255);
                fill_rrect(px + 14, ry + 28, pw - 28, 6, 3, th->chip_bg, 255);
                fill_rrect(px + 14, ry + 28, ((pw - 28) * g_brightness) / 100, 6, 3, th->accent, 255);
            } else if (i == 1) {
                snprintf(buf, sizeof buf, "Volume  (%d%%)", g_volume);
                draw_text_sz(px + 14, ry + 5, buf, 0, th->text, 255);
                fill_rrect(px + 14, ry + 28, pw - 28, 6, 3, th->chip_bg, 255);
                fill_rrect(px + 14, ry + 28, ((pw - 28) * g_volume) / 100, 6, 3, th->accent, 255);
            } else if (i == 2) {
                draw_text_sz(px + 14, ry + 11, "Audio Output", 1, th->text, 255);
                const char *st = g_speaker_on ? "Speaker" : "Headphones (Spk Off)";
                draw_text_sz(px + pw - 16 - text_width_sz(st, 0), ry + 13, st, 0, th->accent, 255);
            } else if (i == 3) {
                draw_text_sz(px + 14, ry + 11, "Screen Off Timer", 1, th->text, 255);
                if (g_screen_off_sec == 0) snprintf(buf, sizeof buf, "Never");
                else if (g_screen_off_sec < 60) snprintf(buf, sizeof buf, "%ds", g_screen_off_sec);
                else snprintf(buf, sizeof buf, "%dm", g_screen_off_sec / 60);
                draw_text_sz(px + pw - 16 - text_width_sz(buf, 1), ry + 11, buf, 1, th->accent, 255);
            } else if (i == 4) {
                draw_text_sz(px + 14, ry + 11, "Sleep Auto-Off", 1, th->text, 255);
                if (g_sleep_off_min == 0) snprintf(buf, sizeof buf, "Never");
                else snprintf(buf, sizeof buf, "%dm", g_sleep_off_min);
                draw_text_sz(px + pw - 16 - text_width_sz(buf, 1), ry + 11, buf, 1, th->accent, 255);
            } else {
                draw_text_sz(px + 14, ry + 11, "Wallpaper", 1, th->text, 255);
                const char *wp = "None";
                if (g_wallpaper_mode == 1) wp = WP_SOLIDS[g_wallpaper_color_idx % 6].name;
                else if (g_wallpaper_mode == 2 && g_wallpaper_path[0])
                    wp = strrchr(g_wallpaper_path, '/') ? strrchr(g_wallpaper_path, '/') + 1 : g_wallpaper_path;
                draw_text_clipped(px + pw - 165, ry + 12, wp, 0, th->accent, 255, 148);
            }
        }
        if (g_wp_menu_open) {
            fill_rect(0, 0, SCR_W, SCR_H, (Color){0, 0, 0}, 120);
            int mw = 300, mh = 236, mx = px + pw - mw - 4, my = 158;
            fill_rrect(mx, my, mw, mh, 12, th->modal_bg, 255);
            stroke_rrect(mx, my, mw, mh, 12, 1, th->divider, 255);
            const char *opts[4] = { "None", "Solid Color", "Pick Media", g_wallpaper_fit ? "Style: Fill (Crop)" : "Style: Fit (Full)" };
            for (int i = 0; i < 4; i++) {
                int ryy = my + 16 + i * 52;
                if (i == g_wp_menu_sel) {
                    fill_rrect(mx + 12, ryy, mw - 24, 42, 8, th->row_sel, 255);
                    stroke_rrect(mx + 12, ryy, mw - 24, 42, 8, 2, pulse, 255);
                }
                draw_text_sz(mx + 26, ryy + 10, opts[i], 1, i == g_wp_menu_sel ? th->accent : th->text, 255);
                if (i == 1) {
                    Color sc = WP_SOLIDS[g_wallpaper_color_idx % 6].c;
                    fill_circle(mx + mw - 38, ryy + 21, 10, sc, 255);
                    stroke_circle(mx + mw - 38, ryy + 21, 10, 1.2f, th->divider, 255);
                }
            }
        }
    } else if (g_set_cat == SET_TIME) {
        time_t t = time(NULL);
        struct tm *tmv = localtime(&t);
        char now_s[64];
        snprintf(now_s, sizeof now_s, "%04d-%02d-%02d   %02d:%02d   UTC%+d",
                 tmv ? tmv->tm_year + 1900 : 2026, tmv ? tmv->tm_mon + 1 : 1,
                 tmv ? tmv->tm_mday : 1, tmv ? tmv->tm_hour : 0, tmv ? tmv->tm_min : 0, g_tz_offset);
        draw_text_sz(px, 114, now_s, 1, th->accent, 255);
        const char *labels[7] = { "Day", "Month", "Year", "Hour", "Minute", "Time Zone", "Show Clock" };
        char vals[7][24];
        snprintf(vals[0], 24, "%02d", tmv ? tmv->tm_mday : 1);
        snprintf(vals[1], 24, "%02d", tmv ? tmv->tm_mon + 1 : 1);
        snprintf(vals[2], 24, "%04d", tmv ? tmv->tm_year + 1900 : 2026);
        snprintf(vals[3], 24, "%02d", tmv ? tmv->tm_hour : 0);
        snprintf(vals[4], 24, "%02d", tmv ? tmv->tm_min : 0);
        snprintf(vals[5], 24, "UTC%+d", g_tz_offset);
        snprintf(vals[6], 24, "%s", g_show_clock ? "ON" : "OFF");
        for (int i = 0; i < 7; i++) {
            int ry = 136 + i * 39;
            int sel = (g_set_in_pane && g_set_row == i);
            fill_rrect(px, ry, pw, 33, 5, th->circle, 255);
            if (sel) stroke_rrect(px - 2, ry - 2, pw + 4, 37, 6, 2, pulse, 255);
            draw_text_sz(px + 14, ry + 7, labels[i], 0, th->text, 255);
            draw_text_sz(px + pw - 16 - text_width_sz(vals[i], 0), ry + 7, vals[i], 0, sel ? th->accent : th->muted, 255);
        }
    } else if (g_set_cat == SET_USB) {
        char line[96];
        snprintf(line, sizeof line, "Status: %s%s",
                 g_usb_host_mode ? "USB Host (OTG Devices)" : "PC Connection",
                 (!g_usb_host_mode && g_usb_pc_conn) ? " - Connected!" : "");
        draw_text_sz(px, 118, line, 1, g_usb_pc_conn ? th->accent : th->text, 255);

        int mirror_on = 0;
        {
            FILE *mf = fopen("/run/arcadia-mirror.pid", "r");
            if (mf) {
                long mp = 0;
                if (fscanf(mf, "%ld", &mp) == 1 && mp > 1 && kill((pid_t)mp, 0) == 0) mirror_on = 1;
                fclose(mf);
            }
        }
        for (int i = 0; i < 5; i++) {
            int ry = 138 + i * 40;
            int sel = (g_set_in_pane && g_set_row == i);
            fill_rrect(px, ry, pw, 34, 6, th->circle, 255);
            if (sel) stroke_rrect(px - 2, ry - 2, pw + 4, 38, 7, 3, pulse, 255);
            if (i == 0) {
                draw_text_sz(px + 16, ry + 8, "MTP File Transfer", 1, th->text, 255);
                const char *st = g_usb_mtp_on ? "ON" : "OFF";
                draw_text_sz(px + pw - 18 - text_width_sz(st, 1), ry + 8, st, 1, g_usb_mtp_on ? th->accent : th->muted, 255);
            } else if (i == 1) {
                draw_text_sz(px + 16, ry + 8, "USB-C Port Mode", 1, th->text, 255);
                const char *st = g_usb_host_mode ? "Host (KB/Mouse)" : "PC (MTP)";
                draw_text_sz(px + pw - 18 - text_width_sz(st, 1), ry + 8, st, 1, th->accent, 255);
            } else if (i == 2) {
                draw_text_sz(px + 16, ry + 8, "PC 2nd Screen (PC -> R36S)", 1, th->text, 255);
                const char *st = "Launch";
                draw_text_sz(px + pw - 18 - text_width_sz(st, 1), ry + 8, st, 1, th->accent, 255);
            } else if (i == 3) {
                draw_text_sz(px + 16, ry + 8, "Bluetooth Controller (Pair)", 1, th->text, 255);
                const char *st = g_has_bt ? "Ready" : "No BT";
                draw_text_sz(px + pw - 18 - text_width_sz(st, 1), ry + 8, st, 1, g_has_bt ? th->accent : th->muted, 255);
            } else {
                draw_text_sz(px + 16, ry + 8, "Mirror to PC (R36S -> PC)", 1, th->text, 255);
                const char *st = mirror_on ? "ON :7475" : "OFF";
                draw_text_sz(px + pw - 18 - text_width_sz(st, 1), ry + 8, st, 1, mirror_on ? th->accent : th->muted, 255);
            }
        }
        draw_text_sz(px, 344, "Mirror streams live native screen over USB to Manager.", 0, th->muted, 255);
        snprintf(line, sizeof line, "Wi-Fi: %s  |  BT: %s  |  USB IP: %s:7475",
                 g_has_wifi ? "ON" : "No", g_has_bt ? "ON" : "No", g_usb_ip[0] ? g_usb_ip : "auto");
        draw_text_sz(px, 368, line, 0, th->muted, 255);
    } else if (g_set_cat == SET_STORAGE) {
        struct statvfs sv;
        char b[96];
        if (statvfs("/sdcard", &sv) == 0) {
            double free_g = (double)sv.f_bavail * (double)sv.f_frsize / 1e9;
            double tot_g  = (double)sv.f_blocks * (double)sv.f_frsize / 1e9;
            snprintf(b, sizeof b, "SD Card:  %.1f GB free / %.1f GB", free_g, tot_g);
        } else snprintf(b, sizeof b, "SD Card:  Not mounted");
        draw_text_sz(px, 120, b, 1, th->text, 255);

        long mem_t = 0, mem_a = 0;
        FILE *fm = fopen("/proc/meminfo", "r");
        if (fm) {
            char ml[128];
            while (fgets(ml, sizeof ml, fm)) {
                if (!strncmp(ml, "MemTotal:", 9)) mem_t = atol(ml + 9);
                else if (!strncmp(ml, "MemAvailable:", 13)) mem_a = atol(ml + 13);
            }
            fclose(fm);
        }
        snprintf(b, sizeof b, "Memory:   %ld MB free / %ld MB", mem_a / 1024, mem_t / 1024);
        draw_text_sz(px, 152, b, 1, th->text, 255);

        int ro = card_is_readonly();
        snprintf(b, sizeof b, "Card Health:  %s", ro ? "READ-ONLY (restart)" : "OK (Writable)");
        draw_text_sz(px, 184, b, 1, ro ? (Color){230,70,60} : (Color){46,184,106}, 255);

        int zram_on = (access(ZRAM_OFF_FILE, F_OK) != 0);
        int ry = 228;
        int sel = (g_set_in_pane && g_set_row == 0);
        fill_rrect(px, ry, pw, 50, 6, th->circle, 255);
        if (sel) stroke_rrect(px - 2, ry - 2, pw + 4, 54, 7, 3, pulse, 255);
        draw_text_sz(px + 16, ry + 16, "Compressed Memory (zram)", 1, th->text, 255);
        draw_text_sz(px + pw - 56, ry + 16, zram_on ? "ON" : "OFF", 1, zram_on ? th->accent : th->muted, 255);
        draw_text_sz(px, 294, "Takes effect on next reboot.", 0, th->muted, 255);
    } else if (g_set_cat == SET_ABOUT) {
        /* Samsung "About phone"-style System Info card with R36S sprite on left */
        int card_h = 224;
        fill_rrect(px, 118, pw, card_h, 10, th->circle, 255);
        int tx = px + 22;
        static int s_r36s_tried = 0;
        if (!s_r36s_tried) { s_r36s_tried = 1; load_r36s_sprite(); }
        if (g_r36s_img) {
            int ix = px + 14;
            int iy = 118 + (card_h - g_r36s_h) / 2;
            blit_rgba(ix, iy, g_r36s_img, g_r36s_w, g_r36s_h);
            tx = ix + g_r36s_w + 18;
        }
        draw_text_sz(tx, 134, "Arcadia R36S", 3, th->text, 255);
        int cov = 0;
        for (int i = 0; i < g_game_count; i++) if (g_games[i].cover) cov++;
        char games_s[48], bat_s[64];
        snprintf(games_s, sizeof games_s, "%d ROMs (%d art)", g_game_count, cov);
        if (g_bat_adc_raw >= 0)
            snprintf(bat_s, sizeof bat_s, "%d%% (ADC %d/%d)", g_bat_smooth, g_bat_adc_raw, g_bat_ref_raw);
        else
            snprintf(bat_s, sizeof bat_s, "%d%% %s", g_bat_smooth, g_charging ? "(Chg)" : "");
        const char *klabels[5] = { "Product", "Model", "OS", "Battery", "Games" };
        const char *kvals[5]   = { g_console_product, g_console_model, "Arcadia v2.1.5", bat_s, games_s };
        for (int i = 0; i < 5; i++) {
            int rowy = 174 + i * 30;
            draw_text_sz(tx, rowy, klabels[i], 0, th->muted, 255);
            draw_text_clipped(tx + 78, rowy, kvals[i], 0, th->text, 255, (px + pw - 12) - (tx + 78));
        }
        int ry = 356;
        int sel = (g_set_in_pane && g_set_row == 0);
        fill_rrect(px, ry, pw, 48, 6, th->circle, 255);
        if (sel) stroke_rrect(px - 2, ry - 2, pw + 4, 52, 7, 3, pulse, 255);
        draw_text_sz(px + 16, ry + 13, "Open Legacy Desktop", 1, th->text, 255);
    } else if (g_set_cat == SET_POWER) {
        const char *opts[3] = { "Restart Arcadia OS UI", "Restart Console", "Power Off Console" };
        for (int i = 0; i < 3; i++) {
            int ry = 126 + i * 58;
            int sel = (g_set_in_pane && g_set_row == i);
            fill_rrect(px, ry, pw, 46, 6, th->circle, 255);
            if (sel) stroke_rrect(px - 2, ry - 2, pw + 4, 50, 7, 3, pulse, 255);
            draw_text_sz(px + 18, ry + 14, opts[i], 1, i == 2 ? (Color){230, 72, 62} : th->text, 255);
        }
    }

    draw_footer(th, g_set_in_pane ? "B Categories     A/Arrows Change" : "A Enter Section     B Back Home");
}

/* ---------- Album (Folders + Photo Grid + Samsung Gallery Filmstrip Viewer) ---------- */
static void ensure_album_thumb(AlbumItem *a) {
    if (a->thumb_tried) return;
    a->thumb_tried = 1;
    a->thumb = load_cover_scaled(a->path, 132, 104);
}

static void render_album(const Theme *th) {
    if (g_album_mode == 2 && g_album_full_img && g_album_count > 0) {
        int cur_raw = g_album_view_idx[g_album_sel];
        AlbumItem *cur = &g_all_album[cur_raw];
        fill_screen((Color){0, 0, 0});
        int ox = (SCR_W - g_album_fw) / 2, oy = (SCR_H - g_album_fh) / 2;
        blit_rgb_rrect(ox, oy, g_album_fw, g_album_fh, 0, g_album_full_img, g_album_fw, g_album_fh);

        if (g_album_full_hud) {
            /* Top bar: folder + filename + favorite + 3-dots menu button (...) */
            fill_rect(0, 0, SCR_W, 44, (Color){0, 0, 0}, 175);
            draw_text_clipped(20, 11, cur->folder, 1, (Color){10, 185, 230}, 255, 240);
            draw_text_clipped(SCR_W - 260, 12, cur->name, 0, (Color){210, 214, 220}, 255, 190);
            if (cur->fav) {
                fill_circle(SCR_W - 58, 22, 9, (Color){241, 196, 15}, 255);
                draw_text_centered_sz(SCR_W - 58, 13, "*", 1, (Color){20, 20, 20}, 255, 14);
            }
            /* Three dots (...) icon on top-right */
            fill_circle(SCR_W - 32, 22, 2, (Color){240, 242, 245}, 255);
            fill_circle(SCR_W - 24, 22, 2, (Color){240, 242, 245}, 255);
            fill_circle(SCR_W - 16, 22, 2, (Color){240, 242, 245}, 255);

            /* Samsung Gallery-style bottom timeline filmstrip (selected centered & larger!) */
            fill_rect(0, SCR_H - 96, SCR_W, 96, (Color){0, 0, 0}, 188);
            int cx = SCR_W / 2, fy = SCR_H - 64;
            for (int off = -4; off <= 4; off++) {
                int idx = g_album_sel + off;
                if (idx < 0 || idx >= g_album_count) continue;
                AlbumItem *it = &g_all_album[g_album_view_idx[idx]];
                ensure_album_thumb(it);
                int is_c = (off == 0);
                int tw = is_c ? 56 : 38;
                int thh = is_c ? 44 : 30;
                int tx = cx + off * 48 - tw / 2;
                int ty = fy - thh / 2;
                if (it->thumb) blit_rgb_rrect(tx, ty, tw, thh, 3, it->thumb, 132, 104);
                else fill_rrect(tx, ty, tw, thh, 3, (Color){60, 64, 72}, 255);
                if (it->fav) fill_circle(tx + tw - 5, ty + 5, 3, (Color){241, 196, 15}, 255);
                if (is_c) stroke_rrect(tx - 2, ty - 2, tw + 4, thh + 4, 4, 2, (Color){10, 185, 230}, 255);
            }
            /* Clean action bar under filmstrip */
            draw_text_centered_sz(100, SCR_H - 26, cur->fav ? "Y Unfav" : "Y Fav", 0, (Color){241, 196, 15}, 255, 160);
            draw_text_centered_sz(SCR_W / 2, SCR_H - 26, "L/R Browse   START Menu (...)", 0, (Color){215, 220, 228}, 255, 280);
            draw_text_centered_sz(SCR_W - 95, SCR_H - 26, "X Del  B Back", 0, (Color){235, 92, 82}, 255, 180);
        }

        if (g_album_menu) {
            fill_rect(0, 0, SCR_W, SCR_H, (Color){0, 0, 0}, 145);
            int mw = 286, mh = 228, mx = SCR_W - mw - 20, my = 52;
            fill_rrect(mx, my, mw, mh, 12, (Color){32, 34, 40}, 255);
            stroke_rrect(mx, my, mw, mh, 12, 1, (Color){74, 78, 90}, 255);
            const char *mopts[5] = {
                "Set as Wallpaper",
                "Clear Wallpaper",
                cur->fav ? "Remove Favorite" : "Add to Favorites",
                "Delete Screenshot",
                "Close"
            };
            for (int i = 0; i < 5; i++) {
                int ry = my + 12 + i * 41;
                if (i == g_album_menu_sel) fill_rrect(mx + 10, ry, mw - 20, 36, 8, (Color){10, 185, 230}, 255);
                Color tc = (i == g_album_menu_sel) ? (Color){255,255,255} : (i == 3 ? (Color){235,92,82} : (Color){235,238,244});
                draw_text_sz(mx + 22, ry + 8, mopts[i], 0, tc, 255);
            }
        }

        if (g_album_confirm_del) {
            fill_rect(0, 0, SCR_W, SCR_H, (Color){0, 0, 0}, 160);
            int mw = 390, mh = 158, mx = (SCR_W - mw) / 2, my = (SCR_H - mh) / 2;
            fill_rrect(mx, my, mw, mh, 12, (Color){32, 34, 40}, 255);
            draw_text_centered_sz(SCR_W / 2, my + 24, "Delete this screenshot?", 2, (Color){255, 255, 255}, 255, mw - 32);
            const char *btns[2] = { "Delete", "Cancel" };
            for (int i = 0; i < 2; i++) {
                int bx = mx + 28 + i * 176, by = my + 90;
                Color bgc = (i == g_album_del_sel) ? (i == 0 ? (Color){220, 58, 58} : (Color){10, 185, 230}) : (Color){54, 58, 66};
                fill_rrect(bx, by, 156, 42, 8, bgc, 255);
                draw_text_centered_sz(bx + 78, by + 11, btns[i], 1, (Color){255, 255, 255}, 255, 140);
            }
        }
        return;
    }

    fill_screen(th->bg);
    Color pulse = get_pulse_color(th);
    stroke_rrect(24, 22, 24, 18, 2, 2, (Color){31, 140, 235}, 255);
    fill_circle(31, 28, 2, (Color){31, 140, 235}, 255);
    draw_line_aa(28.0f, 36.0f, 33.0f, 30.0f, 1.1f, (Color){31, 140, 235}, 255);
    draw_line_aa(33.0f, 30.0f, 37.0f, 34.0f, 1.1f, (Color){31, 140, 235}, 255);
    draw_line_aa(37.0f, 34.0f, 40.0f, 31.0f, 1.1f, (Color){31, 140, 235}, 255);
    draw_line_aa(40.0f, 31.0f, 44.0f, 36.0f, 1.1f, (Color){31, 140, 235}, 255);
    draw_text_clipped(58, 17, g_album_mode == 0 ? "Albums" : g_album_active_folder, 3, th->text, 255, 420);
    char cnt[32];
    snprintf(cnt, sizeof cnt, "%d %s", g_album_mode == 0 ? g_album_folder_count : g_album_count, g_album_mode == 0 ? "albums" : "items");
    draw_text_sz(SCR_W - 24 - text_width_sz(cnt, 0), 23, cnt, 0, th->muted, 255);
    fill_rect(18, 56, SCR_W - 36, 1, th->divider, 255);

    if (g_album_mode == 0) {
        /* Folder cards grid (All Photos, Favorites, plus one folder per game!) */
        int cols = 4, tw = 132, tg = 16, sx0 = 32, sy0 = 76;
        for (int i = 0; i < g_album_folder_count && i < 8; i++) {
            AlbumFolder *af = &g_album_folders[i];
            int col = i % cols, row = i / cols;
            int x = sx0 + col * (tw + tg), y = sy0 + row * 150;
            fill_rrect(x, y, tw, 100, 6, th->card_ghost, 255);
            if (af->cover_idx >= 0) {
                AlbumItem *ci = &g_all_album[af->cover_idx];
                ensure_album_thumb(ci);
                if (ci->thumb) blit_rgb_rrect(x, y, tw, 100, 6, ci->thumb, 132, 104);
            } else if (!strcmp(af->name, "Favorites")) {
                draw_text_centered_sz(x + tw / 2, y + 36, "*", 3, (Color){241, 196, 15}, 255, 60);
            }
            if (i == g_album_folder_sel) stroke_rrect(x - 4, y - 4, tw + 8, 108, 8, 3, pulse, 255);
            draw_text_clipped(x + 2, y + 106, af->name, 0, th->text, 255, tw - 4);
            char cc[16]; snprintf(cc, sizeof cc, "%d", af->count);
            draw_text_sz(x + 2, y + 125, cc, 0, th->muted, 255);
        }
        draw_footer(th, "A Open Album     B Back Home");
    } else if (g_album_count == 0) {
        draw_text_centered_sz(SCR_W / 2, 210, "No screenshots in this album.", 1, th->muted, 255, 420);
        draw_text_centered_sz(SCR_W / 2, 244, "Hold SELECT + L1 anywhere to capture.", 0, th->muted, 255, 420);
        draw_footer(th, "B Albums");
    } else {
        int cols = 4, tw = 132, tg = 16, sx0 = 32, sy0 = 76;
        int cur_row = g_album_sel / cols;
        int start_row = cur_row > 2 ? cur_row - 2 : 0;
        for (int i = start_row * cols; i < g_album_count && i < (start_row + 3) * cols; i++) {
            int col = i % cols, row = i / cols - start_row;
            int x = sx0 + col * (tw + tg), y = sy0 + row * (104 + 14);
            AlbumItem *a = &g_all_album[g_album_view_idx[i]];
            ensure_album_thumb(a);
            if (a->thumb) blit_rgb_rrect(x, y, tw, 104, 4, a->thumb, 132, 104);
            else fill_rrect(x, y, tw, 104, 4, th->card_ghost, 255);
            if (a->fav) {
                fill_circle(x + tw - 14, y + 14, 9, (Color){241, 196, 15}, 255);
                draw_text_centered_sz(x + tw - 14, y + 7, "*", 0, (Color){20, 20, 20}, 255, 12);
            }
            if (g_album_select_mode && g_album_marked[i]) {
                fill_circle(x + 16, y + 16, 10, (Color){10, 185, 230}, 255);
                draw_line_aa((float)(x + 11), (float)(y + 16), (float)(x + 15), (float)(y + 20), 1.8f, (Color){255, 255, 255}, 255);
                draw_line_aa((float)(x + 15), (float)(y + 20), (float)(x + 21), (float)(y + 12), 1.8f, (Color){255, 255, 255}, 255);
            } else if (g_album_select_mode) {
                fill_circle(x + 16, y + 16, 10, (Color){20, 22, 26}, 150);
                stroke_rrect(x + 6, y + 6, 20, 20, 10, 2, (Color){220, 225, 235}, 200);
            }
            if (i == g_album_sel) stroke_rrect(x - 4, y - 4, tw + 8, 112, 6, 3, pulse, 255);
        }
        if (g_album_select_mode) {
            char ftr[80];
            snprintf(ftr, sizeof ftr, "%d selected   A Toggle   X Delete   B Cancel", album_marked_count());
            draw_footer(th, ftr);
        } else {
            draw_footer(th, "A View   Y Fav   X Del (Hold: Multi)   B Albums");
        }
    }
    if (g_album_confirm_del) {
        fill_rect(0, 0, SCR_W, SCR_H, (Color){0, 0, 0}, 160);
        int mw = 410, mh = 158, mx = (SCR_W - mw) / 2, my = (SCR_H - mh) / 2;
        fill_rrect(mx, my, mw, mh, 12, (Color){32, 34, 40}, 255);
        int mc = g_album_select_mode ? album_marked_count() : 1;
        char qbuf[64];
        if (mc > 1) snprintf(qbuf, sizeof qbuf, "Delete %d selected photos?", mc);
        else snprintf(qbuf, sizeof qbuf, "Delete this screenshot?");
        draw_text_centered_sz(SCR_W / 2, my + 24, qbuf, 2, (Color){255, 255, 255}, 255, mw - 32);
        const char *btns[2] = { "Delete", "Cancel" };
        for (int i = 0; i < 2; i++) {
            int bx = mx + 28 + i * 176, by = my + 90;
            Color bgc = (i == g_album_del_sel) ? (i == 0 ? (Color){220, 58, 58} : (Color){10, 185, 230}) : (Color){54, 58, 66};
            fill_rrect(bx, by, 156, 42, 8, bgc, 255);
            draw_text_centered_sz(bx + 78, by + 11, btns[i], 1, (Color){255, 255, 255}, 255, 140);
        }
    }
}

/* ---------- Files Browser ---------- */
static void render_files(const Theme *th) {
    fill_screen(th->bg);
    Color pulse = get_pulse_color(th);
    fill_rrect(24, 24, 22, 16, 2, (Color){245, 166, 35}, 255);
    draw_text_sz(56, 20, "Files", 3, th->text, 255);
    draw_text_clipped(130, 26, g_file_dir, 0, th->muted, 255, SCR_W - 154);
    fill_rect(18, 56, SCR_W - 36, 1, th->divider, 255);

    int vis = 8;
    if (g_file_sel < g_file_scroll) g_file_scroll = g_file_sel;
    if (g_file_sel >= g_file_scroll + vis) g_file_scroll = g_file_sel - vis + 1;

    for (int i = 0; i < vis && g_file_scroll + i < g_file_count; i++) {
        int idx = g_file_scroll + i;
        FileItem *fi = &g_files[idx];
        int ry = 68 + i * 44;
        if (idx == g_file_sel) {
            fill_rrect(20, ry, SCR_W - 40, 38, 6, th->row_sel, 255);
            stroke_rrect(20, ry, SCR_W - 40, 38, 6, 2, pulse, 255);
        }
        if (fi->is_dir) fill_rrect(34, ry + 11, 18, 14, 2, (Color){245, 166, 35}, 255);
        else fill_rrect(36, ry + 10, 14, 18, 2, th->muted, 255);
        draw_text_clipped(62, ry + 10, fi->name, 1, th->text, 255, 430);
        if (!fi->is_dir) {
            char sz[32];
            if (fi->size_kb >= 1024) snprintf(sz, sizeof sz, "%.1f MB", (double)fi->size_kb / 1024.0);
            else snprintf(sz, sizeof sz, "%u KB", fi->size_kb);
            draw_text_sz(SCR_W - 34 - text_width_sz(sz, 0), ry + 12, sz, 0, th->muted, 255);
        }
    }
    if (g_file_count == 0) draw_text_centered_sz(SCR_W / 2, 220, "Folder is empty.", 1, th->muted, 255, 320);
    draw_footer(th, "A Open     B Up / Back Home");
}

/* ---------- Media Browser ---------- */
static void web_free_images(void) {
    for (int i = 0; i < g_web_img_count; i++) {
        if (g_web_imgs[i].rgb) { stbi_image_free(g_web_imgs[i].rgb); g_web_imgs[i].rgb = NULL; }
        g_web_imgs[i].w = g_web_imgs[i].h = 0;
        g_web_imgs[i].rel[0] = '\0';
    }
    g_web_img_count = 0;
}

static int web_load_image(const char *rel) {
    if (!rel || !*rel) return -1;
    for (int i = 0; i < g_web_img_count; i++) {
        if (!strcmp(g_web_imgs[i].rel, rel)) return i;
    }
    if (g_web_img_count >= MAX_WEB_IMGS) return -1;
    char full[512];
    if (rel[0] == '/') snprintf(full, sizeof full, "%s", rel);
    else snprintf(full, sizeof full, "%s/%s", g_web_cur_dir[0] ? g_web_cur_dir : "/sdcard/nzeus/games/web", rel);
    int w = 0, h = 0, ch = 0;
    unsigned char *rgb = stbi_load(full, &w, &h, &ch, 3);
    if (!rgb || w <= 0 || h <= 0) {
        if (rgb) stbi_image_free(rgb);
        return -1;
    }
    int idx = g_web_img_count++;
    snprintf(g_web_imgs[idx].rel, sizeof g_web_imgs[idx].rel, "%s", rel);
    g_web_imgs[idx].rgb = rgb;
    g_web_imgs[idx].w = w;
    g_web_imgs[idx].h = h;
    return idx;
}

static void web_col_metrics(int *out_x, int *out_w) {
    int pad = g_web_reader_margin ? 62 : 24;
    if (out_x) *out_x = pad;
    if (out_w) *out_w = SCR_W - pad * 2;
}

static void web_scan_pages(void) {
    g_web_count = 0;
    const char *dirs[] = { "/sdcard/nzeus/games/web", "/sdcard/web", NULL };
    for (int d = 0; dirs[d]; d++) {
        DIR *dp = opendir(dirs[d]);
        if (!dp) continue;
        struct dirent *de;
        while ((de = readdir(dp)) && g_web_count < MAX_WEB_PAGES) {
            if (de->d_name[0] == '.' || !strcmp(de->d_name, "index.txt")) continue;
            const char *dot = strrchr(de->d_name, '.');
            if (!dot) continue;
            if (strcasecmp(dot, ".arcweb") && strcasecmp(dot, ".txt") && strcasecmp(dot, ".md")) continue;
            WebPage *wp = &g_web_pages[g_web_count++];
            memset(wp, 0, sizeof *wp);
            snprintf(wp->path, sizeof wp->path, "%s/%s", dirs[d], de->d_name);
            snprintf(wp->fname, sizeof wp->fname, "%s", de->d_name);
            snprintf(wp->title, sizeof wp->title, "%s", de->d_name);
            char *extp = strrchr(wp->title, '.');
            if (extp) *extp = '\0';
            FILE *f = fopen(wp->path, "r");
            if (f) {
                char ln[320];
                for (int k = 0; k < 8 && fgets(ln, sizeof ln, f); k++) {
                    char *nl = strpbrk(ln, "\r\n"); if (nl) *nl = '\0';
                    if (!strcmp(ln, "---")) break;
                    if (!strncmp(ln, "TITLE:", 6)) {
                        const char *v = ln + 6; while (*v == ' ') v++;
                        if (*v) snprintf(wp->title, sizeof wp->title, "%s", v);
                    } else if (!strncmp(ln, "URL:", 4)) {
                        const char *v = ln + 4; while (*v == ' ') v++;
                        const char *ss = strstr(v, "://"); v = ss ? ss + 3 : v;
                        const char *sl = strchr(v, '/');
                        size_t dl = sl ? (size_t)(sl - v) : strlen(v);
                        if (dl >= sizeof wp->domain) dl = sizeof wp->domain - 1;
                        memcpy(wp->domain, v, dl); wp->domain[dl] = '\0';
                    } else if (!strncmp(ln, "SAVED:", 6)) {
                        const char *v = ln + 6; while (*v == ' ') v++;
                        snprintf(wp->saved, sizeof wp->saved, "%s", v);
                    } else if (!strncmp(ln, "READTIME:", 9)) {
                        const char *v = ln + 9; while (*v == ' ') v++;
                        snprintf(wp->readtime, sizeof wp->readtime, "%s", v);
                    }
                }
                fclose(f);
            }
        }
        closedir(dp);
    }
    if (g_web_sel >= g_web_count) g_web_sel = g_web_count > 0 ? g_web_count - 1 : 0;
    if (g_web_sel < 0) g_web_sel = 0;
}

/* Parse popular inline markup into plain text + per-char style flags.
 * Supports:
 *   Markdown/GFM: **bold**, __bold__, *italic*, _italic_, ***bold+it***, ~~strike~~, ++under++, `code`, [label](url)
 *   MediaWiki/Wikipedia: '''''bold+it''''', '''bold''', ''italic'', [[Page|label]], [[Page]], [1] citation dim
 *   BBCode: [b]...[/b], [i]...[/i], [u]...[/u], [s]...[/s], [code]...[/code], [url=...]label[/url]
 *   HTML-lite: <b>/<strong>, <i>/<em>, <u>/<ins>, <s>/<del>/<strike>, <code>, <a>, <sup>
 */
static int web_match_ci(const char *s, const char *lit) {
    size_t n = strlen(lit);
    for (size_t i = 0; i < n; i++) {
        char a = s[i], b = lit[i];
        if (!a) return 0;
        if (a >= 'A' && a <= 'Z') a = (char)(a + 32);
        if (b >= 'A' && b <= 'Z') b = (char)(b + 32);
        if (a != b) return 0;
    }
    return 1;
}

static void web_parse_inline(const char *src, char *out, uint8_t *st, size_t max_out) {
    size_t o = 0;
    uint8_t cur = 0;
    const char *p = src ? src : "";
    while (*p && o + 1 < max_out) {
        /* Inline code: `...` (no nested parsing inside code) */
        if (*p == '`') {
            if (cur & WS_CODE) { cur &= (uint8_t)~WS_CODE; p++; continue; }
            const char *end = strchr(p + 1, '`');
            if (end && end > p + 1) {
                p++;
                while (p < end && o + 1 < max_out) { out[o] = *p++; st[o] = (uint8_t)(cur | WS_CODE); o++; }
                if (*p == '`') p++;
                continue;
            }
        }
        /* MediaWiki quotes: ''''' (bold+italic), ''' (bold), '' (italic) */
        if (!strncmp(p, "'''''", 5)) { cur ^= (uint8_t)(WS_BOLD | WS_ITALIC); p += 5; continue; }
        if (!strncmp(p, "'''", 3))   { cur ^= WS_BOLD; p += 3; continue; }
        if (!strncmp(p, "''", 2))    { cur ^= WS_ITALIC; p += 2; continue; }
        /* Markdown bold/italic/strike/under */
        if (!strncmp(p, "***", 3))   { cur ^= (uint8_t)(WS_BOLD | WS_ITALIC); p += 3; continue; }
        if (!strncmp(p, "**", 2))    { cur ^= WS_BOLD; p += 2; continue; }
        if (!strncmp(p, "__", 2))    { cur ^= WS_BOLD; p += 2; continue; }
        if (!strncmp(p, "~~", 2))    { cur ^= WS_STRIKE; p += 2; continue; }
        if (!strncmp(p, "++", 2))    { cur ^= WS_UNDER; p += 2; continue; }
        if (*p == '*' && (cur & WS_ITALIC || (p[1] && p[1] != ' '))) {
            if (cur & WS_ITALIC) { cur &= (uint8_t)~WS_ITALIC; p++; continue; }
            const char *cl = strchr(p + 1, '*');
            if (cl && cl > p + 1 && cl[-1] != ' ') { cur |= WS_ITALIC; p++; continue; }
        }
        if (*p == '_' && (cur & WS_ITALIC || (p[1] && p[1] != ' ' && (p == src || p[-1] == ' ' || p[-1] == '(')))) {
            if (cur & WS_ITALIC) { cur &= (uint8_t)~WS_ITALIC; p++; continue; }
            const char *cl = strchr(p + 1, '_');
            if (cl && cl > p + 1 && cl[-1] != ' ') { cur |= WS_ITALIC; p++; continue; }
        }
        /* MediaWiki [[Page|label]] or [[Page]] */
        if (!strncmp(p, "[[", 2)) {
            const char *end = strstr(p + 2, "]]");
            if (end && end > p + 2 && (size_t)(end - p) < 160) {
                const char *bar = memchr(p + 2, '|', (size_t)(end - (p + 2)));
                const char *lp = bar ? bar + 1 : p + 2;
                while (lp < end && o + 1 < max_out) { out[o] = *lp++; st[o] = (uint8_t)(cur | WS_LINK); o++; }
                p = end + 2;
                continue;
            }
        }
        /* Markdown link [label](url) */
        if (*p == '[') {
            const char *rb = strchr(p + 1, ']');
            if (rb && rb[1] == '(') {
                const char *rp = strchr(rb + 2, ')');
                if (rp && (size_t)(rp - p) < 280) {
                    const char *lp = p + 1;
                    while (lp < rb && o + 1 < max_out) { out[o] = *lp++; st[o] = (uint8_t)(cur | WS_LINK); o++; }
                    p = rp + 1;
                    continue;
                }
            }
            /* Wikipedia citation marker [1], [2], [citation needed] */
            if (rb && rb > p + 1 && (size_t)(rb - p) <= 4) {
                int alldig = 1;
                for (const char *q = p + 1; q < rb; q++) if (*q < '0' || *q > '9') alldig = 0;
                if (alldig) {
                    while (p <= rb && o + 1 < max_out) { out[o] = *p++; st[o] = (uint8_t)(cur | WS_DIM); o++; }
                    continue;
                }
            }
            /* BBCode tags */
            if (web_match_ci(p, "[b]"))      { cur |= WS_BOLD;   p += 3; continue; }
            if (web_match_ci(p, "[/b]"))     { cur &= (uint8_t)~WS_BOLD;   p += 4; continue; }
            if (web_match_ci(p, "[i]"))      { cur |= WS_ITALIC; p += 3; continue; }
            if (web_match_ci(p, "[/i]"))     { cur &= (uint8_t)~WS_ITALIC; p += 4; continue; }
            if (web_match_ci(p, "[u]"))      { cur |= WS_UNDER;  p += 3; continue; }
            if (web_match_ci(p, "[/u]"))     { cur &= (uint8_t)~WS_UNDER;  p += 4; continue; }
            if (web_match_ci(p, "[s]"))      { cur |= WS_STRIKE; p += 3; continue; }
            if (web_match_ci(p, "[/s]"))     { cur &= (uint8_t)~WS_STRIKE; p += 4; continue; }
            if (web_match_ci(p, "[code]"))   { cur |= WS_CODE;   p += 6; continue; }
            if (web_match_ci(p, "[/code]"))  { cur &= (uint8_t)~WS_CODE;   p += 7; continue; }
            if (web_match_ci(p, "[/url]"))   { cur &= (uint8_t)~WS_LINK;   p += 6; continue; }
            if (web_match_ci(p, "[url="))    {
                const char *gt = strchr(p, ']');
                if (gt && (size_t)(gt - p) < 220) { cur |= WS_LINK; p = gt + 1; continue; }
            }
        }
        /* HTML-lite inline tags */
        if (*p == '<') {
            if (web_match_ci(p, "<b>"))           { cur |= WS_BOLD;   p += 3; continue; }
            if (web_match_ci(p, "</b>"))          { cur &= (uint8_t)~WS_BOLD;   p += 4; continue; }
            if (web_match_ci(p, "<strong>"))      { cur |= WS_BOLD;   p += 8; continue; }
            if (web_match_ci(p, "</strong>"))     { cur &= (uint8_t)~WS_BOLD;   p += 9; continue; }
            if (web_match_ci(p, "<i>"))           { cur |= WS_ITALIC; p += 3; continue; }
            if (web_match_ci(p, "</i>"))          { cur &= (uint8_t)~WS_ITALIC; p += 4; continue; }
            if (web_match_ci(p, "<em>"))          { cur |= WS_ITALIC; p += 4; continue; }
            if (web_match_ci(p, "</em>"))         { cur &= (uint8_t)~WS_ITALIC; p += 5; continue; }
            if (web_match_ci(p, "<u>"))           { cur |= WS_UNDER;  p += 3; continue; }
            if (web_match_ci(p, "</u>"))          { cur &= (uint8_t)~WS_UNDER;  p += 4; continue; }
            if (web_match_ci(p, "<ins>"))         { cur |= WS_UNDER;  p += 5; continue; }
            if (web_match_ci(p, "</ins>"))        { cur &= (uint8_t)~WS_UNDER;  p += 6; continue; }
            if (web_match_ci(p, "<s>"))           { cur |= WS_STRIKE; p += 3; continue; }
            if (web_match_ci(p, "</s>"))          { cur &= (uint8_t)~WS_STRIKE; p += 4; continue; }
            if (web_match_ci(p, "<del>"))         { cur |= WS_STRIKE; p += 5; continue; }
            if (web_match_ci(p, "</del>"))        { cur &= (uint8_t)~WS_STRIKE; p += 6; continue; }
            if (web_match_ci(p, "<strike>"))      { cur |= WS_STRIKE; p += 8; continue; }
            if (web_match_ci(p, "</strike>"))     { cur &= (uint8_t)~WS_STRIKE; p += 9; continue; }
            if (web_match_ci(p, "<code>"))        { cur |= WS_CODE;   p += 6; continue; }
            if (web_match_ci(p, "</code>"))       { cur &= (uint8_t)~WS_CODE;   p += 7; continue; }
            if (web_match_ci(p, "<sup>"))         { cur |= WS_DIM;    p += 5; continue; }
            if (web_match_ci(p, "</sup>"))        { cur &= (uint8_t)~WS_DIM;    p += 6; continue; }
            if (web_match_ci(p, "</a>"))          { cur &= (uint8_t)~WS_LINK;   p += 4; continue; }
            if (web_match_ci(p, "<a "))           {
                const char *gt = strchr(p, '>');
                if (gt && (size_t)(gt - p) < 260) { cur |= WS_LINK; p = gt + 1; continue; }
            }
        }
        out[o] = *p++;
        st[o] = cur;
        o++;
    }
    out[o] = '\0';
}

/* Rich text renderer: faux-bold double-stamp, true shear italics, underline, strike, inline code pill, link tint */
static void draw_text_rich(int x, int y, const char *s, const uint8_t *styles, int sidx, Color base, Color muted, Color acc, Color code_bg, uint8_t alpha) {
    if (!g_font_ok || !s || alpha == 0) return;
    int baseline = y + g_ascent[sidx];
    int cx = x;
    int lh = (int)FONT_PX[sidx];
    for (int k = 0; s[k]; k++) {
        unsigned char ch = (unsigned char)s[k];
        if (ch < 32 || ch >= 128) continue;
        const CachedGlyph *cg = &g_glyphs[sidx][ch - 32];
        uint8_t st = styles ? styles[k] : 0;
        Color col = (st & WS_LINK) ? acc : ((st & WS_STRIKE) || (st & WS_DIM) ? muted : ((st & WS_CODE) ? acc : base));
        int adv = cg->adv + ((st & WS_BOLD) ? 1 : 0);
        if (st & WS_CODE) fill_rect(cx - 1, y - 1, adv + 2, lh + 4, code_bg, 255);
        if (cg->bmp) {
            int italic = (st & WS_ITALIC) != 0;
            int bold = (st & WS_BOLD) != 0;
            for (int j = 0; j < cg->h; j++) {
                int py = baseline + cg->yoff + j;
                int shear = italic ? ((baseline - py) * 2) / 9 : 0;
                const uint8_t *row = cg->bmp + j * cg->w;
                for (int i = 0; i < cg->w; i++) {
                    uint8_t v = (uint8_t)((row[i] * alpha) >> 8);
                    if (!v) continue;
                    int px = cx + cg->xoff + i + shear;
                    put_px(px, py, col, v);
                    if (bold) put_px(px + 1, py, col, v);
                }
            }
        }
        if ((st & WS_UNDER) || (st & WS_LINK)) fill_rect(cx, baseline + 2, adv, 1, col, 220);
        if (st & WS_STRIKE) fill_rect(cx, baseline - (lh / 3), adv, 1, col, 230);
        cx += adv;
    }
}

static void web_push_px_wrapped(uint8_t kind, const char *src, const char *target, int sidx, int max_px, int *cur_y, int line_h) {
    if (!src || !*src) {
        if (g_web_line_count < MAX_WEB_LINES) {
            WebLine *wl = &g_web_lines[g_web_line_count++];
            wl->kind = 6; wl->text[0] = '\0'; wl->target[0] = '\0';
            memset(wl->style, 0, sizeof wl->style);
            wl->y = (int16_t)(*cur_y); wl->h = (int16_t)(line_h / 2); wl->img_idx = -1;
            *cur_y += wl->h;
        }
        return;
    }
    char plain[760];
    uint8_t pstyle[760];
    memset(pstyle, 0, sizeof pstyle);
    if (kind == 11) { /* code block: preserve verbatim */
        snprintf(plain, sizeof plain, "%s", src);
    } else {
        web_parse_inline(src, plain, pstyle, sizeof plain);
    }
    if (max_px < 120) max_px = 120;
    size_t len = strlen(plain), pos = 0;
    while (pos < len && g_web_line_count < MAX_WEB_LINES) {
        while (pos < len && plain[pos] == ' ') pos++;
        if (pos >= len) break;
        char buf[140];
        size_t take = 0, last_sp = 0;
        int wpx = 0;
        while (pos + take < len && take < sizeof(buf) - 2) {
            unsigned char ch = (unsigned char)plain[pos + take];
            buf[take] = plain[pos + take];
            buf[take + 1] = '\0';
            if (ch == ' ') last_sp = take;
            int cw = (ch >= 32 && ch < 128 && g_font_ok) ? g_glyphs[sidx][ch - 32].adv : 0;
            if (pstyle[pos + take] & WS_BOLD) cw += 1;
            wpx += cw;
            if (wpx > max_px && take > 4) {
                if (last_sp > 0) take = last_sp;
                break;
            }
            take++;
        }
        buf[take] = '\0';
        WebLine *wl = &g_web_lines[g_web_line_count++];
        wl->kind = kind;
        snprintf(wl->text, sizeof wl->text, "%s", buf);
        memset(wl->style, 0, sizeof wl->style);
        size_t cp = strlen(wl->text);
        if (cp > sizeof wl->style) cp = sizeof wl->style;
        memcpy(wl->style, pstyle + pos, cp);
        snprintf(wl->target, sizeof wl->target, "%s", target ? target : "");
        wl->y = (int16_t)(*cur_y);
        wl->h = (int16_t)line_h;
        wl->img_idx = -1;
        *cur_y += line_h;
        pos += take;
    }
}

static void web_relayout(void) {
    int col_x = 0, col_w = 0;
    web_col_metrics(&col_x, &col_w);
    (void)col_x;
    int body_sidx = g_web_reader_size; /* 0=16px, 1=19px, 2=22px */
    int sp_extra = (g_web_reader_spacing == 0) ? 2 : (g_web_reader_spacing == 1 ? 6 : 12);
    int body_lh = (int)FONT_PX[body_sidx] + sp_extra;
    int h1_lh = (int)FONT_PX[3] + 10;
    int h2_lh = (int)FONT_PX[2] + 8;
    int h3_lh = (int)FONT_PX[1] + 6;
    int cur_y = 14;
    g_web_line_count = 0;

    for (int i = 0; i < g_web_raw_count && g_web_line_count < MAX_WEB_LINES; i++) {
        WebRawBlock *rb = &g_web_raw[i];
        switch (rb->kind) {
            case 6: /* blank */
                cur_y += (g_web_reader_spacing == 0) ? 6 : (g_web_reader_spacing == 1 ? 10 : 14);
                break;
            case 10: { /* horizontal rule */
                WebLine *wl = &g_web_lines[g_web_line_count++];
                wl->kind = 10; wl->text[0] = '\0'; wl->target[0] = '\0';
                cur_y += 6;
                wl->y = (int16_t)cur_y; wl->h = 10; wl->img_idx = -1;
                cur_y += 14;
                break;
            }
            case 1: /* H1 */
                cur_y += 4;
                web_push_px_wrapped(1, rb->raw, "", 3, col_w - 4, &cur_y, h1_lh);
                cur_y += 6;
                break;
            case 2: /* H2 */
                cur_y += 10;
                web_push_px_wrapped(2, rb->raw, "", 2, col_w - 16, &cur_y, h2_lh);
                cur_y += 6;
                break;
            case 7: /* H3 */
                cur_y += 8;
                web_push_px_wrapped(7, rb->raw, "", 1, col_w - 8, &cur_y, h3_lh);
                cur_y += 3;
                break;
            case 3: /* bullet */
                web_push_px_wrapped(3, rb->raw, "", body_sidx, col_w - 22, &cur_y, body_lh);
                cur_y += 2;
                break;
            case 4: /* quote/callout */
                cur_y += 4;
                web_push_px_wrapped(4, rb->raw, "", body_sidx, col_w - 28, &cur_y, body_lh + 2);
                cur_y += 6;
                break;
            case 11: /* fenced code block */
                web_push_px_wrapped(11, rb->raw, "", 0, col_w - 24, &cur_y, 20);
                break;
            case 5: /* link pill */
                cur_y += 4;
                web_push_px_wrapped(5, rb->raw, rb->target, 0, col_w - 92, &cur_y, 28);
                cur_y += 6;
                break;
            case 9: { /* infobox KV row */
                WebLine *wl = &g_web_lines[g_web_line_count++];
                wl->kind = 9;
                snprintf(wl->target, sizeof wl->target, "%s", rb->target);
                snprintf(wl->text, sizeof wl->text, "%s", rb->raw);
                wl->y = (int16_t)cur_y;
                wl->h = 28;
                wl->img_idx = -1;
                cur_y += 29;
                break;
            }
            case 8: { /* image + caption */
                if (!g_web_reader_images) break;
                int img_i = web_load_image(rb->target);
                if (img_i < 0) break;
                WebImg *im = &g_web_imgs[img_i];
                int max_iw = col_w - 12;
                int max_ih = 248;
                int dw = im->w, dh = im->h;
                if (dw > max_iw) { dh = (dh * max_iw) / dw; dw = max_iw; }
                if (dh > max_ih) { dw = (dw * max_ih) / dh; dh = max_ih; }
                if (dw < 40) dw = 40;
                if (dh < 24) dh = 24;
                int cap_h = rb->raw[0] ? 24 : 0;
                cur_y += 6;
                WebLine *wl = &g_web_lines[g_web_line_count++];
                wl->kind = 8;
                snprintf(wl->text, sizeof wl->text, "%s", rb->raw);
                snprintf(wl->target, sizeof wl->target, "%s", rb->target);
                wl->y = (int16_t)cur_y;
                wl->h = (int16_t)(dh + cap_h + 10);
                wl->img_idx = (int16_t)img_i;
                cur_y += wl->h + 8;
                break;
            }
            default: /* body */
                web_push_px_wrapped(0, rb->raw, "", body_sidx, col_w - 4, &cur_y, body_lh);
                break;
        }
    }
    g_web_total_h = cur_y + 28;
    int view_h = g_web_reader_full ? (SCR_H - 12) : (SCR_H - 52 - 36);
    int max_sy = g_web_total_h > view_h ? (g_web_total_h - view_h) : 0;
    if (g_web_scroll_y > max_sy) g_web_scroll_y = max_sy;
    if (g_web_scroll_y < 0) g_web_scroll_y = 0;
}

static void web_open_page(const char *path, int push_hist) {
    FILE *f = fopen(path, "r");
    if (!f) { show_toast("Could not open page"); return; }
    if (push_hist && g_web_hist_idx < 8) snprintf(g_web_hist[g_web_hist_idx++], 256, "%s", path);
    web_free_images();
    snprintf(g_web_cur_path, sizeof g_web_cur_path, "%s", path);
    snprintf(g_web_cur_dir, sizeof g_web_cur_dir, "%s", path);
    char *sl = strrchr(g_web_cur_dir, '/');
    if (sl) *sl = '\0'; else strcpy(g_web_cur_dir, "/sdcard/nzeus/games/web");
    g_web_raw_count = 0;
    g_web_scroll_y = 0;
    g_web_menu_open = 0;
    snprintf(g_web_cur_title, sizeof g_web_cur_title, "%s", sl ? sl + 1 : path);
    g_web_cur_site[0] = '\0';
    g_web_cur_url[0] = '\0';
    g_web_cur_readtime[0] = '\0';

    int in_header = 1, in_code = 0;
    const char *ext = strrchr(path, '.');
    if (ext && strcasecmp(ext, ".arcweb")) in_header = 0;
    char ln[1024];
    while (fgets(ln, sizeof ln, f) && g_web_raw_count < MAX_WEB_RAW) {
        char *nl = strpbrk(ln, "\r\n"); if (nl) *nl = '\0';
        if (in_header) {
            if (!strcmp(ln, "---")) { in_header = 0; continue; }
            if (!strncmp(ln, "TITLE:", 6)) {
                const char *v = ln + 6; while (*v == ' ') v++;
                snprintf(g_web_cur_title, sizeof g_web_cur_title, "%s", v);
            } else if (!strncmp(ln, "SITE:", 5)) {
                const char *v = ln + 5; while (*v == ' ') v++;
                snprintf(g_web_cur_site, sizeof g_web_cur_site, "%s", v);
            } else if (!strncmp(ln, "URL:", 4)) {
                const char *v = ln + 4; while (*v == ' ') v++;
                snprintf(g_web_cur_url, sizeof g_web_cur_url, "%s", v);
            } else if (!strncmp(ln, "READTIME:", 9)) {
                const char *v = ln + 9; while (*v == ' ') v++;
                snprintf(g_web_cur_readtime, sizeof g_web_cur_readtime, "%s", v);
            }
            continue;
        }
        /* Fenced code blocks: ``` or [code]...[/code] */
        if (!strncmp(ln, "```", 3)) { in_code = !in_code; continue; }
        if (in_code) {
            WebRawBlock *rb = &g_web_raw[g_web_raw_count++];
            rb->kind = 11; rb->target[0] = '\0';
            snprintf(rb->raw, sizeof rb->raw, "%s", ln);
            continue;
        }
        WebRawBlock *rb = &g_web_raw[g_web_raw_count++];
        rb->target[0] = '\0';
        if (!ln[0]) { rb->kind = 6; rb->raw[0] = '\0'; }
        else if (!strcmp(ln, "---") || !strcmp(ln, "----") || !strcmp(ln, "***") || !strcmp(ln, "___")) { rb->kind = 10; rb->raw[0] = '\0'; }
        else if (!strncmp(ln, "@IMG|", 5)) {
            rb->kind = 8;
            char *sep = strchr(ln + 5, '|');
            if (sep) {
                size_t tl = (size_t)(sep - (ln + 5));
                if (tl >= sizeof rb->target) tl = sizeof rb->target - 1;
                memcpy(rb->target, ln + 5, tl); rb->target[tl] = '\0';
                snprintf(rb->raw, sizeof rb->raw, "%s", sep + 1);
            } else {
                snprintf(rb->target, sizeof rb->target, "%s", ln + 5);
                rb->raw[0] = '\0';
            }
        } else if (!strncmp(ln, "@KV|", 4)) {
            rb->kind = 9;
            char *sep = strchr(ln + 4, '|');
            if (sep) {
                size_t tl = (size_t)(sep - (ln + 4));
                if (tl >= sizeof rb->target) tl = sizeof rb->target - 1;
                memcpy(rb->target, ln + 4, tl); rb->target[tl] = '\0';
                snprintf(rb->raw, sizeof rb->raw, "%s", sep + 1);
            } else {
                snprintf(rb->target, sizeof rb->target, "%s", ln + 4);
                rb->raw[0] = '\0';
            }
        } else if (!strncmp(ln, "@LINK|", 6)) {
            rb->kind = 5;
            char *sep = strchr(ln + 6, '|');
            if (sep) {
                size_t tl = (size_t)(sep - (ln + 6));
                if (tl >= sizeof rb->target) tl = sizeof rb->target - 1;
                memcpy(rb->target, ln + 6, tl); rb->target[tl] = '\0';
                snprintf(rb->raw, sizeof rb->raw, "%s", sep + 1);
            } else snprintf(rb->raw, sizeof rb->raw, "%s", ln + 6);
        } else if (ln[0] == '=') {
            /* MediaWiki / Wikipedia headings: = H1 =, == H2 ==, === H3 ===, ==== H4 ====, ===== H5 ===== */
            int lvl = 0;
            while (ln[lvl] == '=') lvl++;
            size_t tlen = strlen(ln);
            while (tlen > (size_t)lvl && (ln[tlen - 1] == ' ' || ln[tlen - 1] == '=')) tlen--;
            const char *hs = ln + lvl;
            while (*hs == ' ') hs++;
            if (lvl >= 1 && lvl <= 6 && hs < ln + tlen) {
                char hbuf[256];
                size_t hl = (size_t)((ln + tlen) - hs);
                if (hl >= sizeof hbuf) hl = sizeof hbuf - 1;
                memcpy(hbuf, hs, hl); hbuf[hl] = '\0';
                rb->kind = (lvl == 1) ? 1 : (lvl == 2 ? 2 : 7);
                snprintf(rb->raw, sizeof rb->raw, "%s", hbuf);
            } else { rb->kind = 0; snprintf(rb->raw, sizeof rb->raw, "%s", ln); }
        } else if (ln[0] == '#') {
            /* Markdown / GFM headings: # .. ###### (also strip stray inner MediaWiki =...= markers) */
            int lvl = 0;
            while (ln[lvl] == '#') lvl++;
            if (lvl >= 1 && lvl <= 6 && ln[lvl] == ' ') {
                const char *hs = ln + lvl + 1;
                size_t hl = strlen(hs);
                while (*hs == ' ' || *hs == '=') { hs++; if (hl) hl--; }
                while (hl > 0 && (hs[hl - 1] == ' ' || hs[hl - 1] == '=')) hl--;
                rb->kind = (lvl == 1) ? 1 : (lvl == 2 ? 2 : 7);
                if (hl >= sizeof rb->raw) hl = sizeof rb->raw - 1;
                memcpy(rb->raw, hs, hl); rb->raw[hl] = '\0';
            } else { rb->kind = 0; snprintf(rb->raw, sizeof rb->raw, "%s", ln); }
        } else if (!strncmp(ln, "** ", 3) || !strncmp(ln, "* ", 2) || !strncmp(ln, "- ", 2) || !strncmp(ln, "+ ", 2)) {
            const char *bp = strchr(ln, ' ');
            rb->kind = 3; snprintf(rb->raw, sizeof rb->raw, "%s", bp ? bp + 1 : ln);
        } else if (!strncmp(ln, "> ", 2) || !strncmp(ln, ": ", 2)) {
            rb->kind = 4; snprintf(rb->raw, sizeof rb->raw, "%s", ln + 2);
        } else if (web_match_ci(ln, "[h1]")) {
            rb->kind = 1; snprintf(rb->raw, sizeof rb->raw, "%s", ln + 4);
            char *cl = strstr(rb->raw, "[/h1]"); if (cl) *cl = '\0';
            cl = strstr(rb->raw, "[/H1]"); if (cl) *cl = '\0';
        } else if (web_match_ci(ln, "[h2]")) {
            rb->kind = 2; snprintf(rb->raw, sizeof rb->raw, "%s", ln + 4);
            char *cl = strstr(rb->raw, "[/h2]"); if (cl) *cl = '\0';
            cl = strstr(rb->raw, "[/H2]"); if (cl) *cl = '\0';
        } else if (web_match_ci(ln, "[h3]")) {
            rb->kind = 7; snprintf(rb->raw, sizeof rb->raw, "%s", ln + 4);
            char *cl = strstr(rb->raw, "[/h3]"); if (cl) *cl = '\0';
            cl = strstr(rb->raw, "[/H3]"); if (cl) *cl = '\0';
        } else if (web_match_ci(ln, "[quote]")) {
            rb->kind = 4; snprintf(rb->raw, sizeof rb->raw, "%s", ln + 7);
            char *cl = strstr(rb->raw, "[/quote]"); if (cl) *cl = '\0';
        } else { rb->kind = 0; snprintf(rb->raw, sizeof rb->raw, "%s", ln); }
    }
    fclose(f);
    web_relayout();
    g_web_mode = 1;
}

/* ---------- Offline Cinema / ArcadiaFlix (Netflix Mobile iOS-inspired UI) ---------- */
static void cin_free_cache(void) {
    for (int i = 0; i < g_cin_poster_n; i++) {
        if (g_cin_posters[i].rgb) { stbi_image_free(g_cin_posters[i].rgb); g_cin_posters[i].rgb = NULL; }
        g_cin_posters[i].item_idx = -1;
    }
    g_cin_poster_n = 0;
    if (g_cin_hero_rgb) { stbi_image_free(g_cin_hero_rgb); g_cin_hero_rgb = NULL; }
    g_cin_hero_item = -1;
    g_cin_hero_w = g_cin_hero_h = 0;
}

static int cin_trim_val(char *s) {
    size_t l = strlen(s);
    while (l > 0 && (s[l - 1] == '\r' || s[l - 1] == '\n' || s[l - 1] == ' ' || s[l - 1] == '\t')) s[--l] = '\0';
    return (int)l;
}

static int cin_ep_cmp(const void *a, const void *b) {
    const CinEp *ea = (const CinEp *)a, *eb = (const CinEp *)b;
    if (ea->season != eb->season) return ea->season - eb->season;
    if (ea->episode != eb->episode) return ea->episode - eb->episode;
    return strcasecmp(ea->path, eb->path);
}

static void cin_rebuild_filter(void) {
    g_cin_view_count = 0;
    for (int i = 0; i < g_cin_count; i++) {
        if (g_cin_filter == 1 && !g_cin_items[i].is_show) continue;
        if (g_cin_filter == 2 && g_cin_items[i].is_show) continue;
        g_cin_view_idx[g_cin_view_count++] = i;
    }
    if (g_cin_sel >= g_cin_view_count) g_cin_sel = g_cin_view_count > 0 ? g_cin_view_count - 1 : 0;
    if (g_cin_sel < g_cin_scroll) g_cin_scroll = g_cin_sel;
}

static void cin_load_meta(const char *dir, CinItem *it) {
    char mp[384];
    snprintf(mp, sizeof mp, "%s/meta.ini", dir);
    FILE *f = fopen(mp, "r");
    if (!f) return;
    char ln[512];
    while (fgets(ln, sizeof ln, f)) {
        cin_trim_val(ln);
        char *eq = strchr(ln, '=');
        if (!eq) continue;
        *eq++ = '\0';
        if (!strcmp(ln, "title")) snprintf(it->title, sizeof it->title, "%s", eq);
        else if (!strcmp(ln, "year")) snprintf(it->year, sizeof it->year, "%s", eq);
        else if (!strcmp(ln, "rating")) snprintf(it->rating, sizeof it->rating, "%s", eq);
        else if (!strcmp(ln, "genres")) snprintf(it->genres, sizeof it->genres, "%s", eq);
        else if (!strcmp(ln, "cast")) snprintf(it->cast, sizeof it->cast, "%s", eq);
        else if (!strcmp(ln, "overview")) snprintf(it->overview, sizeof it->overview, "%s", eq);
        else if (!strcmp(ln, "imdb")) snprintf(it->imdb, sizeof it->imdb, "%s", eq);
    }
    fclose(f);
}

static int cin_load_poster(int item_idx) {
    if (item_idx < 0 || item_idx >= g_cin_count) return -1;
    for (int i = 0; i < g_cin_poster_n; i++) {
        if (g_cin_posters[i].item_idx == item_idx) return i;
    }
    char pp[384];
    snprintf(pp, sizeof pp, "%s/poster.jpg", g_cin_items[item_idx].dir);
    int w = 0, h = 0, ch = 0;
    unsigned char *rgb = stbi_load(pp, &w, &h, &ch, 3);
    if (!rgb || w <= 0 || h <= 0) {
        if (rgb) stbi_image_free(rgb);
        return -1;
    }
    int slot;
    if (g_cin_poster_n < CIN_POSTER_CACHE) slot = g_cin_poster_n++;
    else { slot = item_idx % CIN_POSTER_CACHE; if (g_cin_posters[slot].rgb) stbi_image_free(g_cin_posters[slot].rgb); }
    g_cin_posters[slot].item_idx = item_idx;
    g_cin_posters[slot].rgb = rgb;
    g_cin_posters[slot].w = w;
    g_cin_posters[slot].h = h;
    return slot;
}

static void cin_ensure_hero(int item_idx) {
    if (item_idx == g_cin_hero_item) return;
    if (g_cin_hero_rgb) { stbi_image_free(g_cin_hero_rgb); g_cin_hero_rgb = NULL; }
    g_cin_hero_w = g_cin_hero_h = 0;
    g_cin_hero_item = item_idx;
    if (item_idx < 0 || item_idx >= g_cin_count) return;
    char bp[384];
    snprintf(bp, sizeof bp, "%s/backdrop.jpg", g_cin_items[item_idx].dir);
    int w = 0, h = 0, ch = 0;
    unsigned char *rgb = stbi_load(bp, &w, &h, &ch, 3);
    if (!rgb) {
        snprintf(bp, sizeof bp, "%s/poster.jpg", g_cin_items[item_idx].dir);
        rgb = stbi_load(bp, &w, &h, &ch, 3);
    }
    if (rgb && w > 0 && h > 0) { g_cin_hero_rgb = rgb; g_cin_hero_w = w; g_cin_hero_h = h; }
    else if (rgb) stbi_image_free(rgb);
}

static void cin_scan_library(void) {
    cin_free_cache();
    g_cin_count = 0;
    const char *sub[2] = { "shows", "movies" };
    for (int t = 0; t < 2; t++) {
        char root[320];
        snprintf(root, sizeof root, "%s/%s", CINEMA_ROOT, sub[t]);
        DIR *dp = opendir(root);
        if (!dp) continue;
        struct dirent *de;
        while ((de = readdir(dp)) && g_cin_count < MAX_CIN_ITEMS) {
            if (de->d_name[0] == '.') continue;
            char dir[320];
            snprintf(dir, sizeof dir, "%s/%s", root, de->d_name);
            struct stat st;
            if (stat(dir, &st) != 0 || !S_ISDIR(st.st_mode)) continue;
            CinItem *it = &g_cin_items[g_cin_count];
            memset(it, 0, sizeof *it);
            it->is_show = (t == 0);
            it->poster_idx = -1;
            snprintf(it->dir, sizeof it->dir, "%s", dir);
            snprintf(it->title, sizeof it->title, "%s", de->d_name);
            cin_load_meta(dir, it);

            DIR *id = opendir(dir);
            if (!id) continue;
            struct dirent *fe;
            int found_video = 0;
            while ((fe = readdir(id))) {
                const char *ext = strrchr(fe->d_name, '.');
                if (!ext || (strcasecmp(ext, ".mp4") && strcasecmp(ext, ".mkv") && strcasecmp(ext, ".avi"))) continue;
                found_video = 1;
                if (it->is_show) {
                    it->ep_count++;
                    int s = 1, e = 1;
                    if (sscanf(fe->d_name, "S%dE%d", &s, &e) == 2 || sscanf(fe->d_name, "s%de%d", &s, &e) == 2) {
                        int seen = 0;
                        for (int k = 0; k < it->season_count; k++) if (it->seasons[k] == s) seen = 1;
                        if (!seen && it->season_count < 12) it->seasons[it->season_count++] = s;
                    }
                } else {
                    snprintf(it->movie_path, sizeof it->movie_path, "%s/%s", dir, fe->d_name);
                }
            }
            closedir(id);
            if (found_video) g_cin_count++;
        }
        closedir(dp);
    }
    g_cin_sel = 0; g_cin_scroll = 0; g_cin_mode = 0;
    cin_rebuild_filter();
}

static void cin_filter_eps_season(int item_idx) {
    g_cin_ep_view_count = 0;
    int target_s = 1;
    CinItem *it = &g_cin_items[item_idx];
    if (it->season_count > 0 && g_cin_season_sel < it->season_count) target_s = it->seasons[g_cin_season_sel];
    for (int i = 0; i < g_cin_ep_count; i++) {
        if (it->season_count == 0 || g_cin_eps[i].season == target_s)
            g_cin_ep_view[g_cin_ep_view_count++] = i;
    }
    g_cin_ep_sel = 0; g_cin_ep_scroll = 0;
}

static void cin_open_detail(int item_idx) {
    CinItem *it = &g_cin_items[item_idx];
    g_cin_ep_count = 0;
    g_cin_season_sel = 0;
    if (it->is_show) {
        DIR *dp = opendir(it->dir);
        if (dp) {
            struct dirent *de;
            while ((de = readdir(dp)) && g_cin_ep_count < MAX_CIN_EPS) {
                const char *ext = strrchr(de->d_name, '.');
                if (!ext || (strcasecmp(ext, ".mp4") && strcasecmp(ext, ".mkv") && strcasecmp(ext, ".avi"))) continue;
                CinEp *ep = &g_cin_eps[g_cin_ep_count++];
                memset(ep, 0, sizeof *ep);
                ep->season = 1; ep->episode = g_cin_ep_count;
                sscanf(de->d_name, "S%dE%d", &ep->season, &ep->episode);
                sscanf(de->d_name, "s%de%d", &ep->season, &ep->episode);
                snprintf(ep->path, sizeof ep->path, "%s/%s", it->dir, de->d_name);
                snprintf(ep->title, sizeof ep->title, "%s", de->d_name);
                char *ed = strrchr(ep->title, '.'); if (ed) *ed = '\0';
                char ip[384];
                snprintf(ip, sizeof ip, "%s", ep->path);
                char *id = strrchr(ip, '.');
                if (id) strcpy(id, ".ini");
                FILE *f = fopen(ip, "r");
                if (f) {
                    char ln[320];
                    while (fgets(ln, sizeof ln, f)) {
                        cin_trim_val(ln);
                        char *eq = strchr(ln, '='); if (!eq) continue; *eq++ = '\0';
                        if (!strcmp(ln, "season")) ep->season = atoi(eq);
                        else if (!strcmp(ln, "episode")) ep->episode = atoi(eq);
                        else if (!strcmp(ln, "title")) snprintf(ep->title, sizeof ep->title, "%s", eq);
                        else if (!strcmp(ln, "overview")) snprintf(ep->overview, sizeof ep->overview, "%s", eq);
                        else if (!strcmp(ln, "duration")) snprintf(ep->duration, sizeof ep->duration, "%s", eq);
                    }
                    fclose(f);
                }
            }
            closedir(dp);
        }
        qsort(g_cin_eps, (size_t)g_cin_ep_count, sizeof(CinEp), cin_ep_cmp);
    }
    cin_filter_eps_season(item_idx);
    cin_ensure_hero(item_idx);
    g_cin_mode = 1;
}

static void fade_to_black(int steps);
static void cin_play_file(const char *path) {
    if (!path || !*path) return;
    fade_to_black(6);
    if (!play_video_file(path)) { show_toast("Install mpv, ffplay, or mplayer"); }
    g_need_full_redraw = 1;
}

static void draw_cin_wrapped(int x, int y, int max_w, int max_lines, const char *txt, Color col) {
    char buf[360];
    snprintf(buf, sizeof buf, "%s", txt ? txt : "");
    char *p = buf;
    int line = 0;
    while (*p && line < max_lines) {
        char cur[128] = "";
        int clen = 0;
        while (*p) {
            while (*p == ' ') p++;
            if (!*p) break;
            char *sp = strchr(p, ' ');
            int wlen = sp ? (int)(sp - p) : (int)strlen(p);
            if (wlen > 90) wlen = 90;
            char test[140];
            if (clen == 0) { memcpy(test, p, (size_t)wlen); test[wlen] = '\0'; }
            else { snprintf(test, sizeof test, "%s %.*s", cur, wlen, p); }
            if (clen > 0 && text_width_sz(test, 0) > max_w) break;
            snprintf(cur, sizeof cur, "%s", test);
            clen = (int)strlen(cur);
            p += wlen;
            if (!sp) break;
        }
        draw_text_sz(x, y + line * 17, cur, 0, col, 255);
        line++;
    }
}

/* Aspect-ratio cover-crop blit (never stretches 16:9 backdrops into shorter hero banners!) */
static void cin_blit_rgb_cover(int x, int y, int w, int h, const uint8_t *rgb, int sw, int sh) {
    if (!rgb || sw <= 0 || sh <= 0 || w <= 0 || h <= 0) return;
    double sr = (double)sw / (double)sh;
    double dr = (double)w / (double)h;
    int crop_x = 0, crop_y = 0, crop_w = sw, crop_h = sh;
    if (sr > dr) {
        crop_w = (int)(sh * dr);
        if (crop_w < 1) crop_w = 1;
        crop_x = (sw - crop_w) / 2;
    } else if (sr < dr) {
        crop_h = (int)(sw / dr);
        if (crop_h < 1) crop_h = 1;
        /* Bias slightly toward top (25%) so faces/heads stay framed cleanly */
        crop_y = (sh - crop_h) / 4;
    }
    for (int dy = 0; dy < h; dy++) {
        int sy = crop_y + (dy * crop_h) / h;
        if (sy < 0) sy = 0;
        if (sy >= sh) sy = sh - 1;
        const uint8_t *row = rgb + (size_t)sy * (size_t)sw * 3;
        for (int dx = 0; dx < w; dx++) {
            int sx = crop_x + (dx * crop_w) / w;
            if (sx < 0) sx = 0;
            if (sx >= sw) sx = sw - 1;
            const uint8_t *p = row + (size_t)sx * 3;
            put_px(x + dx, y + dy, (Color){ p[0], p[1], p[2] }, 255);
        }
    }
}

static void render_cinema(const Theme *th) {
    (void)th;
    Color bg = {13, 13, 16};
    Color card = {24, 24, 30};
    Color nred = {229, 9, 20};
    Color white = {255, 255, 255};
    Color muted = {168, 168, 180};
    Color green = {70, 211, 105};
    fill_screen(bg);

    if (g_cin_view_count == 0) {
        fill_rrect(22, 16, 28, 28, 6, nred, 255);
        draw_text_centered_sz(36, 19, "A", 2, white, 255, 24);
        draw_text_sz(60, 19, "ArcadiaFlix", 2, white, 255);
        const char *tabs[3] = { "All", "TV Shows", "Movies" };
        int tx = 410;
        for (int t = 0; t < 3; t++) {
            int pw = text_width_sz(tabs[t], 0) + 22;
            fill_rrect(tx, 17, pw, 26, 13, t == g_cin_filter ? white : (Color){38, 38, 46}, 255);
            draw_text_centered_sz(tx + pw / 2, 22, tabs[t], 0, t == g_cin_filter ? bg : muted, 255, pw - 8);
            tx += pw + 8;
        }
        fill_rrect(80, 140, 480, 200, 16, card, 255);
        stroke_rrect(80, 140, 480, 200, 16, 2, (Color){44, 44, 52}, 255);
        draw_text_centered_sz(SCR_W / 2, 184, "Your Offline Library is Empty", 2, white, 255, 440);
        draw_text_centered_sz(SCR_W / 2, 228, "Open Project Arcadia Manager > CINEMA tab", 0, muted, 255, 440);
        draw_text_centered_sz(SCR_W / 2, 252, "Paste any video link to download, compress", 0, muted, 255, 440);
        draw_text_centered_sz(SCR_W / 2, 276, "with IMDb cover art, and sync here.", 0, muted, 255, 440);
        fill_rrect(0, SCR_H - 32, SCR_W, 32, 0, (Color){18, 18, 22}, 255);
        draw_text_sz(24, SCR_H - 24, "L1/R1 Filter   B Back Home", 0, muted, 255);
        return;
    }

    int item_idx = g_cin_view_idx[g_cin_sel];
    CinItem *cur = &g_cin_items[item_idx];
    cin_ensure_hero(item_idx);

    if (g_cin_mode == 0) {
        if (g_cin_hero_rgb) cin_blit_rgb_cover(0, 0, SCR_W, 252, g_cin_hero_rgb, g_cin_hero_w, g_cin_hero_h);
        else fill_rect(0, 0, SCR_W, 252, (Color){28, 18, 22}, 255);
        /* Deeper bottom/left scrim so bright backdrops (e.g. Modern Family) keep white text & IMDb pill crisp */
        for (int y = 0; y < 252; y += 3) {
            int a = (y < 60) ? (140 - y) : (y > 80 ? (int)(75 + (y - 80) * 1.15f) : 75);
            if (a < 0) a = 0;
            if (a > 248) a = 248;
            fill_rect(0, y, SCR_W, 3, bg, (uint8_t)a);
        }

        fill_rrect(20, 14, 28, 28, 6, nred, 255);
        draw_text_centered_sz(34, 17, "A", 2, white, 255, 24);
        draw_text_sz(58, 17, "ArcadiaFlix", 2, white, 255);
        const char *tabs[3] = { "All", "TV Shows", "Movies" };
        int tx = 408;
        for (int t = 0; t < 3; t++) {
            int pw = text_width_sz(tabs[t], 0) + 22;
            fill_rrect(tx, 15, pw, 26, 13, t == g_cin_filter ? white : (Color){34, 34, 42}, 220);
            draw_text_centered_sz(tx + pw / 2, 20, tabs[t], 0, t == g_cin_filter ? bg : white, 255, pw - 8);
            tx += pw + 8;
        }

        draw_text_sz(22, 118, cur->title, 3, white, 255);
        char meta[140];
        snprintf(meta, sizeof meta, "%s%s%s%s%s",
                 cur->rating[0] ? cur->rating : "",
                 cur->rating[0] ? " IMDb   " : "",
                 cur->year[0] ? cur->year : "",
                 cur->genres[0] ? "   " : "",
                 cur->genres);
        draw_text_sz(22, 158, meta, 0, cur->rating[0] ? green : muted, 255);
        if (cur->overview[0]) draw_cin_wrapped(22, 180, 560, 1, cur->overview, (Color){222, 222, 232});

        fill_rrect(22, 206, 118, 34, 8, white, 255);
        draw_text_centered_sz(81, 214, cur->is_show ? "Episodes" : "Play Now", 0, bg, 255, 104);
        fill_rrect(150, 206, 98, 34, 8, (Color){48, 48, 56}, 230);
        draw_text_centered_sz(199, 214, cur->is_show ? "TV Show" : "Movie", 0, white, 255, 86);

        draw_text_sz(22, 258, g_cin_filter == 1 ? "Downloaded TV Shows" : (g_cin_filter == 2 ? "Downloaded Movies" : "My Downloads"), 1, white, 255);
        int cw = 102, ch = 148, gap = 14, sx0 = 22, sy0 = 286;
        int vis = 5;
        if (g_cin_sel < g_cin_scroll) g_cin_scroll = g_cin_sel;
        if (g_cin_sel >= g_cin_scroll + vis) g_cin_scroll = g_cin_sel - vis + 1;
        for (int k = 0; k < vis && g_cin_scroll + k < g_cin_view_count; k++) {
            int gi = g_cin_view_idx[g_cin_scroll + k];
            CinItem *it = &g_cin_items[gi];
            int px = sx0 + k * (cw + gap);
            int sel = (g_cin_scroll + k == g_cin_sel);
            int pi = cin_load_poster(gi);
            if (pi >= 0) blit_rgb_rrect(px, sy0, cw, ch, 8, g_cin_posters[pi].rgb, g_cin_posters[pi].w, g_cin_posters[pi].h);
            else {
                fill_rrect(px, sy0, cw, ch, 8, card, 255);
                draw_text_centered_sz(px + cw / 2, sy0 + 62, it->title, 0, muted, 255, cw - 12);
            }
            fill_rrect(px + 6, sy0 + 6, 20, 18, 4, nred, 240);
            draw_text_centered_sz(px + 16, sy0 + 7, "A", 0, white, 255, 16);
            if (it->is_show && it->ep_count > 0) {
                char eb[16]; snprintf(eb, sizeof eb, "%d Ep", it->ep_count);
                fill_rrect(px + cw - 42, sy0 + ch - 22, 38, 18, 4, (Color){0, 0, 0}, 210);
                draw_text_centered_sz(px + cw - 23, sy0 + ch - 21, eb, 0, white, 255, 34);
            }
            if (sel) stroke_rrect(px - 2, sy0 - 2, cw + 4, ch + 4, 10, 3, white, 255);
        }

        fill_rrect(0, SCR_H - 32, SCR_W, 32, 0, (Color){18, 18, 22}, 255);
        draw_text_sz(22, SCR_H - 24, "L/R Browse   A Open   L1/R1 Filter   B Back Home", 0, muted, 255);
        return;
    }

    if (g_cin_hero_rgb) cin_blit_rgb_cover(0, 0, SCR_W, 188, g_cin_hero_rgb, g_cin_hero_w, g_cin_hero_h);
    else fill_rect(0, 0, SCR_W, 188, (Color){26, 20, 24}, 255);
    for (int y = 0; y < 188; y += 3) {
        int a = 115 + (int)(y * 0.72f); if (a > 248) a = 248;
        fill_rect(0, y, SCR_W, 3, bg, (uint8_t)a);
    }

    int pi = cin_load_poster(item_idx);
    if (pi >= 0) blit_rgb_rrect(22, 22, 98, 144, 8, g_cin_posters[pi].rgb, g_cin_posters[pi].w, g_cin_posters[pi].h);
    else fill_rrect(22, 22, 98, 144, 8, card, 255);
    stroke_rrect(22, 22, 98, 144, 8, 1, (Color){70, 70, 82}, 255);

    draw_text_sz(138, 22, cur->title, 2, white, 255);
    char sub[160];
    snprintf(sub, sizeof sub, "%s%s%s",
             cur->rating[0] ? cur->rating : "",
             cur->rating[0] ? " IMDb  " : "",
             cur->year[0] ? cur->year : "");
    draw_text_sz(138, 52, sub, 0, cur->rating[0] ? green : muted, 255);
    if (cur->genres[0]) draw_text_sz(138, 72, cur->genres, 0, muted, 255);
    if (cur->overview[0]) draw_cin_wrapped(138, 94, 480, 3, cur->overview, (Color){222, 222, 232});
    if (cur->cast[0]) {
        char cb[150]; snprintf(cb, sizeof cb, "Cast: %s", cur->cast);
        draw_text_sz(138, 152, cb, 0, muted, 255);
    }

    if (!cur->is_show) {
        fill_rrect(22, 198, 596, 44, 10, white, 255);
        draw_text_centered_sz(SCR_W / 2, 210, "Play Movie", 1, bg, 255, 220);
        draw_text_centered_sz(SCR_W / 2, 290, "Press A to watch offline in fullscreen", 0, muted, 255, 420);
    } else {
        int sx = 22;
        int sc = cur->season_count > 0 ? cur->season_count : 1;
        for (int k = 0; k < sc && k < 6; k++) {
            int snum = cur->season_count > 0 ? cur->seasons[k] : 1;
            char sb[20]; snprintf(sb, sizeof sb, "Season %d", snum);
            int pw = text_width_sz(sb, 0) + 24;
            fill_rrect(sx, 192, pw, 28, 14, k == g_cin_season_sel ? nred : card, 255);
            draw_text_centered_sz(sx + pw / 2, 198, sb, 0, white, 255, pw - 8);
            sx += pw + 8;
        }
        int vis = 4, ey0 = 232, eh = 50;
        if (g_cin_ep_sel < g_cin_ep_scroll) g_cin_ep_scroll = g_cin_ep_sel;
        if (g_cin_ep_sel >= g_cin_ep_scroll + vis) g_cin_ep_scroll = g_cin_ep_sel - vis + 1;
        for (int k = 0; k < vis && g_cin_ep_scroll + k < g_cin_ep_view_count; k++) {
            CinEp *ep = &g_cin_eps[g_cin_ep_view[g_cin_ep_scroll + k]];
            int ry = ey0 + k * (eh + 5);
            int sel = (g_cin_ep_scroll + k == g_cin_ep_sel);
            fill_rrect(22, ry, SCR_W - 44, eh, 8, sel ? (Color){40, 40, 50} : card, 255);
            if (sel) stroke_rrect(22, ry, SCR_W - 44, eh, 8, 2, white, 255);
            char el[110]; snprintf(el, sizeof el, "%d. %s", ep->episode, ep->title);
            draw_text_sz(36, ry + 7, el, 0, white, 255);
            int rsec = vid_resume_get(ep->path);
            if (rsec > 5) {
                char rb[32], rfmt[16];
                fmt_mmss((float)rsec, rfmt, sizeof rfmt);
                snprintf(rb, sizeof rb, "Resume %s", rfmt);
                int rw = text_width_sz(rb, 0);
                draw_text_sz(SCR_W - 110 - rw, ry + 7, rb, 0, (Color){10, 185, 230}, 255);
            }
            if (ep->duration[0]) {
                int dw = text_width_sz(ep->duration, 0);
                draw_text_sz(SCR_W - 38 - dw, ry + 7, ep->duration, 0, muted, 255);
            }
            if (ep->overview[0]) draw_cin_wrapped(36, ry + 26, SCR_W - 96, 1, ep->overview, muted);
        }
    }

    fill_rrect(0, SCR_H - 32, SCR_W, 32, 0, (Color){18, 18, 22}, 255);
    draw_text_sz(22, SCR_H - 24, cur->is_show ? "U/D Episode   L1/R1 Season   A Play   B Back" : "A Play Movie   B Back", 0, muted, 255);
}

static void render_browser(const Theme *th) {
    Color pulse = get_pulse_color(th);
    if (g_web_mode == 0) {
        fill_screen(th->bg);
        stroke_circle(34, 31, 11, 2.0f, th->accent, 255);
        draw_line_aa(23.0f, 31.0f, 45.0f, 31.0f, 1.4f, th->accent, 255);
        draw_text_sz(56, 20, "Browser", 3, th->text, 255);
        draw_text_sz(182, 27, "Offline Reader", 0, th->muted, 255);
        fill_rect(18, 56, SCR_W - 36, 1, th->divider, 255);

        if (g_web_count == 0) {
            draw_text_centered_sz(SCR_W / 2, 198, "No saved pages yet.", 2, th->text, 255, 420);
            draw_text_centered_sz(SCR_W / 2, 236, "Use the WEB tab in Project Arcadia Manager", 0, th->muted, 255, 460);
            draw_text_centered_sz(SCR_W / 2, 260, "to save articles with images for offline reading.", 0, th->muted, 255, 460);
            draw_text_centered_sz(SCR_W / 2, 288, "Folder: Games\\web\\ (.arcweb, .txt, .md)", 0, th->accent, 255, 460);
        } else {
            int vis = 7;
            for (int i = 0; i < vis && g_web_scroll + i < g_web_count; i++) {
                int idx = g_web_scroll + i;
                WebPage *wp = &g_web_pages[idx];
                int ry = 70 + i * 50;
                if (idx == g_web_sel) {
                    fill_rrect(20, ry, SCR_W - 40, 44, 8, th->row_sel, 255);
                    stroke_rrect(20, ry, SCR_W - 40, 44, 8, 2, pulse, 255);
                } else {
                    fill_rrect(20, ry, SCR_W - 40, 44, 8, th->card, 255);
                }
                draw_text_clipped(34, ry + 6, wp->title, 1, th->text, 255, 460);
                char meta[120];
                snprintf(meta, sizeof meta, "%s%s%s%s%s",
                    wp->domain[0] ? wp->domain : wp->fname,
                    wp->saved[0] ? "  |  " : "", wp->saved,
                    wp->readtime[0] ? "  |  " : "", wp->readtime);
                draw_text_clipped(34, ry + 26, meta, 0, th->muted, 255, 520);
            }
        }
        draw_footer(th, g_web_count > 0 ? "A Read   X Delete   B Home" : "B Home");
        return;
    }

    /* Edge-Mobile Reader color palette */
    Color r_bg = th->bg, r_bar = th->sidebar_bg, r_card = th->card;
    Color r_txt = th->text, r_muted = th->muted, r_acc = th->accent, r_div = th->divider;
    if (g_web_reader_theme == 1) { /* Paper (warm ivory) */
        r_bg = (Color){251, 245, 230}; r_bar = (Color){243, 235, 214}; r_card = (Color){241, 233, 211};
        r_txt = (Color){38, 32, 24};   r_muted = (Color){120, 108, 88}; r_acc = (Color){180, 96, 28}; r_div = (Color){218, 206, 180};
    } else if (g_web_reader_theme == 2) { /* Sepia */
        r_bg = (Color){240, 225, 194}; r_bar = (Color){228, 210, 173}; r_card = (Color){226, 207, 168};
        r_txt = (Color){58, 44, 29};   r_muted = (Color){118, 94, 66}; r_acc = (Color){166, 78, 24}; r_div = (Color){200, 180, 142};
    } else if (g_web_reader_theme == 3) { /* Night (OLED) */
        r_bg = (Color){17, 19, 24};    r_bar = (Color){26, 29, 36};    r_card = (Color){28, 32, 40};
        r_txt = (Color){230, 232, 237}; r_muted = (Color){142, 150, 166}; r_acc = (Color){82, 182, 255}; r_div = (Color){46, 52, 64};
    }

    fill_screen(r_bg);
    int top_h = g_web_reader_full ? 4 : 52;
    int bot_h = g_web_reader_full ? 0 : 34;
    int view_h = SCR_H - top_h - bot_h;
    int col_x = 0, col_w = 0;
    web_col_metrics(&col_x, &col_w);
    int body_sidx = g_web_reader_size;

    /* Draw formatted blocks (clipped cleanly by painting chrome bars AFTER content!) */
    for (int i = 0; i < g_web_line_count; i++) {
        WebLine *wl = &g_web_lines[i];
        int sy = top_h + wl->y - g_web_scroll_y;
        if (sy + wl->h < 0 || sy > SCR_H) continue;
        switch (wl->kind) {
            case 1: /* H1 */
                draw_text_rich(col_x, sy, wl->text, wl->style, 3, r_txt, r_muted, r_acc, r_card, 255);
                fill_rect(col_x, sy + wl->h - 4, col_w > 180 ? 120 : col_w, 3, r_acc, 255);
                break;
            case 2: /* H2 */
                fill_rect(col_x, sy + 4, 4, wl->h - 10, r_acc, 255);
                draw_text_rich(col_x + 12, sy + 1, wl->text, wl->style, 2, r_txt, r_muted, r_acc, r_card, 255);
                break;
            case 7: /* H3 / H4 / Wikipedia === / ==== */
                draw_text_rich(col_x, sy, wl->text, wl->style, 1, r_acc, r_muted, r_acc, r_card, 255);
                break;
            case 3: /* Bullet */
                fill_circle(col_x + 8, sy + (int)FONT_PX[body_sidx] / 2 + 1, 3, r_acc, 255);
                draw_text_rich(col_x + 20, sy, wl->text, wl->style, body_sidx, r_txt, r_muted, r_acc, r_card, 255);
                break;
            case 4: /* Callout / Quote */
                fill_rect(col_x, sy - 2, col_w, wl->h + 2, r_card, 255);
                fill_rect(col_x, sy - 2, 4, wl->h + 2, r_acc, 255);
                draw_text_rich(col_x + 14, sy + 1, wl->text, wl->style, body_sidx, r_muted, r_muted, r_acc, r_bar, 255);
                break;
            case 11: /* Code block */
                fill_rect(col_x, sy - 1, col_w, wl->h + 2, r_card, 255);
                draw_text_sz(col_x + 10, sy + 1, wl->text, 0, r_acc, 255);
                break;
            case 5: /* Link pill */
                fill_rrect(col_x, sy, col_w, 26, 6, r_card, 255);
                stroke_rrect(col_x, sy, col_w, 26, 6, 1, r_acc, 180);
                draw_text_clipped(col_x + 10, sy + 5, wl->text, 0, r_acc, 255, col_w - 82);
                draw_text_sz(col_x + col_w - 64, sy + 5, "OPEN >", 0, r_acc, 255);
                break;
            case 9: { /* Wikipedia Infobox KV row */
                int kw = col_w * 34 / 100;
                if (kw < 110) kw = 110;
                fill_rect(col_x, sy, col_w, wl->h, r_card, 255);
                fill_rect(col_x, sy, kw, wl->h, r_bar, 255);
                fill_rect(col_x, sy + wl->h - 1, col_w, 1, r_div, 255);
                draw_text_clipped(col_x + 10, sy + 6, wl->target, 0, r_muted, 255, kw - 16);
                draw_text_clipped(col_x + kw + 10, sy + 6, wl->text, 0, r_txt, 255, col_w - kw - 16);
                break;
            }
            case 10: /* Horizontal rule */
                fill_rect(col_x, sy + 4, col_w, 1, r_div, 255);
                break;
            case 8: { /* Embedded image + caption */
                if (wl->img_idx < 0 || wl->img_idx >= g_web_img_count) break;
                WebImg *im = &g_web_imgs[wl->img_idx];
                if (!im->rgb) break;
                int max_iw = col_w - 12, max_ih = 248;
                int dw = im->w, dh = im->h;
                if (dw > max_iw) { dh = (dh * max_iw) / dw; dw = max_iw; }
                if (dh > max_ih) { dw = (dw * max_ih) / dh; dh = max_ih; }
                int ix = col_x + (col_w - dw) / 2;
                fill_rrect(ix - 4, sy - 2, dw + 8, dh + 8, 8, r_card, 255);
                blit_rgb_rrect(ix, sy + 2, dw, dh, 6, im->rgb, im->w, im->h);
                stroke_rrect(ix - 4, sy - 2, dw + 8, dh + 8, 8, 1, r_div, 255);
                if (wl->text[0]) {
                    draw_text_centered_sz(SCR_W / 2, sy + dh + 10, wl->text, 0, r_muted, 255, col_w - 8);
                }
                break;
            }
            case 0: /* Body line with rich inline styles */
                draw_text_rich(col_x, sy, wl->text, wl->style, body_sidx, r_txt, r_muted, r_acc, r_card, 255);
                break;
            default: break;
        }
    }

    /* Progress computation */
    int max_sy = g_web_total_h > view_h ? (g_web_total_h - view_h) : 0;
    int pct = max_sy > 0 ? (g_web_scroll_y * 100) / max_sy : 100;
    if (pct > 100) pct = 100;

    /* Chrome bars (painted over scrolling content for crisp clipping!) */
    if (!g_web_reader_full) {
        fill_rect(0, 0, SCR_W, top_h, r_bar, 255);
        draw_text_clipped(18, 7, g_web_cur_title, 1, r_txt, 255, 440);
        char sub[128];
        snprintf(sub, sizeof sub, "%s%s%s",
            g_web_cur_site[0] ? g_web_cur_site : g_web_cur_url,
            g_web_cur_readtime[0] ? "   -   " : "",
            g_web_cur_readtime);
        if (sub[0]) draw_text_clipped(18, 29, sub, 0, r_muted, 255, 450);
        /* Edge-style "Aa" badge pill */
        fill_rrect(SCR_W - 120, 11, 50, 28, 14, r_card, 255);
        stroke_rrect(SCR_W - 120, 11, 50, 28, 14, 1, r_acc, 220);
        draw_text_centered_sz(SCR_W - 95, 16, "Aa", 1, r_acc, 255, 44);
        char pb[16]; snprintf(pb, sizeof pb, "%d%%", pct);
        draw_text_sz(SCR_W - 56, 17, pb, 0, r_muted, 255);
        fill_rect(0, top_h - 3, SCR_W, 3, r_div, 255);
        fill_rect(0, top_h - 3, (SCR_W * pct) / 100, 3, r_acc, 255);

        /* Thin scrollbar */
        if (max_sy > 0) {
            int bh = view_h - 16, by = top_h + 8;
            fill_rect(SCR_W - 6, by, 3, bh, r_div, 140);
            int thm = (bh * view_h) / g_web_total_h; if (thm < 22) thm = 22;
            int ty = by + ((bh - thm) * g_web_scroll_y) / max_sy;
            fill_rect(SCR_W - 6, ty, 3, thm, r_acc, 255);
        }

        fill_rect(0, SCR_H - bot_h, SCR_W, bot_h, r_bar, 255);
        fill_rect(0, SCR_H - bot_h, SCR_W, 1, r_div, 255);
        draw_text_centered_sz(SCR_W / 2, SCR_H - 25,
            "Up/Dn Scroll   L1/R1 Page   X Reader (Aa)   Y Full   B Back", 0, r_muted, 255, SCR_W - 24);
    } else {
        /* Distraction-free Edge-Mobile fullscreen: only a sleek 4px progress line at top! */
        fill_rect(0, 0, SCR_W, 4, r_div, 255);
        fill_rect(0, 0, (SCR_W * pct) / 100, 4, r_acc, 255);
    }

    /* Edge-Mobile "Aa" Reading Mode Bottom Sheet */
    if (g_web_menu_open) {
        int sx = 52, sw = SCR_W - 104, sh = 248, sy = SCR_H - sh - (g_web_reader_full ? 18 : 44);
        fill_rrect(sx - 2, sy - 2, sw + 4, sh + 4, 16, (Color){0, 0, 0}, 90);
        fill_rrect(sx, sy, sw, sh, 14, r_bar, 255);
        stroke_rrect(sx, sy, sw, sh, 14, 2, r_acc, 255);
        draw_text_sz(sx + 20, sy + 12, "Reading Mode  (Aa)", 2, r_txt, 255);
        draw_text_sz(sx + sw - 120, sy + 18, "L/R Change", 0, r_muted, 255);
        fill_rect(sx + 16, sy + 44, sw - 32, 1, r_div, 255);

        static const char *theme_names[4] = { "OS Theme", "Paper", "Sepia", "Night" };
        static const char *size_names[3]  = { "Small", "Medium", "Large" };
        static const char *sp_names[3]    = { "Compact", "Normal", "Relaxed" };
        static const char *mg_names[2]    = { "Wide", "Focus" };
        const char *labels[5] = { "Page Color", "Text Size", "Line Spacing", "Margins", "Images" };
        const char *vals[5] = {
            theme_names[g_web_reader_theme],
            size_names[g_web_reader_size],
            sp_names[g_web_reader_spacing],
            mg_names[g_web_reader_margin],
            g_web_reader_images ? "Show" : "Hide"
        };
        for (int r = 0; r < 5; r++) {
            int ry = sy + 54 + r * 36;
            if (r == g_web_menu_sel) {
                fill_rrect(sx + 14, ry, sw - 28, 32, 8, r_card, 255);
                stroke_rrect(sx + 14, ry, sw - 28, 32, 8, 2, r_acc, 255);
            }
            draw_text_sz(sx + 26, ry + 7, labels[r], 0, r_txt, 255);
            char vb[48]; snprintf(vb, sizeof vb, "<  %s  >", vals[r]);
            int vw = text_width_sz(vb, 0);
            draw_text_sz(sx + sw - 28 - vw, ry + 7, vb, 0, r == g_web_menu_sel ? r_acc : r_muted, 255);
        }
    }
}

static void deck_load_defaults_and_ini(void) {
    static const DeckKey defs[DECK_COUNT] = {
        { "PLAY / PAUSE", "Media",          1, 0x00, 0x00CD, "" },
        { "NEXT TRACK",   "Media",          1, 0x00, 0x00B5, "" },
        { "PREV TRACK",   "Media",          1, 0x00, 0x00B6, "" },
        { "MUTE AUDIO",   "Media",          1, 0x00, 0x00E2, "" },
        { "SCREENSHOT",   "Win+Shift+S",    0, 0x0A, 0x16,   "" },
        { "TASK MGR",     "Ctrl+Shift+Esc", 0, 0x03, 0x29,   "" },
        { "LOCK PC",      "Win+L",          0, 0x08, 0x0F,   "" },
        { "DESKTOP",      "Win+D",          0, 0x08, 0x07,   "" },
        { "COPY",         "Ctrl+C",         0, 0x01, 0x06,   "" },
        { "PASTE",        "Ctrl+V",         0, 0x01, 0x19,   "" },
        { "UNDO",         "Ctrl+Z",         0, 0x01, 0x1D,   "" },
        { "ALT+TAB",      "Switch App",     0, 0x04, 0x2B,   "" },
    };
    memcpy(g_deck_keys, defs, sizeof defs);
    FILE *f = fopen("/sdcard/nzeus/games/deck.ini", "r");
    if (!f) return;
    char ln[640];
    int idx = 0;
    while (idx < DECK_COUNT && fgets(ln, sizeof ln, f)) {
        char *p = ln;
        while (*p == ' ' || *p == '\t') p++;
        if (*p == '#' || *p == '\r' || *p == '\n' || *p == '\0') continue;
        size_t len = strlen(p);
        while (len > 0 && (p[len - 1] == '\r' || p[len - 1] == '\n')) p[--len] = '\0';
        char *c1 = strchr(p, '|'); if (!c1) continue; *c1++ = '\0';
        char *c2 = strchr(c1, '|'); if (!c2) continue; *c2++ = '\0';
        char *c3 = strchr(c2, '|'); if (!c3) continue; *c3++ = '\0';
        if (!strcasecmp(c2, "MACRO")) {
            snprintf(g_deck_keys[idx].label, sizeof g_deck_keys[idx].label, "%s", p);
            snprintf(g_deck_keys[idx].sub, sizeof g_deck_keys[idx].sub, "%s", c1);
            g_deck_keys[idx].is_media = 2;
            g_deck_keys[idx].mod = 0;
            g_deck_keys[idx].code = 0;
            snprintf(g_deck_keys[idx].macro, sizeof g_deck_keys[idx].macro, "%s", c3);
        } else if (!strcasecmp(c2, "MEDIA")) {
            char *extra = strchr(c3, '|');
            if (extra) *extra = '\0';
            snprintf(g_deck_keys[idx].label, sizeof g_deck_keys[idx].label, "%s", p);
            snprintf(g_deck_keys[idx].sub, sizeof g_deck_keys[idx].sub, "%s", c1);
            g_deck_keys[idx].is_media = 1;
            g_deck_keys[idx].mod = 0;
            g_deck_keys[idx].code = (unsigned int)strtoul(c3, NULL, 16);
            g_deck_keys[idx].macro[0] = '\0';
        } else {
            char *c4 = strchr(c3, '|'); if (!c4) continue; *c4++ = '\0';
            snprintf(g_deck_keys[idx].label, sizeof g_deck_keys[idx].label, "%s", p);
            snprintf(g_deck_keys[idx].sub, sizeof g_deck_keys[idx].sub, "%s", c1);
            g_deck_keys[idx].is_media = 0;
            g_deck_keys[idx].mod = (unsigned int)strtoul(c3, NULL, 16);
            g_deck_keys[idx].code = (unsigned int)strtoul(c4, NULL, 16);
            g_deck_keys[idx].macro[0] = '\0';
        }
        idx++;
    }
    fclose(f);
}

static void pad_send_cmd(const char *cmd) {
    int fd = open("/run/arcadia-pad/cmd", O_WRONLY | O_NONBLOCK);
    if (fd < 0) return;
    if (write(fd, cmd, strlen(cmd)) < 0) {}
    close(fd);
}

static void pad_prof_reset_one(PadProfile *p) {
    p->layout = 0;
    p->dpad_mode = 0;
    p->turbo_hz = 0;
    p->turbo_mask = 0;
    for (int i = 0; i < 11; i++) p->map[i] = i;
}

static void pad_profiles_load(void) {
    for (int i = 0; i < PAD_PROFILE_COUNT; i++) pad_prof_reset_one(&g_pad_profs[i]);
    g_pad_prof_idx = 0;
    FILE *f = fopen(PAD_PROFILES_SD, "r");
    if (!f) f = fopen(PAD_PROFILES_DATA, "r");
    if (!f) return;
    char ln[160];
    while (fgets(ln, sizeof ln, f)) {
        char *nl = strpbrk(ln, "\r\n"); if (nl) *nl = '\0';
        int idx = 0, val = 0, s = 0, d = 0;
        unsigned int uv = 0;
        if (sscanf(ln, "active=%d", &val) == 1 && val >= 0 && val < PAD_PROFILE_COUNT) g_pad_prof_idx = val;
        else if (sscanf(ln, "p%d.layout=%d", &idx, &val) == 2 && idx >= 0 && idx < PAD_PROFILE_COUNT && val >= 0 && val <= 2) g_pad_profs[idx].layout = val;
        else if (sscanf(ln, "p%d.dpad=%d", &idx, &val) == 2 && idx >= 0 && idx < PAD_PROFILE_COUNT && val >= 0 && val <= 2) g_pad_profs[idx].dpad_mode = val;
        else if (sscanf(ln, "p%d.turbo_hz=%d", &idx, &val) == 2 && idx >= 0 && idx < PAD_PROFILE_COUNT) g_pad_profs[idx].turbo_hz = val;
        else if (sscanf(ln, "p%d.turbo_mask=%x", &idx, &uv) == 2 && idx >= 0 && idx < PAD_PROFILE_COUNT) g_pad_profs[idx].turbo_mask = uv;
        else if (sscanf(ln, "p%d.map%d=%d", &idx, &s, &d) == 3 && idx >= 0 && idx < PAD_PROFILE_COUNT && s >= 0 && s < 11 && d >= 0 && d < 11) g_pad_profs[idx].map[s] = d;
    }
    fclose(f);
}

static void pad_profiles_save(void) {
    FILE *f = fopen(PAD_PROFILES_SD, "w");
    if (!f) f = fopen(PAD_PROFILES_DATA, "w");
    if (!f) return;
    fprintf(f, "active=%d\n", g_pad_prof_idx);
    for (int i = 0; i < PAD_PROFILE_COUNT; i++) {
        PadProfile *p = &g_pad_profs[i];
        fprintf(f, "p%d.layout=%d\np%d.dpad=%d\np%d.turbo_hz=%d\np%d.turbo_mask=0x%04X\n",
                i, p->layout, i, p->dpad_mode, i, p->turbo_hz, i, p->turbo_mask);
        for (int m = 0; m < 11; m++)
            if (p->map[m] != m) fprintf(f, "p%d.map%d=%d\n", i, m, p->map[m]);
    }
    fclose(f);
}

static void pad_push_active_profile(void) {
    PadProfile *p = &g_pad_profs[g_pad_prof_idx];
    char cmd[96];
    static const char *lay_cmd[3] = { "LAYOUT XBOX\n", "LAYOUT NINTENDO\n", "LAYOUT PS\n" };
    static const char *dp_cmd[3]  = { "DPADMODE STICK\n", "DPADMODE DPAD\n", "DPADMODE BOTH\n" };
    pad_send_cmd(lay_cmd[p->layout % 3]);
    pad_send_cmd(dp_cmd[p->dpad_mode % 3]);
    snprintf(cmd, sizeof cmd, "TURBO %d 0x%04X\n", p->turbo_hz, p->turbo_mask);
    pad_send_cmd(cmd);
    pad_send_cmd("RESETMAP\n");
    for (int m = 0; m < 11; m++) {
        if (p->map[m] != m) {
            snprintf(cmd, sizeof cmd, "REMAP %d %d\n", m, p->map[m]);
            pad_send_cmd(cmd);
        }
    }
}

static void present_fb(void);
static void pad_enter(const Theme *th) {
    memset(g_pad_btns, 0, sizeof g_pad_btns);
    g_pad_up = g_pad_dn = g_pad_lt = g_pad_rt = 0;
    g_pad_lx = g_pad_ly = g_pad_rx = g_pad_ry = 0.0f;
    g_pad_exit_ms = 0;
    g_pad_deck_mode = 0;
    g_pad_screen_off = 0;
    g_pad_fn_last_tap_ms = 0;
    g_pad_fn_down_ms = 0;
    g_pad_fn_chord_used = 0;
    g_pad_fn_long_fired = 0;
    g_pad_menu_open = 0;
    g_pad_menu_row = 0;
    g_pad_menu_btn = 0;
    g_deck_sel = 0;
    g_deck_flash_t = 0.0f;
    deck_load_defaults_and_ini();
    pad_profiles_load();
    g_pad_state = 1;
    snprintf(g_pad_msg, sizeof g_pad_msg, "Switching USB port to Gamepad / Stream Deck...");
    set_screen(SCR_CONTROLLER);
    fill_screen(th->bg);
    fill_rrect(80, 180, 480, 120, 14, th->modal_bg, 255);
    stroke_rrect(80, 180, 480, 120, 14, 2, th->accent, 255);
    draw_text_centered_sz(SCR_W / 2, 212, "Wired PC Controller", 2, th->text, 255, 440);
    draw_text_centered_sz(SCR_W / 2, 252, "Switching USB to Xbox 360 XInput...", 0, th->muted, 255, 440);
    present_fb();

    char pcmd[220];
    snprintf(pcmd, sizeof pcmd, "sh %s pad >/tmp/pad_on.log 2>&1", find_arcadia_script("arcadia-usbpad.sh", "/usr/local/lib/nzeus/usbpad/arcadia-usbpad.sh"));
    int rc = system(pcmd);
    if (rc == 0) {
        g_pad_state = 1;
        pad_push_active_profile();
        snprintf(g_pad_msg, sizeof g_pad_msg, "Plug USB-C OTG cable into PC (Xbox 360 XInput)");
    } else {
        g_pad_state = -1;
        snprintf(g_pad_msg, sizeof g_pad_msg, "USB XInput failed (check /run/arcadia-pad/hid.log)");
    }
    g_pad_poll_ms = 0;
    g_need_full_redraw = 1;
}

static void pad_exit(const Theme *th) {
    if (g_pad_screen_off) {
        g_pad_screen_off = 0;
        apply_brightness(g_brightness);
    }
    fill_screen(th->bg);
    fill_rrect(80, 180, 480, 120, 14, th->modal_bg, 255);
    stroke_rrect(80, 180, 480, 120, 14, 2, th->accent, 255);
    draw_text_centered_sz(SCR_W / 2, 212, "Exiting Controller Mode", 2, th->text, 255, 440);
    draw_text_centered_sz(SCR_W / 2, 252, "Restoring USB file transfer (MTP)...", 0, th->muted, 255, 440);
    present_fb();
    {
        char ocmd[220];
        snprintf(ocmd, sizeof ocmd, "sh %s off >/dev/null 2>&1", find_arcadia_script("arcadia-usbpad.sh", "/usr/local/lib/nzeus/usbpad/arcadia-usbpad.sh"));
        if (system(ocmd) != 0) {}
    }
    g_pad_state = 0;
    g_pad_exit_ms = 0;
    g_pad_deck_mode = 0;
    g_pad_menu_open = 0;
    g_sel_held_ui = 0;
    memset(g_pad_btns, 0, sizeof g_pad_btns);
    set_screen(SCR_HOME);
}

static void pad_poll_status(uint64_t now) {
    if (g_pad_state < 0 || now - g_pad_poll_ms < 800) return;
    g_pad_poll_ms = now;
    FILE *f = fopen("/run/arcadia-pad/hid.log", "r");
    if (!f) return;
    char ln[160];
    int en = 0;
    while (fgets(ln, sizeof ln, f)) {
        if (strstr(ln, "USB ENABLED")) en = 1;
        else if (strstr(ln, "USB disabled")) en = 0;
    }
    fclose(f);
    if (en && g_pad_state != 2) {
        g_pad_state = 2;
        snprintf(g_pad_msg, sizeof g_pad_msg, g_pad_deck_mode
            ? "Connected as Arcadia Macro Deck (Key+Mouse)"
            : "Connected as Xbox 360 Controller (XInput)");
        g_need_full_redraw = 1;
    } else if (!en && g_pad_state == 2) {
        g_pad_state = 1;
        snprintf(g_pad_msg, sizeof g_pad_msg, "Waiting for USB-C OTG cable...");
        g_need_full_redraw = 1;
    }
}

static void render_controller(const Theme *th) {
    fill_screen(th->bg);
    Color badge = g_pad_state == 2 ? (Color){34, 184, 112} : (g_pad_state == -1 ? (Color){230, 68, 72} : (Color){234, 168, 28});
    const char *btxt = g_pad_state == 2 ? "CONNECTED" : (g_pad_state == -1 ? "USB ERROR" : "WAITING");

    draw_text_sz(28, 20, g_pad_deck_mode ? "PC Stream Deck" : "Wired PC Controller", 3, th->text, 255);
    fill_rrect(SCR_W - 268, 20, 102, 28, 14, g_pad_deck_mode ? (Color){245, 198, 48} : (Color){10, 185, 230}, 255);
    draw_text_centered_sz(SCR_W - 217, 25, g_pad_deck_mode ? "DECK MODE" : "PAD MODE", 0, (Color){17, 17, 17}, 255, 94);
    fill_rrect(SCR_W - 156, 20, 128, 28, 14, badge, 255);
    draw_text_centered_sz(SCR_W - 92, 25, btxt, 0, (Color){255, 255, 255}, 255, 116);
    fill_rect(18, 56, SCR_W - 36, 1, th->divider, 255);
    draw_text_centered_sz(SCR_W / 2, 68, g_pad_msg, 0, th->muted, 255, 560);

    if (g_pad_deck_mode) {
        static const Color tile_cols[DECK_COUNT] = {
            { 10, 185, 230 }, { 10, 185, 230 }, { 10, 185, 230 }, { 230, 88, 92 },
            { 168, 110, 240 }, { 245, 188, 44 }, { 72, 196, 132 }, { 92, 152, 245 },
            { 255, 132, 84 }, { 255, 132, 84 }, { 160, 168, 184 }, { 72, 196, 132 },
        };
        int gx0 = 28, gy0 = 100, cw = 136, ch = 102, gap = 12;
        Color ink = (Color){17, 17, 17};
        Color pulse = get_pulse_color(th);
        for (int i = 0; i < DECK_COUNT; i++) {
            int col = i % 4, row = i / 4;
            int tx = gx0 + col * (cw + gap);
            int ty = gy0 + row * (ch + gap);
            int sel = (i == g_deck_sel);
            int flash = (sel && g_deck_flash_t > 0.0f);
            Color bg = flash ? (Color){255, 255, 255} : (sel ? tile_cols[i] : th->chip_bg);
            Color fg = (flash || sel) ? ink : th->text;
            Color sub_fg = (flash || sel) ? (Color){32, 34, 40} : th->muted;
            /* Offset Neo-Brutalist hard shadow */
            fill_rrect(tx + 4, ty + 4, cw, ch, 10, ink, 255);
            fill_rrect(tx, ty, cw, ch, 10, bg, 255);
            /* Top color accent bar on unselected tiles */
            if (!sel && !flash) fill_rrect(tx + 10, ty + 10, cw - 20, 6, 3, tile_cols[i], 255);
            stroke_rrect(tx, ty, cw, ch, 10, sel ? 3 : 2, sel ? pulse : ink, 255);
            draw_text_centered_sz(tx + cw / 2, ty + 36, g_deck_keys[i].label, 1, fg, 255, cw - 12);
            draw_text_centered_sz(tx + cw / 2, ty + 66, g_deck_keys[i].sub, 0, sub_fg, 255, cw - 14);
        }
        draw_footer(th, "A Trigger   FN+START Pad   2xFN Screen Off   Hold SEL+ST Exit");
        return;
    }

    /* Interactive live R36S silhouette */
    int bx = 220, by = 104, bw = 200, bh = 310;
    Color body = g_dark ? (Color){52, 54, 64} : (Color){44, 46, 54};
    Color lit = (Color){10, 185, 230};
    Color dim = (Color){26, 28, 34};

    /* Shoulders L1/L2 R2/R1 */
    fill_rrect(bx + 8,  by - 18, 42, 18, 4, g_pad_btns[4] ? lit : dim, 255);
    fill_rrect(bx + 54, by - 16, 32, 16, 3, g_pad_btns[6] ? lit : dim, 255);
    fill_rrect(bx + 114, by - 16, 32, 16, 3, g_pad_btns[7] ? lit : dim, 255);
    fill_rrect(bx + 150, by - 18, 42, 18, 4, g_pad_btns[5] ? lit : dim, 255);
    draw_text_centered_sz(bx + 29, by - 17, "L1", 0, (Color){255,255,255}, 255, 36);
    draw_text_centered_sz(bx + 70, by - 16, "L2", 0, (Color){255,255,255}, 255, 28);
    draw_text_centered_sz(bx + 130, by - 16, "R2", 0, (Color){255,255,255}, 255, 28);
    draw_text_centered_sz(bx + 171, by - 17, "R1", 0, (Color){255,255,255}, 255, 36);

    /* Side Xbox 360 XInput mapping legends */
    draw_text_sz(22, 146, "XBOX 360 XINPUT", 0, badge, 255);
    draw_text_sz(22, 174, "L1 -> LB", 0, th->text, 255);
    draw_text_sz(22, 198, "L2 -> LT (Inner Left)", 0, th->text, 255);
    draw_text_sz(22, 228, "D-Pad -> Left Stick", 0, th->accent, 255);
    draw_text_sz(22, 250, "FN+SEL -> Stick / Hat", 0, th->muted, 255);
    draw_text_sz(22, 272, "         / Both", 0, th->muted, 255);
    if (g_console_has_shared_sticks) {
        draw_text_sz(22, 310, "Note: R36S V2.7 clone", 0, th->muted, 255);
        draw_text_sz(22, 330, "sticks share PCB traces", 0, th->muted, 255);
        draw_text_sz(22, 350, "with D-Pad & ABXY.", 0, th->muted, 255);
    } else {
        draw_text_sz(22, 310, "Independent dual sticks", 0, th->muted, 255);
        draw_text_sz(22, 330, "via ADC/EV_ABS.", 0, th->muted, 255);
    }

    draw_text_sz(446, 146, "RIGHT SIDE", 0, badge, 255);
    draw_text_sz(446, 174, "R1 -> RB", 0, th->text, 255);
    draw_text_sz(446, 198, "R2 -> RT (Inner Right)", 0, th->text, 255);
    draw_text_sz(446, 228, "A -> A      B -> B", 0, th->text, 255);
    draw_text_sz(446, 250, "X -> X      Y -> Y", 0, th->text, 255);
    draw_text_sz(446, 286, "Rocket League Ready:", 0, th->accent, 255);
    draw_text_sz(446, 308, "R2 = Drive (RT)", 0, th->muted, 255);
    draw_text_sz(446, 330, "L2 = Brake (LT)", 0, th->muted, 255);
    draw_text_sz(446, 352, "L-Pad = Steer (LX/LY)", 0, th->muted, 255);

    fill_rrect(bx, by, bw, bh, 22, body, 255);
    fill_rrect(bx + 18, by + 18, bw - 36, 108, 8, (Color){18, 20, 24}, 255);
    draw_text_centered_sz(bx + bw / 2, by + 48, "XINPUT", 2, badge, 255, 140);
    draw_text_centered_sz(bx + bw / 2, by + 84, "045E:028E XBOX 360", 0, (Color){180, 184, 194}, 255, 150);

    /* D-Pad */
    fill_rrect(bx + 48, by + 148, 18, 52, 4, dim, 255);
    fill_rrect(bx + 31, by + 165, 52, 18, 4, dim, 255);
    if (g_pad_up) fill_rrect(bx + 48, by + 148, 18, 18, 3, lit, 255);
    if (g_pad_dn) fill_rrect(bx + 48, by + 182, 18, 18, 3, lit, 255);
    if (g_pad_lt) fill_rrect(bx + 31, by + 165, 18, 18, 3, lit, 255);
    if (g_pad_rt) fill_rrect(bx + 65, by + 165, 18, 18, 3, lit, 255);

    /* Black FN */
    fill_circle(bx + 100, by + 188, 9, g_pad_btns[10] ? lit : (Color){14, 14, 16}, 255);

    /* Colored ABXY */
    fill_circle(bx + 146, by + 154, 10, g_pad_btns[2] ? (Color){80, 150, 255} : (Color){32, 68, 140}, 255);  /* X */
    fill_circle(bx + 168, by + 174, 10, g_pad_btns[0] ? (Color){255, 90, 90}  : (Color){140, 32, 36}, 255);  /* A */
    fill_circle(bx + 124, by + 174, 10, g_pad_btns[3] ? (Color){80, 220, 120} : (Color){30, 110, 56}, 255);  /* Y */
    fill_circle(bx + 146, by + 194, 10, g_pad_btns[1] ? (Color){255, 224, 71} : (Color){150, 122, 24}, 255); /* B */

    /* Analog sticks */
    fill_circle(bx + 54, by + 248, 22, dim, 255);
    fill_circle(bx + 54 + (int)(g_pad_lx * 11.0f), by + 248 + (int)(g_pad_ly * 11.0f), 11, (Color){110, 118, 130}, 255);
    fill_circle(bx + 146, by + 248, 22, dim, 255);
    fill_circle(bx + 146 + (int)(g_pad_rx * 11.0f), by + 248 + (int)(g_pad_ry * 11.0f), 11, (Color){110, 118, 130}, 255);

    /* SELECT / START */
    fill_rrect(bx + 78, by + 236, 18, 8, 3, g_pad_btns[8] ? lit : dim, 255);
    fill_rrect(bx + 104, by + 236, 18, 8, 3, g_pad_btns[9] ? lit : dim, 255);

    /* Active profile, layout & turbo pills */
    {
        PadProfile *ap = &g_pad_profs[g_pad_prof_idx];
        static const char *lay_short[3] = { "XBOX", "NINT", "PS" };
        char pb[24]; snprintf(pb, sizeof pb, "P%d %s", g_pad_prof_idx + 1, lay_short[ap->layout % 3]);
        fill_rrect(22, 68, 88, 22, 11, th->chip_bg, 255);
        stroke_rrect(22, 68, 88, 22, 11, 1, badge, 255);
        draw_text_centered_sz(66, 71, pb, 0, th->text, 255, 80);
        if (ap->turbo_hz > 0) {
            char tb[24]; snprintf(tb, sizeof tb, "TURBO %dHz", ap->turbo_hz);
            fill_rrect(SCR_W - 122, 68, 100, 22, 11, (Color){245, 198, 48}, 255);
            draw_text_centered_sz(SCR_W - 72, 71, tb, 0, (Color){17, 17, 17}, 255, 92);
        }
    }

    if (g_pad_menu_open) {
        PadProfile *ap = &g_pad_profs[g_pad_prof_idx];
        static const char *lay_names[3]  = { "Xbox (Position)", "Nintendo (Label)", "PlayStation" };
        static const char *dpad_names[3] = { "Left Stick", "D-Pad", "Both" };
        static const char *btn_names[11] = { "A", "B", "X", "Y", "LB", "RB", "LT", "RT", "SEL", "ST", "FN" };
        fill_rect(0, 0, SCR_W, SCR_H, (Color){0, 0, 0}, 168);
        int mx = 70, my = 54, mw = 500, mh = 368;
        fill_rrect(mx + 5, my + 5, mw, mh, 14, (Color){17, 17, 17}, 255);
        fill_rrect(mx, my, mw, mh, 14, th->modal_bg, 255);
        stroke_rrect(mx, my, mw, mh, 14, 3, th->accent, 255);
        draw_text_sz(mx + 22, my + 16, "Controller Profiles & Mapping", 2, th->text, 255);
        draw_text_sz(mx + mw - 124, my + 22, "B Save & Close", 0, th->muted, 255);
        fill_rect(mx + 18, my + 48, mw - 36, 1, th->divider, 255);

        const char *rlabels[7] = { "Profile", "Button Layout", "D-Pad Mode", "Turbo Speed", "Turbo Buttons", "Remap Button", "Reset Profile" };
        for (int r = 0; r < 7; r++) {
            int ry = my + 60 + r * 42;
            int sel = (r == g_pad_menu_row);
            if (sel) {
                fill_rrect(mx + 16, ry, mw - 32, 36, 8, th->chip_bg, 255);
                stroke_rrect(mx + 16, ry, mw - 32, 36, 8, 2, th->accent, 255);
            }
            draw_text_sz(mx + 28, ry + 10, rlabels[r], 0, th->text, 255);
            char vb[96] = "";
            if (r == 0) snprintf(vb, sizeof vb, "<  Profile %d / 4  >", g_pad_prof_idx + 1);
            else if (r == 1) snprintf(vb, sizeof vb, "<  %s  >", lay_names[ap->layout % 3]);
            else if (r == 2) snprintf(vb, sizeof vb, "<  %s  >", dpad_names[ap->dpad_mode % 3]);
            else if (r == 3) {
                if (ap->turbo_hz == 0) snprintf(vb, sizeof vb, "<  Off  >");
                else snprintf(vb, sizeof vb, "<  %d Hz  >", ap->turbo_hz);
            } else if (r == 4) {
                int b = g_pad_menu_btn % 8;
                snprintf(vb, sizeof vb, "< %s : %s >  (A Toggle)", btn_names[b], (ap->turbo_mask & (1u << b)) ? "ON" : "OFF");
            } else if (r == 5) {
                int b = g_pad_menu_btn % 11;
                snprintf(vb, sizeof vb, "< %s -> %s >  (A Next)", btn_names[b], btn_names[ap->map[b] % 11]);
            } else {
                snprintf(vb, sizeof vb, "Press A to reset P%d", g_pad_prof_idx + 1);
            }
            int vw = text_width_sz(vb, 0);
            draw_text_sz(mx + mw - 28 - vw, ry + 10, vb, 0, sel ? th->accent : th->muted, 255);
        }
        draw_footer(th, "U/D Option   L/R Change   A Toggle/Cycle   B Save & Close");
        return;
    }

    draw_footer(th, "Hold FN Menu   FN+START Deck   2xFN Screen Off   Hold SEL+ST Exit");
}

static void music_wheel_update(float lx, float ly) {
    if (g_music_pid <= 0) { g_wheel_active = 0; g_music_tilt_dir = 0; return; }
    uint64_t now = now_ms();
    /* Intuitive linear horizontal tilt seek (Left Stick Left/Right -> ±10s, hold to repeat) */
    if (fabsf(lx) >= 0.65f && fabsf(ly) <= 0.45f) {
        int nd = (lx > 0.0f) ? 1 : -1;
        if (nd != g_music_tilt_dir) {
            g_music_tilt_dir = nd;
            g_music_tilt_next_ms = now + 300;
            music_seek_rel(nd * 10);
        }
        g_wheel_active = 0;
        g_wheel_accum = 0.0f;
        return;
    } else if (fabsf(lx) < 0.45f) {
        g_music_tilt_dir = 0;
    }
    /* Classic iPod circular Click-Wheel spin scrub (±5s per tick) */
    float r2 = lx * lx + ly * ly;
    if (r2 < 0.22f) {
        g_wheel_active = 0;
        g_wheel_accum = 0.0f;
        return;
    }
    float ang = atan2f(ly, lx);
    if (!g_wheel_active) {
        g_wheel_active = 1;
        g_wheel_prev_ang = ang;
        g_wheel_accum = 0.0f;
        return;
    }
    float d = ang - g_wheel_prev_ang;
    if (d > 3.14159265f) d -= 6.2831853f;
    else if (d < -3.14159265f) d += 6.2831853f;
    g_wheel_prev_ang = ang;
    g_wheel_accum += d;
    const float step = 0.42f; /* ~24 deg per iPod click-wheel tick */
    while (g_wheel_accum >= step) { g_wheel_accum -= step; music_seek_rel(5); }
    while (g_wheel_accum <= -step) { g_wheel_accum += step; music_seek_rel(-5); }
}

static void draw_cover_quad(int cx, int cy, int qw, int h_left, int h_right, const uint8_t *rgb, float shade, int with_refl, Color floor_bg) {
    if (!rgb || qw < 4) return;
    int x0 = cx - qw / 2;
    for (int dx = 0; dx < qw; dx++) {
        int px = x0 + dx;
        if (px < 0 || px >= SCR_W) continue;
        float u = (float)dx / (float)(qw - 1);
        int ch = h_left + (int)((h_right - h_left) * u);
        int top = cy - ch / 2;
        int sx = (dx * CF_SZ) / qw;
        if (sx >= CF_SZ) sx = CF_SZ - 1;
        for (int dy = 0; dy < ch; dy++) {
            int py = top + dy;
            if ((unsigned)py >= SCR_H) continue;
            int sy = (dy * CF_SZ) / ch;
            const uint8_t *p = rgb + (sy * CF_SZ + sx) * 3;
            Color c = { (uint8_t)(p[0] * shade), (uint8_t)(p[1] * shade), (uint8_t)(p[2] * shade) };
            put_px(px, py, c, 255);
        }
        /* Glossy floor reflection underneath Cover Flow card */
        if (with_refl) {
            int rh = ch / 2;
            if (rh > 58) rh = 58;
            int bot = top + ch;
            for (int ry = 0; ry < rh; ry++) {
                int py = bot + 2 + ry;
                if ((unsigned)py >= SCR_H) break;
                int sy = CF_SZ - 1 - (ry * CF_SZ) / ch;
                if (sy < 0) sy = 0;
                float a = (1.0f - (float)ry / (float)rh) * 0.42f * shade;
                const uint8_t *p = rgb + (sy * CF_SZ + sx) * 3;
                Color rc = {
                    (uint8_t)(floor_bg.r + (p[0] - floor_bg.r) * a),
                    (uint8_t)(floor_bg.g + (p[1] - floor_bg.g) * a),
                    (uint8_t)(floor_bg.b + (p[2] - floor_bg.b) * a)
                };
                put_px(px, py, rc, 255);
            }
        }
    }
}

static void draw_ipod_gloss_bar(const char *title, int is_dark, int paused, int show_out) {
    /* Authentic iPod Classic 6th/7th Gen brushed metallic vertical gradient header */
    for (int y = 0; y < 44; y++) {
        float t = (float)y / 43.0f;
        uint8_t r, g, b;
        if (is_dark) {
            r = (uint8_t)(82 - 44 * t); g = (uint8_t)(86 - 46 * t); b = (uint8_t)(94 - 48 * t);
        } else {
            r = (uint8_t)(242 - 58 * t); g = (uint8_t)(245 - 56 * t); b = (uint8_t)(250 - 52 * t);
        }
        fill_rect(0, y, SCR_W, 1, (Color){ r, g, b }, 255);
    }
    fill_rect(0, 43, SCR_W, 1, is_dark ? (Color){22, 24, 28} : (Color){142, 148, 158}, 255);

    Color fg = is_dark ? (Color){248, 250, 255} : (Color){24, 28, 36};
    Color sub = is_dark ? (Color){188, 194, 206} : (Color){82, 88, 98};
    Color blue = (Color){42, 148, 248};
    if (paused) {
        fill_rect(22, 14, 4, 15, blue, 255);
        fill_rect(30, 14, 4, 15, blue, 255);
    } else {
        for (int dy = 0; dy < 15; dy++) {
            int w = (dy <= 7) ? (dy * 2 + 1) : ((14 - dy) * 2 + 1);
            fill_rect(22, 14 + dy, w > 13 ? 13 : w, 1, blue, 255);
        }
    }
    draw_text_centered_sz(SCR_W / 2, 11, title, 1, fg, 255, 240);

    if (show_out) {
        const char *out_b = g_speaker_on ? "SPK" : "HP";
        fill_rrect(SCR_W - 144, 11, 38, 20, 10, g_speaker_on ? (is_dark ? (Color){44, 48, 56} : (Color){206, 212, 222}) : blue, 255);
        draw_text_centered_sz(SCR_W - 125, 13, out_b, 0, g_speaker_on ? sub : (Color){255, 255, 255}, 255, 34);
    }
    /* Iconic glossy green iPod Classic battery pill */
    int bx = SCR_W - 58, by = 13;
    fill_rrect(bx, by, 34, 17, 3, is_dark ? (Color){32, 34, 38} : (Color){222, 226, 232}, 255);
    stroke_rrect(bx, by, 34, 17, 3, 1, is_dark ? (Color){168, 174, 184} : (Color){108, 114, 124}, 255);
    fill_rect(bx + 34, by + 5, 3, 7, is_dark ? (Color){168, 174, 184} : (Color){108, 114, 124}, 255);
    int bw = (28 * g_bat_smooth) / 100;
    if (bw < 2) bw = 2;
    Color btop = g_bat_smooth < 20 ? (Color){255, 120, 110} : (Color){132, 232, 92};
    Color bbot = g_bat_smooth < 20 ? (Color){210, 44, 44} : (Color){48, 174, 36};
    fill_rect(bx + 3, by + 3, bw, 5, btop, 255);
    fill_rect(bx + 3, by + 8, bw, 6, bbot, 255);
}

static void render_ipod_cover_flow(const Theme *th) {
    (void)th;
    /* Authentic glossy dark Cover Flow stage */
    Color floor_c = (Color){12, 14, 18};
    for (int y = 0; y < SCR_H; y++) {
        uint8_t v = (y < 290) ? (uint8_t)(28 - (y * 16) / 290) : (uint8_t)(12 + ((y - 290) * 18) / (SCR_H - 290));
        fill_rect(0, y, SCR_W, 1, (Color){ v, (uint8_t)(v + 2), (uint8_t)(v + 5) }, 255);
    }
    draw_ipod_gloss_bar("Cover Flow", 1, g_music_pid <= 0 || g_music_paused, 1);

    if (g_media_count == 0) {
        draw_text_centered_sz(SCR_W / 2, 220, "No music found.", 1, (Color){190, 196, 206}, 255, 360);
        return;
    }

    int cur = g_media_sel;
    int cy = 204;
    /* Back-to-front painter's order for 3 flanking albums on each side + center focal cover */
    for (int d = 3; d >= 1; d--) {
        int li = (cur - d + g_media_count * 4) % g_media_count;
        int ri = (cur + d + g_media_count * 4) % g_media_count;
        float sh = d == 1 ? 0.72f : (d == 2 ? 0.48f : 0.28f);
        int qw = d == 1 ? 66 : (d == 2 ? 52 : 42);
        int h_in = d == 1 ? 148 : (d == 2 ? 128 : 112);
        int h_out = d == 1 ? 174 : (d == 2 ? 150 : 130);
        int dx = 128 + d * 48;
        if (g_media_count > d * 2 || d == 1) {
            draw_cover_quad(SCR_W / 2 - dx, cy, qw, h_out, h_in, cf_get_thumb(li), sh, 1, floor_c);
            draw_cover_quad(SCR_W / 2 + dx, cy, qw, h_in, h_out, cf_get_thumb(ri), sh, 1, floor_c);
        }
    }
    /* Crisp front-facing center album cover + reflection */
    const uint8_t *center_art = cf_get_thumb(cur);
    if (center_art) {
        int asz = 192, ax = (SCR_W - asz) / 2, ay = cy - asz / 2;
        fill_rect(ax - 3, ay - 3, asz + 6, asz + 6, (Color){248, 250, 255}, 255);
        draw_cover_quad(SCR_W / 2, cy, asz, asz, asz, center_art, 1.0f, 1, floor_c);
    }

    /* Centered song title + muted track number below Cover Flow stage */
    const char *base = strrchr(g_media_paths[cur], '/');
    base = base ? base + 1 : g_media_paths[cur];
    char title_buf[128];
    snprintf(title_buf, sizeof title_buf, "%s", base);
    char *dot = strrchr(title_buf, '.'); if (dot) *dot = '\0';
    draw_text_centered_sz(SCR_W / 2, 378, title_buf, 2, (Color){252, 252, 255}, 255, SCR_W - 60);
    char sub[64];
    snprintf(sub, sizeof sub, "Track %d of %d%s", cur + 1, g_media_count, (g_music_idx == cur && g_music_pid > 0 && !g_music_paused) ? "   -   Playing" : "");
    draw_text_centered_sz(SCR_W / 2, 408, sub, 0, (Color){168, 174, 188}, 255, 360);

    fill_rect(18, 438, SCR_W - 36, 1, (Color){44, 48, 58}, 255);
    draw_text_centered_sz(SCR_W / 2, 449, "L / Left Prev   R / Right Next   A Play   Y Now Playing   B List", 0, (Color){168, 174, 188}, 255, SCR_W - 24);
}

static void render_ipod_now_playing(const Theme *th) {
    if (g_music_view == 3) {
        render_ipod_cover_flow(th);
        return;
    }
    int is_dark = (g_dark != 0);
    int is_glow = (g_dark == 2 || g_theme_glow);
    Color bg     = (g_dark == 2) ? (Color){12, 14, 18} : (is_dark ? (Color){16, 18, 22} : (Color){252, 252, 254});
    Color fg     = is_dark ? (Color){250, 250, 255} : (Color){20, 22, 28};
    Color sub    = is_dark ? (Color){166, 172, 186} : (Color){108, 114, 124};
    Color line_c = is_dark ? (Color){52, 56, 68} : (Color){202, 208, 218};
    Color prog_bg= is_dark ? (Color){42, 46, 56} : (Color){228, 232, 238};
    Color prog_a = (Color){62, 162, 255};
    Color prog_hi= (Color){158, 214, 255};

    fill_screen(bg);
    draw_ipod_gloss_bar(g_music_view == 2 ? "Lyrics" : "Now Playing", is_dark, g_music_paused, 1);

    int cur_lrc = lrc_current_index();

    if (g_music_view == 2 && g_lrc_count > 0) {
        /* Full-screen synced .lrc Lyrics view (only reachable when .lrc exists!) */
        int tx = 28, ty = 58;
        const uint8_t *art = g_music_cover ? g_music_cover : cf_get_thumb(g_music_idx);
        int asz = g_music_cover ? MUSIC_COV_SZ : CF_SZ;
        if (art) blit_rgb_rrect(tx, ty, 52, 52, 6, art, asz, asz);
        draw_text_clipped(tx + 66, ty + 6, g_music_title[0] ? g_music_title : "Untitled", 2, fg, 255, 480);
        draw_text_clipped(tx + 66, ty + 32, g_music_artist[0] ? g_music_artist : "Arcadia Music", 0, sub, 255, 480);
        fill_rect(28, 120, SCR_W - 56, 1, line_c, 255);

        for (int off = -3; off <= 3; off++) {
            int li = cur_lrc + off;
            if (li < 0 || li >= g_lrc_count) continue;
            int ly = 236 + off * 32;
            if (off == 0) {
                fill_rrect(36, ly - 5, SCR_W - 72, 30, 6, is_dark ? (Color){34, 46, 68} : (Color){222, 238, 255}, 255);
                draw_text_centered_sz(SCR_W / 2, ly + 2, g_lrc[li].text, 1, prog_a, 255, SCR_W - 96);
            } else {
                uint8_t a = (abs(off) == 1) ? 210 : (abs(off) == 2 ? 140 : 88);
                draw_text_centered_sz(SCR_W / 2, ly + 4, g_lrc[li].text, 0, sub, a, SCR_W - 96);
            }
        }
    } else {
        /* Authentic horizontal iPod Classic 6th/7th Gen Split Now Playing */
        int ax = 40, ay = 80, asz = MUSIC_COV_SZ;
        const uint8_t *art = g_music_cover ? g_music_cover : cf_get_thumb(g_music_idx);
        int art_src_sz = g_music_cover ? MUSIC_COV_SZ : CF_SZ;
        if (is_glow) {
            Color g4[4] = { g_music_glow, g_music_glow, g_music_glow, g_music_glow };
            draw_tile_ambilight(ax, ay, asz, g4, 1);
        }
        fill_rrect(ax + 2, ay + 4, asz, asz, 4, (Color){0, 0, 0}, is_dark ? 110 : 38);
        if (art) {
            blit_rgb_rrect(ax, ay, asz, asz, 4, art, art_src_sz, art_src_sz);
            /* Authentic glossy mirror floor reflection underneath album cover */
            for (int ry = 0; ry < 48; ry++) {
                int sy = art_src_sz - 1 - (ry * art_src_sz) / asz;
                if (sy < 0) sy = 0;
                uint8_t alpha = (uint8_t)((48 - ry) * (is_dark ? 82 : 64) / 48);
                for (int rx = 0; rx < asz; rx += 2) {
                    int sx = (art_src_sz == asz) ? rx : (rx * art_src_sz) / asz;
                    const uint8_t *p = art + (sy * art_src_sz + sx) * 3;
                    Color rc = { p[0], p[1], p[2] };
                    put_px(ax + rx, ay + asz + 2 + ry, rc, alpha);
                    put_px(ax + rx + 1, ay + asz + 2 + ry, rc, alpha);
                }
            }
        }

        /* Right pane: spacious iPod Classic Title / Artist / Album (+ lyrics ONLY if .lrc exists!) */
        int rx = 286, rw = SCR_W - rx - 30;
        int meta_y = (g_lrc_count > 0 && cur_lrc >= 0) ? 88 : 134;
        draw_text_clipped(rx, meta_y, g_music_title[0] ? g_music_title : "Untitled", 3, fg, 255, rw);
        draw_text_clipped(rx, meta_y + 38, g_music_artist[0] ? g_music_artist : "Arcadia Music", 2, sub, 255, rw);
        if (g_music_album[0]) draw_text_clipped(rx, meta_y + 70, g_music_album, 1, sub, 200, rw);
        if (g_lrc_count <= 0 || cur_lrc < 0) {
            char tr[32];
            snprintf(tr, sizeof tr, "%d of %d", g_music_idx >= 0 ? g_music_idx + 1 : 1, g_media_count > 0 ? g_media_count : 1);
            draw_text_sz(rx, meta_y + (g_music_album[0] ? 104 : 76), tr, 0, sub, 165);
        }

        if (g_lrc_count > 0 && cur_lrc >= 0) {
            fill_rect(rx, 198, rw, 1, line_c, 255);
            for (int off = 0; off <= 2; off++) {
                int li = cur_lrc + off;
                if (li < 0 || li >= g_lrc_count) continue;
                int ly = 216 + off * 32;
                if (off == 0) {
                    fill_rrect(rx - 8, ly - 5, rw + 12, 29, 6, is_dark ? (Color){32, 46, 68} : (Color){222, 238, 255}, 255);
                    draw_text_clipped(rx, ly + 2, g_lrc[li].text, 1, prog_a, 255, rw - 6);
                } else {
                    draw_text_clipped(rx, ly + 4, g_lrc[li].text, 0, sub, off == 1 ? 190 : 120, rw - 6);
                }
            }
        }

        if (g_music_seek_badge_t > 0.01f && g_music_seek_badge != 0) {
            char sb[24];
            snprintf(sb, sizeof sb, g_music_seek_badge > 0 ? ">> +%ds" : "<< %ds", g_music_seek_badge);
            fill_rrect(rx, 318, 98, 26, 13, prog_a, 255);
            draw_text_centered_sz(rx + 49, 322, sb, 0, (Color){255, 255, 255}, 255, 88);
        }
    }

    /* Bottom horizontal glossy iPod Classic aqua scrubber bar */
    int bx = 86, by = 398, bw_bar = SCR_W - 172, bh_bar = 14;
    float frac = (g_music_dur_sec > 0.1f) ? (g_music_pos_sec / g_music_dur_sec) : 0.0f;
    if (frac < 0.0f) frac = 0.0f; if (frac > 1.0f) frac = 1.0f;
    char t_el[16], t_rem[16];
    fmt_mmss(g_music_pos_sec, t_el, sizeof t_el);
    if (g_music_dur_sec > 0.1f) {
        char tmp[16]; fmt_mmss(g_music_dur_sec - g_music_pos_sec, tmp, sizeof tmp);
        snprintf(t_rem, sizeof t_rem, "-%s", tmp);
    } else snprintf(t_rem, sizeof t_rem, "--:--");

    draw_text_sz(28, 396, t_el, 0, fg, 255);
    draw_text_sz(SCR_W - 30 - text_width_sz(t_rem, 0), 396, t_rem, 0, sub, 255);

    fill_rrect(bx, by, bw_bar, bh_bar, 7, prog_bg, 255);
    int fw = (int)(bw_bar * frac);
    if (fw > 4) {
        fill_rrect(bx, by, fw, bh_bar, 7, prog_a, 255);
        fill_rrect(bx + 2, by + 1, fw - 4 > 0 ? fw - 4 : 1, 6, 3, prog_hi, 215);
    }
    stroke_rrect(bx, by, bw_bar, bh_bar, 7, 1, line_c, 220);

    fill_rect(18, 438, SCR_W - 36, 1, line_c, 255);
    draw_text_centered_sz(SCR_W / 2, 449,
        g_lrc_count > 0 ? "L/R Track   L2/R2 Seek   A Play   X HP/Spk   Y Cover Flow/Lyrics"
                        : "L/R Track   L2/R2 Seek   A Play   X HP/Spk   Y Cover Flow",
        0, sub, 255, SCR_W - 24);
}

static void render_media(const Theme *th) {
    if (g_media_tab == 1 && (g_music_view == 3 || (g_music_view > 0 && g_music_idx >= 0))) {
        render_ipod_now_playing(th);
        return;
    }
    fill_screen(th->bg);
    Color pulse = get_pulse_color(th);
    stroke_rrect(24, 23, 24, 16, 4, 2, (Color){230, 0, 18}, 255);
    draw_text_sz(58, 20, "Media", 3, th->text, 255);
    /* Tabs */
    const char *tabs[2] = { "Videos", "Music" };
    for (int t = 0; t < 2; t++) {
        int tx = 440 + t * 92;
        fill_rrect(tx, 19, 82, 28, 14, t == g_media_tab ? th->accent : th->chip_bg, 255);
        draw_text_centered_sz(tx + 41, 24, tabs[t], 0, t == g_media_tab ? (Color){255,255,255} : th->text, 255, 72);
    }
    fill_rect(18, 56, SCR_W - 36, 1, th->divider, 255);

    if (g_media_tab == 0 && !g_has_mplayer) {
        fill_rrect(40, 82, SCR_W - 80, 48, 8, th->row_sel, 255);
        draw_text_sz(56, 97, "Video playback uses MPlayer (not yet installed).", 0, th->accent, 255);
    }
    if (g_media_count == 0) {
        draw_text_centered_sz(SCR_W / 2, 220, g_media_tab == 0 ? "No videos found." : "No music found.", 1, th->muted, 255, 360);
        draw_text_centered_sz(SCR_W / 2, 252, g_media_tab == 0 ? "Drop MP4s in MTP > Videos." : "Drop MP3/OGG/WAV in Games\\music.", 0, th->muted, 255, 420);
    } else {
        int vis = (g_media_tab == 1 && g_music_pid > 0) ? 6 : 7;
        int sy0 = (g_media_tab == 0 && !g_has_mplayer) ? 142 : 70;
        for (int i = 0; i < vis && g_media_scroll + i < g_media_count; i++) {
            int idx = g_media_scroll + i;
            const char *base = strrchr(g_media_paths[idx], '/');
            base = base ? base + 1 : g_media_paths[idx];
            int ry = sy0 + i * 42;
            if (idx == g_media_sel) {
                fill_rrect(22, ry, SCR_W - 44, 36, 6, th->row_sel, 255);
                stroke_rrect(22, ry, SCR_W - 44, 36, 6, 2, pulse, 255);
            }
            if (g_media_select_mode) {
                if (g_media_marked[idx]) {
                    fill_circle(40, ry + 18, 9, (Color){10, 185, 230}, 255);
                    draw_line_aa(36.0f, (float)(ry + 18), 39.0f, (float)(ry + 21), 1.6f, (Color){255, 255, 255}, 255);
                    draw_line_aa(39.0f, (float)(ry + 21), 45.0f, (float)(ry + 14), 1.6f, (Color){255, 255, 255}, 255);
                } else {
                    stroke_rrect(31, ry + 9, 18, 18, 9, 2, th->muted, 180);
                }
                draw_text_clipped(58, ry + 9, base, 1, th->text, 255, SCR_W - 108);
            } else {
                int rsec = (g_media_tab == 0) ? vid_resume_get(g_media_paths[idx]) : 0;
                draw_text_clipped(38, ry + 9, base, 1, th->text, 255, rsec > 5 ? SCR_W - 210 : SCR_W - 88);
                if (rsec > 5) {
                    char rb[32], rfmt[16];
                    fmt_mmss((float)rsec, rfmt, sizeof rfmt);
                    snprintf(rb, sizeof rb, "Resume %s", rfmt);
                    draw_text_sz(SCR_W - 44 - text_width_sz(rb, 0), ry + 11, rb, 0, th->accent, 255);
                }
            }
        }
    }
    if (g_media_tab == 1 && g_music_pid > 0 && g_music_idx >= 0 && g_music_idx < g_media_count) {
        const char *np = strrchr(g_media_paths[g_music_idx], '/');
        np = np ? np + 1 : g_media_paths[g_music_idx];
        fill_rrect(22, 376, SCR_W - 44, 52, 10, th->modal_bg, 255);
        stroke_rrect(22, 376, SCR_W - 44, 52, 10, 2, th->accent, 255);
        fill_rrect(36, 390, 74, 24, 12, g_music_paused ? (Color){234, 168, 28} : (Color){34, 184, 112}, 255);
        draw_text_centered_sz(73, 393, g_music_paused ? "PAUSED" : "PLAYING", 0, (Color){255, 255, 255}, 255, 68);
        draw_text_clipped(122, 391, np, 1, th->text, 255, 420);
        char tr[24]; snprintf(tr, sizeof tr, "%d / %d", g_music_idx + 1, g_media_count);
        draw_text_sz(SCR_W - 92, 393, tr, 0, th->muted, 255);
    }
    if (g_media_select_mode) {
        char ftr[80];
        snprintf(ftr, sizeof ftr, "%d selected   A Toggle   X Delete   B Cancel", media_marked_count());
        draw_footer(th, ftr);
    } else if (g_media_tab == 1 && g_music_pid > 0) {
        draw_footer(th, "A Pause/Play   L/R Track   L1/R1 Tab   B Stop/Home");
    } else {
        draw_footer(th, g_media_tab == 1 && g_media_count > 0
            ? "L1/R1 Tab   A Play   Y Cover Flow   X Del (Hold: Multi)   B Home"
            : "L1/R1 Tab   A Play   X Del (Hold: Multi)   B Home");
    }
    if (g_media_confirm_del) {
        fill_rect(0, 0, SCR_W, SCR_H, (Color){0, 0, 0}, 160);
        int mw = 410, mh = 158, mx = (SCR_W - mw) / 2, my = (SCR_H - mh) / 2;
        fill_rrect(mx, my, mw, mh, 12, (Color){32, 34, 40}, 255);
        int mc = g_media_select_mode ? media_marked_count() : 1;
        char qbuf[64];
        if (mc > 1) snprintf(qbuf, sizeof qbuf, "Delete %d selected files?", mc);
        else snprintf(qbuf, sizeof qbuf, "Delete this media file?");
        draw_text_centered_sz(SCR_W / 2, my + 24, qbuf, 2, (Color){255, 255, 255}, 255, mw - 32);
        const char *btns[2] = { "Delete", "Cancel" };
        for (int i = 0; i < 2; i++) {
            int bx = mx + 28 + i * 176, by = my + 90;
            Color bgc = (i == g_media_del_sel) ? (i == 0 ? (Color){220, 58, 58} : (Color){10, 185, 230}) : (Color){54, 58, 66};
            fill_rrect(bx, by, 156, 42, 8, bgc, 255);
            draw_text_centered_sz(bx + 78, by + 11, btns[i], 1, (Color){255, 255, 255}, 255, 140);
        }
    }
}

/* ---------- Power Overlay (Switch Modal Scrim) ---------- */
static void render_power_modal(const Theme *th) {
    render_home(th);
    float ease = 1.0f - (1.0f - g_app_anim) * (1.0f - g_app_anim);
    fill_rect(0, 0, SCR_W, SCR_H, (Color){0, 0, 0}, (uint8_t)(165 * ease));
    Color pulse = get_pulse_color(th);
    int mw = 360, mh = 264;
    int mx = (SCR_W - mw) / 2, my = (SCR_H - mh) / 2;
    fill_rrect(mx, my, mw, mh, 12, th->modal_bg, 255);
    draw_power_icon(mx + 34, my + 34, 10, th->text);
    draw_text_sz(mx + 56, my + 22, "Power Options", 2, th->text, 255);
    const char *opts[4] = { "Restart Arcadia OS", "Restart Console", "Power Off", "Cancel" };
    for (int i = 0; i < 4; i++) {
        int ry = my + 66 + i * 45;
        if (i == g_power_sel) {
            fill_rrect(mx + 18, ry, mw - 36, 38, 6, th->row_sel, 255);
            stroke_rrect(mx + 18, ry, mw - 36, 38, 6, 3, pulse, 255);
        }
        draw_text_sz(mx + 32, ry + 10, opts[i], 1, i == 2 ? (Color){230, 72, 62} : th->text, 255);
    }
}

/* ---------- Confirm / Info Modals ---------- */
static void render_confirm(const Theme *th) {
    if (g_prev_screen == SCR_SETTINGS) render_settings(th);
    else render_home(th);
    fill_rect(0, 0, SCR_W, SCR_H, (Color){0, 0, 0}, 155);
    Color pulse = get_pulse_color(th);
    int mw = 440, mh = 186;
    int mx = (SCR_W - mw) / 2, my = (SCR_H - mh) / 2;
    fill_rrect(mx, my, mw, mh, 10, th->modal_bg, 255);
    draw_text_centered_sz(SCR_W / 2, my + 28, g_confirm_msg, 1, th->text, 255, mw - 40);
    const char *btns[2] = { "Confirm", "Cancel" };
    for (int i = 0; i < 2; i++) {
        int bx = mx + 36 + i * 194, by = my + 114;
        fill_rrect(bx, by, 174, 44, 6, i == g_confirm_sel ? th->row_sel : th->chip_bg, 255);
        if (i == g_confirm_sel) stroke_rrect(bx, by, 174, 44, 6, 3, pulse, 255);
        draw_text_centered_sz(bx + 87, by + 13, btns[i], 1, i == g_confirm_sel ? th->accent : th->text, 255, 160);
    }
}

static void render_info(const Theme *th) {
    if (g_prev_screen == SCR_OPTIONS) render_options_modal(th);
    else render_home(th);
    fill_rect(0, 0, SCR_W, SCR_H, (Color){0, 0, 0}, 145);
    Color pulse = get_pulse_color(th);
    int mw = 420, mh = 250;
    int mx = (SCR_W - mw) / 2, my = (SCR_H - mh) / 2;
    fill_rrect(mx, my, mw, mh, 10, th->modal_bg, 255);
    draw_text_centered_sz(SCR_W / 2, my + 20, g_info_title, 2, th->text, 255, mw - 36);
    fill_rect(mx + 22, my + 56, mw - 44, 1, th->divider, 255);
    for (int i = 0; i < g_info_count; i++)
        draw_text_clipped(mx + 26, my + 74 + i * 32, g_info_lines[i], 0, th->text, 255, mw - 52);
    draw_text_centered_sz(SCR_W / 2, my + mh - 38, "Press A or B to close", 0, pulse, 255, 300);
}

/* ---------- Real Linux s2idle Sleep (ONLY Power button wakes!) ---------- */
static void present_fb(void);
static void fade_to_black(int steps);
static void backlight_off_all(void) {
    glob_t g;
    if (glob("/sys/class/backlight/*", 0, NULL, &g) == 0) {
        for (size_t i = 0; i < g.gl_pathc; i++) {
            char bp[160];
            snprintf(bp, sizeof bp, "%s/brightness", g.gl_pathv[i]);
            write_str_file(bp, "0\n");
        }
        globfree(&g);
    }
    write_str_file("/sys/class/backlight/r36s-avp/brightness", "0\n");
}

static void enter_real_sleep(void) {
    /* Debounce so wake press never immediately re-triggers sleep */
    if (g_last_wake_ms != 0 && now_ms() - g_last_wake_ms < 600) return;
    save_config();
    sync();

    /* Smooth fade out to black */
    if (g_fb_ready) fade_to_black(6);

    /* Backlight off on ALL devices (never call FBIOBLANK - that flashes the boot logo!) */
    backlight_off_all();
    drain_input_events();
    usleep(220000);

    /* Real suspend-to-idle; kernel wakes only on Power IRQ */
    uint64_t sleep_start = now_ms();
    int rc = write_str_file("/sys/power/state", "freeze\n");
    if (rc != 0) rc = write_str_file("/sys/power/state", "mem\n");
    if (rc != 0) {
        /* Strict fallback: ONLY fresh KEY_POWER press wakes the console; auto power-off after g_sleep_off_min */
        drain_input_events();
        int awake = 0;
        while (!awake) {
            struct input_event ev;
            for (int i = 0; i < g_ev_n; i++) {
                while (read(g_ev_fds[i], &ev, sizeof ev) == (ssize_t)sizeof ev) {
                    if (ev.type == EV_KEY && ev.value == 1 && ev.code == KEY_POWER)
                        awake = 1;
                }
            }
            if (g_sleep_off_min > 0 && now_ms() - sleep_start >= (uint64_t)g_sleep_off_min * 60000ULL) {
                sync();
                reboot(RB_POWER_OFF);
            }
            usleep(60000);
        }
    }

    /* Consume wake release/bounce events & restore EXACT saved brightness cleanly */
    drain_input_events();
    g_pwr_held = 0;
    g_pwr_long_fired = 0;
    g_a_held = 0;
    g_a_long_fired = 0;
    g_fn_held = 0;
    g_last_wake_ms = now_ms();
    g_last_input_ms = g_last_wake_ms;
    g_screen_dimmed = 0;
    g_pad_screen_off = 0;
    usleep(120000);
    apply_brightness(g_brightness);
    hw_apply_speaker(g_speaker_on);
    hw_apply_volume(g_volume);
    usleep(150000);
    apply_brightness(g_brightness);
    g_status_last_ms = 0;
    g_fade_in_t = 1.0f;
    g_need_full_redraw = 1;
}

/* ---------- iOS-style frosted glass "slide to power off" overlay ---------- */
static void render_slide_power(const Theme *th) {
    if (g_prev_screen == SCR_SETTINGS) render_settings(th);
    else if (g_prev_screen == SCR_ALBUM) render_album(th);
    else if (g_prev_screen == SCR_FILES) render_files(th);
    else if (g_prev_screen == SCR_CINEMA) render_cinema(th);
    else if (g_prev_screen == SCR_BROWSER) render_browser(th);
    else if (g_prev_screen == SCR_MEDIA) render_media(th);
    else render_home(th);

    float ease = 1.0f - (1.0f - g_app_anim) * (1.0f - g_app_anim);
    /* Full-screen dark black tint (no modal box!) */
    fill_rect(0, 0, SCR_W, SCR_H, (Color){0, 0, 0}, (uint8_t)(205 * ease));

    /* Centered frosted white pill track */
    int tw = 360, thh = 74;
    int tx = (SCR_W - tw) / 2, ty = (SCR_H - thh) / 2 - 12;
    int kr = 30;
    int max_dx = tw - kr * 2 - 14;
    int kx = tx + kr + 7 + (int)(g_slide_pos * (float)max_dx);
    int ky = ty + thh / 2;

    fill_rrect(tx, ty, tw, thh, 37, (Color){242, 244, 248}, (uint8_t)(222 * ease));
    /* Red fill for the swiped area behind the knob */
    if (g_slide_pos > 0.01f) {
        int rw = (kx + kr + 7) - tx;
        if (rw > tw) rw = tw;
        if (rw < thh) rw = thh;
        fill_rrect(tx, ty, rw, thh, 37, (Color){230, 42, 46}, (uint8_t)(235 * ease));
    }
    if (g_slide_pos < 0.7f) {
        uint8_t ta = (uint8_t)((1.0f - g_slide_pos / 0.7f) * 235.0f * ease);
        draw_text_centered_sz(SCR_W / 2 + 28, ty + 23, "slide to power off", 2, (Color){108, 112, 118}, ta, 260);
    }

    /* Crisp white circular knob with red power symbol */
    fill_circle(kx, ky + 1, kr, (Color){0, 0, 0}, (uint8_t)(48 * ease));
    fill_circle(kx, ky, kr, (Color){255, 255, 255}, (uint8_t)(255 * ease));
    draw_power_icon(kx, ky, 12, (Color){232, 20, 28});

    /* Subtle tiny caption line directly underneath (exact iOS style!) */
    draw_text_centered_sz(SCR_W / 2, ty + thh + 18, "A  Sleep     Y  Restart     B  Cancel", 0, (Color){192, 196, 204}, (uint8_t)(210 * ease), 420);
}

static void render_volume_hud(const Theme *th) {
    (void)th;
    if (g_bri_hud_t > 0.01f) {
        uint8_t a = g_bri_hud_t < 0.35f ? (uint8_t)(g_bri_hud_t / 0.35f * 245.0f) : 245;
        int vx = 24, vy = 18, vw = 232, vh = 44;
        fill_rrect(vx, vy, vw, vh, 22, (Color){28, 30, 36}, a);
        char bt[16];
        snprintf(bt, sizeof bt, "%d%%", g_brightness);
        draw_text_sz(vx + 16, vy + 12, bt, 0, (Color){255, 255, 255}, a);
        int bx = vx + 66, by = vy + 18, bw = vw - 84, bh = 8;
        fill_rrect(bx, by, bw, bh, 4, (Color){84, 88, 98}, a);
        int fw = (bw * g_brightness) / 100;
        if (fw > 0) fill_rrect(bx, by, fw, bh, 4, (Color){250, 206, 68}, a);
        return;
    }
    if (g_vol_hud_t <= 0.01f) return;
    uint8_t a = g_vol_hud_t < 0.35f ? (uint8_t)(g_vol_hud_t / 0.35f * 245.0f) : 245;
    int vx = 24, vy = 18, vw = 216, vh = 44;
    fill_rrect(vx, vy, vw, vh, 22, (Color){28, 30, 36}, a);
    /* Crisp speaker bar + percentage / MUTE */
    char vt[16];
    if (g_volume <= 0) snprintf(vt, sizeof vt, "MUTE");
    else snprintf(vt, sizeof vt, "%d%%", g_volume);
    draw_text_sz(vx + 16, vy + 12, vt, 0, g_volume <= 0 ? (Color){255, 110, 110} : (Color){255, 255, 255}, a);
    int bx = vx + 68, by = vy + 18, bw = vw - 86, bh = 8;
    fill_rrect(bx, by, bw, bh, 4, (Color){84, 88, 98}, a);
    int fw = (bw * g_volume) / 100;
    if (fw > 0) fill_rrect(bx, by, fw, bh, 4, (Color){10, 185, 230}, a);
}

static void render_charging_overlay(void) {
    if (g_charge_anim_t <= 0.01f) return;
    float fade = g_charge_anim_t > 2.2f ? (2.6f - g_charge_anim_t) / 0.4f : (g_charge_anim_t < 0.5f ? g_charge_anim_t / 0.5f : 1.0f);
    if (fade < 0.0f) fade = 0.0f;
    if (fade > 1.0f) fade = 1.0f;
    uint8_t bg_a = (uint8_t)(fade * 218.0f);
    fill_rect(0, 0, SCR_W, SCR_H, (Color){10, 14, 18}, bg_a);

    int cx = SCR_W / 2, cy = SCR_H / 2 - 8;
    /* One UI thicker rotating emerald-cyan charging ring */
    stroke_circle(cx, cy, 68, 12.0f, (Color){38, 48, 56}, (uint8_t)(fade * 255.0f));
    float head = g_pulse_t * 4.2f;
    for (int k = 0; k < 34; k++) {
        float ang = head - (float)k * 0.09f;
        float t = 1.0f - (float)k / 34.0f;
        Color col = { (uint8_t)(16 + 34 * t), (uint8_t)(185 + 58 * t), (uint8_t)(145 + 78 * t) };
        int px = cx + (int)(cosf(ang) * 68.0f);
        int py = cy + (int)(sinf(ang) * 68.0f);
        fill_circle(px, py, 6, col, (uint8_t)(fade * (0.2f + 0.8f * t) * 255.0f));
    }
    /* Crisp lightning bolt + percentage INSIDE the circle */
    Color bolt = {64, 240, 180};
    draw_line_aa((float)(cx + 3), (float)(cy - 34), (float)(cx - 7), (float)(cy - 14), 2.0f, bolt, (uint8_t)(fade * 255.0f));
    draw_line_aa((float)(cx - 7), (float)(cy - 14), (float)(cx + 4), (float)(cy - 14), 2.0f, bolt, (uint8_t)(fade * 255.0f));
    draw_line_aa((float)(cx + 4), (float)(cy - 14), (float)(cx - 4), (float)(cy + 4), 2.0f, bolt, (uint8_t)(fade * 255.0f));

    char pct[16];
    snprintf(pct, sizeof pct, "%d%%", g_bat_smooth);
    draw_text_centered_sz(cx, cy + 12, pct, 3, (Color){255, 255, 255}, (uint8_t)(fade * 255.0f), 110);
    draw_text_centered_sz(cx, cy + 88, "Charging", 0, (Color){120, 225, 195}, (uint8_t)(fade * 255.0f), 160);
}

static const char *const k_osk_rows[4] = {
    "ABCDEFGHIJ",
    "KLMNOPQRST",
    "UVWXYZ0123",
    "456789 _<>"
};

static void render_search(const Theme *th) {
    render_home(th);
    fill_rect(0, 0, SCR_W, SCR_H, (Color){0, 0, 0}, 165);
    int mw = 540, mh = 324, mx = (SCR_W - mw) / 2, my = (SCR_H - mh) / 2;
    fill_rrect(mx, my, mw, mh, 14, th->modal_bg, 255);
    stroke_rrect(mx, my, mw, mh, 14, 2, th->accent, 255);
    draw_text_sz(mx + 22, my + 16, "Search All Games", 2, th->text, 255);
    char mcnt[40];
    snprintf(mcnt, sizeof mcnt, "%d match%s", g_filtered_count, g_filtered_count == 1 ? "" : "es");
    draw_text_sz(mx + mw - 24 - text_width_sz(mcnt, 0), my + 22, mcnt, 0, th->accent, 255);
    fill_rrect(mx + 20, my + 54, mw - 40, 38, 8, th->chip_bg, 255);
    stroke_rrect(mx + 20, my + 54, mw - 40, 38, 8, 2, th->divider, 255);
    draw_text_clipped(mx + 34, my + 63, g_search_query[0] ? g_search_query : "Type game or console...", 1, g_search_query[0] ? th->text : th->muted, 255, mw - 68);
    int kw = 44, kh = 38, gap = 6;
    int kx0 = mx + (mw - (10 * kw + 9 * gap)) / 2;
    int ky0 = my + 108;
    for (int r = 0; r < 4; r++) {
        for (int c = 0; c < 10; c++) {
            char ch = k_osk_rows[r][c];
            char one[2] = { ch, '\0' };
            const char *lbl = (ch == '_') ? "SP" : ((ch == '<') ? "DEL" : ((ch == '>') ? "OK" : one));
            int bx = kx0 + c * (kw + gap);
            int by = ky0 + r * (kh + gap);
            int sel = (r == g_search_row && c == g_search_col);
            fill_rrect(bx, by, kw, kh, 6, sel ? th->accent : th->circle, 255);
            if (sel) stroke_rrect(bx - 1, by - 1, kw + 2, kh + 2, 7, 2, (Color){255, 255, 255}, 255);
            draw_text_centered_sz(bx + kw / 2, by + 10, lbl, 0, sel ? (Color){255, 255, 255} : th->text, 255, kw - 4);
        }
    }
    draw_text_centered_sz(SCR_W / 2, my + mh - 28, "A Type   X Clear   Y Backspace   START Apply   B Close", 0, th->muted, 255, mw - 20);
}

static void render_frame(const Theme *th) {
    switch (g_screen) {
        case SCR_HOME:        render_home(th); break;
        case SCR_OPTIONS:     render_options_modal(th); break;
        case SCR_SETTINGS:    render_settings(th); break;
        case SCR_POWER:       render_power_modal(th); break;
        case SCR_SLIDE_POWER: render_slide_power(th); break;
        case SCR_ALBUM:       render_album(th); break;
        case SCR_FILES:       render_files(th); break;
        case SCR_CINEMA:      render_cinema(th); break;
        case SCR_BROWSER:     render_browser(th); break;
        case SCR_CONTROLLER:  render_controller(th); break;
        case SCR_MEDIA:       render_media(th); break;
        case SCR_CONFIRM:     render_confirm(th); break;
        case SCR_INFO:        render_info(th); break;
        case SCR_SLOTS:       render_slots_modal(th); break;
        case SCR_SEARCH:      render_search(th); break;
    }
    if (g_toast_t > 0.01f) {
        uint8_t ta = g_toast_t < 0.4f ? (uint8_t)(g_toast_t / 0.4f * 235.0f) : 235;
        int tw = text_width_sz(g_toast, 0) + 34;
        if (tw > SCR_W - 40) tw = SCR_W - 40;
        fill_rrect((SCR_W - tw) / 2, 68, tw, 34, 17, (Color){24, 24, 24}, ta);
        draw_text_centered_sz(SCR_W / 2, 76, g_toast, 0, (Color){255,255,255}, ta, tw - 20);
    }
    render_volume_hud(th);
    render_charging_overlay();
    if (g_flash_t > 0.01f) {
        fill_rect(0, 0, SCR_W, SCR_H, (Color){255, 255, 255}, (uint8_t)(g_flash_t * 180.0f));
    }
}

/* ---------- Presentation ---------- */
static void write_ppm(const char *path) {
    FILE *f = fopen(path, "wb");
    if (!f) return;
    fprintf(f, "P6\n%d %d\n255\n", SCR_W, SCR_H);
    for (int i = 0; i < SCR_W * SCR_H; i++) fwrite(g_fb + i * 4, 1, 3, f);
    fclose(f);
}

static uint32_t g_fb32_buf[SCR_W * SCR_H];
static int g_fb_vsync_ok = 1;
static int g_scale_w = 0, g_scale_h = 0, g_scale_ox = 0, g_scale_oy = 0, g_scale_dw = 0, g_scale_dh = 0;
static int g_scale_cleared = 0;
static uint16_t g_fb_xmap[1920];
static uint16_t g_fb_ymap[1080];

static void fb_ensure_scale_lut(void) {
    if (g_scale_w == g_fb_w && g_scale_h == g_fb_h) return;
    g_scale_w = g_fb_w;
    g_scale_h = g_fb_h;
    g_scale_cleared = 0;
    int fw = g_fb_w > 1920 ? 1920 : g_fb_w;
    int fh = g_fb_h > 1080 ? 1080 : g_fb_h;
    if (fw <= 0 || fh <= 0) { g_scale_dw = g_scale_dh = 0; return; }
    /* Aspect-locked 4:3 fit centered inside the actual panel (1:1 crisp on 854x480 SF3000!) */
    if ((long)fw * SCR_H >= (long)fh * SCR_W) {
        g_scale_dh = fh;
        g_scale_dw = (int)(((long)fh * SCR_W) / SCR_H);
    } else {
        g_scale_dw = fw;
        g_scale_dh = (int)(((long)fw * SCR_H) / SCR_W);
    }
    if (g_scale_dw > fw) g_scale_dw = fw;
    if (g_scale_dh > fh) g_scale_dh = fh;
    g_scale_ox = (fw - g_scale_dw) / 2;
    g_scale_oy = (fh - g_scale_dh) / 2;
    for (int x = 0; x < g_scale_dw; x++)
        g_fb_xmap[x] = (uint16_t)(((long)x * SCR_W) / g_scale_dw);
    for (int y = 0; y < g_scale_dh; y++)
        g_fb_ymap[y] = (uint16_t)(((long)y * SCR_H) / g_scale_dh);
}

static void present_fb(void) {
    if (!g_fb_ready || !g_fb_map) return;
    if (g_fb_vsync_ok) {
        int zero = 0;
        if (ioctl(g_fbfd, FBIO_WAITFORVSYNC, &zero) != 0) g_fb_vsync_ok = 0;
    }

    /* Fast path: native 640x480 (zero scaling overhead) */
    if (g_fb_w == SCR_W && g_fb_h == SCR_H) {
        if (g_fb_bpp == 32) {
            for (int y = 0; y < SCR_H; y++) {
                uint32_t *dst = g_fb32_buf + y * SCR_W;
                const uint8_t *src = g_fb + y * SCR_W * 4;
                for (int x = 0; x < SCR_W; x++)
                    dst[x] = 0xFF000000u | ((uint32_t)src[x*4] << 16) | ((uint32_t)src[x*4+1] << 8) | src[x*4+2];
            }
            if (g_fb_stride == SCR_W * 4) {
                memcpy(g_fb_map, g_fb32_buf, (size_t)SCR_W * (size_t)SCR_H * 4);
            } else {
                for (int y = 0; y < SCR_H; y++)
                    memcpy(g_fb_map + y * g_fb_stride, g_fb32_buf + y * SCR_W, (size_t)SCR_W * 4);
            }
        } else if (g_fb_bpp == 16) {
            for (int y = 0; y < SCR_H; y++) {
                uint16_t *dst = g_fb16 + y * SCR_W;
                const uint32_t *src = (const uint32_t *)(g_fb + y * SCR_W * 4);
                for (int x = 0; x < SCR_W; x++) {
                    uint32_t p = src[x];
                    dst[x] = (uint16_t)(((p & 0xF8u) << 8) | ((p & 0xFC00u) >> 5) | ((p & 0xF80000u) >> 19));
                }
                if (g_fb_stride == SCR_W * 2) continue;
                memcpy(g_fb_map + y * g_fb_stride, dst, (size_t)SCR_W * 2);
            }
            if (g_fb_stride == SCR_W * 2) {
                memcpy(g_fb_map, g_fb16, (size_t)SCR_W * (size_t)SCR_H * 2);
            }
        }
        return;
    }

    /* Dynamic aspect-fit scaling/centering path (e.g. 854x480 SF3000, 480x320, 720x720, 1280x720) */
    fb_ensure_scale_lut();
    if (g_scale_dw <= 0 || g_scale_dh <= 0) return;
    if (!g_scale_cleared) {
        size_t clear_bytes = (size_t)(g_fb_h > 1080 ? 1080 : g_fb_h) * (size_t)g_fb_stride;
        memset(g_fb_map, 0, clear_bytes);
        g_scale_cleared = 1;
    }
    if (g_fb_bpp == 32) {
        static uint32_t row32[1920];
        for (int y = 0; y < g_scale_dh; y++) {
            const uint8_t *src = g_fb + (size_t)g_fb_ymap[y] * SCR_W * 4;
            for (int x = 0; x < g_scale_dw; x++) {
                int sx = g_fb_xmap[x] * 4;
                row32[x] = 0xFF000000u | ((uint32_t)src[sx] << 16) | ((uint32_t)src[sx + 1] << 8) | src[sx + 2];
            }
            uint8_t *dp = g_fb_map + (size_t)(g_scale_oy + y) * g_fb_stride + (size_t)g_scale_ox * 4;
            memcpy(dp, row32, (size_t)g_scale_dw * 4);
        }
    } else if (g_fb_bpp == 16) {
        static uint16_t row16[1920];
        for (int y = 0; y < g_scale_dh; y++) {
            const uint32_t *src = (const uint32_t *)(g_fb + (size_t)g_fb_ymap[y] * SCR_W * 4);
            for (int x = 0; x < g_scale_dw; x++) {
                uint32_t p = src[g_fb_xmap[x]];
                row16[x] = (uint16_t)(((p & 0xF8u) << 8) | ((p & 0xFC00u) >> 5) | ((p & 0xF80000u) >> 19));
            }
            uint8_t *dp = g_fb_map + (size_t)(g_scale_oy + y) * g_fb_stride + (size_t)g_scale_ox * 2;
            memcpy(dp, row16, (size_t)g_scale_dw * 2);
        }
    }
}

/* ---------- Game & App Launchers ---------- */
static void fade_to_black(int steps) {
    if (!g_fb_ready) return;
    for (int f = 1; f <= steps; f++) {
        uint8_t a = (uint8_t)((f * 255) / steps);
        fill_rect(0, 0, SCR_W, SCR_H, (Color){10, 10, 12}, (uint8_t)(a / 2 + 24));
        present_fb();
        usleep(16000);
    }
    fill_screen((Color){10, 10, 12});
    present_fb();
}

static void show_notice_fb(const char *title, const char *detail, int ms) {
    const Theme *t = active_theme();
    fill_screen(t->bg);
    fill_rrect(70, 170, 500, 140, 14, t->modal_bg, 255);
    stroke_rrect(70, 170, 500, 140, 14, 2, t->accent, 255);
    draw_text_centered_sz(SCR_W / 2, 206, title, 2, t->text, 255, 460);
    draw_text_centered_sz(SCR_W / 2, 246, detail, 0, t->muted, 255, 460);
    present_fb();
    usleep((useconds_t)ms * 1000);
}

static int find_core_path(const char *core_rel, char *out, size_t out_sz) {
    if (!core_rel || !core_rel[0]) return 0;
    const char *bases[] = {
        "/sdcard/nzeus/games/cores",
        "/data/nzeus/deck/nzeus/games/cores",
        NULL
    };
    for (int i = 0; bases[i]; i++) {
        snprintf(out, out_sz, "%s/%s", bases[i], core_rel);
        if (access(out, R_OK) == 0) return 1;
    }
    /* Also allow flat .so directly in cores/ */
    const char *slash = strrchr(core_rel, '/');
    if (slash) {
        for (int i = 0; bases[i]; i++) {
            snprintf(out, out_sz, "%s/%s", bases[i], slash + 1);
            if (access(out, R_OK) == 0) return 1;
        }
    }
    return 0;
}

static int copy_to_exec_tmp(const char *src, const char *dst) {
    FILE *fi = fopen(src, "rb");
    if (!fi) return -1;
    FILE *fo = fopen(dst, "wb");
    if (!fo) { fclose(fi); return -1; }
    char buf[16384];
    size_t n;
    while ((n = fread(buf, 1, sizeof buf, fi)) > 0) fwrite(buf, 1, n, fo);
    fclose(fi);
    fclose(fo);
    chmod(dst, 0755);
    return 0;
}

static void launch_game_path(const char *path, int cidx) {
    if (!path || !path[0]) return;
    /* Record active game title so SELECT+L1 screenshots save into /sdcard/pictures/<Game>/ */
    int matched = 0;
    int matched_idx = -1;
    for (int i = 0; i < g_game_count; i++) {
        if (!strcmp(g_games[i].path, path)) {
            snprintf(g_active_game_title, sizeof g_active_game_title, "%s", g_games[i].title);
            matched = 1;
            matched_idx = i;
            break;
        }
    }
    if (!matched) snprintf(g_active_game_title, sizeof g_active_game_title, "%s", CONSOLES[cidx].full_name);
    music_stop();
    hw_apply_speaker(g_speaker_on);
    hw_apply_volume(g_volume);
    uint64_t play_start_sec = now_ms() / 1000ULL;
    snprintf(g_last_game_path, sizeof g_last_game_path, "%s", path);

    const char *cid = CONSOLES[cidx].id;
    const char *ext = strrchr(path, '.');
    char core_path[256] = "";
    int is_native = !strcmp(cid, "native");
    int is_java   = !strcmp(cid, "java");
    int is_psx    = !strcmp(cid, "psx");

    if (is_java) {
        /* Prefer full nano_j2me libretro core (MIPS32/ARM64 JIT, verified 11/11 games!), fallback to arcadia-j2me */
        if (!find_core_path(CONSOLES[cidx].core_rel, core_path, sizeof core_path) &&
            access("/usr/local/bin/arcadia-j2me", X_OK) != 0) {
            show_notice_fb("Java ME Runtime Missing", "Install nano_j2me from Manager Store", 2200);
            return;
        }
    } else if (!is_native && !is_psx) {
        const char *rel = CONSOLES[cidx].core_rel;
        if (!strcmp(cid, "pico8") && ext && !strcasecmp(ext, ".tic"))
            rel = "retro-tic80/tic80_libretro.so";
        if (!find_core_path(rel, core_path, sizeof core_path)) {
            /* Alternate core fallbacks for multi-core systems (N64, DS, PSP) */
            if (!strcmp(cid, "n64"))
                find_core_path("retro-mupen64plus-next/mupen64plus_next_libretro.so", core_path, sizeof core_path);
            else if (!strcmp(cid, "nds"))
                find_core_path("retro-desmume/desmume_libretro.so", core_path, sizeof core_path);
            else if (!strcmp(cid, "psp"))
                find_core_path("retro-ppsspp/ppsspp_xtreme_libretro.so", core_path, sizeof core_path);
        }
        if (!core_path[0]) {
            char msg[128];
            snprintf(msg, sizeof msg, "Install %s core from Manager Store", CONSOLES[cidx].label);
            show_notice_fb("Core Not Installed", msg, 2200);
            return;
        }
    }

    fade_to_black(8);
    const char *emu_bin = "/data/nzeus/deck/nzeus/games/nzeus-emulators/nzeus-emulators";
    const char *pcsx_bin = "/data/nzeus/deck/nzeus/games/nzeus-pcsx/nzeus-pcsx";
    char save_dir[256];
    snprintf(save_dir, sizeof save_dir, "/data/nzeus/deck/nzeus/games/saves/%s", cid);
    mkdir(save_dir, 0755);

    /* If Manager imported a save to the active slot over USB/SD, auto-restore it before launch */
    {
        int ex = 0, ht = 0, imp = 0; uint32_t by = 0;
        slot_stat_dir(cid, path, g_active_slot, &ex, &by, &ht, &imp);
        if (imp) slot_load_to_savedir(cid, path, g_active_slot);
    }

    pid_t pid = fork();
    if (pid == 0) {
        const Theme *t = active_theme();
        char nz_ui[160];
        snprintf(nz_ui, sizeof nz_ui, "%02x%02x%02x %02x%02x%02x %02x%02x%02x %02x%02x%02x %02x%02x%02x ffffff %02x%02x%02x %02x%02x%02x 8",
                 t->bg.r, t->bg.g, t->bg.b,
                 t->modal_bg.r, t->modal_bg.g, t->modal_bg.b,
                 t->row_sel.r, t->row_sel.g, t->row_sel.b,
                 t->divider.r, t->divider.g, t->divider.b,
                 t->accent.r, t->accent.g, t->accent.b,
                 t->text.r, t->text.g, t->text.b,
                 t->muted.r, t->muted.g, t->muted.b);
        setenv("NZ_UI", nz_ui, 1);
        setenv("NZ_GAMES_ROMS", "/sdcard/nzeus/games/roms", 1);
        setenv("NZ_GAMES_SAVES", "/data/nzeus/deck/nzeus/games/saves", 1);
        setenv("NZ_GAMES_CORES", "/sdcard/nzeus/games/cores", 1);
        setenv("ARCADIA_DARK", g_dark ? "1" : "0", 1);
        if (is_psx) {
            execl(pcsx_bin, "nzeus-pcsx", "-iso", path, (char *)NULL);
        } else if (is_native) {
            if (ext && !strcasecmp(ext, ".sh")) {
                execl("/bin/sh", "sh", path, (char *)NULL);
            } else {
                const char *tmpb = "/tmp/arcadia_native_run";
                if (copy_to_exec_tmp(path, tmpb) == 0)
                    execl(tmpb, tmpb, (char *)NULL);
            }
        } else if (is_java) {
            if (core_path[0]) {
                if (access("/usr/local/lib/arcadia/libarcadia_ff.so", R_OK) == 0)
                    setenv("LD_PRELOAD", "/usr/local/lib/arcadia/libarcadia_ff.so", 1);
                if (access(emu_bin, X_OK) == 0)
                    execl(emu_bin, "nzeus-emulators", "--play", "-m", "int", core_path, path, save_dir, (char *)NULL);
                else if (access("/usr/bin/retroarch", X_OK) == 0)
                    execl("/usr/bin/retroarch", "retroarch", "-L", core_path, path, (char *)NULL);
            }
            execl("/usr/local/bin/arcadia-j2me", "arcadia-j2me", path, (char *)NULL);
        } else if (core_path[0]) {
            /* Inject universal fast-forward shim (FN+R2/L2: 1x/1.5x/1.75x/2x/3x + top-right HUD badge) */
            if (access("/usr/local/lib/arcadia/libarcadia_ff.so", R_OK) == 0)
                setenv("LD_PRELOAD", "/usr/local/lib/arcadia/libarcadia_ff.so", 1);
            if (access(emu_bin, X_OK) == 0) {
                /* -m int uses fast exact integer scaling on 640x480 (no slow fractional CPU scaling!) */
                execl(emu_bin, "nzeus-emulators", "--play", "-m", "int", core_path, path, save_dir, (char *)NULL);
            } else if (access("/usr/bin/retroarch", X_OK) == 0) {
                execl("/usr/bin/retroarch", "retroarch", "-L", core_path, path, (char *)NULL);
            }
        }
        _exit(127);
    }
    if (pid > 0) {
        /* Watch SELECT+START (exit), SELECT+L1 (screenshot), FN+Vol (brightness), Vol (repeat + double-tap mute), 3s FN (Task Manager) while game runs */
        int sel_held = 0, st_held = 0, l1_held = 0, l1_fired = 0;
        int game_vol_rep = 0;
        uint64_t game_vol_next_ms = 0;
        uint64_t game_voldown_last_ms = 0;
        uint64_t chord_start = 0;
        uint64_t fn_hold_start = 0;
        int fn_hold_chord = 0, fn_hold_fired = 0;
        int requested_exit = 0;
        int emu_handles_vol = (!is_native && !is_java && !is_psx);
        int pre_fn_vol = g_volume;
        while (waitpid(pid, NULL, WNOHANG) == 0) {
            uint64_t tnow = now_ms();
            struct input_event ev;
            for (int i = 0; i < g_ev_n; i++) {
                while (read(g_ev_fds[i], &ev, sizeof ev) == (ssize_t)sizeof ev) {
                    if (ev.type == EV_KEY && ev.value != 2) {
                        if (ev.code == KEY_ESC) sel_held = (ev.value != 0);
                        if (ev.code == KEY_ENTER) st_held = (ev.value != 0);
                        if (ev.code == KEY_TAB) { l1_held = (ev.value != 0); if (!l1_held) l1_fired = 0; }
                        if (ev.code == KEY_MENU || ev.code == BTN_MODE) {
                            g_fn_held = (ev.value != 0);
                            if (g_fn_held) {
                                int hv = hw_read_volume(); pre_fn_vol = (hv >= 0) ? hv : g_volume;
                                fn_hold_start = tnow; fn_hold_chord = 0; fn_hold_fired = 0;
                            } else {
                                fn_hold_start = 0; fn_hold_chord = 0; fn_hold_fired = 0;
                            }
                        } else if (ev.value == 1 && g_fn_held) {
                            fn_hold_chord = 1;
                        }
                        if (ev.code == KEY_VOLUMEUP) {
                            if (ev.value == 1) {
                                if (fn_physically_held()) {
                                    apply_brightness(g_brightness + 10); save_config();
                                    if (emu_handles_vol) hw_apply_volume(pre_fn_vol);
                                } else if (!emu_handles_vol) hw_apply_volume(g_volume + 10);
                                game_vol_rep = KEY_VOLUMEUP;
                                game_vol_next_ms = tnow + 280;
                            } else if (ev.value == 0 && game_vol_rep == KEY_VOLUMEUP) {
                                game_vol_rep = 0;
                                if (!emu_handles_vol) save_config();
                            }
                        }
                        if (ev.code == KEY_VOLUMEDOWN) {
                            if (ev.value == 1) {
                                if (fn_physically_held()) {
                                    apply_brightness(g_brightness - 10); save_config();
                                    if (emu_handles_vol) hw_apply_volume(pre_fn_vol);
                                } else if (!emu_handles_vol) {
                                    uint64_t dv = tnow - game_voldown_last_ms;
                                    if (game_voldown_last_ms != 0 && dv >= 60 && dv <= 220 && g_volume > 0) {
                                        hw_apply_volume(0);
                                        game_voldown_last_ms = 0;
                                    } else {
                                        hw_apply_volume(g_volume - 10);
                                        game_voldown_last_ms = tnow;
                                    }
                                }
                                game_vol_rep = KEY_VOLUMEDOWN;
                                game_vol_next_ms = tnow + 280;
                            } else if (ev.value == 0 && game_vol_rep == KEY_VOLUMEDOWN) {
                                game_vol_rep = 0;
                                if (!emu_handles_vol) save_config();
                            }
                        }
                    }
                }
            }
            if (game_vol_rep && tnow >= game_vol_next_ms) {
                int dir = (game_vol_rep == KEY_VOLUMEUP) ? 10 : -10;
                if (fn_physically_held()) {
                    apply_brightness(g_brightness + dir);
                    if (emu_handles_vol) hw_apply_volume(pre_fn_vol);
                } else if (!emu_handles_vol) hw_apply_volume(g_volume + dir);
                game_vol_next_ms = tnow + 110;
            }
            if (sel_held && l1_held && !l1_fired) {
                l1_fired = 1;
                save_fb_screenshot();
            }
            /* 3-second FN long-press opens Task Manager over ANY running game/app */
            if (g_fn_held && !fn_hold_chord && !fn_hold_fired && fn_hold_start > 0 && tnow - fn_hold_start >= 3000) {
                fn_hold_fired = 1;
                kill(pid, SIGSTOP);
                int tm_rc = launch_task_manager(pid);
                if (tm_rc == 42) {
                    kill(pid, SIGKILL);
                    waitpid(pid, NULL, 0);
                    goto game_done;
                }
                kill(pid, SIGCONT);
                fn_hold_start = 0;
            }
            if (sel_held && st_held) {
                if (!chord_start) chord_start = now_ms();
                else if (now_ms() - chord_start >= 250 && !requested_exit) {
                    requested_exit = 1;
                    /* Capture live screenshot thumbnail into the active slot BEFORE SIGTERM clears the screen */
                    if (!is_native && !is_java) {
                        char stem[160], sdir[320], tp[384];
                        get_rom_stem(path, stem, sizeof stem);
                        slot_dir_path(cid, stem, g_active_slot, sdir, sizeof sdir);
                        mkdir_p_path(sdir);
                        snprintf(tp, sizeof tp, "%s/thumb.png", sdir);
                        capture_fb_thumb_png(tp, 160, 120);
                    }
                    /* SIGTERM first so emulator can flush saves/states cleanly */
                    kill(pid, SIGTERM);
                    for (int w = 0; w < 15; w++) {
                        if (waitpid(pid, NULL, WNOHANG) > 0) goto game_done;
                        usleep(100000);
                    }
                    kill(pid, SIGKILL);
                    waitpid(pid, NULL, 0);
                    goto game_done;
                }
            } else {
                chord_start = 0;
            }
            usleep(40000); /* 25 Hz poll: leaves max single-core MIPS CPU for the emulator */
        }
    }
game_done:
    {
        int hv = hw_read_volume();
        if (hv >= 0 && hv <= 100) g_volume = hv;
        hw_apply_speaker(g_speaker_on);
        g_fn_held = 0;
        if (!is_native && !is_java) {
            slot_save_from_savedir(cid, path, g_active_slot, 0);
        }
        uint64_t elapsed = (now_ms() / 1000ULL) - play_start_sec;
        if (matched_idx >= 0 && elapsed >= 3 && elapsed < 86400ULL) {
            g_games[matched_idx].playtime_sec += (uint32_t)elapsed;
        }
        save_playtime();
        rebuild_filter();
    }
    snprintf(g_active_game_title, sizeof g_active_game_title, "Screenshots");
    g_a_held = 0;
    g_a_long_fired = 0;
    g_fade_in_t = 1.0f; /* Smooth fade back into HOME screen */
    g_need_full_redraw = 1;
}

static void adjust_time_row(int row, int dir) {
    time_t t = time(NULL);
    struct tm tm = *localtime(&t);
    if (row == 0) t += dir * 86400;
    else if (row == 1) { tm.tm_mon += dir; t = mktime(&tm); }
    else if (row == 2) { tm.tm_year += dir; t = mktime(&tm); }
    else if (row == 3) t += dir * 3600;
    else if (row == 4) t += dir * 60;
    else if (row == 5) { hw_apply_tz(g_tz_offset + dir); save_config(); return; }
    struct timespec ts = { t, 0 };
    if (clock_settime(CLOCK_REALTIME, &ts) != 0) show_toast("Cannot set system clock");
}

static void ask_confirm(const char *msg, int action) {
    snprintf(g_confirm_msg, sizeof g_confirm_msg, "%s", msg);
    g_confirm_action = action;
    g_confirm_sel = 1;
    set_screen(SCR_CONFIRM);
}

static void exec_confirm(void) {
    int act = g_confirm_action;
    g_screen = g_prev_screen;
    if (act == 1) {
        char ucmd[220];
        snprintf(ucmd, sizeof ucmd, "sh %s host >/tmp/usb.log 2>&1 &", find_arcadia_script("arcadia-usbmode.sh", "/usr/local/lib/nzeus/deck-bin/nzeus-usbmode.sh"));
        run_usb_cmd_async(ucmd, "Switching to USB Host (OTG)...");
        g_usb_host_mode = 1;
    } else if (act == 2) {
        sync();
        reboot(RB_AUTOBOOT);
    } else if (act == 3) {
        sync();
        reboot(RB_POWER_OFF);
    } else if (act == 4) {
        exit(0);
    } else if (act == 5) {
        exit(42);
    }
}

/* ---------- Input Handling (ZERO accidental theme toggle on sticks/X/L2/R2!) ---------- */
static int cycle_int(int cur, int dir, const int *vals, int n) {
    int idx = 0;
    for (int i = 0; i < n; i++) if (vals[i] == cur) idx = i;
    idx = (idx + dir + n) % n;
    return vals[idx];
}

static int is_repeatable_key(int code) {
    return code == KEY_LEFT || code == KEY_RIGHT || code == KEY_UP || code == KEY_DOWN ||
           code == KEY_VOLUMEUP || code == KEY_VOLUMEDOWN;
}

static void handle_key_ex(int code, int down, int is_repeat) {
    g_last_input_ms = now_ms();
    if (!is_repeat && is_repeatable_key(code)) {
        if (down) {
            g_rep_key = code;
            g_rep_next_ms = g_last_input_ms + 280;
        } else if (g_rep_key == code) {
            g_rep_key = 0;
            if (g_rep_dirty_cfg) { g_rep_dirty_cfg = 0; save_config(); }
        }
    }
    if (g_screen_dimmed) {
        g_screen_dimmed = 0;
        apply_brightness(g_brightness);
        g_fade_in_t = 0.8f;
        return;
    }
    /* Track middle FN button (KEY_MENU on R36S HiChip, BTN_MODE on gamepads) */
    if (code == KEY_MENU || code == BTN_MODE) {
        g_fn_held = down;
        if (g_screen == SCR_CONTROLLER) {
            g_pad_btns[10] = down;
            if (!is_repeat) {
                uint64_t tnow = now_ms();
                if (down) {
                    g_pad_fn_down_ms = tnow;
                    g_pad_fn_chord_used = 0;
                    g_pad_fn_long_fired = 0;
                } else {
                    uint64_t held = (g_pad_fn_down_ms > 0 && tnow >= g_pad_fn_down_ms) ? (tnow - g_pad_fn_down_ms) : 9999;
                    if (!g_pad_fn_long_fired && !g_pad_fn_chord_used && held < 350 && !g_pad_menu_open) {
                        uint64_t gap = (g_pad_fn_last_tap_ms > 0 && tnow >= g_pad_fn_last_tap_ms) ? (tnow - g_pad_fn_last_tap_ms) : 9999;
                        if (gap >= 50 && gap <= 450) {
                            g_pad_fn_last_tap_ms = 0;
                            g_pad_screen_off = !g_pad_screen_off;
                            if (g_pad_screen_off) backlight_off_all();
                            else { apply_brightness(g_brightness); g_need_full_redraw = 1; }
                        } else {
                            g_pad_fn_last_tap_ms = tnow;
                        }
                    } else {
                        g_pad_fn_last_tap_ms = 0;
                    }
                    g_pad_fn_down_ms = 0;
                    g_pad_fn_chord_used = 0;
                }
            }
        } else if (!is_repeat) {
            /* Track 3-second FN hold (Task Manager) AND 2xFN tap (Wireless & BT settings) */
            uint64_t tnow = now_ms();
            if (down) {
                g_ui_fn_down_ms = tnow;
                g_ui_fn_chord_used = 0;
                g_ui_fn_taskmgr_fired = 0;
            } else {
                uint64_t held = (g_ui_fn_down_ms > 0 && tnow >= g_ui_fn_down_ms) ? (tnow - g_ui_fn_down_ms) : 9999;
                if (!g_ui_fn_taskmgr_fired && !g_ui_fn_chord_used && held < 400) {
                    uint64_t gap = (g_ui_fn_last_tap_ms > 0 && tnow >= g_ui_fn_last_tap_ms) ? (tnow - g_ui_fn_last_tap_ms) : 9999;
                    if (gap >= 50 && gap <= 450) {
                        g_ui_fn_last_tap_ms = 0;
                        g_screen = SCR_SETTINGS;
                        g_set_cat = SET_USB;
                        g_set_in_pane = 1;
                        g_set_row = 3;
                        g_need_full_redraw = 1;
                        show_toast(g_has_bt ? "Wireless & Bluetooth Controller" : "Wireless / USB (No BT dongle)");
                    } else {
                        g_ui_fn_last_tap_ms = tnow;
                    }
                } else {
                    g_ui_fn_last_tap_ms = 0;
                }
                g_ui_fn_down_ms = 0;
                g_ui_fn_chord_used = 0;
            }
        }
        return;
    }
    if (down && g_fn_held && g_screen != SCR_CONTROLLER) g_ui_fn_chord_used = 1;
    /* When inside Wired PC Controller / Stream Deck app */
    if (g_screen == SCR_CONTROLLER && code != KEY_POWER && code != KEY_VOLUMEUP && code != KEY_VOLUMEDOWN) {
        if (g_pad_menu_open) {
            if (down) {
                PadProfile *ap = &g_pad_profs[g_pad_prof_idx];
                static const int hz_opts[5] = { 0, 5, 10, 15, 20 };
                if (code == KEY_UP && g_pad_menu_row > 0) g_pad_menu_row--;
                else if (code == KEY_DOWN && g_pad_menu_row < 6) g_pad_menu_row++;
                else if (code == KEY_LEFT || code == KEY_RIGHT) {
                    int dir = (code == KEY_RIGHT) ? 1 : -1;
                    if (g_pad_menu_row == 0) g_pad_prof_idx = (g_pad_prof_idx + dir + PAD_PROFILE_COUNT) % PAD_PROFILE_COUNT;
                    else if (g_pad_menu_row == 1) ap->layout = (ap->layout + dir + 3) % 3;
                    else if (g_pad_menu_row == 2) ap->dpad_mode = (ap->dpad_mode + dir + 3) % 3;
                    else if (g_pad_menu_row == 3) {
                        int hi = 0; for (int k = 0; k < 5; k++) if (hz_opts[k] == ap->turbo_hz) hi = k;
                        ap->turbo_hz = hz_opts[(hi + dir + 5) % 5];
                    } else if (g_pad_menu_row == 4) g_pad_menu_btn = (g_pad_menu_btn + dir + 8) % 8;
                    else if (g_pad_menu_row == 5) g_pad_menu_btn = (g_pad_menu_btn + dir + 11) % 11;
                } else if (code == KEY_LEFTCTRL && !is_repeat) {
                    if (g_pad_menu_row == 4) ap->turbo_mask ^= (1u << (g_pad_menu_btn % 8));
                    else if (g_pad_menu_row == 5) { int b = g_pad_menu_btn % 11; ap->map[b] = (ap->map[b] + 1) % 11; }
                    else if (g_pad_menu_row == 6) { pad_prof_reset_one(ap); show_toast("Profile reset"); }
                } else if (code == KEY_LEFTALT && !is_repeat) {
                    g_pad_menu_open = 0;
                    pad_profiles_save();
                    pad_push_active_profile();
                    pad_send_cmd("PAUSE 0\n");
                }
            }
            return;
        }
        if (down && !is_repeat && g_fn_held) g_pad_fn_chord_used = 1;
        switch (code) {
            case KEY_LEFTCTRL:  g_pad_btns[0] = down; break;
            case KEY_LEFTALT:   g_pad_btns[1] = down; break;
            case KEY_SPACE:     g_pad_btns[2] = down; break;
            case KEY_LEFTSHIFT: g_pad_btns[3] = down; break;
            case KEY_TAB:       g_pad_btns[4] = down; break;
            case KEY_BACKSPACE: g_pad_btns[5] = down; break;
            case KEY_PAGEUP:    g_pad_btns[6] = down; break; /* L2 (inner left) */
            case KEY_PAGEDOWN:  g_pad_btns[7] = down; break; /* R2 (inner right) */
            case KEY_ESC:       g_pad_btns[8] = down; g_sel_held_ui = down; break;
            case KEY_ENTER:     g_pad_btns[9] = down; break;
            case KEY_UP:        g_pad_up = down; break;
            case KEY_DOWN:      g_pad_dn = down; break;
            case KEY_LEFT:      g_pad_lt = down; break;
            case KEY_RIGHT:     g_pad_rt = down; break;
        }
        if (down && !is_repeat && code == KEY_ENTER && g_fn_held) {
            g_pad_deck_mode = !g_pad_deck_mode;
            g_deck_flash_t = 0.0f;
            const Theme *t = active_theme();
            fill_rrect(110, 190, 420, 100, 14, t->modal_bg, 255);
            stroke_rrect(110, 190, 420, 100, 14, 2, t->accent, 255);
            draw_text_centered_sz(SCR_W / 2, 218, g_pad_deck_mode ? "Switching to Stream Deck..." : "Switching to Xbox 360 Pad...", 1, t->text, 255, 380);
            draw_text_centered_sz(SCR_W / 2, 252, g_pad_deck_mode ? "USB HID Keyboard + Mouse + Macros" : "USB XInput (045E:028E)", 0, t->muted, 255, 380);
            present_fb();
            if (g_pad_deck_mode) {
                deck_load_defaults_and_ini();
                char dcmd[220];
                snprintf(dcmd, sizeof dcmd, "sh %s deck >/tmp/pad_on.log 2>&1", find_arcadia_script("arcadia-usbpad.sh", "/usr/local/lib/nzeus/usbpad/arcadia-usbpad.sh"));
                int rc = system(dcmd);
                g_pad_state = (rc == 0) ? 1 : -1;
                snprintf(g_pad_msg, sizeof g_pad_msg, rc == 0
                    ? "Stream Deck active (edit macros in Manager > DECK)"
                    : "Stream Deck USB failed (check /tmp/pad_on.log)");
            } else {
                char dcmd[220];
                snprintf(dcmd, sizeof dcmd, "sh %s pad >/tmp/pad_on.log 2>&1", find_arcadia_script("arcadia-usbpad.sh", "/usr/local/lib/nzeus/usbpad/arcadia-usbpad.sh"));
                int rc = system(dcmd);
                g_pad_state = (rc == 0) ? 1 : -1;
                if (rc == 0) pad_push_active_profile();
                snprintf(g_pad_msg, sizeof g_pad_msg, rc == 0
                    ? "Plug USB-C OTG cable into PC (Xbox 360 XInput)"
                    : "USB XInput failed (check /tmp/pad_on.log)");
            }
            g_pad_poll_ms = 0;
            g_need_full_redraw = 1;
            return;
        }
        if (g_pad_deck_mode && down) {
            if (code == KEY_LEFT)  g_deck_sel = (g_deck_sel % 4 > 0) ? g_deck_sel - 1 : g_deck_sel + 3;
            else if (code == KEY_RIGHT) g_deck_sel = (g_deck_sel % 4 < 3) ? g_deck_sel + 1 : g_deck_sel - 3;
            else if (code == KEY_UP)    g_deck_sel = (g_deck_sel >= 4) ? g_deck_sel - 4 : g_deck_sel + 8;
            else if (code == KEY_DOWN)  g_deck_sel = (g_deck_sel < 8)  ? g_deck_sel + 4 : g_deck_sel - 8;
            else if (code == KEY_LEFTCTRL && !is_repeat) {
                char cmd[640];
                if (g_deck_keys[g_deck_sel].is_media == 2)
                    snprintf(cmd, sizeof cmd, "MACRO %s\n", g_deck_keys[g_deck_sel].macro);
                else if (g_deck_keys[g_deck_sel].is_media == 1)
                    snprintf(cmd, sizeof cmd, "MEDIA 0x%04X\n", g_deck_keys[g_deck_sel].code);
                else
                    snprintf(cmd, sizeof cmd, "KEY 0x%02X 0x%02X\n", g_deck_keys[g_deck_sel].mod, g_deck_keys[g_deck_sel].code);
                pad_send_cmd(cmd);
                g_deck_flash_t = 0.25f;
            }
        }
        return;
    }
    /* Global hardware Volume buttons (FN+Vol = Brightness, Vol = Volume, quick double-tap Vol- = Mute) */
    if (code == KEY_VOLUMEUP && down) {
        if (fn_physically_held()) {
            apply_brightness(g_brightness + 10);
            g_bri_hud_t = 1.6f;
        } else {
            hw_apply_volume(g_volume + 10);
            g_vol_hud_t = 1.6f;
        }
        if (is_repeat) g_rep_dirty_cfg = 1;
        else save_config();
        return;
    }
    if (code == KEY_VOLUMEDOWN && down) {
        if (fn_physically_held()) {
            apply_brightness(g_brightness - 10);
            g_bri_hud_t = 1.6f;
        } else if (!is_repeat && g_voldown_last_ms != 0 &&
                   (g_last_input_ms - g_voldown_last_ms >= 90) &&
                   (g_last_input_ms - g_voldown_last_ms <= 200) && g_volume > 10) {
            hw_apply_volume(0);
            g_vol_hud_t = 1.6f;
            g_voldown_last_ms = 0;
            show_toast("Muted (Vol+ to unmute)");
        } else {
            hw_apply_volume(g_volume - 10);
            g_vol_hud_t = 1.6f;
            if (!is_repeat) g_voldown_last_ms = g_last_input_ms;
        }
        if (is_repeat) g_rep_dirty_cfg = 1;
        else save_config();
        return;
    }
    /* Global Screenshot chord: hold SELECT (KEY_ESC) + press L1 (KEY_TAB); tap SELECT on Home -> Search */
    if (code == KEY_ESC) {
        if (down && !is_repeat) { g_sel_held_ui = 1; g_sel_chord_used = 0; }
        else if (!down) {
            int was_chord = g_sel_chord_used;
            g_sel_held_ui = 0;
            g_sel_chord_used = 0;
            if (!was_chord && g_screen == SCR_HOME) {
                g_search_row = 0; g_search_col = 0;
                set_screen(SCR_SEARCH);
            }
        }
        return;
    }
    if (code == KEY_TAB) g_l1_held_ui = down;
    if (code == KEY_BACKSPACE) g_r1_held_ui = down;
    if (code == KEY_TAB && down && g_sel_held_ui) { g_sel_chord_used = 1; save_fb_screenshot(); return; }

    /* Hardware Power button: short tap = real s2idle sleep, long press = Slide to Power Off */
    if (code == KEY_POWER) {
        if (g_last_wake_ms != 0 && now_ms() - g_last_wake_ms < 500) return;
        if (down && !g_pwr_held) { g_pwr_held = 1; g_pwr_long_fired = 0; g_pwr_down_ms = now_ms(); }
        else if (!down && g_pwr_held) {
            g_pwr_held = 0;
            if (!g_pwr_long_fired) enter_real_sleep();
        }
        return;
    }
    /* Slide-to-Power-Off overlay controls */
    if (g_screen == SCR_SLIDE_POWER) {
        if (code == KEY_RIGHT) { g_slide_right_key = down; return; }
        if (!down) return;
        if (code == KEY_LEFTALT) { g_slide_pos = 0.0f; g_slide_right_key = 0; g_slide_right_axis = 0; g_screen = g_prev_screen; }
        else if (code == KEY_LEFTCTRL) { g_slide_pos = 0.0f; g_screen = g_prev_screen; enter_real_sleep(); }
        else if (code == KEY_LEFTSHIFT) { sync(); reboot(RB_AUTOBOOT); }
        return;
    }
    if (code == KEY_LEFTCTRL) { /* A */
        if (down && !g_a_held) { g_a_held = 1; g_a_long_fired = 0; g_a_down_ms = now_ms(); }
        else if (!down && g_a_held) {
            g_a_held = 0;
            if (!g_a_long_fired) {
                if (g_screen == SCR_HOME) {
                    if (g_zone == 0 && g_filtered_count > 0) {
                        GameEntry *g = &g_games[g_filtered[g_sel_game]];
                        launch_game_path(g->path, g->console_idx);
                    } else if (g_zone == 1) {
                        if (g_sel_dock == 0) { load_files_dir("/sdcard"); set_screen(SCR_FILES); }
                        else if (g_sel_dock == 1) { if (!g_album_loaded) load_album(); set_screen(SCR_ALBUM); }
                        else if (g_sel_dock == 2) { load_media_tab(0); set_screen(SCR_MEDIA); }
                        else if (g_sel_dock == 3) { cin_scan_library(); set_screen(SCR_CINEMA); }
                        else if (g_sel_dock == 4) { web_scan_pages(); g_web_mode = 0; g_web_hist_idx = 0; set_screen(SCR_BROWSER); }
                        else if (g_sel_dock == 5) { pad_enter(active_theme()); }
                        else if (g_sel_dock == 6) {
                            g_dark = (g_dark + 1) % 3;
                            if (g_dark == 2) g_theme_glow = 1;
                            save_config();
                            show_toast(g_dark == 2 ? "OLED Glow Theme" : (g_dark == 1 ? "Basic Black Theme" : "Basic White Theme"));
                        }
                        else if (g_sel_dock == 7) { g_set_in_pane = 0; refresh_usb_status(); set_screen(SCR_SETTINGS); }
                        else if (g_sel_dock == 8) { enter_real_sleep(); }
                    }
                } else if (g_screen == SCR_OPTIONS && g_filtered_count > 0) {
                    GameEntry *g = &g_games[g_filtered[g_sel_game]];
                    if (g_opt_sel == 0) { set_screen(SCR_HOME); launch_game_path(g->path, g->console_idx); }
                    else if (g_opt_sel == 1) { open_slots_modal(g_filtered[g_sel_game]); }
                    else if (g_opt_sel == 2) {
                        g->fav = !g->fav;
                        save_favorites();
                        rebuild_filter();
                        show_toast(g->fav ? "Added to Favorites" : "Removed from Favorites");
                        set_screen(SCR_HOME);
                    } else if (g_opt_sel == 3) {
                        snprintf(g_info_title, sizeof g_info_title, "%s", g->title);
                        g_info_count = 5;
                        snprintf(g_info_lines[0], 96, "System: %s", CONSOLES[g->console_idx].label);
                        snprintf(g_info_lines[1], 96, "Size: %u KB", g->size_kb);
                        char ptbuf[48]; format_playtime(g->playtime_sec, ptbuf, sizeof ptbuf);
                        snprintf(g_info_lines[2], 96, "Playtime: %s", ptbuf);
                        snprintf(g_info_lines[3], 96, "Cover: %s", g->cover ? "Loaded" : "Missing (run sync-covers)");
                        snprintf(g_info_lines[4], 96, "ROM: %s", g->path);
                        set_screen(SCR_INFO);
                    } else set_screen(SCR_HOME);
                } else if (g_screen == SCR_SLOTS && g_slot_game_idx >= 0) {
                    GameEntry *g = &g_games[g_slot_game_idx];
                    const char *cid = CONSOLES[g->console_idx].id;
                    g_active_slot = g_slot_sel + 1;
                    if (g_slots[g_slot_sel].exists) slot_load_to_savedir(cid, g->path, g_active_slot);
                    save_playtime();
                    set_screen(SCR_HOME);
                    launch_game_path(g->path, g->console_idx);
                } else if (g_screen == SCR_SETTINGS) {
                    if (g_wp_menu_open) {
                        if (g_wp_menu_sel == 0) {
                            g_wallpaper_mode = 0; g_wallpaper_path[0] = '\0'; load_wallpaper(""); save_config();
                            show_toast("Wallpaper removed");
                        } else if (g_wp_menu_sel == 1) {
                            g_wallpaper_mode = 1; save_config();
                            show_toast(WP_SOLIDS[g_wallpaper_color_idx % 6].name);
                        } else if (g_wp_menu_sel == 2) {
                            g_wp_menu_open = 0;
                            g_album_pick_wp = 1;
                            if (!g_album_loaded) load_album();
                            set_screen(SCR_ALBUM);
                            return;
                        } else {
                            g_wallpaper_fit = !g_wallpaper_fit;
                            if (g_wallpaper_mode == 2 && g_wallpaper_path[0]) load_wallpaper(g_wallpaper_path);
                            save_config();
                            show_toast(g_wallpaper_fit ? "Wallpaper: Fill (Crop)" : "Wallpaper: Fit (Full)");
                        }
                        g_wp_menu_open = 0;
                    } else if (!g_set_in_pane) { g_set_in_pane = 1; g_set_row = 0; }
                    else if (g_set_cat == SET_THEME) {
                        if (g_set_row < 3) {
                            g_dark = g_set_row;
                            if (g_dark == 2) g_theme_glow = 1;
                            save_config();
                            show_toast(g_dark == 2 ? "OLED Glow applied" : (g_dark == 1 ? "Basic Black applied" : "Basic White applied"));
                        } else if (g_set_row == 3) {
                            g_theme_glow = !g_theme_glow;
                            if (!g_theme_glow && g_dark == 2) g_dark = 1;
                            save_config();
                            show_toast(g_theme_glow ? "Ambient Glow ON" : "Ambient Glow OFF");
                        } else {
                            g_loop_games = !g_loop_games;
                            save_config();
                            show_toast(g_loop_games ? "Loop Game Row ON" : "Loop Game Row OFF");
                        }
                    }
                    else if (g_set_cat == SET_DISPLAY && g_set_row == 2) {
                        hw_apply_speaker(!g_speaker_on);
                        save_config();
                        show_toast(g_speaker_on ? "Audio Output: Speaker ON" : "Audio Output: Headphones (Speaker OFF)");
                    }
                    else if (g_set_cat == SET_DISPLAY && g_set_row == 5) { g_wp_menu_open = 1; g_wp_menu_sel = g_wallpaper_mode; }
                    else if (g_set_cat == SET_TIME && g_set_row == 6) { g_show_clock = !g_show_clock; save_config(); }
                    else if (g_set_cat == SET_USB) {
                        if (g_set_row == 0) {
                            g_usb_mtp_on = !g_usb_mtp_on;
                            char mcmd[220];
                            snprintf(mcmd, sizeof mcmd, "sh %s %s >/dev/null 2>&1 &",
                                     find_arcadia_script("arcadia-usbmtp.sh", "/usr/local/lib/nzeus/usbmtp/usb-mtp.sh"),
                                     g_usb_mtp_on ? "on" : "off");
                            run_usb_cmd_async(mcmd, g_usb_mtp_on ? "Enabling MTP (Arcadia OS)..." : "Disabling MTP...");
                        } else if (g_set_row == 1) {
                            if (!g_usb_host_mode) ask_confirm("Is the PC cable unplugged? Switch to USB Host?", 1);
                            else {
                                char ucmd[220];
                                snprintf(ucmd, sizeof ucmd, "sh %s pc >/tmp/usb.log 2>&1 &",
                                         find_arcadia_script("arcadia-usbmode.sh", "/usr/local/lib/nzeus/deck-bin/nzeus-usbmode.sh"));
                                run_usb_cmd_async(ucmd, "Switching back to PC (MTP) mode...");
                                g_usb_host_mode = 0;
                            }
                        } else if (g_set_row == 4) {
                            long mp = 0;
                            FILE *mf = fopen("/run/arcadia-mirror.pid", "r");
                            if (mf) { if (fscanf(mf, "%ld", &mp) != 1) mp = 0; fclose(mf); }
                            if (mp > 1 && kill((pid_t)mp, 0) == 0) {
                                kill((pid_t)mp, SIGTERM);
                                unlink("/run/arcadia-mirror.pid");
                                show_toast("Mirror to PC stopped");
                            } else {
                                const char *mbin = (access("/usr/local/sbin/arcadia-mirror", X_OK) == 0)
                                    ? "/usr/local/sbin/arcadia-mirror"
                                    : (access("/usr/local/bin/arcadia-mirror", X_OK) == 0 ? "/usr/local/bin/arcadia-mirror" : NULL);
                                if (mbin) {
                                    char mcmd[220];
                                    snprintf(mcmd, sizeof mcmd, "%s 7475 >/run/arcadia-mirror.log 2>&1 &", mbin);
                                    int rc = system(mcmd); (void)rc;
                                    show_toast("Mirror to PC ON (:7475) — open Manager SCREEN tab");
                                } else {
                                    show_notice_fb("Missing arcadia-mirror", "Update OS to enable live Mirror to PC", 2200);
                                }
                            }
                            g_need_full_redraw = 1;
                        } else if (g_set_row == 3) {
                            const char *btsh = find_arcadia_script("arcadia-bt-pad.sh", "/usr/local/bin/arcadia-bt-pad.sh");
                            if (g_has_bt && access(btsh, F_OK) == 0) {
                                char bcmd[260];
                                snprintf(bcmd, sizeof bcmd, "sh %s pair >/tmp/bt.log 2>&1 &", btsh);
                                run_usb_cmd_async(bcmd, "Bluetooth pairing ON (requires BlueZ HID)");
                            } else if (g_has_bt) {
                                show_toast("BT found — install bluez/bt-pad script");
                            } else {
                                show_toast("No Bluetooth chip/dongle detected");
                            }
                        } else {
                            const Theme *th = active_theme();
                            fill_screen(th->bg);
                            fill_rrect(58, 128, 524, 224, 14, th->modal_bg, 255);
                            stroke_rrect(58, 128, 524, 224, 14, 2, th->accent, 255);
                            draw_text_centered_sz(SCR_W / 2, 154, "PC 2nd Screen + Deck (640x480)", 2, th->text, 255, 480);
                            draw_text_centered_sz(SCR_W / 2, 196, "1. Plug USB-C cable into your PC", 0, th->text, 255, 480);
                            draw_text_centered_sz(SCR_W / 2, 222, "2. Open Project Arcadia Manager", 0, th->accent, 255, 480);
                            draw_text_centered_sz(SCR_W / 2, 248, "   -> Auto-connects! (Zero setup needed)", 0, th->muted, 255, 480);
                            draw_text_centered_sz(SCR_W / 2, 276, "Press A/B/X/Y/L/R/D-Pad for Deck Macros", 0, th->muted, 255, 480);
                            char ipm[96];
                            snprintf(ipm, sizeof ipm, "USB IP: %s:7474  |  B Cancel  |  Hold SEL+ST Exit", g_usb_ip[0] ? g_usb_ip : "auto");
                            draw_text_centered_sz(SCR_W / 2, 314, ipm, 0, th->muted, 255, 490);
                            present_fb();
                            if (access("/usr/local/sbin/arcadia-screen", X_OK) == 0) {
                                int rc = system("/usr/local/sbin/arcadia-screen 7474 >/run/arcadia-screen.log 2>&1");
                                (void)rc;
                            } else {
                                show_notice_fb("Missing arcadia-screen", "Update OS to v2.1 to enable 2nd Screen", 2200);
                            }
                            g_need_full_redraw = 1;
                            drain_input_events();
                        }
                    } else if (g_set_cat == SET_STORAGE) {
                        if (access(ZRAM_OFF_FILE, F_OK) == 0) remove(ZRAM_OFF_FILE);
                        else write_str_file(ZRAM_OFF_FILE, "1\n");
                        show_toast("zram setting saved (reboot to apply)");
                    } else if (g_set_cat == SET_ABOUT) {
                        ask_confirm("Exit Switch UI to legacy desktop?", 5);
                    } else if (g_set_cat == SET_POWER) {
                        if (g_set_row == 0) ask_confirm("Restart Arcadia OS UI?", 4);
                        else if (g_set_row == 1) ask_confirm("Restart console now?", 2);
                        else if (g_set_row == 2) ask_confirm("Power off console now?", 3);
                    }
                } else if (g_screen == SCR_POWER) {
                    if (g_power_sel == 0) exit(0);
                    else if (g_power_sel == 1) { sync(); reboot(RB_AUTOBOOT); }
                    else if (g_power_sel == 2) { sync(); reboot(RB_POWER_OFF); }
                    else set_screen(SCR_HOME);
                } else if (g_screen == SCR_ALBUM) {
                    if (g_album_menu && g_album_count > 0) {
                        int raw_idx = g_album_view_idx[g_album_sel];
                        if (g_album_menu_sel == 0) {
                            snprintf(g_wallpaper_path, sizeof g_wallpaper_path, "%s", g_all_album[raw_idx].path);
                            g_wallpaper_mode = 2;
                            load_wallpaper(g_wallpaper_path);
                            save_config();
                            show_toast("Wallpaper updated");
                        } else if (g_album_menu_sel == 1) {
                            g_wallpaper_mode = 0;
                            g_wallpaper_path[0] = '\0';
                            load_wallpaper("");
                            save_config();
                            show_toast("Wallpaper cleared");
                        } else if (g_album_menu_sel == 2) {
                            toggle_fav_current_album_photo();
                        } else if (g_album_menu_sel == 3) {
                            g_album_confirm_del = 1; g_album_del_sel = 1;
                        }
                        g_album_menu = 0;
                    } else if (g_album_confirm_del) {
                        if (g_album_del_sel == 0) {
                            if (g_album_select_mode) delete_selected_album_photos();
                            else delete_current_album_photo();
                        } else {
                            g_album_confirm_del = 0;
                        }
                    } else if (g_album_mode == 0 && g_album_folder_count > 0) {
                        memset(g_album_marked, 0, sizeof g_album_marked);
                        g_album_select_mode = 0;
                        rebuild_album_view(g_album_folders[g_album_folder_sel].name);
                        g_album_sel = 0;
                        g_album_mode = 1;
                    } else if (g_album_mode == 1 && g_album_count > 0) {
                        if (g_album_select_mode) {
                            g_album_marked[g_album_sel] = !g_album_marked[g_album_sel];
                        } else if (g_album_pick_wp) {
                            int raw_idx = g_album_view_idx[g_album_sel];
                            snprintf(g_wallpaper_path, sizeof g_wallpaper_path, "%s", g_all_album[raw_idx].path);
                            g_wallpaper_mode = 2;
                            load_wallpaper(g_wallpaper_path);
                            save_config();
                            g_album_pick_wp = 0;
                            show_toast("Wallpaper updated");
                            set_screen(SCR_SETTINGS);
                        } else {
                            open_album_fullscreen(g_all_album[g_album_view_idx[g_album_sel]].path);
                        }
                    } else if (g_album_mode == 2) {
                        g_album_full_hud = !g_album_full_hud;
                    }
                } else if (g_screen == SCR_FILES && g_file_count > 0) {
                    FileItem *fi = &g_files[g_file_sel];
                    if (fi->is_dir) {
                        if (!strcmp(fi->name, "..")) {
                            char parent[256];
                            snprintf(parent, sizeof parent, "%s", g_file_dir);
                            char *sl = strrchr(parent, '/');
                            if (sl && sl != parent) *sl = '\0';
                            else strcpy(parent, "/");
                            load_files_dir(parent);
                        } else {
                            char next[256];
                            snprintf(next, sizeof next, "%s/%s", strcmp(g_file_dir, "/") == 0 ? "" : g_file_dir, fi->name);
                            load_files_dir(next);
                        }
                    } else {
                        char full[384];
                        snprintf(full, sizeof full, "%s/%s", strcmp(g_file_dir, "/") == 0 ? "" : g_file_dir, fi->name);
                        if (is_image_ext(fi->name)) {
                            load_album();
                            open_album_fullscreen(full);
                            set_screen(SCR_ALBUM);
                        } else {
                            for (int c = 1; c < MAX_CONSOLES; c++) {
                                if (valid_rom_ext(fi->name, c)) { launch_game_path(full, c); break; }
                            }
                        }
                    }
                } else if (g_screen == SCR_CINEMA && g_cin_view_count > 0) {
                    int item_idx = g_cin_view_idx[g_cin_sel];
                    if (g_cin_mode == 0) {
                        cin_open_detail(item_idx);
                    } else if (!g_cin_items[item_idx].is_show) {
                        cin_play_file(g_cin_items[item_idx].movie_path);
                    } else if (g_cin_ep_view_count > 0) {
                        cin_play_file(g_cin_eps[g_cin_ep_view[g_cin_ep_sel]].path);
                    }
                } else if (g_screen == SCR_BROWSER) {
                    if (g_web_mode == 0 && g_web_count > 0) {
                        web_open_page(g_web_pages[g_web_sel].path, 1);
                    } else if (g_web_mode == 1) {
                        if (g_web_menu_open) {
                            if (g_web_menu_sel == 0) g_web_reader_theme = (g_web_reader_theme + 1) % 4;
                            else if (g_web_menu_sel == 1) g_web_reader_size = (g_web_reader_size + 1) % 3;
                            else if (g_web_menu_sel == 2) g_web_reader_spacing = (g_web_reader_spacing + 1) % 3;
                            else if (g_web_menu_sel == 3) g_web_reader_margin = !g_web_reader_margin;
                            else if (g_web_menu_sel == 4) g_web_reader_images = !g_web_reader_images;
                            web_relayout();
                        } else {
                            int top_h = g_web_reader_full ? 4 : 52;
                            int view_h = SCR_H - top_h - (g_web_reader_full ? 0 : 34);
                            for (int i = 0; i < g_web_line_count; i++) {
                                WebLine *wl = &g_web_lines[i];
                                int sy = top_h + wl->y - g_web_scroll_y;
                                if (wl->kind == 5 && wl->target[0] && sy >= top_h - 4 && sy < top_h + view_h) {
                                    char tp[320];
                                    snprintf(tp, sizeof tp, "%s/%s", g_web_cur_dir[0] ? g_web_cur_dir : "/sdcard/nzeus/games/web", wl->target);
                                    if (access(tp, R_OK) == 0) web_open_page(tp, 1);
                                    else show_toast("Linked page not cached");
                                    break;
                                }
                            }
                        }
                    }
                } else if (g_screen == SCR_MEDIA && g_media_count > 0) {
                    if (g_media_confirm_del) {
                        if (g_media_del_sel == 0) {
                            if (!g_media_select_mode) {
                                memset(g_media_marked, 0, sizeof g_media_marked);
                                g_media_marked[g_media_sel] = 1;
                            }
                            delete_selected_media();
                        } else {
                            g_media_confirm_del = 0;
                        }
                    } else if (g_media_select_mode) {
                        g_media_marked[g_media_sel] = !g_media_marked[g_media_sel];
                    } else if (g_media_tab == 0 && g_has_mplayer) {
                        music_stop();
                        if (!play_video_file(g_media_paths[g_media_sel])) {
                            show_toast("Install mpv, ffplay, or mplayer");
                        }
                    } else if (g_media_tab == 1) {
                        if (g_music_pid > 0 && g_music_idx == g_media_sel) {
                            if (g_music_view == 0 || g_music_view == 3) g_music_view = 1;
                            else music_toggle_pause();
                        } else {
                            music_play_idx(g_media_sel);
                        }
                    } else {
                        show_toast("Install MPlayer to play videos");
                    }
                } else if (g_screen == SCR_CONFIRM) {
                    if (g_confirm_sel == 0) exec_confirm();
                    else g_screen = g_prev_screen;
                } else if (g_screen == SCR_INFO) {
                    g_screen = g_prev_screen;
                }
            }
        }
        return;
    }
    if (code == KEY_SPACE && !down) {
        if (g_x_held && !g_x_long_fired) {
            if (g_screen == SCR_ALBUM && g_album_mode == 1 && g_album_count > 0 && !g_album_select_mode) {
                g_album_confirm_del = 1; g_album_del_sel = 1;
            } else if (g_screen == SCR_MEDIA && g_media_count > 0 && !g_media_select_mode) {
                g_media_confirm_del = 1; g_media_del_sel = 1;
            }
        }
        g_x_held = 0;
        g_x_long_fired = 0;
        return;
    }
    if (!down && (code == KEY_PAGEDOWN || code == KEY_PAGEUP) && g_music_seek_key_held == code) {
        g_music_seek_key_held = 0;
        return;
    }
    if (!down) return;

    /* B = Back */
    if (code == KEY_LEFTALT) {
        if (g_screen == SCR_SETTINGS) {
            if (g_wp_menu_open) g_wp_menu_open = 0;
            else if (g_set_in_pane) g_set_in_pane = 0;
            else set_screen(SCR_HOME);
        } else if (g_screen == SCR_ALBUM) {
            if (g_album_menu) g_album_menu = 0;
            else if (g_album_confirm_del) g_album_confirm_del = 0;
            else if (g_album_select_mode) { g_album_select_mode = 0; memset(g_album_marked, 0, sizeof g_album_marked); }
            else if (g_album_mode == 2) g_album_mode = 1;
            else if (g_album_mode == 1) g_album_mode = 0;
            else if (g_album_pick_wp) { g_album_pick_wp = 0; set_screen(SCR_SETTINGS); }
            else set_screen(SCR_HOME);
        } else if (g_screen == SCR_CINEMA) {
            if (g_cin_mode == 1) g_cin_mode = 0;
            else { cin_free_cache(); set_screen(SCR_HOME); }
        } else if (g_screen == SCR_BROWSER) {
            if (g_web_mode == 1) {
                if (g_web_menu_open) { g_web_menu_open = 0; }
                else if (g_web_reader_full) { g_web_reader_full = 0; web_relayout(); }
                else if (g_web_hist_idx > 1) { g_web_hist_idx--; web_open_page(g_web_hist[g_web_hist_idx - 1], 0); }
                else { web_free_images(); g_web_hist_idx = 0; g_web_mode = 0; }
            } else { web_free_images(); set_screen(SCR_HOME); }
        } else if (g_screen == SCR_MEDIA) {
            if (g_media_confirm_del) g_media_confirm_del = 0;
            else if (g_media_select_mode) { g_media_select_mode = 0; memset(g_media_marked, 0, sizeof g_media_marked); }
            else if (g_media_tab == 1 && g_music_view > 0) { g_music_view = 0; media_sync_scroll(); }
            else { music_stop(); cf_free_cache(); set_screen(SCR_HOME); }
        } else if (g_screen == SCR_FILES && strcmp(g_file_dir, "/") != 0 && strcmp(g_file_dir, "/sdcard") != 0) {
            char parent[256];
            snprintf(parent, sizeof parent, "%s", g_file_dir);
            char *sl = strrchr(parent, '/');
            if (sl && sl != parent) *sl = '\0'; else strcpy(parent, "/");
            load_files_dir(parent);
        } else if (g_screen == SCR_SLOTS) {
            set_screen(SCR_OPTIONS);
        } else if (g_screen == SCR_CONFIRM || g_screen == SCR_INFO) {
            g_screen = g_prev_screen;
        } else if (g_screen != SCR_HOME) {
            set_screen(SCR_HOME);
        }
        return;
    }

    /* Per-screen navigation */
    if (g_screen == SCR_SEARCH) {
        if (code == KEY_UP)    g_search_row = (g_search_row + 3) % 4;
        else if (code == KEY_DOWN)  g_search_row = (g_search_row + 1) % 4;
        else if (code == KEY_LEFT)  g_search_col = (g_search_col + 9) % 10;
        else if (code == KEY_RIGHT) g_search_col = (g_search_col + 1) % 10;
        else if (code == KEY_ENTER) { set_screen(SCR_HOME); }
        else if (code == KEY_SPACE) { g_search_query[0] = '\0'; g_sel_game = 0; rebuild_filter(); }
        else if (code == KEY_LEFTSHIFT) {
            size_t len = strlen(g_search_query);
            if (len > 0) g_search_query[len - 1] = '\0';
            g_sel_game = 0; rebuild_filter();
        } else if (code == KEY_LEFTCTRL) {
            char ch = k_osk_rows[g_search_row][g_search_col];
            size_t len = strlen(g_search_query);
            if (ch == '>') { set_screen(SCR_HOME); }
            else if (ch == '<') { if (len > 0) g_search_query[len - 1] = '\0'; g_sel_game = 0; rebuild_filter(); }
            else if (ch == '_') { if (len + 1 < sizeof(g_search_query)) { g_search_query[len] = ' '; g_search_query[len + 1] = '\0'; g_sel_game = 0; rebuild_filter(); } }
            else if (len + 1 < sizeof(g_search_query)) { g_search_query[len] = ch; g_search_query[len + 1] = '\0'; g_sel_game = 0; rebuild_filter(); }
        }
        return;
    }
    if (g_screen == SCR_SLOTS && g_slot_game_idx >= 0) {
        GameEntry *g = &g_games[g_slot_game_idx];
        const char *cid = CONSOLES[g->console_idx].id;
        if (code == KEY_LEFT && g_slot_sel > 0) g_slot_sel--;
        else if (code == KEY_RIGHT && g_slot_sel < 2) g_slot_sel++;
        else if (code == KEY_LEFTSHIFT) {
            int target_slot = g_slot_sel + 1;
            g_active_slot = target_slot;
            int n = slot_save_from_savedir(cid, g->path, target_slot, 0);
            /* Preserve an existing game slot thumbnail if target slot doesn't have one yet */
            {
                char stem[160], dst_dir[320], dst_tp[384], src_dir[320], src_tp[384];
                struct stat st;
                get_rom_stem(g->path, stem, sizeof stem);
                slot_dir_path(cid, stem, target_slot, dst_dir, sizeof dst_dir);
                snprintf(dst_tp, sizeof dst_tp, "%s/thumb.png", dst_dir);
                if (stat(dst_tp, &st) != 0) {
                    for (int s = 1; s <= 3; s++) {
                        if (s == target_slot) continue;
                        slot_dir_path(cid, stem, s, src_dir, sizeof src_dir);
                        snprintf(src_tp, sizeof src_tp, "%s/thumb.png", src_dir);
                        if (stat(src_tp, &st) == 0) { copy_file_raw(src_tp, dst_tp); break; }
                    }
                }
            }
            write_stats_mirror();
            open_slots_modal(g_slot_game_idx);
            show_toast(n > 0 ? "Saved current state to slot" : "No save files yet for game");
        } else if (code == KEY_SPACE) {
            char stem[160], sdir[320];
            get_rom_stem(g->path, stem, sizeof stem);
            slot_dir_path(cid, stem, g_slot_sel + 1, sdir, sizeof sdir);
            slot_clear_files(sdir);
            write_stats_mirror();
            open_slots_modal(g_slot_game_idx);
            show_toast("Slot cleared");
        }
        return;
    }
    if (g_screen == SCR_OPTIONS) {
        if (code == KEY_UP && g_opt_sel > 0) g_opt_sel--;
        else if (code == KEY_DOWN && g_opt_sel < 4) g_opt_sel++;
        return;
    }
    if (g_screen == SCR_POWER) {
        if (code == KEY_UP && g_power_sel > 0) g_power_sel--;
        else if (code == KEY_DOWN && g_power_sel < 3) g_power_sel++;
        return;
    }
    if (g_screen == SCR_CONFIRM) {
        if (code == KEY_LEFT) g_confirm_sel = 0;
        else if (code == KEY_RIGHT) g_confirm_sel = 1;
        return;
    }
    if (g_screen == SCR_SETTINGS) {
        if (g_wp_menu_open) {
            if (code == KEY_UP && g_wp_menu_sel > 0) g_wp_menu_sel--;
            else if (code == KEY_DOWN && g_wp_menu_sel < 3) g_wp_menu_sel++;
            else if (g_wp_menu_sel == 1 && (code == KEY_LEFT || code == KEY_RIGHT)) {
                int dir = code == KEY_RIGHT ? 1 : -1;
                g_wallpaper_color_idx = (g_wallpaper_color_idx + dir + 6) % 6;
                g_wallpaper_mode = 1;
                save_config();
            } else if (g_wp_menu_sel == 3 && (code == KEY_LEFT || code == KEY_RIGHT)) {
                g_wallpaper_fit = !g_wallpaper_fit;
                if (g_wallpaper_mode == 2 && g_wallpaper_path[0]) load_wallpaper(g_wallpaper_path);
                save_config();
                show_toast(g_wallpaper_fit ? "Wallpaper: Fill (Crop)" : "Wallpaper: Fit (Full)");
            }
            return;
        }
        if (!g_set_in_pane) {
            if (code == KEY_UP && g_set_cat > 0) g_set_cat--;
            else if (code == KEY_DOWN && g_set_cat < SET_CAT_COUNT - 1) g_set_cat++;
            else if (code == KEY_RIGHT) { g_set_in_pane = 1; g_set_row = 0; }
        } else {
            int maxr = settings_row_count(g_set_cat) - 1;
            if (code == KEY_UP && g_set_row > 0) g_set_row--;
            else if (code == KEY_DOWN && g_set_row < maxr) g_set_row++;
            else if (code == KEY_LEFT || code == KEY_RIGHT) {
                int dir = code == KEY_RIGHT ? 1 : -1;
                if (g_set_cat == SET_DISPLAY) {
                    static const int screen_opts[5] = { 0, 30, 60, 120, 300 };
                    static const int sleep_opts[5]  = { 0, 1, 5, 10, 30 };
                    if (g_set_row == 0) { apply_brightness(g_brightness + dir * 10); save_config(); }
                    else if (g_set_row == 1) { hw_apply_volume(g_volume + dir * 10); save_config(); }
                    else if (g_set_row == 2) {
                        hw_apply_speaker(!g_speaker_on);
                        save_config();
                        show_toast(g_speaker_on ? "Audio Output: Speaker ON" : "Audio Output: Headphones (Speaker OFF)");
                    }
                    else if (g_set_row == 3) { g_screen_off_sec = cycle_int(g_screen_off_sec, dir, screen_opts, 5); save_config(); }
                    else if (g_set_row == 4) { g_sleep_off_min = cycle_int(g_sleep_off_min, dir, sleep_opts, 5); save_config(); }
                    else if (g_set_row == 5) {
                        if (g_wallpaper_mode == 2 && g_wallpaper_path[0]) {
                            g_wallpaper_fit = !g_wallpaper_fit;
                            load_wallpaper(g_wallpaper_path);
                            save_config();
                            show_toast(g_wallpaper_fit ? "Wallpaper: Fill (Crop)" : "Wallpaper: Fit (Full)");
                        } else {
                            g_wp_menu_open = 1; g_wp_menu_sel = g_wallpaper_mode;
                        }
                    }
                } else if (g_set_cat == SET_TIME) {
                    if (g_set_row == 6) { g_show_clock = !g_show_clock; save_config(); }
                    else adjust_time_row(g_set_row, dir);
                } else if (code == KEY_LEFT) {
                    g_set_in_pane = 0;
                }
            }
        }
        return;
    }
    if (g_screen == SCR_ALBUM) {
        if (g_album_menu) {
            if (code == KEY_UP && g_album_menu_sel > 0) g_album_menu_sel--;
            else if (code == KEY_DOWN && g_album_menu_sel < 4) g_album_menu_sel++;
            return;
        }
        if (g_album_confirm_del) {
            if (code == KEY_LEFT) g_album_del_sel = 0;
            else if (code == KEY_RIGHT) g_album_del_sel = 1;
            return;
        }
        if (g_album_mode == 0) {
            if (code == KEY_LEFT && g_album_folder_sel > 0) g_album_folder_sel--;
            else if (code == KEY_RIGHT && g_album_folder_sel + 1 < g_album_folder_count) g_album_folder_sel++;
            else if (code == KEY_UP && g_album_folder_sel >= 4) g_album_folder_sel -= 4;
            else if (code == KEY_DOWN && g_album_folder_sel + 4 < g_album_folder_count) g_album_folder_sel += 4;
        } else if (g_album_mode == 1) {
            if (code == KEY_LEFTSHIFT && !g_album_select_mode) toggle_fav_current_album_photo();
            else if (code == KEY_SPACE && g_album_count > 0) {
                g_x_held = 1; g_x_long_fired = 0; g_x_down_ms = now_ms();
                if (g_album_select_mode) {
                    if (album_marked_count() > 0) { g_album_confirm_del = 1; g_album_del_sel = 1; }
                    else g_album_select_mode = 0;
                    g_x_long_fired = 1;
                }
            }
            else if (code == KEY_LEFT && g_album_sel > 0) g_album_sel--;
            else if (code == KEY_RIGHT && g_album_sel + 1 < g_album_count) g_album_sel++;
            else if (code == KEY_UP && g_album_sel >= 4) g_album_sel -= 4;
            else if (code == KEY_DOWN && g_album_sel + 4 < g_album_count) g_album_sel += 4;
        } else if (g_album_mode == 2) {
            if (code == KEY_ENTER) { g_album_menu = 1; g_album_menu_sel = 0; }
            else if (code == KEY_LEFTSHIFT) toggle_fav_current_album_photo();
            else if (code == KEY_SPACE && g_album_count > 0) { g_album_confirm_del = 1; g_album_del_sel = 1; }
            else if ((code == KEY_LEFT || code == KEY_TAB) && g_album_sel > 0) {
                g_album_sel--;
                open_album_fullscreen(g_all_album[g_album_view_idx[g_album_sel]].path);
            } else if ((code == KEY_RIGHT || code == KEY_BACKSPACE) && g_album_sel + 1 < g_album_count) {
                g_album_sel++;
                open_album_fullscreen(g_all_album[g_album_view_idx[g_album_sel]].path);
            }
        }
        return;
    }
    if (g_screen == SCR_FILES) {
        if (code == KEY_UP && g_file_sel > 0) g_file_sel--;
        else if (code == KEY_DOWN && g_file_sel + 1 < g_file_count) g_file_sel++;
        return;
    }
    if (g_screen == SCR_CINEMA) {
        if (g_cin_mode == 0) {
            if (code == KEY_LEFT && g_cin_sel > 0) g_cin_sel--;
            else if (code == KEY_RIGHT && g_cin_sel + 1 < g_cin_view_count) g_cin_sel++;
            else if (code == KEY_TAB || code == KEY_BACKSPACE || code == KEY_SPACE) {
                int dir = (code == KEY_TAB) ? -1 : 1;
                g_cin_filter = (g_cin_filter + dir + 3) % 3;
                cin_rebuild_filter();
            }
        } else if (g_cin_view_count > 0) {
            int item_idx = g_cin_view_idx[g_cin_sel];
            CinItem *it = &g_cin_items[item_idx];
            if (it->is_show) {
                if (code == KEY_UP && g_cin_ep_sel > 0) g_cin_ep_sel--;
                else if (code == KEY_DOWN && g_cin_ep_sel + 1 < g_cin_ep_view_count) g_cin_ep_sel++;
                else if ((code == KEY_TAB || code == KEY_BACKSPACE) && it->season_count > 1) {
                    int dir = (code == KEY_TAB) ? -1 : 1;
                    g_cin_season_sel = (g_cin_season_sel + dir + it->season_count) % it->season_count;
                    cin_filter_eps_season(item_idx);
                }
            }
        }
        return;
    }
    if (g_screen == SCR_BROWSER) {
        if (g_web_mode == 0) {
            if (code == KEY_UP && g_web_sel > 0) { g_web_sel--; if (g_web_sel < g_web_scroll) g_web_scroll = g_web_sel; }
            else if (code == KEY_DOWN && g_web_sel + 1 < g_web_count) { g_web_sel++; if (g_web_sel >= g_web_scroll + 7) g_web_scroll = g_web_sel - 6; }
            else if (code == KEY_SPACE && g_web_count > 0) {
                unlink(g_web_pages[g_web_sel].path);
                show_toast("Deleted saved page");
                web_scan_pages();
            }
        } else if (g_web_menu_open) {
            if (code == KEY_UP && g_web_menu_sel > 0) g_web_menu_sel--;
            else if (code == KEY_DOWN && g_web_menu_sel < 4) g_web_menu_sel++;
            else if (code == KEY_LEFT || code == KEY_RIGHT) {
                int dir = code == KEY_RIGHT ? 1 : -1;
                if (g_web_menu_sel == 0) g_web_reader_theme = (g_web_reader_theme + dir + 4) % 4;
                else if (g_web_menu_sel == 1) g_web_reader_size = (g_web_reader_size + dir + 3) % 3;
                else if (g_web_menu_sel == 2) g_web_reader_spacing = (g_web_reader_spacing + dir + 3) % 3;
                else if (g_web_menu_sel == 3) g_web_reader_margin = !g_web_reader_margin;
                else if (g_web_menu_sel == 4) g_web_reader_images = !g_web_reader_images;
                web_relayout();
            } else if (code == KEY_SPACE) {
                g_web_menu_open = 0;
            }
        } else {
            int top_h = g_web_reader_full ? 4 : 52;
            int view_h = SCR_H - top_h - (g_web_reader_full ? 0 : 34);
            int max_sy = g_web_total_h > view_h ? (g_web_total_h - view_h) : 0;
            if (code == KEY_UP) { g_web_scroll_y -= 48; if (g_web_scroll_y < 0) g_web_scroll_y = 0; }
            else if (code == KEY_DOWN) { g_web_scroll_y += 48; if (g_web_scroll_y > max_sy) g_web_scroll_y = max_sy; }
            else if (code == KEY_TAB) { g_web_scroll_y -= (view_h - 48); if (g_web_scroll_y < 0) g_web_scroll_y = 0; }
            else if (code == KEY_BACKSPACE) { g_web_scroll_y += (view_h - 48); if (g_web_scroll_y > max_sy) g_web_scroll_y = max_sy; }
            else if (code == KEY_PAGEDOWN) { g_web_scroll_y = 0; }
            else if (code == KEY_PAGEUP) { g_web_scroll_y = max_sy; }
            else if (code == KEY_SPACE) { g_web_menu_open = 1; g_web_menu_sel = 0; }
            else if (code == KEY_LEFTSHIFT) { g_web_reader_full = !g_web_reader_full; web_relayout(); show_toast(g_web_reader_full ? "Fullscreen Reading (B/Y exit)" : "Reader bars shown"); }
        }
        return;
    }
    if (g_screen == SCR_MEDIA) {
        if (g_media_confirm_del) {
            if (code == KEY_LEFT) g_media_del_sel = 0;
            else if (code == KEY_RIGHT) g_media_del_sel = 1;
            return;
        }
        if (code == KEY_SPACE && g_media_count > 0) {
            if (g_media_tab == 1 && g_music_view > 0) {
                hw_apply_speaker(!g_speaker_on);
                save_config();
                show_toast(g_speaker_on ? "Speaker ON" : "Headphones (Speaker OFF)");
                return;
            }
            g_x_held = 1; g_x_long_fired = 0; g_x_down_ms = now_ms();
            if (g_media_select_mode) {
                if (media_marked_count() > 0) { g_media_confirm_del = 1; g_media_del_sel = 1; }
                else g_media_select_mode = 0;
                g_x_long_fired = 1;
            }
            return;
        }
        if (g_media_tab == 1 && g_music_view > 0 && g_music_pid > 0 && (code == KEY_PAGEDOWN || code == KEY_PAGEUP)) {
            int dir = (code == KEY_PAGEUP) ? 1 : -1;
            if (g_swap_lr_music) dir = -dir;
            music_seek_rel(dir * 10);
            g_music_seek_key_held = code;
            g_music_seek_key_next_ms = now_ms() + 300;
            return;
        }
        if (code == KEY_LEFTSHIFT && g_media_tab == 1 && g_media_count > 0) {
            if (g_music_view == 0) g_music_view = 3;
            else if (g_music_view == 1) g_music_view = 3;
            else if (g_music_view == 3) g_music_view = (g_lrc_count > 0 && g_music_pid > 0) ? 2 : (g_music_pid > 0 ? 1 : 0);
            else g_music_view = (g_music_pid > 0) ? 1 : 0;
            return;
        }
        if (code == KEY_TAB || code == KEY_BACKSPACE) {
            if (g_media_tab == 1 && g_music_view > 0 && g_media_count > 1) {
                int dir = (code == KEY_BACKSPACE) ? 1 : -1;
                if (g_swap_lr_music) dir = -dir;
                if (g_music_view == 3) {
                    g_media_sel = (g_media_sel + dir + g_media_count) % g_media_count;
                    media_sync_scroll();
                } else {
                    int nxt = (g_music_idx + dir + g_media_count) % g_media_count;
                    music_play_idx(nxt);
                }
            } else {
                g_media_select_mode = 0;
                memset(g_media_marked, 0, sizeof g_media_marked);
                load_media_tab(!g_media_tab);
            }
        } else if (g_media_tab == 1 && (g_music_view == 3 || g_music_pid > 0) && (code == KEY_LEFT || code == KEY_RIGHT)) {
            int dir = (code == KEY_RIGHT) ? 1 : -1;
            if (g_music_view == 3) {
                g_media_sel = (g_media_sel + dir + g_media_count) % g_media_count;
                media_sync_scroll();
            } else {
                int nxt = (g_music_idx + dir + g_media_count) % g_media_count;
                music_play_idx(nxt);
            }
        } else if (code == KEY_UP && g_media_sel > 0) {
            g_media_sel--;
            media_sync_scroll();
        } else if (code == KEY_DOWN && g_media_sel + 1 < g_media_count) {
            g_media_sel++;
            media_sync_scroll();
        }
        return;
    }

    /* HOME menu navigation */
    if (code == KEY_LEFTSHIFT && g_last_game_path[0]) { /* Y = Quick Resume last played game */
        for (int i = 0; i < g_game_count; i++) {
            if (!strcmp(g_games[i].path, g_last_game_path)) {
                launch_game_path(g_games[i].path, g_games[i].console_idx);
                return;
            }
        }
    }
    if (code == KEY_ENTER && g_zone == 0 && g_filtered_count > 0) {
        g_opt_sel = 0; set_screen(SCR_OPTIONS);
    } else if ((code == KEY_TAB && g_r1_held_ui) || (code == KEY_BACKSPACE && g_l1_held_ui)) { /* L1+R1 -> Favorites */
        g_console_filter = -1;
        g_active_pos = g_active_count - 1;
        g_zone = 0;
        g_sel_game = 0;
        g_filter_fade = 1.0f;
        rebuild_filter();
    } else if (code == KEY_TAB && g_active_count > 1) { /* L1 ONLY */
        g_active_pos = (g_active_pos + g_active_count - 1) % g_active_count;
        g_console_filter = g_active_consoles[g_active_pos];
        g_filter_fade = 1.0f;
        rebuild_filter();
    } else if (code == KEY_BACKSPACE && g_active_count > 1) { /* R1 ONLY */
        g_active_pos = (g_active_pos + 1) % g_active_count;
        g_console_filter = g_active_consoles[g_active_pos];
        g_filter_fade = 1.0f;
        rebuild_filter();
    } else if (code == KEY_DOWN) {
        g_zone = 1;
    } else if (code == KEY_UP) {
        g_zone = 0;
    } else if (code == KEY_LEFT) {
        if (g_zone == 0 && g_filtered_count > 0) {
            if (g_sel_game > 0) g_sel_game--;
            else if (g_loop_games && g_filtered_count > 1) g_sel_game = g_filtered_count - 1;
        }
        else if (g_zone == 1 && g_sel_dock > 0) g_sel_dock--;
    } else if (code == KEY_RIGHT) {
        if (g_zone == 0 && g_filtered_count > 0) {
            if (g_sel_game + 1 < g_filtered_count) g_sel_game++;
            else if (g_loop_games && g_filtered_count > 1) g_sel_game = 0;
        }
        else if (g_zone == 1 && g_sel_dock + 1 < DOCK_COUNT) g_sel_dock++;
    }
}

int main(int argc, char **argv) {
    load_console_conf();
    load_font();
    load_console_icons();
    load_config();
    if (g_wallpaper_mode == 2 && g_wallpaper_path[0]) load_wallpaper(g_wallpaper_path);
    struct utsname uts;
    if (uname(&uts) == 0) snprintf(g_kernel_str, sizeof g_kernel_str, "%s %s", uts.sysname, uts.release);

    /* Full multi-screen preview QA modes! */
    if (argc >= 3 && !strncmp(argv[1], "--preview-", 10)) {
        const char *mode = argv[1] + 10;
        const char *covers = (argc >= 4) ? argv[3] : NULL;
        add_demo_games(covers);
        g_usb_configured = 1;
        g_charging = 1;
        g_bat_smooth = 86;
        if (!strcmp(mode, "dark")) { g_dark = 1; g_zone = 1; g_sel_dock = 4; }
        else if (!strcmp(mode, "glow")) { g_dark = 2; g_theme_glow = 1; g_zone = 1; g_sel_dock = 2; }
        else if (!strcmp(mode, "cinema")) { cin_scan_library(); g_screen = SCR_CINEMA; g_cin_mode = 0; g_cin_sel = 0; }
        else if (!strcmp(mode, "cinema-detail")) { cin_scan_library(); g_screen = SCR_CINEMA; if (g_cin_view_count > 0) cin_open_detail(g_cin_view_idx[0]); }
        else if (!strcmp(mode, "themes")) { g_dark = 2; g_theme_glow = 1; g_screen = SCR_SETTINGS; g_set_cat = SET_THEME; g_set_in_pane = 1; g_set_row = 2; }
        else if (!strncmp(mode, "ipod-", 5)) {
            g_screen = SCR_MEDIA; g_media_tab = 1; g_media_count = 12; g_music_idx = 2; g_music_paused = 0;
            g_music_pos_sec = 84.0f; g_music_dur_sec = 225.0f;
            snprintf(g_music_title, sizeof g_music_title, "Starlight Boulevard");
            snprintf(g_music_artist, sizeof g_music_artist, "Arcadia Synthwave");
            snprintf(g_music_album, sizeof g_music_album, "Midnight Handhelds (2026)");
            g_lrc_count = 5;
            g_lrc[0] = (LrcLine){ 72.0f, "Neon reflections on the glass tonight" };
            g_lrc[1] = (LrcLine){ 82.0f, "Spinning the wheel beneath the pale moonlight" };
            g_lrc[2] = (LrcLine){ 92.0f, "Every old melody feels brand new" };
            g_lrc[3] = (LrcLine){ 102.0f, "Sixty frames drifting in electric blue" };
            g_lrc[4] = (LrcLine){ 112.0f, "Hold on tight till the morning comes" };
            if (covers) {
                char cp[320];
                snprintf(cp, sizeof cp, "%s/gba/1636 - Pokemon Fire Red (U)(Squirrels).png", covers);
                music_try_load_cover_file(cp);
            }
            if (!strcmp(mode, "ipod-light")) { g_dark = 0; g_theme_glow = 0; g_music_view = 1; }
            else if (!strcmp(mode, "ipod-dark")) { g_dark = 1; g_theme_glow = 0; g_music_view = 1; }
            else if (!strcmp(mode, "ipod-glow")) { g_dark = 2; g_theme_glow = 1; g_music_view = 1; g_music_seek_badge = 5; g_music_seek_badge_t = 0.8f; }
            else { g_dark = 1; g_theme_glow = 0; g_music_view = 2; }
        }
        else if (!strcmp(mode, "settings")) { g_screen = SCR_SETTINGS; g_set_cat = SET_DISPLAY; g_set_in_pane = 1; g_set_row = 0; }
        else if (!strcmp(mode, "sysinfo")) { g_screen = SCR_SETTINGS; g_set_cat = SET_ABOUT; g_set_in_pane = 0; }
        else if (!strcmp(mode, "usb")) { g_screen = SCR_SETTINGS; g_set_cat = SET_USB; g_set_in_pane = 1; g_usb_pc_conn = 1; g_usb_mtp_on = 1; }
        else if (!strcmp(mode, "options")) { g_screen = SCR_OPTIONS; g_opt_sel = 0; }
        else if (!strcmp(mode, "power")) { g_screen = SCR_POWER; g_power_sel = 1; }
        else if (!strcmp(mode, "slidepower")) { g_screen = SCR_SLIDE_POWER; g_slide_pos = 0.0f; }
        else if (!strcmp(mode, "volhud")) { g_volume = 70; g_vol_hud_t = 1.5f; }
        else if (!strcmp(mode, "charging")) { g_charge_anim_t = 1.5f; g_pulse_t = 0.7f; g_bat_smooth = 74; }
        else if (!strcmp(mode, "gba")) { g_console_filter = 1; rebuild_filter(); }
        else if (!strcmp(mode, "wallpaper")) {
            g_wallpaper_mode = 2;
            if (covers) {
                char wp[320];
                snprintf(wp, sizeof wp, "%s/gba/Pokemon - Emerald Version (USA, Europe).png", covers);
                load_wallpaper(wp);
            }
            g_game_count = 2; /* leave room for frosted translucent ghost boxes! */
            rebuild_filter();
        }
        else if (!strcmp(mode, "web") && covers) {
            g_screen = SCR_BROWSER;
            g_web_reader_theme = 1; /* warm Sepia Reading Mode */
            g_web_reader_images = 1;
            web_open_page(covers, 0);
            g_web_mode = 1;
            g_web_scroll_y = 0;
        }
        else if (!strcmp(mode, "web-ball") && covers) {
            g_screen = SCR_BROWSER;
            g_web_reader_theme = 0; /* crisp Light Reading Mode */
            g_web_reader_images = 1;
            web_open_page(covers, 0);
            g_web_mode = 1;
            g_web_scroll_y = 0;
            for (int wi = 0; wi < g_web_line_count; wi++) {
                if (g_web_lines[wi].kind == 8 && strstr(g_web_lines[wi].target, "poke_ball")) {
                    g_web_scroll_y = g_web_lines[wi].y > 38 ? g_web_lines[wi].y - 38 : 0;
                    break;
                }
            }
        }
        else if (!strcmp(mode, "web-fmt") && covers) {
            g_screen = SCR_BROWSER;
            g_web_reader_theme = 0;
            g_web_reader_images = 1;
            web_open_page(covers, 0);
            g_web_mode = 1;
            g_web_scroll_y = 0;
        }
        else if (!strcmp(mode, "album")) { g_screen = SCR_ALBUM; g_album_mode = 0; rebuild_album_folders(); }
        else if (!strcmp(mode, "albumfull")) {
            g_screen = SCR_ALBUM;
            if (covers) {
                char gd[320];
                snprintf(gd, sizeof gd, "%s/gba", covers);
                scan_album_recursive(gd, "Game Boy Advance", 0);
                if (g_all_album_count > 1) g_all_album[1].fav = 1;
                rebuild_album_folders();
                rebuild_album_view("All Photos");
                if (g_album_count > 2) { g_album_sel = 2; open_album_fullscreen(g_all_album[g_album_view_idx[g_album_sel]].path); }
            }
        }
        render_frame(active_theme());
        write_ppm(argv[2]);
        printf("PREVIEW_OK %s\n", argv[2]);
        return 0;
    }

    scan_games();
    apply_brightness(g_brightness);
    hw_apply_volume(g_volume);
    hw_apply_speaker(g_speaker_on);
    /* Deferred refresh_usb_status(): avoids blocking Frame 1 on popen("sh nzeus-usbmode.sh status") on E3100! */

    int fbfd = open("/dev/fb0", O_RDWR | O_CLOEXEC);
    if (fbfd < 0) { perror("/dev/fb0"); return 1; }
    g_fbfd = fbfd;
    struct fb_fix_screeninfo finfo;
    struct fb_var_screeninfo vinfo;
    ioctl(fbfd, FBIOGET_FSCREENINFO, &finfo);
    ioctl(fbfd, FBIOGET_VSCREENINFO, &vinfo);
    g_fb_map = (uint8_t *)mmap(NULL, finfo.smem_len, PROT_READ | PROT_WRITE, MAP_SHARED, fbfd, 0);
    if (g_fb_map == MAP_FAILED) { perror("mmap /dev/fb0"); return 1; }
    g_fb_bpp = (int)vinfo.bits_per_pixel;
    g_fb_stride = (int)finfo.line_length;
    g_fb_w = (int)vinfo.xres;
    g_fb_h = (int)vinfo.yres;
    g_fb_ready = 1;
    ioctl(fbfd, FBIOBLANK, FB_BLANK_UNBLANK);
    fprintf(stderr, "arcadia-home: fb ready %dx%d %dbpp stride=%d\n", g_fb_w, g_fb_h, g_fb_bpp, g_fb_stride);
    fflush(stderr);

    for (int i = 0; i < 8; i++) {
        char p[32];
        snprintf(p, sizeof p, "/dev/input/event%d", i);
        int fd = open(p, O_RDONLY | O_NONBLOCK | O_CLOEXEC);
        if (fd >= 0) {
            struct input_absinfo ai;
            if (ioctl(fd, EVIOCGABS(ABS_X), &ai) == 0 && ai.maximum > ai.minimum) {
                g_abs_x_min = ai.minimum;
                g_abs_x_max = ai.maximum;
            }
            if (ioctl(fd, EVIOCGABS(ABS_Y), &ai) == 0 && ai.maximum > ai.minimum) {
                g_abs_y_min = ai.minimum;
                g_abs_y_max = ai.maximum;
            }
            g_ev_fds[g_ev_n++] = fd;
        }
    }

    uint64_t last = now_ms();
    g_last_input_ms = last;
    for (;;) {
        uint64_t frame_start = now_ms();
        float dt = (float)(frame_start - last) / 1000.0f;
        if (dt > 0.1f) dt = 0.016f;
        last = frame_start;
        g_pulse_t += dt;
        if (g_app_anim < 1.0f) { g_app_anim += dt * 6.5f; if (g_app_anim > 1.0f) g_app_anim = 1.0f; }
        if (g_filter_fade > 0.0f) { g_filter_fade -= dt * 0.9f; if (g_filter_fade < 0.0f) g_filter_fade = 0.0f; }
        if (g_toast_t > 0.0f) { g_toast_t -= dt; if (g_toast_t < 0.0f) g_toast_t = 0.0f; }
        if (g_vol_hud_t > 0.0f) { g_vol_hud_t -= dt; if (g_vol_hud_t < 0.0f) g_vol_hud_t = 0.0f; }
        if (g_bri_hud_t > 0.0f) { g_bri_hud_t -= dt; if (g_bri_hud_t < 0.0f) g_bri_hud_t = 0.0f; }
        if (g_flash_t > 0.0f) { g_flash_t -= dt * 4.5f; if (g_flash_t < 0.0f) g_flash_t = 0.0f; }
        if (g_charge_anim_t > 0.0f) { g_charge_anim_t -= dt; if (g_charge_anim_t < 0.0f) g_charge_anim_t = 0.0f; }
        if (g_fade_in_t > 0.0f) { g_fade_in_t -= dt * 4.0f; if (g_fade_in_t < 0.0f) g_fade_in_t = 0.0f; }
        if (g_music_seek_badge_t > 0.0f) { g_music_seek_badge_t -= dt; if (g_music_seek_badge_t < 0.0f) g_music_seek_badge_t = 0.0f; }
        if (g_music_pid > 0 && !g_music_paused) {
            g_music_pos_sec += dt;
            if (g_music_dur_sec > 0.0f && g_music_pos_sec > g_music_dur_sec) g_music_pos_sec = g_music_dur_sec;
        }
        /* Auto sleep timer on HOME / system apps (paused while Wired PC Controller or Music Player is active) */
        if (g_screen_off_sec > 0 && !g_screen_dimmed && g_screen != SCR_SLIDE_POWER && g_screen != SCR_CONTROLLER &&
            !(g_screen == SCR_MEDIA && g_media_tab == 1 && g_music_pid > 0 && !g_music_paused) &&
            frame_start - g_last_input_ms >= (uint64_t)g_screen_off_sec * 1000ULL) {
            enter_real_sleep();
            last = now_ms();
            continue;
        }
        update_status(frame_start);
        music_poll_auto_next();
        if (g_screen == SCR_CONTROLLER) {
            if (g_deck_flash_t > 0.0f) {
                g_deck_flash_t -= dt;
                if (g_deck_flash_t <= 0.0f) { g_deck_flash_t = 0.0f; g_need_full_redraw = 1; }
            }
            pad_poll_status(frame_start);
            if (!g_pad_deck_mode && !g_pad_menu_open && !g_pad_screen_off &&
                g_fn_held && g_pad_fn_down_ms > 0 && !g_pad_fn_chord_used && !g_pad_fn_long_fired &&
                frame_start - g_pad_fn_down_ms >= 550) {
                g_pad_fn_long_fired = 1;
                g_pad_menu_open = 1;
                pad_send_cmd("PAUSE 1\n");
                g_need_full_redraw = 1;
            }
            if (g_pad_btns[8] && g_pad_btns[9] && !g_fn_held) {
                if (!g_pad_exit_ms) g_pad_exit_ms = frame_start;
                else if (frame_start - g_pad_exit_ms >= 600) pad_exit(active_theme());
            } else g_pad_exit_ms = 0;
        }

        /* 3-second FN long-press opens Task Manager from HOME & all built-in apps */
        if (g_screen != SCR_CONTROLLER && g_screen != SCR_SLIDE_POWER &&
            g_fn_held && g_ui_fn_down_ms > 0 && !g_ui_fn_chord_used && !g_ui_fn_taskmgr_fired &&
            frame_start - g_ui_fn_down_ms >= 3000) {
            g_ui_fn_taskmgr_fired = 1;
            g_ui_fn_last_tap_ms = 0;
            if (launch_task_manager(0) < 0) show_toast("arcadia-taskmgr not installed");
            last = now_ms();
            continue;
        }

        struct input_event ev;
        for (int i = 0; i < g_ev_n; i++) {
            while (read(g_ev_fds[i], &ev, sizeof ev) == (ssize_t)sizeof ev) {
                if (ev.type == EV_KEY && ev.value != 2) {
                    handle_key_ex(ev.code, ev.value != 0, 0);
                    g_need_full_redraw = 1;
                } else if (ev.type == EV_ABS && ev.code == ABS_X) {
                    int mid = (g_abs_x_min + g_abs_x_max) / 2;
                    int half = (g_abs_x_max - g_abs_x_min) / 2;
                    if (g_screen == SCR_MEDIA && g_media_tab == 1 && g_music_view > 0 && half > 0) {
                        g_pad_lx = (float)(ev.value - mid) / (float)half;
                        music_wheel_update(g_pad_lx, g_pad_ly);
                        g_need_full_redraw = 1;
                    } else if (g_screen == SCR_CONTROLLER && half > 0) {
                        g_pad_lx = (float)(ev.value - mid) / (float)half;
                        if (g_pad_lx > 1.0f) g_pad_lx = 1.0f; if (g_pad_lx < -1.0f) g_pad_lx = -1.0f;
                        g_need_full_redraw = 1;
                    }
                    int nd = 0;
                    if (half > 0) {
                        if (ev.value > mid + half / 2) nd = 1;
                        else if (ev.value < mid - half / 2) nd = -1;
                    }
                    if (g_screen == SCR_SLIDE_POWER) {
                        g_slide_right_axis = (nd > 0);
                    } else if (g_screen != SCR_CONTROLLER && !(g_screen == SCR_MEDIA && g_media_tab == 1 && g_music_view > 0) && nd != g_stick_dir_x) {
                        if (g_stick_dir_x < 0) handle_key_ex(KEY_LEFT, 0, 0);
                        else if (g_stick_dir_x > 0) handle_key_ex(KEY_RIGHT, 0, 0);
                        g_stick_dir_x = nd;
                        if (nd < 0) handle_key_ex(KEY_LEFT, 1, 0);
                        else if (nd > 0) handle_key_ex(KEY_RIGHT, 1, 0);
                        g_need_full_redraw = 1;
                    }
                } else if (ev.type == EV_ABS && ev.code == ABS_Y && g_screen != SCR_SLIDE_POWER) {
                    int mid = (g_abs_y_min + g_abs_y_max) / 2;
                    int half = (g_abs_y_max - g_abs_y_min) / 2;
                    if (g_screen == SCR_MEDIA && g_media_tab == 1 && g_music_view > 0 && half > 0) {
                        g_pad_ly = (float)(ev.value - mid) / (float)half;
                        music_wheel_update(g_pad_lx, g_pad_ly);
                        g_need_full_redraw = 1;
                    } else if (g_screen == SCR_CONTROLLER && half > 0) {
                        g_pad_ly = (float)(ev.value - mid) / (float)half;
                        if (g_pad_ly > 1.0f) g_pad_ly = 1.0f; if (g_pad_ly < -1.0f) g_pad_ly = -1.0f;
                        g_need_full_redraw = 1;
                    }
                    int nd = 0;
                    if (half > 0) {
                        if (ev.value > mid + half / 2) nd = 1;
                        else if (ev.value < mid - half / 2) nd = -1;
                    }
                    if (g_screen != SCR_CONTROLLER && !(g_screen == SCR_MEDIA && g_media_tab == 1 && g_music_view > 0) && nd != g_stick_dir_y) {
                        if (g_stick_dir_y < 0) handle_key_ex(KEY_UP, 0, 0);
                        else if (g_stick_dir_y > 0) handle_key_ex(KEY_DOWN, 0, 0);
                        g_stick_dir_y = nd;
                        if (nd < 0) handle_key_ex(KEY_UP, 1, 0);
                        else if (nd > 0) handle_key_ex(KEY_DOWN, 1, 0);
                        g_need_full_redraw = 1;
                    }
                } else if (g_screen == SCR_CONTROLLER && ev.type == EV_ABS && (ev.code == ABS_RX || ev.code == ABS_RY)) {
                    int mid = (g_abs_x_min + g_abs_x_max) / 2;
                    int half = (g_abs_x_max - g_abs_x_min) / 2;
                    if (half > 0) {
                        float nv = (float)(ev.value - mid) / (float)half;
                        if (nv > 1.0f) nv = 1.0f; if (nv < -1.0f) nv = -1.0f;
                        if (ev.code == ABS_RX) g_pad_rx = nv; else g_pad_ry = nv;
                        g_need_full_redraw = 1;
                    }
                }
            }
        }
        /* Software auto-repeat for held D-pad, analog stick, Volume, and FN+Volume brightness */
        if (g_rep_key && now_ms() >= g_rep_next_ms) {
            handle_key_ex(g_rep_key, 1, 1);
            g_rep_next_ms = now_ms() + ((g_rep_key == KEY_VOLUMEUP || g_rep_key == KEY_VOLUMEDOWN) ? 110 : 75);
            g_need_full_redraw = 1;
        }
        /* Continuous seek while holding Left Stick horizontally or L2/R2 in iPod Now Playing */
        if (g_screen == SCR_MEDIA && g_media_tab == 1 && g_music_view > 0 && g_music_pid > 0) {
            uint64_t tnow = now_ms();
            if (g_music_tilt_dir != 0 && tnow >= g_music_tilt_next_ms) {
                music_seek_rel(g_music_tilt_dir * 10);
                g_music_tilt_next_ms = tnow + 240;
                g_need_full_redraw = 1;
            } else if (g_music_seek_key_held && tnow >= g_music_seek_key_next_ms) {
                int sdir = (g_music_seek_key_held == KEY_PAGEUP) ? 1 : -1;
                if (g_swap_lr_music) sdir = -sdir;
                music_seek_rel(sdir * 10);
                g_music_seek_key_next_ms = tnow + 240;
                g_need_full_redraw = 1;
            }
        }
        /* Long-press Power button (0.40s, well before kernel 3s hard cutoff!) -> Slide to Power Off */
        if (g_pwr_held && !g_pwr_long_fired && g_screen != SCR_SLIDE_POWER) {
            uint64_t held_ms = now_ms() - g_pwr_down_ms;
            if (held_ms > 2500) {
                g_pwr_held = 0; /* stale stuck state guard */
            } else if (held_ms >= 400) {
                g_pwr_long_fired = 1;
                g_slide_pos = 0.0f; g_slide_right_key = 0; g_slide_right_axis = 0;
                set_screen(SCR_SLIDE_POWER);
                g_need_full_redraw = 1;
            }
        }
        if (g_x_held && !g_x_long_fired && now_ms() - g_x_down_ms >= 450) {
            if (g_screen == SCR_ALBUM && g_album_mode == 1 && g_album_count > 0 && !g_album_confirm_del) {
                g_x_long_fired = 1;
                g_album_select_mode = 1;
                memset(g_album_marked, 0, sizeof g_album_marked);
                g_album_marked[g_album_sel] = 1;
                g_need_full_redraw = 1;
            } else if (g_screen == SCR_MEDIA && g_media_count > 0 && !g_media_confirm_del) {
                g_x_long_fired = 1;
                g_media_select_mode = 1;
                memset(g_media_marked, 0, sizeof g_media_marked);
                g_media_marked[g_media_sel] = 1;
                g_need_full_redraw = 1;
            }
        }
        if (g_a_held && !g_a_long_fired && g_screen == SCR_HOME && now_ms() - g_a_down_ms >= 550) {
            if (g_zone == 0 && g_filtered_count > 0) {
                g_a_long_fired = 1;
                g_opt_sel = 0;
                set_screen(SCR_OPTIONS);
                g_need_full_redraw = 1;
            } else if (g_zone == 1 && g_sel_dock == 8) {
                g_a_long_fired = 1;
                g_slide_pos = 0.0f; g_slide_right_key = 0; g_slide_right_axis = 0;
                set_screen(SCR_SLIDE_POWER);
                g_need_full_redraw = 1;
            }
        }
        /* Smooth Slide-to-Power-Off progression / snap-back */
        if (g_screen == SCR_SLIDE_POWER) {
            if (g_slide_right_key || g_slide_right_axis) {
                g_slide_pos += dt * 1.45f;
                if (g_slide_pos >= 1.0f) {
                    g_slide_pos = 1.0f;
                    save_config();
                    fade_to_black(6);
                    sync();
                    reboot(RB_POWER_OFF);
                }
            } else if (g_slide_pos > 0.0f) {
                g_slide_pos -= dt * 3.8f;
                if (g_slide_pos < 0.0f) g_slide_pos = 0.0f;
            }
        }

        if (g_screen == SCR_CONTROLLER && g_pad_screen_off) {
            /* Backlight is physically off; skip rendering & sleep longer to save extra battery while USB pad stays live */
            g_need_full_redraw = 0;
            usleep(35000);
            continue;
        }
        render_frame(active_theme());
        if (g_fade_in_t > 0.01f)
            fill_rect(0, 0, SCR_W, SCR_H, (Color){10, 10, 12}, (uint8_t)(g_fade_in_t * 255.0f));
        present_fb();
        g_need_full_redraw = 0;

        /* Exact 60 FPS frame pacing (sleep ONLY remaining budget, never blind 16ms!) */
        uint64_t elapsed = now_ms() - frame_start;
        if (elapsed < 16) usleep((useconds_t)((16 - elapsed) * 1000));
    }
    return 0;
}

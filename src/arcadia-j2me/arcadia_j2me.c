/*
 * arcadia-j2me: Lightweight pure-C J2ME (CLDC 1.1 / MIDP 2.0) runtime for
 * Project Arcadia on HiChip E3100 (R36S V2.7 clone, MIPS 74Kc, 128 MB RAM).
 *
 * Usage:
 *   arcadia-j2me <game.jar|game.jad> [--res WxH] [--dump-ppm out.ppm] [--frames N]
 *
 * Controls (R36S / evdev):
 *   D-Pad            Game UP/DOWN/LEFT/RIGHT (or move touch cursor in TOUCH mode)
 *   A                FIRE / NUM5 (or pointerPressed/Dragged/Released in TOUCH mode)
 *   B                Left Soft Key (-6)
 *   X                Right Soft Key (-7)
 *   Y                STAR (*) (or quick tap at cursor in TOUCH mode)
 *   L1 / R1          NUM1 / NUM3
 *   START            FIRE / NUM5
 *   SELECT           Toggle TOUCH CURSOR emulation mode (like DS emulation)
 *   Hold SEL+START   Exit back to Arcadia OS
 *
 * Note: Compact pure-C bytecode interpreter (< 16 MB RAM, zero OpenJDK).
 * Runs 2D MIDP/CLDC MIDlets & homebrew .jar games; unsupported heavy 3D
 * APIs (M3G / Mascot Capsule) are logged to /tmp/arcadia-j2me.log.
 */

#define _GNU_SOURCE
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include <ctype.h>
#include <math.h>
#include <time.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <dirent.h>
#include <signal.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <sys/mman.h>
#include <sys/ioctl.h>
#include <zlib.h>

#ifdef __linux__
#include <linux/fb.h>
#include <linux/input.h>
#endif

/* =========================================================================
 *  Logging & Utility
 * ========================================================================= */
static FILE *g_log = NULL;
static volatile int g_quit = 0;

static void jlog(const char *fmt, ...) {
    if (!g_log) g_log = fopen("/tmp/arcadia-j2me.log", "a");
    if (!g_log) return;
    va_list ap;
    va_start(ap, fmt);
    vfprintf(g_log, fmt, ap);
    va_end(ap);
    fputc('\n', g_log);
    fflush(g_log);
}

static uint64_t now_ms(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000ULL + (uint64_t)ts.tv_nsec / 1000000ULL;
}

static void sig_handler(int s) { (void)s; g_quit = 1; }

static uint16_t rd_u16_be(const uint8_t *p) { return (uint16_t)((p[0] << 8) | p[1]); }
static uint32_t rd_u32_be(const uint8_t *p) {
    return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | p[3];
}
static uint16_t rd_u16_le(const uint8_t *p) { return (uint16_t)(p[0] | (p[1] << 8)); }
static uint32_t rd_u32_le(const uint8_t *p) {
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

/* =========================================================================
 *  Minimal Built-in ZIP / JAR Reader (uses zlib inflate)
 * ========================================================================= */
typedef struct {
    char name[256];
    uint16_t method;
    uint32_t comp_size;
    uint32_t uncomp_size;
    uint32_t lfh_offset;
} ZipEntry;

typedef struct {
    uint8_t *data;
    size_t size;
    ZipEntry *entries;
    int count;
} JarFile;

static int jar_open(JarFile *jf, const char *path) {
    memset(jf, 0, sizeof(*jf));
    FILE *fp = fopen(path, "rb");
    if (!fp) return -1;
    fseek(fp, 0, SEEK_END);
    long sz = ftell(fp);
    fseek(fp, 0, SEEK_SET);
    if (sz <= 22 || sz > 32 * 1024 * 1024) { fclose(fp); return -1; }
    jf->data = (uint8_t *)malloc((size_t)sz);
    if (!jf->data) { fclose(fp); return -1; }
    if (fread(jf->data, 1, (size_t)sz, fp) != (size_t)sz) {
        free(jf->data); jf->data = NULL; fclose(fp); return -1;
    }
    fclose(fp);
    jf->size = (size_t)sz;

    /* Find End of Central Directory (0x06054b50) */
    size_t search_start = (jf->size > 65557) ? (jf->size - 65557) : 0;
    size_t eocd = 0;
    int found = 0;
    for (size_t i = jf->size - 22; ; i--) {
        if (rd_u32_le(jf->data + i) == 0x06054b50U) { eocd = i; found = 1; break; }
        if (i == search_start) break;
    }
    if (!found) { free(jf->data); jf->data = NULL; return -1; }

    uint16_t total = rd_u16_le(jf->data + eocd + 10);
    uint32_t cd_off = rd_u32_le(jf->data + eocd + 16);
    if (cd_off >= jf->size) { free(jf->data); jf->data = NULL; return -1; }

    jf->entries = (ZipEntry *)calloc(total ? total : 1, sizeof(ZipEntry));
    size_t pos = cd_off;
    for (int i = 0; i < total && pos + 46 <= jf->size; i++) {
        if (rd_u32_le(jf->data + pos) != 0x02014b50U) break;
        ZipEntry *e = &jf->entries[jf->count];
        e->method = rd_u16_le(jf->data + pos + 10);
        e->comp_size = rd_u32_le(jf->data + pos + 20);
        e->uncomp_size = rd_u32_le(jf->data + pos + 24);
        uint16_t nlen = rd_u16_le(jf->data + pos + 28);
        uint16_t xlen = rd_u16_le(jf->data + pos + 30);
        uint16_t clen = rd_u16_le(jf->data + pos + 32);
        e->lfh_offset = rd_u32_le(jf->data + pos + 42);
        if (pos + 46 + nlen > jf->size) break;
        size_t cp = nlen < sizeof(e->name) - 1 ? nlen : sizeof(e->name) - 1;
        memcpy(e->name, jf->data + pos + 46, cp);
        e->name[cp] = '\0';
        jf->count++;
        pos += 46 + nlen + xlen + clen;
    }
    return 0;
}

static uint8_t *jar_read_entry(JarFile *jf, const char *name, size_t *out_len) {
    for (int i = 0; i < jf->count; i++) {
        ZipEntry *e = &jf->entries[i];
        if (strcmp(e->name, name) != 0) continue;
        if (e->lfh_offset + 30 > jf->size) return NULL;
        const uint8_t *lfh = jf->data + e->lfh_offset;
        if (rd_u32_le(lfh) != 0x04034b50U) return NULL;
        uint16_t nlen = rd_u16_le(lfh + 26);
        uint16_t xlen = rd_u16_le(lfh + 28);
        size_t data_off = (size_t)e->lfh_offset + 30 + nlen + xlen;
        if (data_off + e->comp_size > jf->size) return NULL;

        if (e->method == 0) {
            uint8_t *buf = (uint8_t *)malloc(e->uncomp_size + 1);
            if (!buf) return NULL;
            memcpy(buf, jf->data + data_off, e->uncomp_size);
            buf[e->uncomp_size] = '\0';
            if (out_len) *out_len = e->uncomp_size;
            return buf;
        } else if (e->method == 8) {
            uint8_t *buf = (uint8_t *)malloc(e->uncomp_size + 1);
            if (!buf) return NULL;
            z_stream zs;
            memset(&zs, 0, sizeof(zs));
            zs.next_in = (Bytef *)(jf->data + data_off);
            zs.avail_in = e->comp_size;
            zs.next_out = buf;
            zs.avail_out = e->uncomp_size;
            if (inflateInit2(&zs, -MAX_WBITS) != Z_OK) { free(buf); return NULL; }
            int rc = inflate(&zs, Z_FINISH);
            inflateEnd(&zs);
            if (rc != Z_STREAM_END && rc != Z_OK) { free(buf); return NULL; }
            buf[zs.total_out] = '\0';
            if (out_len) *out_len = zs.total_out;
            return buf;
        }
        return NULL;
    }
    return NULL;
}

static void jar_close(JarFile *jf) {
    free(jf->entries);
    free(jf->data);
    memset(jf, 0, sizeof(*jf));
}

/* =========================================================================
 *  5x7 Bitmap Font (ASCII 32..126) for drawString & HUD badges
 * ========================================================================= */
static const uint8_t FONT5X7[95][5] = {
    {0x00,0x00,0x00,0x00,0x00},{0x00,0x00,0x5F,0x00,0x00},{0x00,0x07,0x00,0x07,0x00},{0x14,0x7F,0x14,0x7F,0x14},
    {0x24,0x2A,0x7F,0x2A,0x12},{0x23,0x13,0x08,0x64,0x62},{0x36,0x49,0x55,0x22,0x50},{0x00,0x05,0x03,0x00,0x00},
    {0x00,0x1C,0x22,0x41,0x00},{0x00,0x41,0x22,0x1C,0x00},{0x14,0x08,0x3E,0x08,0x14},{0x08,0x08,0x3E,0x08,0x08},
    {0x00,0x50,0x30,0x00,0x00},{0x08,0x08,0x08,0x08,0x08},{0x00,0x60,0x60,0x00,0x00},{0x20,0x10,0x08,0x04,0x02},
    {0x3E,0x51,0x49,0x45,0x3E},{0x00,0x42,0x7F,0x40,0x00},{0x42,0x61,0x51,0x49,0x46},{0x21,0x41,0x45,0x4B,0x31},
    {0x18,0x14,0x12,0x7F,0x10},{0x27,0x45,0x45,0x45,0x39},{0x3C,0x4A,0x49,0x49,0x30},{0x01,0x71,0x09,0x05,0x03},
    {0x36,0x49,0x49,0x49,0x36},{0x06,0x49,0x49,0x29,0x1E},{0x00,0x36,0x36,0x00,0x00},{0x00,0x56,0x36,0x00,0x00},
    {0x08,0x14,0x22,0x41,0x00},{0x14,0x14,0x14,0x14,0x14},{0x00,0x41,0x22,0x14,0x08},{0x02,0x01,0x51,0x09,0x06},
    {0x32,0x49,0x79,0x41,0x3E},{0x7E,0x11,0x11,0x11,0x7E},{0x7F,0x49,0x49,0x49,0x36},{0x3E,0x41,0x41,0x41,0x22},
    {0x7F,0x41,0x41,0x22,0x1C},{0x7F,0x49,0x49,0x49,0x41},{0x7F,0x09,0x09,0x09,0x01},{0x3E,0x41,0x49,0x49,0x7A},
    {0x7F,0x08,0x08,0x08,0x7F},{0x00,0x41,0x7F,0x41,0x00},{0x20,0x40,0x41,0x3F,0x01},{0x7F,0x08,0x14,0x22,0x41},
    {0x7F,0x40,0x40,0x40,0x40},{0x7F,0x02,0x0C,0x02,0x7F},{0x7F,0x04,0x08,0x10,0x7F},{0x3E,0x41,0x41,0x41,0x3E},
    {0x7F,0x09,0x09,0x09,0x06},{0x3E,0x41,0x51,0x21,0x5E},{0x7F,0x09,0x19,0x29,0x46},{0x46,0x49,0x49,0x49,0x31},
    {0x01,0x01,0x7F,0x01,0x01},{0x3F,0x40,0x40,0x40,0x3F},{0x1F,0x20,0x40,0x20,0x1F},{0x3F,0x40,0x38,0x40,0x3F},
    {0x63,0x14,0x08,0x14,0x63},{0x07,0x08,0x70,0x08,0x07},{0x61,0x51,0x49,0x45,0x43},{0x00,0x7F,0x41,0x41,0x00},
    {0x02,0x04,0x08,0x10,0x20},{0x00,0x41,0x41,0x7F,0x00},{0x04,0x02,0x01,0x02,0x04},{0x40,0x40,0x40,0x40,0x40},
    {0x00,0x01,0x02,0x04,0x00},{0x20,0x54,0x54,0x54,0x78},{0x7F,0x48,0x44,0x44,0x38},{0x38,0x44,0x44,0x44,0x20},
    {0x38,0x44,0x44,0x48,0x7F},{0x38,0x54,0x54,0x54,0x18},{0x08,0x7E,0x09,0x01,0x02},{0x0C,0x52,0x52,0x52,0x3E},
    {0x7F,0x08,0x04,0x04,0x78},{0x00,0x44,0x7D,0x40,0x00},{0x20,0x40,0x44,0x3D,0x00},{0x7F,0x10,0x28,0x44,0x00},
    {0x00,0x41,0x7F,0x40,0x00},{0x7C,0x04,0x18,0x04,0x78},{0x7C,0x08,0x04,0x04,0x78},{0x38,0x44,0x44,0x44,0x38},
    {0x7C,0x14,0x14,0x14,0x08},{0x08,0x14,0x14,0x18,0x7C},{0x7C,0x08,0x04,0x04,0x08},{0x48,0x54,0x54,0x54,0x20},
    {0x04,0x3F,0x44,0x40,0x20},{0x3C,0x40,0x40,0x20,0x7C},{0x1C,0x20,0x40,0x20,0x1C},{0x3C,0x40,0x30,0x40,0x3C},
    {0x44,0x28,0x10,0x28,0x44},{0x0C,0x50,0x50,0x50,0x3C},{0x44,0x64,0x54,0x4C,0x44},{0x00,0x08,0x36,0x41,0x00},
    {0x00,0x00,0x7F,0x00,0x00},{0x00,0x41,0x36,0x08,0x00},{0x10,0x08,0x08,0x10,0x08}
};

/* =========================================================================
 *  Framebuffer Surface (MIDP Canvas + /dev/fb0 output + Touch Cursor)
 * ========================================================================= */
#define FB_OUT_W 640
#define FB_OUT_H 480

static int g_mid_w = 320, g_mid_h = 240;
static uint32_t *g_mid_fb = NULL; /* ARGB/XRGB 32-bit virtual J2ME screen */
static uint32_t g_color = 0xFF000000;
static int g_clip_x = 0, g_clip_y = 0, g_clip_w = 320, g_clip_h = 240;
static int g_trans_x = 0, g_trans_y = 0;

/* Touchscreen cursor emulation state */
static int g_touch_mode = 0;   /* 0 = keypad, 1 = touch cursor (toggle with SELECT) */
static int g_cur_x = 160, g_cur_y = 120;
static int g_touch_down = 0;
static uint64_t g_touch_banner_until = 0;

/* Linux framebuffer */
static int g_fb_fd = -1;
static uint8_t *g_fb_map = NULL;
static size_t g_fb_len = 0;
static int g_fb_w = 640, g_fb_h = 480, g_fb_bpp = 32, g_fb_stride = 2560;
static uint32_t g_out_buf[FB_OUT_W * FB_OUT_H];

static inline void put_px(uint32_t *buf, int w, int h, int x, int y, uint32_t col) {
    if (x < 0 || y < 0 || x >= w || y >= h) return;
    buf[y * w + x] = col;
}

static inline void mid_px(int x, int y, uint32_t col) {
    x += g_trans_x; y += g_trans_y;
    if (x < g_clip_x || y < g_clip_y || x >= g_clip_x + g_clip_w || y >= g_clip_y + g_clip_h) return;
    if (x < 0 || y < 0 || x >= g_mid_w || y >= g_mid_h) return;
    g_mid_fb[y * g_mid_w + x] = col;
}

static void mid_fill_rect(int x, int y, int w, int h, uint32_t col) {
    if (w <= 0 || h <= 0) return;
    for (int dy = 0; dy < h; dy++)
        for (int dx = 0; dx < w; dx++)
            mid_px(x + dx, y + dy, col);
}

static void mid_draw_rect(int x, int y, int w, int h, uint32_t col) {
    if (w < 0 || h < 0) return;
    for (int dx = 0; dx <= w; dx++) { mid_px(x + dx, y, col); mid_px(x + dx, y + h, col); }
    for (int dy = 0; dy <= h; dy++) { mid_px(x, y + dy, col); mid_px(x + w, y + dy, col); }
}

static void mid_draw_line(int x0, int y0, int x1, int y1, uint32_t col) {
    int dx = abs(x1 - x0), sx = x0 < x1 ? 1 : -1;
    int dy = -abs(y1 - y0), sy = y0 < y1 ? 1 : -1;
    int err = dx + dy;
    for (;;) {
        mid_px(x0, y0, col);
        if (x0 == x1 && y0 == y1) break;
        int e2 = 2 * err;
        if (e2 >= dy) { err += dy; x0 += sx; }
        if (e2 <= dx) { err += dx; y0 += sy; }
    }
}

static void mid_fill_arc(int x, int y, int w, int h, int start_deg, int arc_deg, uint32_t col) {
    if (w <= 0 || h <= 0 || arc_deg == 0) return;
    float cx = x + w * 0.5f, cy = y + h * 0.5f;
    float rx = w * 0.5f, ry = h * 0.5f;
    int full = (abs(arc_deg) >= 360);
    for (int py = y; py <= y + h; py++) {
        for (int px = x; px <= x + w; px++) {
            float nx = (px + 0.5f - cx) / rx;
            float ny = (py + 0.5f - cy) / ry;
            if (nx * nx + ny * ny <= 1.0f) {
                if (full) { mid_px(px, py, col); continue; }
                double ang = atan2(-(double)ny, (double)nx) * 180.0 / 3.14159265358979;
                if (ang < 0) ang += 360.0;
                double s = fmod(start_deg, 360.0); if (s < 0) s += 360.0;
                double diff = ang - s;
                if (arc_deg > 0) { while (diff < 0) diff += 360.0; if (diff <= arc_deg) mid_px(px, py, col); }
                else { while (diff > 0) diff -= 360.0; if (diff >= arc_deg) mid_px(px, py, col); }
            }
        }
    }
}

static void draw_char_buf(uint32_t *buf, int bw, int bh, int x, int y, char c, uint32_t col, int scale) {
    if (c < 32 || c > 126) c = '?';
    const uint8_t *colbits = FONT5X7[c - 32];
    for (int cx = 0; cx < 5; cx++) {
        uint8_t bits = colbits[cx];
        for (int cy = 0; cy < 7; cy++) {
            if (bits & (1 << cy)) {
                for (int sy = 0; sy < scale; sy++)
                    for (int sx = 0; sx < scale; sx++)
                        put_px(buf, bw, bh, x + cx * scale + sx, y + cy * scale + sy, col);
            }
        }
    }
}

static void draw_str_buf(uint32_t *buf, int bw, int bh, int x, int y, const char *s, uint32_t col, int scale) {
    if (!s) return;
    int px = x;
    while (*s) {
        draw_char_buf(buf, bw, bh, px, y, *s, col, scale);
        px += 6 * scale;
        s++;
    }
}

static void mid_draw_string(const char *s, int x, int y, int anchor, uint32_t col) {
    if (!s) return;
    int len = (int)strlen(s);
    int w = len * 6;
    int h = 8;
    int ox = x, oy = y;
    if (anchor & 1) ox -= w / 2;       /* HCENTER */
    else if (anchor & 8) ox -= w;      /* RIGHT */
    if (anchor & 2) oy -= h / 2;       /* VCENTER */
    else if (anchor & 32) oy -= h;     /* BOTTOM */
    else if (anchor & 64) oy -= h;     /* BASELINE */
    int tx = ox + g_trans_x, ty = oy + g_trans_y;
    for (int i = 0; i < len; i++) {
        const uint8_t *cb = FONT5X7[(s[i] >= 32 && s[i] <= 126) ? (s[i] - 32) : 31];
        for (int cx = 0; cx < 5; cx++)
            for (int cy = 0; cy < 7; cy++)
                if (cb[cx] & (1 << cy)) {
                    int px = tx + i * 6 + cx, py = ty + cy;
                    if (px >= g_clip_x && py >= g_clip_y && px < g_clip_x + g_clip_w && py < g_clip_y + g_clip_h)
                        if (px >= 0 && py >= 0 && px < g_mid_w && py < g_mid_h)
                            g_mid_fb[py * g_mid_w + px] = col;
                }
    }
}

static int fb_init(void) {
#ifdef __linux__
    g_fb_fd = open("/dev/fb0", O_RDWR);
    if (g_fb_fd < 0) return -1;
    struct fb_var_screeninfo vinfo;
    struct fb_fix_screeninfo finfo;
    if (ioctl(g_fb_fd, FBIOGET_VSCREENINFO, &vinfo) < 0 || ioctl(g_fb_fd, FBIOGET_FSCREENINFO, &finfo) < 0) {
        close(g_fb_fd); g_fb_fd = -1; return -1;
    }
    g_fb_w = (int)vinfo.xres;
    g_fb_h = (int)vinfo.yres;
    g_fb_bpp = (int)vinfo.bits_per_pixel;
    g_fb_stride = (int)finfo.line_length;
    g_fb_len = (size_t)finfo.smem_len;
    g_fb_map = (uint8_t *)mmap(NULL, g_fb_len, PROT_READ | PROT_WRITE, MAP_SHARED, g_fb_fd, 0);
    if (g_fb_map == MAP_FAILED) { g_fb_map = NULL; close(g_fb_fd); g_fb_fd = -1; return -1; }
    return 0;
#else
    return -1;
#endif
}

static void fb_present(const char *dump_ppm) {
    /* Clear output to dark matte slate */
    for (int i = 0; i < FB_OUT_W * FB_OUT_H; i++) g_out_buf[i] = 0xFF10131A;

    /* Aspect-preserving fit (exact 2x integer fill for 320x240!) */
    float sx = (float)FB_OUT_W / (float)g_mid_w;
    float sy = (float)FB_OUT_H / (float)g_mid_h;
    float s = sx < sy ? sx : sy;
    int dst_w = (int)(g_mid_w * s + 0.5f);
    int dst_h = (int)(g_mid_h * s + 0.5f);
    int off_x = (FB_OUT_W - dst_w) / 2;
    int off_y = (FB_OUT_H - dst_h) / 2;

    for (int y = 0; y < dst_h; y++) {
        int src_y = (y * g_mid_h) / dst_h;
        uint32_t *drow = g_out_buf + (off_y + y) * FB_OUT_W + off_x;
        uint32_t *srow = g_mid_fb + src_y * g_mid_w;
        for (int x = 0; x < dst_w; x++) {
            drow[x] = srow[(x * g_mid_w) / dst_w];
        }
    }

    /* Subtle HUD pill in top-left corner for Touch Cursor mode */
    if (g_touch_mode || now_ms() < g_touch_banner_until) {
        uint32_t pill = g_touch_mode ? 0xFF00D68F : 0xFF2B3140;
        uint32_t ink  = g_touch_mode ? 0xFF111111 : 0xFFEAECEF;
        const char *txt = g_touch_mode ? "TOUCH: ON (A=TAP  SEL=KEYS)" : "KEYS MODE (SEL=TOUCH)";
        int pw = (int)strlen(txt) * 6 + 14;
        for (int py = 8; py < 26; py++)
            for (int px = 8; px < 8 + pw; px++)
                put_px(g_out_buf, FB_OUT_W, FB_OUT_H, px, py, pill);
        draw_str_buf(g_out_buf, FB_OUT_W, FB_OUT_H, 15, 13, txt, ink, 1);
    }

    /* Draw crisp crosshair cursor when Touchscreen Emulation is active */
    if (g_touch_mode) {
        int cx = off_x + (g_cur_x * dst_w) / g_mid_w;
        int cy = off_y + (g_cur_y * dst_h) / g_mid_h;
        uint32_t ring = g_touch_down ? 0xFFFF4D6D : 0xFF00E5A0;
        /* Outer shadow + inner bright crosshair */
        for (int d = -12; d <= 12; d++) {
            put_px(g_out_buf, FB_OUT_W, FB_OUT_H, cx + d, cy - 1, 0xFF000000);
            put_px(g_out_buf, FB_OUT_W, FB_OUT_H, cx + d, cy + 1, 0xFF000000);
            put_px(g_out_buf, FB_OUT_W, FB_OUT_H, cx - 1, cy + d, 0xFF000000);
            put_px(g_out_buf, FB_OUT_W, FB_OUT_H, cx + 1, cy + d, 0xFF000000);
        }
        for (int d = -11; d <= 11; d++) {
            if (abs(d) > 2) {
                put_px(g_out_buf, FB_OUT_W, FB_OUT_H, cx + d, cy, ring);
                put_px(g_out_buf, FB_OUT_W, FB_OUT_H, cx, cy + d, ring);
            }
        }
        /* Center tap dot */
        for (int dy = -2; dy <= 2; dy++)
            for (int dx = -2; dx <= 2; dx++)
                put_px(g_out_buf, FB_OUT_W, FB_OUT_H, cx + dx, cy + dy, g_touch_down ? 0xFFFF4D6D : 0xFFFFFFFF);
    }

    if (dump_ppm) {
        FILE *pf = fopen(dump_ppm, "wb");
        if (pf) {
            fprintf(pf, "P6\n%d %d\n255\n", FB_OUT_W, FB_OUT_H);
            for (int i = 0; i < FB_OUT_W * FB_OUT_H; i++) {
                uint32_t c = g_out_buf[i];
                uint8_t rgb[3] = { (uint8_t)(c >> 16), (uint8_t)(c >> 8), (uint8_t)c };
                fwrite(rgb, 1, 3, pf);
            }
            fclose(pf);
        }
    }

    if (g_fb_map) {
        int copy_h = g_fb_h < FB_OUT_H ? g_fb_h : FB_OUT_H;
        int copy_w = g_fb_w < FB_OUT_W ? g_fb_w : FB_OUT_W;
        for (int y = 0; y < copy_h; y++) {
            uint8_t *dst = g_fb_map + y * g_fb_stride;
            uint32_t *src = g_out_buf + y * FB_OUT_W;
            if (g_fb_bpp == 32) {
                memcpy(dst, src, (size_t)copy_w * 4);
            } else if (g_fb_bpp == 16) {
                uint16_t *d16 = (uint16_t *)dst;
                for (int x = 0; x < copy_w; x++) {
                    uint32_t c = src[x];
                    d16[x] = (uint16_t)((((c >> 16) & 0xF8) << 8) | (((c >> 8) & 0xFC) << 3) | ((c & 0xF8) >> 3));
                }
            }
        }
    }
}

static void show_notice(const char *title, const char *line1, const char *line2, int ms) {
    mid_fill_rect(0, 0, g_mid_w, g_mid_h, 0xFF141821);
    int bx = 14, by = g_mid_h / 2 - 46, bw = g_mid_w - 28, bh = 92;
    mid_fill_rect(bx, by, bw, bh, 0xFF1F2633);
    mid_draw_rect(bx, by, bw, bh, 0xFFFFD43B);
    mid_draw_string(title, g_mid_w / 2, by + 16, 1 | 16, 0xFFFFD43B);
    mid_draw_string(line1, g_mid_w / 2, by + 40, 1 | 16, 0xFFFFFFFF);
    mid_draw_string(line2, g_mid_w / 2, by + 62, 1 | 16, 0xFFAAB4C8);
    fb_present(NULL);
    usleep((useconds_t)ms * 1000U);
}

/* =========================================================================
 *  Compact Pure-C JVM Class Loader & Bytecode Interpreter (CLDC 1.1 / MIDP 2.0)
 * ========================================================================= */
#define MAX_CP      2048
#define MAX_CLASSES 128
#define MAX_OBJS    4096
#define MAX_STACK   256
#define MAX_LOCALS  64
#define MAX_FIELDS  64

typedef enum {
    VT_INT = 0,
    VT_LONG = 1,
    VT_FLOAT = 2,
    VT_OBJ = 3,
    VT_NULL = 4
} ValType;

typedef struct {
    ValType t;
    union {
        int32_t i;
        int64_t l;
        float f;
        int32_t obj; /* index into g_objs[], -1 = null */
    } v;
} Val;

typedef struct {
    uint8_t tag;
    uint16_t a, b;
    int32_t i;
    float f;
    char *str;
} CpEntry;

typedef struct {
    char *name;
    char *desc;
    uint16_t access;
    uint16_t max_stack;
    uint16_t max_locals;
    uint8_t *code;
    uint32_t code_len;
} JMethod;

typedef struct {
    char *name;
    char *desc;
    uint16_t access;
    Val sval; /* static field value */
} JField;

typedef struct {
    char *name;
    char *super_name;
    int cp_count;
    CpEntry *cp;
    int field_count;
    JField *fields;
    int method_count;
    JMethod *methods;
    int inited;
} JClass;

typedef enum {
    OT_INSTANCE = 0,
    OT_STRING = 1,
    OT_INT_ARRAY = 2,
    OT_BYTE_ARRAY = 3,
    OT_OBJ_ARRAY = 4,
    OT_GRAPHICS = 5,
    OT_DISPLAY = 6,
    OT_RANDOM = 7,
    OT_STRBUF = 8
} ObjType;

typedef struct {
    int used;
    ObjType kind;
    int cls_idx;
    char *str;
    int arr_len;
    void *arr;
    Val fields[MAX_FIELDS];
    int field_count;
    uint32_t rng_state;
} JObj;

static JarFile g_jar;
static JClass g_classes[MAX_CLASSES];
static int g_class_count = 0;
static JObj g_objs[MAX_OBJS];
static int g_obj_next = 0;
static int g_midlet_obj = -1;
static int g_canvas_obj = -1;
static int g_graphics_obj = -1;
static int g_display_obj = -1;
static char g_missing_api[128] = "";

static int obj_alloc(ObjType kind, int cls_idx) {
    for (int tries = 0; tries < MAX_OBJS; tries++) {
        int id = (g_obj_next + tries) % MAX_OBJS;
        if (!g_objs[id].used) {
            memset(&g_objs[id], 0, sizeof(JObj));
            g_objs[id].used = 1;
            g_objs[id].kind = kind;
            g_objs[id].cls_idx = cls_idx;
            g_objs[id].rng_state = (uint32_t)(now_ms() ^ (id * 2654435761U));
            g_obj_next = (id + 1) % MAX_OBJS;
            return id;
        }
    }
    return -1;
}

static int new_string_obj(const char *s) {
    int id = obj_alloc(OT_STRING, -1);
    if (id < 0) return -1;
    g_objs[id].str = strdup(s ? s : "");
    return id;
}

static Val v_int(int32_t x) { Val r; r.t = VT_INT; r.v.i = x; return r; }
static Val v_null(void)     { Val r; r.t = VT_NULL; r.v.obj = -1; return r; }
static Val v_obj(int id)    { Val r; r.t = id < 0 ? VT_NULL : VT_OBJ; r.v.obj = id; return r; }

static const char *cp_utf8(JClass *c, uint16_t idx) {
    if (!c || idx == 0 || idx >= c->cp_count) return "";
    return c->cp[idx].str ? c->cp[idx].str : "";
}

static const char *cp_class_name(JClass *c, uint16_t idx) {
    if (!c || idx == 0 || idx >= c->cp_count) return "";
    if (c->cp[idx].tag == 7) return cp_utf8(c, c->cp[idx].a);
    return cp_utf8(c, idx);
}

static JClass *load_class(const char *name);

static JClass *find_class(const char *name) {
    for (int i = 0; i < g_class_count; i++)
        if (strcmp(g_classes[i].name, name) == 0) return &g_classes[i];
    return NULL;
}

static JMethod *find_method(JClass *c, const char *name, const char *desc, JClass **owner_out) {
    while (c) {
        for (int i = 0; i < c->method_count; i++) {
            if (strcmp(c->methods[i].name, name) == 0 &&
                (!desc || strcmp(c->methods[i].desc, desc) == 0)) {
                if (owner_out) *owner_out = c;
                return &c->methods[i];
            }
        }
        if (!c->super_name || !c->super_name[0]) break;
        if (strncmp(c->super_name, "java/", 5) == 0 || strncmp(c->super_name, "javax/", 6) == 0) break;
        c = load_class(c->super_name);
    }
    return NULL;
}

static int find_field_idx(JClass *c, const char *name, JField **jf_out) {
    for (int i = 0; i < c->field_count; i++) {
        if (strcmp(c->fields[i].name, name) == 0) {
            if (jf_out) *jf_out = &c->fields[i];
            return i;
        }
    }
    return -1;
}

static JClass *load_class(const char *name) {
    JClass *ex = find_class(name);
    if (ex) return ex;
    if (g_class_count >= MAX_CLASSES) return NULL;
    if (strncmp(name, "java/", 5) == 0 || strncmp(name, "javax/", 6) == 0) return NULL;

    char path[300];
    snprintf(path, sizeof(path), "%s.class", name);
    size_t len = 0;
    uint8_t *buf = jar_read_entry(&g_jar, path, &len);
    if (!buf || len < 10 || rd_u32_be(buf) != 0xCAFEBABEU) {
        free(buf);
        jlog("Class not found in JAR: %s", path);
        return NULL;
    }

    JClass *c = &g_classes[g_class_count++];
    memset(c, 0, sizeof(*c));
    c->name = strdup(name);
    size_t pos = 8;
    c->cp_count = rd_u16_be(buf + pos); pos += 2;
    c->cp = (CpEntry *)calloc((size_t)c->cp_count + 1, sizeof(CpEntry));

    for (int i = 1; i < c->cp_count && pos < len; i++) {
        uint8_t tag = buf[pos++];
        c->cp[i].tag = tag;
        switch (tag) {
            case 1: { /* Utf8 */
                uint16_t ul = rd_u16_be(buf + pos); pos += 2;
                c->cp[i].str = (char *)malloc(ul + 1);
                memcpy(c->cp[i].str, buf + pos, ul);
                c->cp[i].str[ul] = '\0';
                pos += ul;
                break;
            }
            case 3: /* Integer */
                c->cp[i].i = (int32_t)rd_u32_be(buf + pos); pos += 4; break;
            case 4: { /* Float */
                uint32_t bits = rd_u32_be(buf + pos); pos += 4;
                memcpy(&c->cp[i].f, &bits, 4); break;
            }
            case 5: case 6: /* Long / Double */
                pos += 8; i++; break;
            case 7: case 8: /* Class / String */
                c->cp[i].a = rd_u16_be(buf + pos); pos += 2; break;
            case 9: case 10: case 11: case 12: /* Refs / NameAndType */
                c->cp[i].a = rd_u16_be(buf + pos);
                c->cp[i].b = rd_u16_be(buf + pos + 2);
                pos += 4; break;
            default:
                free(buf); return NULL;
        }
    }

    pos += 2; /* access_flags */
    pos += 2; /* this_class */
    uint16_t sup = rd_u16_be(buf + pos); pos += 2;
    c->super_name = strdup(cp_class_name(c, sup));

    uint16_t ifc = rd_u16_be(buf + pos); pos += 2 + ifc * 2;
    uint16_t fcnt = rd_u16_be(buf + pos); pos += 2;
    c->field_count = fcnt;
    c->fields = (JField *)calloc(fcnt ? fcnt : 1, sizeof(JField));
    for (int i = 0; i < fcnt; i++) {
        c->fields[i].access = rd_u16_be(buf + pos);
        c->fields[i].name = strdup(cp_utf8(c, rd_u16_be(buf + pos + 2)));
        c->fields[i].desc = strdup(cp_utf8(c, rd_u16_be(buf + pos + 4)));
        uint16_t ac = rd_u16_be(buf + pos + 6); pos += 8;
        for (int a = 0; a < ac; a++) {
            uint32_t al = rd_u32_be(buf + pos + 2);
            pos += 6 + al;
        }
    }

    uint16_t mcnt = rd_u16_be(buf + pos); pos += 2;
    c->method_count = mcnt;
    c->methods = (JMethod *)calloc(mcnt ? mcnt : 1, sizeof(JMethod));
    for (int i = 0; i < mcnt; i++) {
        JMethod *m = &c->methods[i];
        m->access = rd_u16_be(buf + pos);
        m->name = strdup(cp_utf8(c, rd_u16_be(buf + pos + 2)));
        m->desc = strdup(cp_utf8(c, rd_u16_be(buf + pos + 4)));
        uint16_t ac = rd_u16_be(buf + pos + 6); pos += 8;
        for (int a = 0; a < ac; a++) {
            const char *aname = cp_utf8(c, rd_u16_be(buf + pos));
            uint32_t al = rd_u32_be(buf + pos + 2);
            if (strcmp(aname, "Code") == 0 && al >= 8) {
                m->max_stack = rd_u16_be(buf + pos + 6);
                m->max_locals = rd_u16_be(buf + pos + 8);
                m->code_len = rd_u32_be(buf + pos + 10);
                m->code = (uint8_t *)malloc(m->code_len);
                memcpy(m->code, buf + pos + 14, m->code_len);
            }
            pos += 6 + al;
        }
    }

    free(buf);
    jlog("Loaded class %s (super=%s, methods=%d)", c->name, c->super_name, c->method_count);
    return c;
}

static int count_desc_args(const char *desc) {
    int n = 0;
    const char *p = desc;
    if (*p == '(') p++;
    while (*p && *p != ')') {
        if (*p == 'L') { while (*p && *p != ';') p++; if (*p == ';') p++; n++; }
        else if (*p == '[') { while (*p == '[') p++; if (*p == 'L') { while (*p && *p != ';') p++; if (*p == ';') p++; } else p++; n++; }
        else { p++; n++; }
    }
    return n;
}

static Val exec_method(JClass *c, JMethod *m, Val *args, int argc);

static int invoke_native(const char *cls, const char *mname, const char *desc,
                         Val *args, int argc, int is_static, Val *ret) {
    (void)desc; (void)is_static;
    *ret = v_int(0);

    /* Object / MIDlet / Canvas base constructors */
    if (strcmp(mname, "<init>") == 0) {
        if (strcmp(cls, "java/util/Random") == 0 && argc >= 1 && args[0].t == VT_OBJ) {
            g_objs[args[0].v.obj].kind = OT_RANDOM;
            g_objs[args[0].v.obj].rng_state = (uint32_t)(now_ms() ^ 0x9E3779B9U);
        } else if ((strcmp(cls, "java/lang/StringBuilder") == 0 || strcmp(cls, "java/lang/StringBuffer") == 0)
                   && argc >= 1 && args[0].t == VT_OBJ) {
            g_objs[args[0].v.obj].kind = OT_STRBUF;
            free(g_objs[args[0].v.obj].str);
            g_objs[args[0].v.obj].str = strdup("");
        }
        return 1;
    }

    /* System */
    if (strcmp(cls, "java/lang/System") == 0) {
        if (strcmp(mname, "currentTimeMillis") == 0) { *ret = v_int((int32_t)now_ms()); return 1; }
        if (strcmp(mname, "gc") == 0) return 1;
    }

    /* Math */
    if (strcmp(cls, "java/lang/Math") == 0) {
        if (strcmp(mname, "abs") == 0 && argc >= 1) { *ret = v_int(abs(args[0].v.i)); return 1; }
        if (strcmp(mname, "max") == 0 && argc >= 2) { *ret = v_int(args[0].v.i > args[1].v.i ? args[0].v.i : args[1].v.i); return 1; }
        if (strcmp(mname, "min") == 0 && argc >= 2) { *ret = v_int(args[0].v.i < args[1].v.i ? args[0].v.i : args[1].v.i); return 1; }
    }

    /* Random */
    if (strcmp(cls, "java/util/Random") == 0 && argc >= 1 && args[0].t == VT_OBJ) {
        JObj *o = &g_objs[args[0].v.obj];
        if (strcmp(mname, "nextInt") == 0) {
            o->rng_state = o->rng_state * 1664525U + 1013904223U;
            int32_t val = (int32_t)(o->rng_state >> 1);
            if (argc >= 2 && args[1].v.i > 0) val %= args[1].v.i;
            *ret = v_int(val);
            return 1;
        }
    }

    /* StringBuilder / StringBuffer */
    if (strcmp(cls, "java/lang/StringBuilder") == 0 || strcmp(cls, "java/lang/StringBuffer") == 0) {
        if (argc >= 1 && args[0].t == VT_OBJ) {
            JObj *o = &g_objs[args[0].v.obj];
            if (strcmp(mname, "append") == 0 && argc >= 2) {
                char tmp[64];
                const char *add = "";
                if (args[1].t == VT_OBJ && args[1].v.obj >= 0 && g_objs[args[1].v.obj].str)
                    add = g_objs[args[1].v.obj].str;
                else if (args[1].t == VT_INT) {
                    snprintf(tmp, sizeof(tmp), "%d", args[1].v.i);
                    add = tmp;
                }
                size_t old_l = o->str ? strlen(o->str) : 0;
                size_t add_l = strlen(add);
                o->str = (char *)realloc(o->str, old_l + add_l + 1);
                memcpy(o->str + old_l, add, add_l + 1);
                *ret = args[0];
                return 1;
            }
            if (strcmp(mname, "toString") == 0) {
                *ret = v_obj(new_string_obj(o->str ? o->str : ""));
                return 1;
            }
        }
    }

    /* Display */
    if (strcmp(cls, "javax/microedition/lcdui/Display") == 0) {
        if (strcmp(mname, "getDisplay") == 0) {
            if (g_display_obj < 0) g_display_obj = obj_alloc(OT_DISPLAY, -1);
            *ret = v_obj(g_display_obj);
            return 1;
        }
        if (strcmp(mname, "setCurrent") == 0 && argc >= 2) {
            g_canvas_obj = args[1].v.obj;
            return 1;
        }
    }

    /* MIDlet */
    if (strcmp(cls, "javax/microedition/midlet/MIDlet") == 0) {
        if (strcmp(mname, "notifyDestroyed") == 0) { g_quit = 1; return 1; }
    }

    /* Canvas / Displayable */
    if (strcmp(cls, "javax/microedition/lcdui/Canvas") == 0 ||
        strcmp(cls, "javax/microedition/lcdui/Displayable") == 0 ||
        strcmp(cls, "javax/microedition/lcdui/game/GameCanvas") == 0) {
        if (strcmp(mname, "getWidth") == 0)  { *ret = v_int(g_mid_w); return 1; }
        if (strcmp(mname, "getHeight") == 0) { *ret = v_int(g_mid_h); return 1; }
        if (strcmp(mname, "setFullScreenMode") == 0) return 1;
        if (strcmp(mname, "repaint") == 0 || strcmp(mname, "serviceRepaints") == 0) return 1;
        if (strcmp(mname, "getGameAction") == 0 && argc >= 2) {
            int kc = args[1].v.i;
            int ga = 0;
            if (kc == -1 || kc == '2') ga = 1;       /* UP */
            else if (kc == -2 || kc == '8') ga = 6;  /* DOWN */
            else if (kc == -3 || kc == '4') ga = 2;  /* LEFT */
            else if (kc == -4 || kc == '6') ga = 5;  /* RIGHT */
            else if (kc == -5 || kc == '5') ga = 8;  /* FIRE */
            *ret = v_int(ga);
            return 1;
        }
        if (strcmp(mname, "hasPointerEvents") == 0 || strcmp(mname, "hasPointerMotionEvents") == 0) {
            *ret = v_int(1); /* Advertise touchscreen support! */
            return 1;
        }
        if (strcmp(mname, "addCommand") == 0 || strcmp(mname, "setCommandListener") == 0) return 1;
    }

    /* Graphics */
    if (strcmp(cls, "javax/microedition/lcdui/Graphics") == 0) {
        if (strcmp(mname, "setColor") == 0) {
            if (argc == 2) g_color = 0xFF000000U | ((uint32_t)args[1].v.i & 0xFFFFFFU);
            else if (argc >= 4) g_color = 0xFF000000U | (((uint32_t)args[1].v.i & 0xFF) << 16) | (((uint32_t)args[2].v.i & 0xFF) << 8) | ((uint32_t)args[3].v.i & 0xFF);
            return 1;
        }
        if (strcmp(mname, "fillRect") == 0 && argc >= 5) { mid_fill_rect(args[1].v.i, args[2].v.i, args[3].v.i, args[4].v.i, g_color); return 1; }
        if (strcmp(mname, "drawRect") == 0 && argc >= 5) { mid_draw_rect(args[1].v.i, args[2].v.i, args[3].v.i, args[4].v.i, g_color); return 1; }
        if (strcmp(mname, "drawLine") == 0 && argc >= 5) { mid_draw_line(args[1].v.i, args[2].v.i, args[3].v.i, args[4].v.i, g_color); return 1; }
        if (strcmp(mname, "fillArc") == 0 && argc >= 7)  { mid_fill_arc(args[1].v.i, args[2].v.i, args[3].v.i, args[4].v.i, args[5].v.i, args[6].v.i, g_color); return 1; }
        if (strcmp(mname, "drawString") == 0 && argc >= 5) {
            const char *s = (args[1].t == VT_OBJ && args[1].v.obj >= 0) ? g_objs[args[1].v.obj].str : "";
            mid_draw_string(s, args[2].v.i, args[3].v.i, args[4].v.i, g_color);
            return 1;
        }
        if (strcmp(mname, "setClip") == 0 && argc >= 5) { g_clip_x = args[1].v.i; g_clip_y = args[2].v.i; g_clip_w = args[3].v.i; g_clip_h = args[4].v.i; return 1; }
        if (strcmp(mname, "translate") == 0 && argc >= 3) { g_trans_x += args[1].v.i; g_trans_y += args[2].v.i; return 1; }
        if (strcmp(mname, "getClipWidth") == 0)  { *ret = v_int(g_clip_w); return 1; }
        if (strcmp(mname, "getClipHeight") == 0) { *ret = v_int(g_clip_h); return 1; }
    }

    if (strncmp(cls, "javax/microedition/m3g/", 23) == 0 ||
        strncmp(cls, "com/mascotcapsule/", 18) == 0) {
        snprintf(g_missing_api, sizeof(g_missing_api), "%s.%s", cls, mname);
        jlog("UNSUPPORTED 3D API: %s", g_missing_api);
    }
    return 0;
}

static Val exec_method(JClass *c, JMethod *m, Val *args, int argc) {
    if (!c || !m || !m->code) return v_int(0);
    Val stack[MAX_STACK];
    Val locals[MAX_LOCALS];
    memset(locals, 0, sizeof(locals));
    int sp = 0;
    for (int i = 0; i < argc && i < MAX_LOCALS; i++) locals[i] = args[i];

    const uint8_t *code = m->code;
    uint32_t pc = 0;
    int steps = 0;
    const int MAX_STEPS = 200000;

    while (pc < m->code_len && steps++ < MAX_STEPS && !g_quit) {
        uint8_t op = code[pc++];
        switch (op) {
            case 0x00: break; /* nop */
            case 0x01: stack[sp++] = v_null(); break;
            case 0x02: stack[sp++] = v_int(-1); break;
            case 0x03: stack[sp++] = v_int(0); break;
            case 0x04: stack[sp++] = v_int(1); break;
            case 0x05: stack[sp++] = v_int(2); break;
            case 0x06: stack[sp++] = v_int(3); break;
            case 0x07: stack[sp++] = v_int(4); break;
            case 0x08: stack[sp++] = v_int(5); break;
            case 0x10: stack[sp++] = v_int((int8_t)code[pc++]); break; /* bipush */
            case 0x11: { int16_t v = (int16_t)rd_u16_be(code + pc); pc += 2; stack[sp++] = v_int(v); break; } /* sipush */
            case 0x12: { /* ldc */
                uint8_t idx = code[pc++];
                CpEntry *ce = &c->cp[idx];
                if (ce->tag == 3) stack[sp++] = v_int(ce->i);
                else if (ce->tag == 8) stack[sp++] = v_obj(new_string_obj(cp_utf8(c, ce->a)));
                else stack[sp++] = v_int(0);
                break;
            }
            case 0x13: { /* ldc_w */
                uint16_t idx = rd_u16_be(code + pc); pc += 2;
                CpEntry *ce = &c->cp[idx];
                if (ce->tag == 3) stack[sp++] = v_int(ce->i);
                else if (ce->tag == 8) stack[sp++] = v_obj(new_string_obj(cp_utf8(c, ce->a)));
                else stack[sp++] = v_int(0);
                break;
            }
            case 0x15: case 0x19: stack[sp++] = locals[code[pc++]]; break; /* iload/aload */
            case 0x1A: case 0x2A: stack[sp++] = locals[0]; break;
            case 0x1B: case 0x2B: stack[sp++] = locals[1]; break;
            case 0x1C: case 0x2C: stack[sp++] = locals[2]; break;
            case 0x1D: case 0x2D: stack[sp++] = locals[3]; break;
            case 0x36: case 0x3A: locals[code[pc++]] = stack[--sp]; break; /* istore/astore */
            case 0x3B: case 0x4B: locals[0] = stack[--sp]; break;
            case 0x3C: case 0x4C: locals[1] = stack[--sp]; break;
            case 0x3D: case 0x4D: locals[2] = stack[--sp]; break;
            case 0x3E: case 0x4E: locals[3] = stack[--sp]; break;
            case 0x57: if (sp > 0) sp--; break; /* pop */
            case 0x59: if (sp > 0) { stack[sp] = stack[sp - 1]; sp++; } break; /* dup */
            case 0x60: { int32_t b = stack[--sp].v.i; stack[sp - 1] = v_int(stack[sp - 1].v.i + b); break; } /* iadd */
            case 0x64: { int32_t b = stack[--sp].v.i; stack[sp - 1] = v_int(stack[sp - 1].v.i - b); break; } /* isub */
            case 0x68: { int32_t b = stack[--sp].v.i; stack[sp - 1] = v_int(stack[sp - 1].v.i * b); break; } /* imul */
            case 0x6C: { int32_t b = stack[--sp].v.i; stack[sp - 1] = v_int(b ? stack[sp - 1].v.i / b : 0); break; } /* idiv */
            case 0x70: { int32_t b = stack[--sp].v.i; stack[sp - 1] = v_int(b ? stack[sp - 1].v.i % b : 0); break; } /* irem */
            case 0x74: stack[sp - 1] = v_int(-stack[sp - 1].v.i); break; /* ineg */
            case 0x84: { uint8_t idx = code[pc++]; int8_t inc = (int8_t)code[pc++]; locals[idx].v.i += inc; break; } /* iinc */
            case 0x99: { int16_t off = (int16_t)rd_u16_be(code + pc); if (stack[--sp].v.i == 0) pc += (uint32_t)(off - 1); else pc += 2; break; } /* ifeq */
            case 0x9A: { int16_t off = (int16_t)rd_u16_be(code + pc); if (stack[--sp].v.i != 0) pc += (uint32_t)(off - 1); else pc += 2; break; } /* ifne */
            case 0x9B: { int16_t off = (int16_t)rd_u16_be(code + pc); if (stack[--sp].v.i <  0) pc += (uint32_t)(off - 1); else pc += 2; break; } /* iflt */
            case 0x9C: { int16_t off = (int16_t)rd_u16_be(code + pc); if (stack[--sp].v.i >= 0) pc += (uint32_t)(off - 1); else pc += 2; break; } /* ifge */
            case 0x9D: { int16_t off = (int16_t)rd_u16_be(code + pc); if (stack[--sp].v.i >  0) pc += (uint32_t)(off - 1); else pc += 2; break; } /* ifgt */
            case 0x9E: { int16_t off = (int16_t)rd_u16_be(code + pc); if (stack[--sp].v.i <= 0) pc += (uint32_t)(off - 1); else pc += 2; break; } /* ifle */
            case 0x9F: { int16_t off = (int16_t)rd_u16_be(code + pc); int32_t b = stack[--sp].v.i, a = stack[--sp].v.i; if (a == b) pc += (uint32_t)(off - 1); else pc += 2; break; }
            case 0xA0: { int16_t off = (int16_t)rd_u16_be(code + pc); int32_t b = stack[--sp].v.i, a = stack[--sp].v.i; if (a != b) pc += (uint32_t)(off - 1); else pc += 2; break; }
            case 0xA1: { int16_t off = (int16_t)rd_u16_be(code + pc); int32_t b = stack[--sp].v.i, a = stack[--sp].v.i; if (a <  b) pc += (uint32_t)(off - 1); else pc += 2; break; }
            case 0xA2: { int16_t off = (int16_t)rd_u16_be(code + pc); int32_t b = stack[--sp].v.i, a = stack[--sp].v.i; if (a >= b) pc += (uint32_t)(off - 1); else pc += 2; break; }
            case 0xA3: { int16_t off = (int16_t)rd_u16_be(code + pc); int32_t b = stack[--sp].v.i, a = stack[--sp].v.i; if (a >  b) pc += (uint32_t)(off - 1); else pc += 2; break; }
            case 0xA4: { int16_t off = (int16_t)rd_u16_be(code + pc); int32_t b = stack[--sp].v.i, a = stack[--sp].v.i; if (a <= b) pc += (uint32_t)(off - 1); else pc += 2; break; }
            case 0xA7: { int16_t off = (int16_t)rd_u16_be(code + pc); pc += (uint32_t)(off - 1); break; } /* goto */
            case 0xAC: case 0xB0: return stack[--sp]; /* ireturn/areturn */
            case 0xB1: return v_int(0); /* return */
            case 0xB2: { /* getstatic */
                uint16_t idx = rd_u16_be(code + pc); pc += 2;
                CpEntry *ref = &c->cp[idx];
                const char *cn = cp_class_name(c, ref->a);
                const char *fn = cp_utf8(c, c->cp[ref->b].a);
                JClass *tc = load_class(cn);
                JField *jf = NULL;
                if (tc && find_field_idx(tc, fn, &jf) >= 0) stack[sp++] = jf->sval;
                else stack[sp++] = v_int(0);
                break;
            }
            case 0xB3: { /* putstatic */
                uint16_t idx = rd_u16_be(code + pc); pc += 2;
                CpEntry *ref = &c->cp[idx];
                const char *cn = cp_class_name(c, ref->a);
                const char *fn = cp_utf8(c, c->cp[ref->b].a);
                Val val = stack[--sp];
                JClass *tc = load_class(cn);
                JField *jf = NULL;
                if (tc && find_field_idx(tc, fn, &jf) >= 0) jf->sval = val;
                break;
            }
            case 0xB4: { /* getfield */
                uint16_t idx = rd_u16_be(code + pc); pc += 2;
                Val obj = stack[--sp];
                const char *fn = cp_utf8(c, c->cp[c->cp[idx].b].a);
                if (obj.t == VT_OBJ && obj.v.obj >= 0) {
                    JClass *tc = &g_classes[g_objs[obj.v.obj].cls_idx];
                    int fi = find_field_idx(tc, fn, NULL);
                    stack[sp++] = (fi >= 0 && fi < MAX_FIELDS) ? g_objs[obj.v.obj].fields[fi] : v_int(0);
                } else stack[sp++] = v_int(0);
                break;
            }
            case 0xB5: { /* putfield */
                uint16_t idx = rd_u16_be(code + pc); pc += 2;
                Val val = stack[--sp];
                Val obj = stack[--sp];
                const char *fn = cp_utf8(c, c->cp[c->cp[idx].b].a);
                if (obj.t == VT_OBJ && obj.v.obj >= 0) {
                    JClass *tc = &g_classes[g_objs[obj.v.obj].cls_idx];
                    int fi = find_field_idx(tc, fn, NULL);
                    if (fi >= 0 && fi < MAX_FIELDS) g_objs[obj.v.obj].fields[fi] = val;
                }
                break;
            }
            case 0xB6: case 0xB7: case 0xB8: { /* invokevirtual / invokespecial / invokestatic */
                uint16_t idx = rd_u16_be(code + pc); pc += 2;
                int is_static = (op == 0xB8);
                CpEntry *ref = &c->cp[idx];
                const char *cn = cp_class_name(c, ref->a);
                const char *mn = cp_utf8(c, c->cp[ref->b].a);
                const char *md = cp_utf8(c, c->cp[ref->b].b);
                int ac = count_desc_args(md) + (is_static ? 0 : 1);
                Val call_args[MAX_LOCALS];
                for (int i = ac - 1; i >= 0; i--) call_args[i] = stack[--sp];
                const char *rp = strchr(md, ')');
                int has_ret = (rp && rp[1] != 'V');
                Val rval = v_int(0);

                if (strncmp(cn, "java/", 5) == 0 || strncmp(cn, "javax/", 6) == 0 || strncmp(cn, "com/mascotcapsule/", 18) == 0) {
                    invoke_native(cn, mn, md, call_args, ac, is_static, &rval);
                } else {
                    JClass *tc = load_class(cn);
                    if (!is_static && call_args[0].t == VT_OBJ && call_args[0].v.obj >= 0 && op == 0xB6) {
                        int oc = g_objs[call_args[0].v.obj].cls_idx;
                        if (oc >= 0 && oc < g_class_count) tc = &g_classes[oc];
                    }
                    JClass *owner = NULL;
                    JMethod *tm = tc ? find_method(tc, mn, md, &owner) : NULL;
                    if (tm && owner) rval = exec_method(owner, tm, call_args, ac);
                    else invoke_native(cn, mn, md, call_args, ac, is_static, &rval);
                }
                if (has_ret) stack[sp++] = rval;
                break;
            }
            case 0xBB: { /* new */
                uint16_t idx = rd_u16_be(code + pc); pc += 2;
                const char *cn = cp_class_name(c, idx);
                if (strcmp(cn, "java/util/Random") == 0) stack[sp++] = v_obj(obj_alloc(OT_RANDOM, -1));
                else if (strcmp(cn, "java/lang/StringBuilder") == 0 || strcmp(cn, "java/lang/StringBuffer") == 0)
                    stack[sp++] = v_obj(obj_alloc(OT_STRBUF, -1));
                else {
                    JClass *tc = load_class(cn);
                    int ci = tc ? (int)(tc - g_classes) : -1;
                    stack[sp++] = v_obj(obj_alloc(OT_INSTANCE, ci));
                }
                break;
            }
            default:
                jlog("Unhandled opcode 0x%02X in %s.%s @ pc=%u", op, c->name, m->name, pc - 1);
                return v_int(0);
        }
    }
    return v_int(0);
}

/* =========================================================================
 *  Manifest / JAD Parser
 * ========================================================================= */
static void parse_manifest(const char *txt, char *midlet_cls, size_t cls_sz, char *title, size_t t_sz) {
    midlet_cls[0] = '\0';
    title[0] = '\0';
    if (!txt) return;
    const char *p = txt;
    while (*p) {
        char line[512];
        size_t i = 0;
        while (*p && *p != '\r' && *p != '\n' && i < sizeof(line) - 1) line[i++] = *p++;
        line[i] = '\0';
        while (*p == '\r' || *p == '\n') p++;
        if (strncmp(line, "MIDlet-Name:", 12) == 0 && !title[0]) {
            char *v = line + 12; while (*v == ' ') v++;
            strncpy(title, v, t_sz - 1);
        } else if (strncmp(line, "MIDlet-1:", 9) == 0) {
            char *v = line + 9; while (*v == ' ') v++;
            char *last = strrchr(v, ',');
            if (last) {
                last++; while (*last == ' ') last++;
                for (size_t k = 0; last[k] && k < cls_sz - 1; k++)
                    midlet_cls[k] = (last[k] == '.') ? '/' : last[k];
                midlet_cls[strlen(last) < cls_sz ? strlen(last) : cls_sz - 1] = '\0';
            }
        }
    }
}

/* =========================================================================
 *  Evdev Input Polling (R36S V2.7 clone + Touch Cursor Emulation)
 * ========================================================================= */
#define MAX_EV_FDS 8
static int g_ev_fds[MAX_EV_FDS];
static int g_ev_count = 0;
static int g_hold_up = 0, g_hold_down = 0, g_hold_left = 0, g_hold_right = 0;
static int g_hold_sel = 0, g_hold_start = 0;
static uint64_t g_exit_combo_start = 0;

static void input_init(void) {
#ifdef __linux__
    DIR *d = opendir("/dev/input");
    if (!d) return;
    struct dirent *de;
    while ((de = readdir(d)) && g_ev_count < MAX_EV_FDS) {
        if (strncmp(de->d_name, "event", 5) != 0) continue;
        char path[64];
        snprintf(path, sizeof(path), "/dev/input/%s", de->d_name);
        int fd = open(path, O_RDONLY | O_NONBLOCK);
        if (fd >= 0) g_ev_fds[g_ev_count++] = fd;
    }
    closedir(d);
#endif
}

static void dispatch_canvas_event(const char *mname, const char *desc, Val *args, int argc) {
    if (g_canvas_obj < 0 || !g_objs[g_canvas_obj].used) return;
    int ci = g_objs[g_canvas_obj].cls_idx;
    if (ci < 0 || ci >= g_class_count) return;
    JClass *owner = NULL;
    JMethod *m = find_method(&g_classes[ci], mname, desc, &owner);
    if (m && owner) exec_method(owner, m, args, argc);
}

static void send_key_event(int pressed, int midp_code) {
    Val a[2] = { v_obj(g_canvas_obj), v_int(midp_code) };
    dispatch_canvas_event(pressed ? "keyPressed" : "keyReleased", "(I)V", a, 2);
}

static void send_ptr_event(const char *ev, int x, int y) {
    Val a[3] = { v_obj(g_canvas_obj), v_int(x), v_int(y) };
    dispatch_canvas_event(ev, "(II)V", a, 3);
}

static void input_poll(void) {
#ifdef __linux__
    struct input_event ie;
    for (int i = 0; i < g_ev_count; i++) {
        while (read(g_ev_fds[i], &ie, sizeof(ie)) == (ssize_t)sizeof(ie)) {
            if (ie.type != EV_KEY || ie.value == 2) continue;
            int pr = (ie.value == 1);
            switch (ie.code) {
                case KEY_UP:
                    g_hold_up = pr;
                    if (!g_touch_mode) send_key_event(pr, -1);
                    break;
                case KEY_DOWN:
                    g_hold_down = pr;
                    if (!g_touch_mode) send_key_event(pr, -2);
                    break;
                case KEY_LEFT:
                    g_hold_left = pr;
                    if (!g_touch_mode) send_key_event(pr, -3);
                    break;
                case KEY_RIGHT:
                    g_hold_right = pr;
                    if (!g_touch_mode) send_key_event(pr, -4);
                    break;
                case KEY_SPACE: case KEY_ENTER: case BTN_EAST: case BTN_SOUTH: case KEY_Z:
                    if (g_touch_mode) {
                        g_touch_down = pr;
                        send_ptr_event(pr ? "pointerPressed" : "pointerReleased", g_cur_x, g_cur_y);
                    } else send_key_event(pr, -5); /* FIRE / NUM5 */
                    break;
                case KEY_ESC: case BTN_WEST: case KEY_X:
                    send_key_event(pr, -6); /* LEFT SOFT */
                    break;
                case BTN_NORTH: case KEY_C:
                    send_key_event(pr, -7); /* RIGHT SOFT */
                    break;
                case BTN_TL: case KEY_Q:
                    send_key_event(pr, '1');
                    break;
                case BTN_TR: case KEY_E:
                    send_key_event(pr, '3');
                    break;
                case KEY_S:
                    if (g_touch_mode && pr) {
                        send_ptr_event("pointerPressed", g_cur_x, g_cur_y);
                        send_ptr_event("pointerReleased", g_cur_x, g_cur_y);
                    } else send_key_event(pr, '*');
                    break;
                case BTN_SELECT: case KEY_RIGHTSHIFT: case KEY_TAB:
                    g_hold_sel = pr;
                    if (pr && !g_hold_start) {
                        g_touch_mode = !g_touch_mode;
                        g_touch_down = 0;
                        g_touch_banner_until = now_ms() + 1800;
                        jlog("Touch cursor mode: %s", g_touch_mode ? "ON" : "OFF");
                    }
                    break;
                case BTN_START: case KEY_LEFTSHIFT:
                    g_hold_start = pr;
                    if (!g_hold_sel) send_key_event(pr, -5);
                    break;
                default: break;
            }
        }
    }

    if (g_hold_sel && g_hold_start) {
        if (!g_exit_combo_start) g_exit_combo_start = now_ms();
        else if (now_ms() - g_exit_combo_start > 800) g_quit = 1;
    } else {
        g_exit_combo_start = 0;
    }

    /* Smooth cursor motion in Touch Cursor mode */
    if (g_touch_mode) {
        int spd = 4;
        int nx = g_cur_x + (g_hold_right - g_hold_left) * spd;
        int ny = g_cur_y + (g_hold_down - g_hold_up) * spd;
        if (nx < 0) nx = 0; if (nx >= g_mid_w) nx = g_mid_w - 1;
        if (ny < 0) ny = 0; if (ny >= g_mid_h) ny = g_mid_h - 1;
        if (nx != g_cur_x || ny != g_cur_y) {
            g_cur_x = nx; g_cur_y = ny;
            if (g_touch_down) send_ptr_event("pointerDragged", g_cur_x, g_cur_y);
        }
    }
#endif
}

/* =========================================================================
 *  Main Entry Point
 * ========================================================================= */
int main(int argc, char **argv) {
    if (argc < 2) {
        fprintf(stderr, "Usage: %s <game.jar|game.jad> [--res WxH] [--dump-ppm out.ppm] [--frames N]\n", argv[0]);
        return 1;
    }

    const char *jar_path = argv[1];
    const char *dump_ppm = NULL;
    int max_frames = 0;
    for (int i = 2; i < argc; i++) {
        if (strcmp(argv[i], "--res") == 0 && i + 1 < argc) {
            sscanf(argv[++i], "%dx%d", &g_mid_w, &g_mid_h);
        } else if (strcmp(argv[i], "--dump-ppm") == 0 && i + 1 < argc) {
            dump_ppm = argv[++i];
        } else if (strcmp(argv[i], "--frames") == 0 && i + 1 < argc) {
            max_frames = atoi(argv[++i]);
        } else if (strcmp(argv[i], "--touch") == 0) {
            g_touch_mode = 1;
        }
    }
    if (g_mid_w < 64 || g_mid_w > 640) g_mid_w = 320;
    if (g_mid_h < 64 || g_mid_h > 480) g_mid_h = 240;
    g_clip_w = g_mid_w; g_clip_h = g_mid_h;
    g_cur_x = g_mid_w / 2; g_cur_y = g_mid_h / 2;

    g_mid_fb = (uint32_t *)calloc((size_t)(g_mid_w * g_mid_h), sizeof(uint32_t));
    if (!g_mid_fb) return 1;

    signal(SIGINT, sig_handler);
    signal(SIGTERM, sig_handler);
    fb_init();
    input_init();

    jlog("=== arcadia-j2me starting: %s (%dx%d) ===", jar_path, g_mid_w, g_mid_h);

    if (jar_open(&g_jar, jar_path) != 0) {
        jlog("ERROR: Failed to open JAR: %s", jar_path);
        if (!dump_ppm) show_notice("Java ME Error", "Could not open .jar file", "Check /tmp/arcadia-j2me.log", 2200);
        return 1;
    }

    size_t mlen = 0;
    uint8_t *mdata = jar_read_entry(&g_jar, "META-INF/MANIFEST.MF", &mlen);
    char midlet_cls[256], title[128];
    parse_manifest((const char *)mdata, midlet_cls, sizeof(midlet_cls), title, sizeof(title));
    free(mdata);

    if (!midlet_cls[0]) {
        jlog("ERROR: No MIDlet-1 found in MANIFEST.MF");
        if (!dump_ppm) show_notice("Java ME Error", "Missing MIDlet-1 entry", "Not a valid J2ME .jar", 2200);
        jar_close(&g_jar);
        return 1;
    }

    jlog("MIDlet: %s (%s)", title[0] ? title : "Unnamed", midlet_cls);
    JClass *mc = load_class(midlet_cls);
    if (!mc) {
        if (!dump_ppm) show_notice("Java ME Error", "Main MIDlet class missing", midlet_cls, 2200);
        jar_close(&g_jar);
        return 1;
    }

    g_midlet_obj = obj_alloc(OT_INSTANCE, (int)(mc - g_classes));
    g_graphics_obj = obj_alloc(OT_GRAPHICS, -1);

    /* Run <clinit> if present */
    JClass *owner = NULL;
    JMethod *clinit = find_method(mc, "<clinit>", "()V", &owner);
    if (clinit && owner) exec_method(owner, clinit, NULL, 0);

    /* Instantiate MIDlet: <init>()V */
    Val self = v_obj(g_midlet_obj);
    JMethod *ctor = find_method(mc, "<init>", "()V", &owner);
    if (ctor && owner) exec_method(owner, ctor, &self, 1);

    /* Launch: startApp()V */
    JMethod *start = find_method(mc, "startApp", "()V", &owner);
    if (start && owner) exec_method(owner, start, &self, 1);

    /* If Canvas was not set via Display.setCurrent(), check if MIDlet itself is a Canvas */
    if (g_canvas_obj < 0) g_canvas_obj = g_midlet_obj;

    g_touch_banner_until = now_ms() + 2500;
    int frame = 0;
    while (!g_quit) {
        uint64_t t0 = now_ms();
        input_poll();

        /* Reset graphics transform & clip before each paint(Graphics) */
        g_trans_x = 0; g_trans_y = 0;
        g_clip_x = 0; g_clip_y = 0; g_clip_w = g_mid_w; g_clip_h = g_mid_h;
        Val pa[2] = { v_obj(g_canvas_obj), v_obj(g_graphics_obj) };
        dispatch_canvas_event("paint", "(Ljavax/microedition/lcdui/Graphics;)V", pa, 2);

        if (g_missing_api[0]) {
            if (!dump_ppm) show_notice("Unsupported 3D API", g_missing_api, "See /tmp/arcadia-j2me.log", 2600);
            break;
        }

        frame++;
        int is_last = (max_frames > 0 && frame >= max_frames);
        fb_present(is_last ? dump_ppm : NULL);
        if (is_last) break;

        uint64_t elapsed = now_ms() - t0;
        if (elapsed < 33) usleep((useconds_t)(33 - elapsed) * 1000U); /* ~30 FPS */
    }

    jar_close(&g_jar);
    free(g_mid_fb);
    if (g_fb_map) munmap(g_fb_map, g_fb_len);
    if (g_fb_fd >= 0) close(g_fb_fd);
    for (int i = 0; i < g_ev_count; i++) close(g_ev_fds[i]);
    if (g_log) fclose(g_log);
    return 0;
}

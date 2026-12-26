/* arc_fb.h - Tiny zero-dependency 640x480 /dev/fb0 + evdev engine for Arcadia OS Native C Ports */
#ifndef ARC_FB_H
#define ARC_FB_H
#define _GNU_SOURCE
#include <ctype.h>
#include <errno.h>
#include <fcntl.h>
#include <glob.h>
#include <linux/fb.h>
#include <linux/input.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#define AW 640
#define AH 480

typedef struct { uint8_t r, g, b; } AC;

static int g_fb = -1;
static struct fb_var_screeninfo g_vi;
static struct fb_fix_screeninfo g_fi;
static uint8_t *g_fbp = NULL;
static size_t g_fbsz = 0;
static uint32_t g_buf[AW * AH];
static int g_ev[16];
static int g_evn = 0;
static int g_dark = 0;

/* Input state */
static int g_in_up = 0, g_in_dn = 0, g_in_lt = 0, g_in_rt = 0;
static int g_in_a = 0, g_in_b = 0, g_in_x = 0, g_in_y = 0;
static int g_in_l1 = 0, g_in_r1 = 0, g_in_l2 = 0, g_in_r2 = 0;
static int g_in_sel = 0, g_in_st = 0;
static int g_ax = 0, g_ay = 0;
static float g_lx = 0.0f, g_ly = 0.0f, g_rx = 0.0f, g_ry = 0.0f;
static int g_abs_min[4] = {0, 0, 0, 0}, g_abs_max[4] = {255, 255, 255, 255};
static int g_quit = 0;

/* Edge triggers (cleared each frame by arc_poll_end) */
static int g_p_up = 0, g_p_dn = 0, g_p_lt = 0, g_p_rt = 0;
static int g_p_a = 0, g_p_b = 0, g_p_x = 0, g_p_y = 0, g_p_st = 0;
static int g_p_l1 = 0, g_p_r1 = 0, g_p_l2 = 0, g_p_r2 = 0;

static uint64_t arc_ms(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000ULL + (uint64_t)(ts.tv_nsec / 1000000ULL);
}

static void arc_init(void) {
    const char *dm = getenv("ARCADIA_DARK");
    g_dark = (dm && dm[0] == '1');

    g_fb = open("/dev/fb0", O_RDWR);
    if (g_fb >= 0 && ioctl(g_fb, FBIOGET_VSCREENINFO, &g_vi) == 0 && ioctl(g_fb, FBIOGET_FSCREENINFO, &g_fi) == 0) {
        g_fbsz = (size_t)g_fi.line_length * (size_t)g_vi.yres_virtual;
        void *p = mmap(NULL, g_fbsz, PROT_READ | PROT_WRITE, MAP_SHARED, g_fb, 0);
        if (p != MAP_FAILED) g_fbp = (uint8_t *)p;
    }

    glob_t gl;
    if (glob("/dev/input/event*", 0, NULL, &gl) == 0) {
        for (size_t i = 0; i < gl.gl_pathc && g_evn < 16; i++) {
            int fd = open(gl.gl_pathv[i], O_RDONLY | O_NONBLOCK);
            if (fd >= 0) {
                struct input_absinfo ai;
                static const int codes[4] = { ABS_X, ABS_Y, ABS_RX, ABS_RY };
                for (int k = 0; k < 4; k++) {
                    if (ioctl(fd, EVIOCGABS(codes[k]), &ai) == 0 && ai.maximum > ai.minimum) {
                        g_abs_min[k] = ai.minimum; g_abs_max[k] = ai.maximum;
                    }
                }
                g_ev[g_evn++] = fd;
            }
        }
        globfree(&gl);
    }
    srand((unsigned int)(time(NULL) ^ getpid()));
}

static void arc_shutdown(void) {
    if (g_fbp && g_fbp != MAP_FAILED) munmap(g_fbp, g_fbsz);
    if (g_fb >= 0) close(g_fb);
    for (int i = 0; i < g_evn; i++) close(g_ev[i]);
}

static void arc_poll(void) {
    g_p_up = g_p_dn = g_p_lt = g_p_rt = 0;
    g_p_a = g_p_b = g_p_x = g_p_y = g_p_st = 0;
    g_p_l1 = g_p_r1 = g_p_l2 = g_p_r2 = 0;
    struct input_event ev;
    for (int i = 0; i < g_evn; i++) {
        while (read(g_ev[i], &ev, sizeof ev) == (ssize_t)sizeof ev) {
            if (ev.type == EV_KEY && ev.value != 2) {
                int v = (ev.value != 0);
                int pr = (ev.value == 1);
                switch (ev.code) {
                    case KEY_UP:        g_in_up = v; if (pr) g_p_up = 1; break;
                    case KEY_DOWN:      g_in_dn = v; if (pr) g_p_dn = 1; break;
                    case KEY_LEFT:      g_in_lt = v; if (pr) g_p_lt = 1; break;
                    case KEY_RIGHT:     g_in_rt = v; if (pr) g_p_rt = 1; break;
                    case KEY_LEFTCTRL:
                    case KEY_Z:
                    case BTN_EAST:      g_in_a = v; if (pr) g_p_a = 1; break;
                    case KEY_LEFTALT:
                    case KEY_X:
                    case BTN_SOUTH:     g_in_b = v; if (pr) g_p_b = 1; break;
                    case KEY_SPACE:
                    case KEY_A:
                    case BTN_NORTH:     g_in_x = v; if (pr) g_p_x = 1; break;
                    case KEY_LEFTSHIFT:
                    case KEY_S:
                    case BTN_WEST:      g_in_y = v; if (pr) g_p_y = 1; break;
                    case KEY_TAB:
                    case BTN_TL:        g_in_l1 = v; if (pr) g_p_l1 = 1; break;
                    case KEY_BACKSPACE:
                    case BTN_TR:        g_in_r1 = v; if (pr) g_p_r1 = 1; break;
                    case KEY_PAGEDOWN:
                    case BTN_TL2:       g_in_l2 = v; if (pr) g_p_l2 = 1; break;
                    case KEY_PAGEUP:
                    case BTN_TR2:       g_in_r2 = v; if (pr) g_p_r2 = 1; break;
                    case KEY_ESC:
                    case BTN_SELECT:    g_in_sel = v; break;
                    case KEY_ENTER:
                    case BTN_START:     g_in_st = v; if (pr) g_p_st = 1; break;
                }
            } else if (ev.type == EV_ABS) {
                if (ev.code == ABS_X || ev.code == ABS_HAT0X) {
                    if (ev.code == ABS_X && g_abs_max[0] > g_abs_min[0]) {
                        float mid = 0.5f * (g_abs_min[0] + g_abs_max[0]);
                        float half = 0.5f * (g_abs_max[0] - g_abs_min[0]);
                        g_lx = (ev.value - mid) / half;
                        if (g_lx < -1.0f) g_lx = -1.0f; if (g_lx > 1.0f) g_lx = 1.0f;
                    }
                    int n = (ev.code == ABS_HAT0X) ? ev.value : (g_lx < -0.45f ? -1 : (g_lx > 0.45f ? 1 : 0));
                    if (n != g_ax) {
                        if (n == -1) g_p_lt = 1;
                        if (n == 1)  g_p_rt = 1;
                        g_ax = n;
                    }
                } else if (ev.code == ABS_Y || ev.code == ABS_HAT0Y) {
                    if (ev.code == ABS_Y && g_abs_max[1] > g_abs_min[1]) {
                        float mid = 0.5f * (g_abs_min[1] + g_abs_max[1]);
                        float half = 0.5f * (g_abs_max[1] - g_abs_min[1]);
                        g_ly = (ev.value - mid) / half;
                        if (g_ly < -1.0f) g_ly = -1.0f; if (g_ly > 1.0f) g_ly = 1.0f;
                    }
                    int n = (ev.code == ABS_HAT0Y) ? ev.value : (g_ly < -0.45f ? -1 : (g_ly > 0.45f ? 1 : 0));
                    if (n != g_ay) {
                        if (n == -1) g_p_up = 1;
                        if (n == 1)  g_p_dn = 1;
                        g_ay = n;
                    }
                } else if (ev.code == ABS_RX && g_abs_max[2] > g_abs_min[2]) {
                    float mid = 0.5f * (g_abs_min[2] + g_abs_max[2]);
                    float half = 0.5f * (g_abs_max[2] - g_abs_min[2]);
                    g_rx = (ev.value - mid) / half;
                    if (g_rx < -1.0f) g_rx = -1.0f; if (g_rx > 1.0f) g_rx = 1.0f;
                } else if (ev.code == ABS_RY && g_abs_max[3] > g_abs_min[3]) {
                    float mid = 0.5f * (g_abs_min[3] + g_abs_max[3]);
                    float half = 0.5f * (g_abs_max[3] - g_abs_min[3]);
                    g_ry = (ev.value - mid) / half;
                    if (g_ry < -1.0f) g_ry = -1.0f; if (g_ry > 1.0f) g_ry = 1.0f;
                }
            }
        }
    }
    if (g_in_sel && g_in_st) g_quit = 1;
}

static inline uint32_t arc_px(AC c) { return ((uint32_t)c.r << 16) | ((uint32_t)c.g << 8) | c.b; }

static void arc_clear(AC c) {
    uint32_t p = arc_px(c);
    for (int i = 0; i < AW * AH; i++) g_buf[i] = p;
}

static void arc_rect(int x, int y, int w, int h, AC c) {
    int x0 = x < 0 ? 0 : x, y0 = y < 0 ? 0 : y;
    int x1 = x + w > AW ? AW : x + w, y1 = y + h > AH ? AH : y + h;
    uint32_t p = arc_px(c);
    for (int j = y0; j < y1; j++) {
        uint32_t *row = g_buf + j * AW;
        for (int i = x0; i < x1; i++) row[i] = p;
    }
}

static void arc_rrect(int x, int y, int w, int h, int r, AC c) {
    if (r <= 0) { arc_rect(x, y, w, h, c); return; }
    arc_rect(x + r, y, w - 2 * r, h, c);
    arc_rect(x, y + r, r, h - 2 * r, c);
    arc_rect(x + w - r, y + r, r, h - 2 * r, c);
    uint32_t p = arc_px(c);
    int rr = r * r;
    for (int dy = 0; dy < r; dy++) {
        for (int dx = 0; dx < r; dx++) {
            int ox = r - 1 - dx, oy = r - 1 - dy;
            if (ox * ox + oy * oy <= rr) {
                int lx = x + dx, rx = x + w - 1 - dx;
                int ty = y + dy, by = y + h - 1 - dy;
                if (lx >= 0 && lx < AW && ty >= 0 && ty < AH) g_buf[ty * AW + lx] = p;
                if (rx >= 0 && rx < AW && ty >= 0 && ty < AH) g_buf[ty * AW + rx] = p;
                if (lx >= 0 && lx < AW && by >= 0 && by < AH) g_buf[by * AW + lx] = p;
                if (rx >= 0 && rx < AW && by >= 0 && by < AH) g_buf[by * AW + rx] = p;
            }
        }
    }
}

static void arc_circle(int cx, int cy, int r, AC c) {
    uint32_t p = arc_px(c);
    int rr = r * r;
    for (int dy = -r; dy <= r; dy++) {
        int py = cy + dy; if (py < 0 || py >= AH) continue;
        for (int dx = -r; dx <= r; dx++) {
            int px = cx + dx; if (px < 0 || px >= AW) continue;
            if (dx * dx + dy * dy <= rr) g_buf[py * AW + px] = p;
        }
    }
}

/* Crisp built-in 5x7 bitmap font (ASCII 32..95) so native binaries are 100% self-contained */
static const uint8_t ARC_F57[64][7] = {
    {0,0,0,0,0,0,0}, {4,4,4,4,4,0,4}, {10,10,0,0,0,0,0}, {10,31,10,10,31,10,0},
    {4,15,20,14,5,30,4}, {24,25,2,4,8,19,3}, {12,18,20,8,21,18,13}, {4,4,0,0,0,0,0},
    {2,4,8,8,8,4,2}, {8,4,2,2,2,4,8}, {0,4,21,14,21,4,0}, {0,4,4,31,4,4,0},
    {0,0,0,0,4,4,8}, {0,0,0,31,0,0,0}, {0,0,0,0,0,6,6}, {1,2,4,8,16,0,0},
    {14,17,19,21,25,17,14}, {4,12,4,4,4,4,14}, {14,17,1,2,4,8,31}, {31,2,4,2,1,17,14},
    {2,6,10,18,31,2,2}, {31,16,30,1,1,17,14}, {6,8,16,30,17,17,14}, {31,1,2,4,8,8,8},
    {14,17,17,14,17,17,14}, {14,17,17,15,1,2,12}, {0,6,6,0,6,6,0}, {0,6,6,0,6,6,12},
    {2,4,8,16,8,4,2}, {0,0,31,0,31,0,0}, {8,4,2,1,2,4,8}, {14,17,1,2,4,0,4},
    {14,17,23,21,23,16,14},
    {14,17,17,31,17,17,17}, {30,17,17,30,17,17,30}, {14,17,16,16,16,17,14}, {28,18,17,17,17,18,28},
    {31,16,16,30,16,16,31}, {31,16,16,30,16,16,16}, {14,17,16,23,17,17,15}, {17,17,17,31,17,17,17},
    {14,4,4,4,4,4,14}, {7,2,2,2,2,18,12}, {17,18,20,24,20,18,17}, {16,16,16,16,16,16,31},
    {17,27,21,21,17,17,17}, {17,17,25,21,19,17,17}, {14,17,17,17,17,17,14}, {30,17,17,30,16,16,16},
    {14,17,17,17,21,18,13}, {30,17,17,30,20,18,17}, {15,16,16,14,1,1,30}, {31,4,4,4,4,4,4},
    {17,17,17,17,17,17,14}, {17,17,17,17,17,10,4}, {17,17,17,21,21,27,17}, {17,17,10,4,10,17,17},
    {17,17,10,4,4,4,4}, {31,1,2,4,8,16,31}, {14,8,8,8,8,8,14}, {16,8,4,2,1,0,0},
    {14,2,2,2,2,2,14}, {4,10,17,0,0,0,0}, {0,0,0,0,0,0,31}
};

static void arc_text(int x, int y, const char *s, int sc, AC c) {
    int cx = x;
    for (; *s; s++) {
        char ch = (char)toupper((unsigned char)*s);
        if (ch < 32 || ch > 95) ch = '?';
        const uint8_t *g = ARC_F57[ch - 32];
        for (int r = 0; r < 7; r++)
            for (int col = 0; col < 5; col++)
                if (g[r] & (1 << (4 - col)))
                    arc_rect(cx + col * sc, y + r * sc, sc, sc, c);
        cx += 6 * sc;
    }
}

static void arc_text_c(int cx, int y, const char *s, int sc, AC c) {
    int w = (int)strlen(s) * 6 * sc - sc;
    arc_text(cx - w / 2, y, s, sc, c);
}

static void arc_present(void) {
    if (!g_fbp) return;
    int w = (int)g_vi.xres < AW ? (int)g_vi.xres : AW;
    int h = (int)g_vi.yres < AH ? (int)g_vi.yres : AH;
    if (g_vi.bits_per_pixel == 32) {
        for (int y = 0; y < h; y++) {
            uint32_t *dst = (uint32_t *)(g_fbp + (size_t)y * g_fi.line_length);
            memcpy(dst, g_buf + y * AW, (size_t)w * 4);
        }
    } else if (g_vi.bits_per_pixel == 16) {
        for (int y = 0; y < h; y++) {
            uint16_t *dst = (uint16_t *)(g_fbp + (size_t)y * g_fi.line_length);
            const uint32_t *src = g_buf + y * AW;
            for (int x = 0; x < w; x++) {
                uint32_t p = src[x];
                dst[x] = (uint16_t)((((p >> 16) & 0xF8) << 8) | (((p >> 8) & 0xFC) << 3) | ((p & 0xF8) >> 3));
            }
        }
    }
}

static int arc_load_best(const char *name) {
    char p[128]; snprintf(p, sizeof p, "/data/arcadia/%s.best", name);
    FILE *f = fopen(p, "r"); if (!f) return 0;
    int v = 0; if (fscanf(f, "%d", &v) != 1) v = 0;
    fclose(f); return v;
}

static void arc_save_best(const char *name, int val) {
    mkdir("/data/arcadia", 0755);
    char p[128]; snprintf(p, sizeof p, "/data/arcadia/%s.best", name);
    FILE *f = fopen(p, "w"); if (!f) return;
    fprintf(f, "%d\n", val); fclose(f);
}

static void arc_dump_ppm(const char *path) {
    FILE *f = fopen(path, "wb");
    if (!f) return;
    fprintf(f, "P6\n%d %d\n255\n", AW, AH);
    for (int i = 0; i < AW * AH; i++) {
        uint32_t p = g_buf[i];
        uint8_t rgb[3] = { (uint8_t)(p >> 16), (uint8_t)(p >> 8), (uint8_t)p };
        fwrite(rgb, 1, 3, f);
    }
    fclose(f);
}

#endif

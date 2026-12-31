/* arcadia_ff.c - Universal LD_PRELOAD fast-forward shim for Project Arcadia libretro emulators
 *
 * Works across ALL cores hosted by nzeus-emulators without modifying nzdata.img:
 *   - FN + R2 (KEY_PAGEDOWN, inner right) -> step UP:   1x -> 1.5x -> 1.75x -> 2x -> 3x -> 4x (max 4x)
 *   - FN + L2 (KEY_PAGEUP,   inner left)  -> step DOWN: 4x -> 3x -> 2x -> 1.75x -> 1.5x -> 1x (min 1x)
 *   - Draws crisp top-right corner speed badge (1.5x / 1.75x / 2x / 3x / 4x) on /dev/fb0
 *   - Uses monotonic virtual clock + fractional ALSA frame decimation so speed stays exact
 *     and audio stays pitch-coherent without stalling on the ALSA ring buffer.
 *
 * Hardware note: on single-core MIPS 74Kc @ 900 MHz, lighter cores (GB/GBC/NES/SMS/PCE)
 * reach 1.5x-3x cleanly; heavier cores (SNES/GBA/MD) cap at peak CPU speed.
 */
#define _GNU_SOURCE
#include <dlfcn.h>
#include <errno.h>
#include <fcntl.h>
#include <glob.h>
#include <linux/fb.h>
#include <linux/input.h>
#include <pthread.h>
#include <sound/asound.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <time.h>
#include <unistd.h>

static const float g_ff_levels[6] = { 1.0f, 1.5f, 1.75f, 2.0f, 3.0f, 4.0f };
static const char *g_ff_labels[6] = { "1x", "1.5x", "1.75x", "2x", "3x", "4x" };

static pthread_mutex_t g_mu = PTHREAD_MUTEX_INITIALIZER;
static int g_init_done = 0;

/* Real libc pointers */
static int (*real_open)(const char *, int, ...) = NULL;
static int (*real_open64)(const char *, int, ...) = NULL;
static int (*real_openat)(int, const char *, int, ...) = NULL;
static int (*real_close)(int) = NULL;
static int (*real_ioctl)(int, unsigned long, ...) = NULL;
static void *(*real_mmap)(void *, size_t, int, int, int, off_t) = NULL;
static void *(*real_mmap64)(void *, size_t, int, int, int, off64_t) = NULL;
static int (*real_munmap)(void *, size_t) = NULL;
static int (*real_clock_gettime)(clockid_t, struct timespec *) = NULL;
static int (*real_clock_nanosleep)(clockid_t, int, const struct timespec *, struct timespec *) = NULL;
static int (*real_usleep)(useconds_t) = NULL;

/* Speed & virtual monotonic clock state */
static int g_ff_idx = 0;
static int g_fn_held = 0;
static int g_r2_held = 0;
static int g_l2_held = 0;
static uint64_t g_flash_until_ns = 0;
static uint64_t g_base_real_ns = 0;
static uint64_t g_base_virt_ns = 0;
static uint64_t g_last_poll_ns = 0;

/* Input devices */
static int g_ev_fds[12];
static int g_ev_n = 0;
static int g_ev_opened = 0;

/* Framebuffer tracking */
static int g_fb_fd = -1;
static uint8_t *g_fb_ptr = NULL;
static size_t g_fb_len = 0;
static uint32_t g_fb_w = 0, g_fb_h = 0, g_fb_bpp = 0, g_fb_stride = 0, g_fb_yoff = 0;

/* ALSA PCM tracking */
static int g_pcm_fd = -1;
static uint32_t g_pcm_channels = 2;
static uint32_t g_pcm_bytes_per_sample = 2;
static double g_pcm_accum = 0.0;
static uint8_t g_pcm_tmp[32768];

static void resolve_syms(void) {
    if (g_init_done) return;
    g_init_done = 1;
    real_open            = dlsym(RTLD_NEXT, "open");
    real_open64          = dlsym(RTLD_NEXT, "open64");
    real_openat          = dlsym(RTLD_NEXT, "openat");
    real_close           = dlsym(RTLD_NEXT, "close");
    real_ioctl           = dlsym(RTLD_NEXT, "ioctl");
    real_mmap            = dlsym(RTLD_NEXT, "mmap");
    real_mmap64          = dlsym(RTLD_NEXT, "mmap64");
    real_munmap          = dlsym(RTLD_NEXT, "munmap");
    real_clock_gettime   = dlsym(RTLD_NEXT, "clock_gettime");
    real_clock_nanosleep = dlsym(RTLD_NEXT, "clock_nanosleep");
    real_usleep          = dlsym(RTLD_NEXT, "usleep");
}

static uint64_t ts_to_ns(const struct timespec *ts) {
    return (uint64_t)ts->tv_sec * 1000000000ULL + (uint64_t)ts->tv_nsec;
}

static void ns_to_ts(uint64_t ns, struct timespec *ts) {
    ts->tv_sec = (time_t)(ns / 1000000000ULL);
    ts->tv_nsec = (long)(ns % 1000000000ULL);
}

static uint64_t real_now_ns(void) {
    resolve_syms();
    struct timespec ts = { 0, 0 };
    if (real_clock_gettime) real_clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts_to_ns(&ts);
}

static uint64_t virt_now_ns_locked(uint64_t rnow) {
    if (g_base_real_ns == 0) {
        g_base_real_ns = rnow;
        g_base_virt_ns = rnow;
        return rnow;
    }
    double mult = (double)g_ff_levels[g_ff_idx];
    uint64_t delta = (rnow >= g_base_real_ns) ? (rnow - g_base_real_ns) : 0;
    return g_base_virt_ns + (uint64_t)((double)delta * mult);
}

/* Pure stepping helper (also unit-testable via ARCADIA_FF_TEST) */
int arcadia_ff_step(int cur_idx, int dir) {
    int n = cur_idx + dir;
    if (n < 0) n = 0;
    if (n > 5) n = 5;
    return n;
}

static void set_speed_idx_locked(int new_idx, uint64_t rnow) {
    new_idx = arcadia_ff_step(new_idx, 0);
    if (new_idx == g_ff_idx) {
        if (new_idx == 0) g_flash_until_ns = rnow + 600000000ULL;
        return;
    }
    g_base_virt_ns = virt_now_ns_locked(rnow);
    g_base_real_ns = rnow;
    g_ff_idx = new_idx;
    g_pcm_accum = 0.0;
    if (new_idx == 0) g_flash_until_ns = rnow + 700000000ULL;
    else g_flash_until_ns = 0;
}

static void ensure_inputs_locked(void) {
    if (g_ev_opened) return;
    g_ev_opened = 1;
    glob_t gl;
    if (glob("/dev/input/event*", 0, NULL, &gl) != 0) return;
    for (size_t i = 0; i < gl.gl_pathc && g_ev_n < 12; i++) {
        int fd = real_open ? real_open(gl.gl_pathv[i], O_RDONLY | O_NONBLOCK | O_CLOEXEC) : -1;
        if (fd >= 0) g_ev_fds[g_ev_n++] = fd;
    }
    globfree(&gl);
}

static void poll_inputs_locked(uint64_t rnow) {
    if (rnow - g_last_poll_ns < 8000000ULL) return; /* 8ms throttle */
    g_last_poll_ns = rnow;
    ensure_inputs_locked();
    struct input_event ev;
    for (int i = 0; i < g_ev_n; i++) {
        while (read(g_ev_fds[i], &ev, sizeof ev) == (ssize_t)sizeof ev) {
            if (ev.type != EV_KEY || ev.value == 2) continue;
            int v = (ev.value != 0);
            if (ev.code == KEY_MENU || ev.code == KEY_HOME || ev.code == BTN_MODE) {
                g_fn_held = v;
            } else if (ev.code == KEY_PAGEDOWN || ev.code == BTN_TR2) {
                if (v && !g_r2_held && g_fn_held) {
                    set_speed_idx_locked(arcadia_ff_step(g_ff_idx, +1), rnow);
                }
                g_r2_held = v;
            } else if (ev.code == KEY_PAGEUP || ev.code == BTN_TL2) {
                if (v && !g_l2_held && g_fn_held) {
                    set_speed_idx_locked(arcadia_ff_step(g_ff_idx, -1), rnow);
                }
                g_l2_held = v;
            }
        }
    }
}

/* ---------- Tiny crisp 5x7 font for top-right multiplier badge ---------- */
static uint8_t glyph_row(char ch, int row) {
    static const uint8_t d1[7] = { 0x04, 0x0C, 0x04, 0x04, 0x04, 0x04, 0x0E };
    static const uint8_t d2[7] = { 0x0E, 0x11, 0x01, 0x06, 0x08, 0x10, 0x1F };
    static const uint8_t d3[7] = { 0x1E, 0x01, 0x01, 0x0E, 0x01, 0x01, 0x1E };
    static const uint8_t d4[7] = { 0x02, 0x06, 0x0A, 0x12, 0x1F, 0x02, 0x02 };
    static const uint8_t d5[7] = { 0x1F, 0x10, 0x1E, 0x01, 0x01, 0x11, 0x0E };
    static const uint8_t d7[7] = { 0x1F, 0x01, 0x02, 0x04, 0x08, 0x08, 0x08 };
    static const uint8_t gx[7] = { 0x00, 0x00, 0x11, 0x0A, 0x04, 0x0A, 0x11 };
    static const uint8_t gp[7] = { 0x00, 0x00, 0x00, 0x00, 0x00, 0x0C, 0x0C };
    if (row < 0 || row > 6) return 0;
    switch (ch) {
        case '1': return d1[row];
        case '2': return d2[row];
        case '3': return d3[row];
        case '4': return d4[row];
        case '5': return d5[row];
        case '7': return d7[row];
        case 'x': return gx[row];
        case '.': return gp[row];
        default:  return 0;
    }
}

static void put_px(uint8_t *base, int x, int y, uint32_t c32, uint16_t c16) {
    if (x < 0 || y < 0 || (uint32_t)x >= g_fb_w || (uint32_t)y >= g_fb_h) return;
    uint32_t py = (uint32_t)y + g_fb_yoff;
    size_t off = (size_t)py * g_fb_stride + (size_t)x * (g_fb_bpp / 8);
    if (off + (g_fb_bpp / 8) > g_fb_len) return;
    if (g_fb_bpp == 32) {
        *(uint32_t *)(base + off) = c32;
    } else if (g_fb_bpp == 16) {
        *(uint16_t *)(base + off) = c16;
    }
}

static void draw_rect(int x, int y, int w, int h, uint32_t c32, uint16_t c16) {
    for (int j = 0; j < h; j++)
        for (int i = 0; i < w; i++)
            put_px(g_fb_ptr, x + i, y + j, c32, c16);
}

static void draw_badge_locked(uint64_t rnow) {
    if (!g_fb_ptr || g_fb_w < 160 || g_fb_h < 120 || (g_fb_bpp != 32 && g_fb_bpp != 16)) return;
    if (g_ff_idx == 0 && rnow >= g_flash_until_ns) return;

    const char *txt = g_ff_labels[g_ff_idx];
    int nch = (int)strlen(txt);
    int scale = 2;
    int gw = 5 * scale;
    int gap = 2;
    int tw = nch * gw + (nch - 1) * gap;
    int th = 7 * scale;
    int pad_x = 8, pad_y = 5;
    int bw = tw + pad_x * 2 + 12; /* room for tiny >> icon */
    int bh = th + pad_y * 2;
    int bx = (int)g_fb_w - bw - 12;
    int by = 10;

    /* Neo-Brutalist pill colors: bright yellow for active FF, cool gray for 1x flash */
    uint32_t bg32  = (g_ff_idx > 0) ? 0x00FFE047u : 0x00E4E6ECu;
    uint16_t bg16  = (g_ff_idx > 0) ? 0xFF08u     : 0xE73Du;
    uint32_t ink32 = 0x00111111u;
    uint16_t ink16 = 0x0842u;

    /* Hard offset shadow (2px) */
    draw_rect(bx + 2, by + 2, bw, bh, ink32, ink16);
    /* Outer ink border */
    draw_rect(bx, by, bw, bh, ink32, ink16);
    /* Inner fill */
    draw_rect(bx + 2, by + 2, bw - 4, bh - 4, bg32, bg16);

    /* Fast-forward >> chevrons on the left inside the pill */
    int ix = bx + 6, iy = by + bh / 2;
    int nchev = (g_ff_idx > 0) ? 2 : 0;
    for (int c = 0; c < nchev; c++) {
        int cx = ix + c * 5;
        for (int r = -3; r <= 3; r++) {
            int dx = 3 - (r < 0 ? -r : r);
            put_px(g_fb_ptr, cx + dx, iy + r, ink32, ink16);
            put_px(g_fb_ptr, cx + dx + 1, iy + r, ink32, ink16);
        }
    }

    int tx = bx + pad_x + (g_ff_idx > 0 ? 12 : 6);
    int ty = by + pad_y;
    for (int ci = 0; ci < nch; ci++) {
        for (int r = 0; r < 7; r++) {
            uint8_t bits = glyph_row(txt[ci], r);
            for (int c = 0; c < 5; c++) {
                if (bits & (1u << (4 - c))) {
                    draw_rect(tx + c * scale, ty + r * scale, scale, scale, ink32, ink16);
                }
            }
        }
        tx += gw + gap;
    }
}

/* ---------- Framebuffer & ALSA FD hooks ---------- */
static void track_fd_path(const char *path, int fd) {
    if (!path || fd < 0) return;
    pthread_mutex_lock(&g_mu);
    if (!strcmp(path, "/dev/fb0")) {
        g_fb_fd = fd;
        struct fb_var_screeninfo vi;
        struct fb_fix_screeninfo fi;
        if (real_ioctl && real_ioctl(fd, FBIOGET_VSCREENINFO, &vi) == 0 &&
            real_ioctl(fd, FBIOGET_FSCREENINFO, &fi) == 0) {
            g_fb_w = vi.xres;
            g_fb_h = vi.yres;
            g_fb_bpp = vi.bits_per_pixel;
            g_fb_yoff = vi.yoffset;
            g_fb_stride = fi.line_length;
        }
    } else if (strstr(path, "/dev/snd/pcm") != NULL) {
        g_pcm_fd = fd;
        g_pcm_accum = 0.0;
    }
    pthread_mutex_unlock(&g_mu);
}

int open(const char *path, int flags, ...) {
    resolve_syms();
    mode_t mode = 0;
    if (flags & O_CREAT) {
        va_list ap; va_start(ap, flags); mode = (mode_t)va_arg(ap, int); va_end(ap);
    }
    int fd = real_open(path, flags, mode);
    track_fd_path(path, fd);
    return fd;
}

int open64(const char *path, int flags, ...) {
    resolve_syms();
    mode_t mode = 0;
    if (flags & O_CREAT) {
        va_list ap; va_start(ap, flags); mode = (mode_t)va_arg(ap, int); va_end(ap);
    }
    int fd = real_open64 ? real_open64(path, flags, mode) : real_open(path, flags, mode);
    track_fd_path(path, fd);
    return fd;
}

int openat(int dirfd, const char *path, int flags, ...) {
    resolve_syms();
    mode_t mode = 0;
    if (flags & O_CREAT) {
        va_list ap; va_start(ap, flags); mode = (mode_t)va_arg(ap, int); va_end(ap);
    }
    int fd = real_openat(dirfd, path, flags, mode);
    track_fd_path(path, fd);
    return fd;
}

int close(int fd) {
    resolve_syms();
    pthread_mutex_lock(&g_mu);
    if (fd == g_fb_fd) { g_fb_fd = -1; }
    if (fd == g_pcm_fd) { g_pcm_fd = -1; g_pcm_accum = 0.0; }
    pthread_mutex_unlock(&g_mu);
    return real_close(fd);
}

void *mmap(void *addr, size_t len, int prot, int flags, int fd, off_t off) {
    resolve_syms();
    void *p = real_mmap(addr, len, prot, flags, fd, off);
    if (p != MAP_FAILED) {
        pthread_mutex_lock(&g_mu);
        if (fd == g_fb_fd && g_fb_fd >= 0) {
            g_fb_ptr = (uint8_t *)p;
            g_fb_len = len;
        }
        pthread_mutex_unlock(&g_mu);
    }
    return p;
}

void *mmap64(void *addr, size_t len, int prot, int flags, int fd, off64_t off) {
    resolve_syms();
    void *p = real_mmap64 ? real_mmap64(addr, len, prot, flags, fd, off) : real_mmap(addr, len, prot, flags, fd, (off_t)off);
    if (p != MAP_FAILED) {
        pthread_mutex_lock(&g_mu);
        if (fd == g_fb_fd && g_fb_fd >= 0) {
            g_fb_ptr = (uint8_t *)p;
            g_fb_len = len;
        }
        pthread_mutex_unlock(&g_mu);
    }
    return p;
}

int munmap(void *addr, size_t len) {
    resolve_syms();
    pthread_mutex_lock(&g_mu);
    if ((uint8_t *)addr == g_fb_ptr) { g_fb_ptr = NULL; g_fb_len = 0; }
    pthread_mutex_unlock(&g_mu);
    return real_munmap(addr, len);
}

static uint32_t sample_bytes_for_fmt(snd_pcm_format_t fmt) {
    switch (fmt) {
        case SNDRV_PCM_FORMAT_S8:
        case SNDRV_PCM_FORMAT_U8: return 1;
        case SNDRV_PCM_FORMAT_S24_3LE:
        case SNDRV_PCM_FORMAT_S24_3BE: return 3;
        case SNDRV_PCM_FORMAT_S32_LE:
        case SNDRV_PCM_FORMAT_S32_BE:
        case SNDRV_PCM_FORMAT_S24_LE:
        case SNDRV_PCM_FORMAT_FLOAT_LE: return 4;
        default: return 2; /* S16_LE */
    }
}

int ioctl(int fd, unsigned long req, ...) {
    resolve_syms();
    va_list ap;
    va_start(ap, req);
    void *arg = va_arg(ap, void *);
    va_end(ap);

    /* Decimate ALSA PCM frames during fast-forward so audio doesn't throttle speed back to 1x */
    if (req == SNDRV_PCM_IOCTL_WRITEI_FRAMES && arg != NULL) {
        pthread_mutex_lock(&g_mu);
        int is_pcm = (fd == g_pcm_fd);
        float mult = g_ff_levels[g_ff_idx];
        uint32_t bpf = g_pcm_channels * g_pcm_bytes_per_sample;
        if (is_pcm && mult > 1.0f && bpf > 0 && bpf <= 16) {
            struct snd_xferi *x = (struct snd_xferi *)arg;
            if (x->buf && x->frames > 0) {
                const uint8_t *src = (const uint8_t *)x->buf;
                size_t in_n = (size_t)x->frames;
                size_t max_out = sizeof(g_pcm_tmp) / bpf;
                size_t out_n = 0;
                for (size_t i = 0; i < in_n && out_n < max_out; i++) {
                    g_pcm_accum += 1.0;
                    if (g_pcm_accum >= (double)mult) {
                        g_pcm_accum -= (double)mult;
                        memcpy(g_pcm_tmp + out_n * bpf, src + i * bpf, bpf);
                        out_n++;
                    }
                }
                if (out_n == 0) {
                    x->result = (snd_pcm_sframes_t)in_n;
                    pthread_mutex_unlock(&g_mu);
                    return 0;
                }
                struct snd_xferi dx;
                dx.result = 0;
                dx.buf = g_pcm_tmp;
                dx.frames = (snd_pcm_uframes_t)out_n;
                pthread_mutex_unlock(&g_mu);
                int r = real_ioctl(fd, req, &dx);
                x->result = (r == 0) ? (snd_pcm_sframes_t)in_n : dx.result;
                return r;
            }
        }
        pthread_mutex_unlock(&g_mu);
    }

    int rc = real_ioctl(fd, req, arg);

    if (rc == 0 && arg != NULL) {
        pthread_mutex_lock(&g_mu);
        if (fd == g_fb_fd) {
            if (req == FBIOGET_VSCREENINFO) {
                struct fb_var_screeninfo *vi = (struct fb_var_screeninfo *)arg;
                g_fb_w = vi->xres; g_fb_h = vi->yres; g_fb_bpp = vi->bits_per_pixel; g_fb_yoff = vi->yoffset;
            } else if (req == FBIOGET_FSCREENINFO) {
                struct fb_fix_screeninfo *fi = (struct fb_fix_screeninfo *)arg;
                g_fb_stride = fi->line_length;
            } else if (req == FBIOPAN_DISPLAY) {
                struct fb_var_screeninfo *vi = (struct fb_var_screeninfo *)arg;
                g_fb_yoff = vi->yoffset;
                uint64_t rnow = real_now_ns();
                poll_inputs_locked(rnow);
                draw_badge_locked(rnow);
            }
        } else if (fd == g_pcm_fd && req == SNDRV_PCM_IOCTL_HW_PARAMS) {
            struct snd_pcm_hw_params *hw = (struct snd_pcm_hw_params *)arg;
            unsigned int ch = hw->intervals[SNDRV_PCM_HW_PARAM_CHANNELS - SNDRV_PCM_HW_PARAM_FIRST_INTERVAL].min;
            if (ch >= 1 && ch <= 8) g_pcm_channels = ch;
            for (int f = 0; f < 32; f++) {
                if (hw->masks[SNDRV_PCM_HW_PARAM_FORMAT - SNDRV_PCM_HW_PARAM_FIRST_MASK].bits[0] & (1u << f)) {
                    g_pcm_bytes_per_sample = sample_bytes_for_fmt((snd_pcm_format_t)f);
                    break;
                }
            }
        }
        pthread_mutex_unlock(&g_mu);
    }
    return rc;
}

/* ---------- Virtual monotonic clock & fast-forward sleep hooks ---------- */
int clock_gettime(clockid_t clk_id, struct timespec *tp) {
    resolve_syms();
    int rc = real_clock_gettime(clk_id, tp);
    if (rc == 0 && clk_id == CLOCK_MONOTONIC && tp) {
        pthread_mutex_lock(&g_mu);
        uint64_t rnow = ts_to_ns(tp);
        poll_inputs_locked(rnow);
        uint64_t vnow = virt_now_ns_locked(rnow);
        ns_to_ts(vnow, tp);
        pthread_mutex_unlock(&g_mu);
    }
    return rc;
}

int clock_nanosleep(clockid_t clk_id, int flags, const struct timespec *req, struct timespec *rem) {
    resolve_syms();
    if (clk_id != CLOCK_MONOTONIC || !req)
        return real_clock_nanosleep(clk_id, flags, req, rem);

    uint64_t rnow = real_now_ns();
    pthread_mutex_lock(&g_mu);
    poll_inputs_locked(rnow);
    draw_badge_locked(rnow);
    float mult = g_ff_levels[g_ff_idx];
    uint64_t vnow = virt_now_ns_locked(rnow);
    pthread_mutex_unlock(&g_mu);

    uint64_t vdiff = 0;
    if (flags & TIMER_ABSTIME) {
        uint64_t target = ts_to_ns(req);
        if (target <= vnow) return 0;
        vdiff = target - vnow;
    } else {
        vdiff = ts_to_ns(req);
    }
    uint64_t rsleep = (uint64_t)((double)vdiff / (double)mult);
    if (rsleep == 0) return 0;
    struct timespec rts;
    ns_to_ts(rsleep, &rts);
    return real_clock_nanosleep(CLOCK_MONOTONIC, 0, &rts, rem);
}

int usleep(useconds_t usec) {
    resolve_syms();
    uint64_t rnow = real_now_ns();
    pthread_mutex_lock(&g_mu);
    poll_inputs_locked(rnow);
    draw_badge_locked(rnow);
    float mult = g_ff_levels[g_ff_idx];
    pthread_mutex_unlock(&g_mu);

    if (mult <= 1.0f || usec == 0) return real_usleep(usec);
    useconds_t scaled = (useconds_t)((double)usec / (double)mult);
    if (scaled == 0) return 0;
    return real_usleep(scaled);
}

/* arcadia_mirror.c - Low-latency Console -> PC Live Framebuffer Mirror
 *
 * Reads /dev/fb0 at its native resolution (e.g. 640x480) and streams dirty-row
 * RLE-compressed RGB565 frames over USB networking (TCP port 7475) to
 * Project Arcadia Manager's borderless fullscreen viewer.
 *
 * Security: binds ONLY to the wired USB gadget interface (usb0/rndis0/ncm0/ecm0/usb1),
 * explicit IP/iface (argv[2] or ARCADIA_MIRROR_BIND), or loopback (127.0.0.1).
 * Never binds INADDR_ANY on Wi-Fi/LAN.
 *
 * Wire format (12-byte little-endian header):
 *   bytes 0..3:  "AMRF" (full frame RLE RGB565)
 *                "AMRU" (full frame raw RGB565)
 *                "AMRD" (dirty-row delta: [u16 y, u16 rle_bytes, rle_bytes...])
 *   bytes 4..5:  uint16_t width  (native fb xres, 1..1280)
 *   bytes 6..7:  uint16_t height (native fb yres, 1..960)
 *   bytes 8..11: uint32_t payload_len
 *
 * RLE payload: repeating 4-byte tuples [uint16_t run_count, uint16_t rgb565_le].
 * Client may send "KEY\n" at any time to request a fresh full keyframe.
 */
#ifndef ARCADIA_MIRROR_SELFTEST
#define _GNU_SOURCE
#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <linux/fb.h>
#include <net/if.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <poll.h>
#include <signal.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <time.h>
#include <unistd.h>
#endif
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define ARCADIA_MIRROR_PORT 7475
#define ARCADIA_MIRROR_PID  "/run/arcadia-mirror.pid"
#define MAX_W 1280
#define MAX_H 960

#ifndef ARCADIA_MIRROR_SELFTEST
static volatile sig_atomic_t g_stop = 0;
static void on_sig(int s) { (void)s; g_stop = 1; }

static uint64_t now_ms(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000ULL + (uint64_t)(ts.tv_nsec / 1000000ULL);
}
#endif

static inline void put_u16_le(uint8_t *p, uint16_t v) {
    p[0] = (uint8_t)(v & 0xFFu);
    p[1] = (uint8_t)((v >> 8) & 0xFFu);
}

#ifndef ARCADIA_MIRROR_SELFTEST
static inline void put_u32_le(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)(v & 0xFFu);
    p[1] = (uint8_t)((v >> 8) & 0xFFu);
    p[2] = (uint8_t)((v >> 16) & 0xFFu);
    p[3] = (uint8_t)((v >> 24) & 0xFFu);
}
#endif

/* Pack one RLE stream from RGB565 pixels; returns encoded byte count or 0 if >= max_bytes. */
static size_t encode_rle565(const uint16_t *src, size_t count, uint8_t *out, size_t max_bytes) {
    size_t i = 0, op = 0;
    while (i < count) {
        uint16_t px = src[i];
        size_t run = 1;
        while (i + run < count && run < 65535u && src[i + run] == px) run++;
        if (op + 4 > max_bytes) return 0;
        put_u16_le(out + op, (uint16_t)run);
        put_u16_le(out + op + 2, px);
        op += 4;
        i += run;
    }
    return op;
}

#ifndef ARCADIA_MIRROR_SELFTEST
static int send_all(int fd, const uint8_t *buf, size_t n) {
    size_t sent = 0;
    while (sent < n && !g_stop) {
        ssize_t r = send(fd, buf + sent, n - sent, MSG_NOSIGNAL);
        if (r > 0) { sent += (size_t)r; continue; }
        if (r < 0 && errno == EINTR) continue;
        return -1;
    }
    return (sent == n) ? 0 : -1;
}

static int send_packet(int fd, const char magic[4], uint16_t w, uint16_t h,
                       const uint8_t *payload, uint32_t payload_len) {
    uint8_t hdr[12];
    memcpy(hdr, magic, 4);
    put_u16_le(hdr + 4, w);
    put_u16_le(hdr + 6, h);
    put_u32_le(hdr + 8, payload_len);
    if (send_all(fd, hdr, 12) != 0) return -1;
    if (payload_len > 0 && send_all(fd, payload, payload_len) != 0) return -1;
    return 0;
}

/* Convert one framebuffer scanline to packed RGB565 LE using exact fb_var_screeninfo channel layout. */
static void convert_row_to_565(const uint8_t *src_row, uint16_t *dst_row, uint32_t w,
                               const struct fb_var_screeninfo *vi) {
    uint32_t bpp = vi->bits_per_pixel;
    if (bpp == 16 && vi->red.offset == 11 && vi->green.offset == 5 && vi->blue.offset == 0) {
        memcpy(dst_row, src_row, (size_t)w * 2u);
        return;
    }
    if (bpp == 16) {
        const uint16_t *sp = (const uint16_t *)src_row;
        uint32_t rmask = vi->red.length ? ((1u << vi->red.length) - 1u) : 0x1Fu;
        uint32_t gmask = vi->green.length ? ((1u << vi->green.length) - 1u) : 0x3Fu;
        uint32_t bmask = vi->blue.length ? ((1u << vi->blue.length) - 1u) : 0x1Fu;
        for (uint32_t x = 0; x < w; x++) {
            uint32_t v = sp[x];
            uint32_t r = ((v >> vi->red.offset) & rmask);
            uint32_t g = ((v >> vi->green.offset) & gmask);
            uint32_t b = ((v >> vi->blue.offset) & bmask);
            r = (rmask == 31u) ? r : (r * 31u) / rmask;
            g = (gmask == 63u) ? g : (g * 63u) / gmask;
            b = (bmask == 31u) ? b : (b * 31u) / bmask;
            dst_row[x] = (uint16_t)((r << 11) | (g << 5) | b);
        }
        return;
    }
    if (bpp == 32) {
        const uint32_t *sp = (const uint32_t *)src_row;
        uint32_t ro = vi->red.offset, go = vi->green.offset, bo = vi->blue.offset;
        if (ro == 16 && go == 8 && bo == 0) {
            /* Fast path: XRGB8888 / ARGB8888 */
            for (uint32_t x = 0; x < w; x++) {
                uint32_t p = sp[x];
                dst_row[x] = (uint16_t)(((p >> 8) & 0xF800u) | ((p >> 5) & 0x07E0u) | ((p >> 3) & 0x001Fu));
            }
        } else {
            uint32_t rmask = vi->red.length ? ((1u << vi->red.length) - 1u) : 0xFFu;
            uint32_t gmask = vi->green.length ? ((1u << vi->green.length) - 1u) : 0xFFu;
            uint32_t bmask = vi->blue.length ? ((1u << vi->blue.length) - 1u) : 0xFFu;
            for (uint32_t x = 0; x < w; x++) {
                uint32_t p = sp[x];
                uint32_t r = (((p >> ro) & rmask) * 31u) / rmask;
                uint32_t g = (((p >> go) & gmask) * 63u) / gmask;
                uint32_t b = (((p >> bo) & bmask) * 31u) / bmask;
                dst_row[x] = (uint16_t)((r << 11) | (g << 5) | b);
            }
        }
        return;
    }
    memset(dst_row, 0, (size_t)w * 2u);
}
#endif

/* Encode either dirty-row delta (AMRD) or full frame (AMRF/AMRU) into out_buf.
 * Returns packet payload length (0 if no pixels changed and force_key == 0). */
static uint32_t build_frame_packet(const uint16_t *cur, uint16_t *prev,
                                   uint32_t w, uint32_t h, int force_key,
                                   uint8_t *out_buf, size_t raw_bytes, char magic[4]) {
    size_t row_bytes = (size_t)w * 2u;
    uint32_t dirty = 0;
    size_t dp = 0;

    if (!force_key) {
        int overflow = 0;
        for (uint32_t y = 0; y < h; y++) {
            const uint16_t *cr = cur + (size_t)y * w;
            uint16_t *pr = prev + (size_t)y * w;
            if (memcmp(cr, pr, row_bytes) == 0) continue;
            dirty++;
            if (dirty * 100u > h * 65u) { overflow = 1; break; }
            if (dp + 4 >= raw_bytes) { overflow = 1; break; }
            size_t rlen = encode_rle565(cr, w, out_buf + dp + 4, raw_bytes - dp - 4);
            if (rlen == 0 || rlen > 65535u || dp + 4 + rlen >= raw_bytes) {
                overflow = 1;
                break;
            }
            put_u16_le(out_buf + dp, (uint16_t)y);
            put_u16_le(out_buf + dp + 2, (uint16_t)rlen);
            dp += 4 + rlen;
        }
        if (dirty == 0) return 0;
        if (!overflow) {
            memcpy(prev, cur, raw_bytes);
            memcpy(magic, "AMRD", 4);
            return (uint32_t)dp;
        }
    }

    memcpy(prev, cur, raw_bytes);
    size_t rle_len = encode_rle565(cur, (size_t)w * h, out_buf, raw_bytes);
    if (rle_len > 0 && rle_len < raw_bytes) {
        memcpy(magic, "AMRF", 4);
        return (uint32_t)rle_len;
    }
    memcpy(out_buf, cur, raw_bytes);
    memcpy(magic, "AMRU", 4);
    return (uint32_t)raw_bytes;
}

#ifdef ARCADIA_MIRROR_SELFTEST
static int decode_rle_test(const uint8_t *in, size_t len, uint16_t *out, size_t max_px) {
    size_t ip = 0, op = 0;
    while (ip + 4 <= len) {
        uint16_t run = (uint16_t)in[ip] | ((uint16_t)in[ip + 1] << 8);
        uint16_t px  = (uint16_t)in[ip + 2] | ((uint16_t)in[ip + 3] << 8);
        ip += 4;
        if (run == 0 || op + run > max_px) return -1;
        for (uint16_t i = 0; i < run; i++) out[op++] = px;
    }
    return (ip == len && op == max_px) ? 0 : -1;
}

static int apply_packet_test(const char magic[4], const uint8_t *pay, uint32_t plen,
                             uint16_t *dst, uint32_t w, uint32_t h) {
    size_t total = (size_t)w * h;
    if (!memcmp(magic, "AMRU", 4)) {
        if (plen != total * 2u) return -1;
        memcpy(dst, pay, plen);
        return 0;
    }
    if (!memcmp(magic, "AMRF", 4)) {
        return decode_rle_test(pay, plen, dst, total);
    }
    if (!memcmp(magic, "AMRD", 4)) {
        size_t ip = 0;
        while (ip + 4 <= plen) {
            uint16_t y = (uint16_t)pay[ip] | ((uint16_t)pay[ip + 1] << 8);
            uint16_t rl = (uint16_t)pay[ip + 2] | ((uint16_t)pay[ip + 3] << 8);
            ip += 4;
            if (y >= h || ip + rl > plen) return -1;
            if (decode_rle_test(pay + ip, rl, dst + (size_t)y * w, w) != 0) return -1;
            ip += rl;
        }
        return (ip == plen) ? 0 : -1;
    }
    return -1;
}

static int run_selftest(void) {
    const uint32_t w = 640, h = 480;
    size_t raw_bytes = (size_t)w * h * 2u;
    uint16_t *cur = calloc(w * h, 2);
    uint16_t *prev = calloc(w * h, 2);
    uint16_t *dec = calloc(w * h, 2);
    uint8_t *pkt = malloc(raw_bytes);
    char magic[4];

    /* Case 1: Keyframe RLE (AMRF) */
    for (uint32_t y = 0; y < h; y++)
        for (uint32_t x = 0; x < w; x++)
            cur[y * w + x] = (uint16_t)(((y / 32) << 11) | ((x / 64) << 5) | 0x15u);
    uint32_t n = build_frame_packet(cur, prev, w, h, 1, pkt, raw_bytes, magic);
    if (n == 0 || memcmp(magic, "AMRF", 4) != 0) { fprintf(stderr, "FAIL keyframe\n"); return 1; }
    if (apply_packet_test(magic, pkt, n, dec, w, h) != 0 || memcmp(cur, dec, raw_bytes) != 0) {
        fprintf(stderr, "FAIL keyframe decode mismatch\n"); return 1;
    }
    printf("OK keyframe AMRF: %u B (%.1f%% of raw)\n", n, (100.0 * n) / (double)raw_bytes);

    /* Case 2: No changes -> 0 bytes */
    n = build_frame_packet(cur, prev, w, h, 0, pkt, raw_bytes, magic);
    if (n != 0) { fprintf(stderr, "FAIL static frame should be 0 B\n"); return 1; }
    printf("OK static frame: 0 B\n");

    /* Case 3: 5 dirty rows -> AMRD */
    for (uint32_t y = 100; y < 105; y++)
        for (uint32_t x = 0; x < w; x++)
            cur[y * w + x] = (uint16_t)((x & 1) ? 0xF800u : 0x07E0u);
    n = build_frame_packet(cur, prev, w, h, 0, pkt, raw_bytes, magic);
    if (n == 0 || memcmp(magic, "AMRD", 4) != 0) { fprintf(stderr, "FAIL dirty AMRD\n"); return 1; }
    if (apply_packet_test(magic, pkt, n, dec, w, h) != 0 || memcmp(cur, dec, raw_bytes) != 0) {
        fprintf(stderr, "FAIL dirty decode mismatch\n"); return 1;
    }
    printf("OK dirty AMRD (5 rows): %u B\n", n);

    /* Case 4: High-entropy full change -> AMRU raw fallback */
    uint32_t rng = 0x12345678u;
    for (size_t i = 0; i < (size_t)w * h; i++) {
        rng = rng * 1664525u + 1013904223u;
        cur[i] = (uint16_t)(rng >> 16);
    }
    n = build_frame_packet(cur, prev, w, h, 0, pkt, raw_bytes, magic);
    if (n != raw_bytes || memcmp(magic, "AMRU", 4) != 0) { fprintf(stderr, "FAIL raw AMRU\n"); return 1; }
    if (apply_packet_test(magic, pkt, n, dec, w, h) != 0 || memcmp(cur, dec, raw_bytes) != 0) {
        fprintf(stderr, "FAIL raw decode mismatch\n"); return 1;
    }
    printf("OK raw AMRU fallback: %u B\n", n);

    free(cur); free(prev); free(dec); free(pkt);
    printf("ARCADIA_MIRROR_SELFTEST_OK\n");
    return 0;
}

int main(void) { return run_selftest(); }
#else

static void write_pid_file(void) {
    FILE *f = fopen(ARCADIA_MIRROR_PID, "w");
    if (f) { fprintf(f, "%ld\n", (long)getpid()); fclose(f); }
}

int main(int argc, char **argv) {
    int port = (argc > 1) ? atoi(argv[1]) : ARCADIA_MIRROR_PORT;
    if (port <= 0 || port > 65535) port = ARCADIA_MIRROR_PORT;
    const char *bind_arg = (argc > 2 && argv[2][0]) ? argv[2] : getenv("ARCADIA_MIRROR_BIND");
    int fps = (argc > 3) ? atoi(argv[3]) : 30;
    if (fps < 1 || fps > 60) fps = 30;
    uint64_t frame_ms = (uint64_t)(1000 / fps);
    if (frame_ms < 16) frame_ms = 16;

    signal(SIGTERM, on_sig);
    signal(SIGINT, on_sig);
    signal(SIGPIPE, SIG_IGN);

    int fbfd = open("/dev/fb0", O_RDONLY);
    if (fbfd < 0) { perror("open /dev/fb0"); return 1; }
    struct fb_fix_screeninfo fi;
    struct fb_var_screeninfo vi;
    if (ioctl(fbfd, FBIOGET_FSCREENINFO, &fi) != 0 || ioctl(fbfd, FBIOGET_VSCREENINFO, &vi) != 0) {
        close(fbfd); return 1;
    }
    uint32_t w = vi.xres, h = vi.yres;
    if (w == 0 || h == 0 || w > MAX_W || h > MAX_H) {
        fprintf(stderr, "arcadia-mirror: unsupported fb size %ux%u\n", w, h);
        close(fbfd); return 1;
    }
    size_t fb_sz = fi.smem_len;
    const uint8_t *fb = (const uint8_t *)mmap(NULL, fb_sz, PROT_READ, MAP_SHARED, fbfd, 0);
    if (fb == MAP_FAILED) { perror("mmap /dev/fb0"); close(fbfd); return 1; }

    int srv = socket(AF_INET, SOCK_STREAM, 0);
    if (srv < 0) { munmap((void *)fb, fb_sz); close(fbfd); return 1; }
    int opt = 1;
    setsockopt(srv, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof opt);
    struct sockaddr_in addr;
    memset(&addr, 0, sizeof addr);
    addr.sin_family = AF_INET;
    addr.sin_port = htons((uint16_t)port);

    char bound_desc[64];
    int bound_ok = 0;
    if (bind_arg && bind_arg[0]) {
        struct in_addr explicit_ip;
        if (inet_pton(AF_INET, bind_arg, &explicit_ip) == 1) {
            addr.sin_addr = explicit_ip;
            snprintf(bound_desc, sizeof bound_desc, "%s:%d", bind_arg, port);
            bound_ok = 1;
        } else if (strlen(bind_arg) < IFNAMSIZ &&
                   setsockopt(srv, SOL_SOCKET, SO_BINDTODEVICE, bind_arg, (socklen_t)(strlen(bind_arg) + 1)) == 0) {
            addr.sin_addr.s_addr = htonl(INADDR_ANY);
            snprintf(bound_desc, sizeof bound_desc, "iface=%s:%d", bind_arg, port);
            bound_ok = 1;
        }
        if (!bound_ok) {
            fprintf(stderr, "arcadia-mirror: failed to bind '%s'\n", bind_arg);
            close(srv); munmap((void *)fb, fb_sz); close(fbfd); return 1;
        }
    } else {
        static const char *const usb_ifaces[] = { "usb0", "rndis0", "ncm0", "ecm0", "usb1", NULL };
        for (int i = 0; usb_ifaces[i]; i++) {
            char sp[64];
            snprintf(sp, sizeof sp, "/sys/class/net/%s", usb_ifaces[i]);
            if (access(sp, F_OK) == 0 &&
                setsockopt(srv, SOL_SOCKET, SO_BINDTODEVICE, usb_ifaces[i], (socklen_t)(strlen(usb_ifaces[i]) + 1)) == 0) {
                addr.sin_addr.s_addr = htonl(INADDR_ANY);
                snprintf(bound_desc, sizeof bound_desc, "iface=%s:%d", usb_ifaces[i], port);
                bound_ok = 1;
                break;
            }
        }
        if (!bound_ok) {
            addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
            snprintf(bound_desc, sizeof bound_desc, "127.0.0.1:%d (no USB iface)", port);
        }
    }

    if (bind(srv, (struct sockaddr *)&addr, sizeof addr) != 0 || listen(srv, 1) != 0) {
        perror("bind/listen");
        close(srv); munmap((void *)fb, fb_sz); close(fbfd); return 1;
    }

    size_t raw_bytes = (size_t)w * (size_t)h * 2u;
    uint16_t *cur = (uint16_t *)malloc(raw_bytes);
    uint16_t *prev = (uint16_t *)malloc(raw_bytes);
    uint8_t *pkt = (uint8_t *)malloc(raw_bytes);
    if (!cur || !prev || !pkt) {
        free(cur); free(prev); free(pkt);
        close(srv); munmap((void *)fb, fb_sz); close(fbfd); return 1;
    }

    write_pid_file();
    fprintf(stderr, "arcadia-mirror: listening on %s (%ux%u %ubpp @ %d fps max)\n",
            bound_desc, w, h, vi.bits_per_pixel, fps);
    fflush(stderr);

    while (!g_stop) {
        struct pollfd pfd = { .fd = srv, .events = POLLIN };
        if (poll(&pfd, 1, 200) <= 0 || !(pfd.revents & POLLIN)) continue;

        int cli = accept(srv, NULL, NULL);
        if (cli < 0) continue;
        int nd = 1, sndbuf = 262144;
        setsockopt(cli, IPPROTO_TCP, TCP_NODELAY, &nd, sizeof nd);
        setsockopt(cli, SOL_SOCKET, SO_SNDBUF, &sndbuf, sizeof sndbuf);
        struct timeval sto = { .tv_sec = 2, .tv_usec = 0 };
        setsockopt(cli, SOL_SOCKET, SO_SNDTIMEO, &sto, sizeof sto);
        fprintf(stderr, "arcadia-mirror: PC connected\n");
        fflush(stderr);

        int force_key = 1;
        while (!g_stop) {
            uint64_t t0 = now_ms();

            /* Check non-blocking client commands ("KEY\n" forces a fresh full keyframe). */
            struct pollfd cp = { .fd = cli, .events = POLLIN };
            if (poll(&cp, 1, 0) > 0) {
                if (cp.revents & (POLLERR | POLLHUP | POLLNVAL)) break;
                if (cp.revents & POLLIN) {
                    char cmd[32];
                    ssize_t cr = recv(cli, cmd, sizeof cmd - 1, MSG_DONTWAIT);
                    if (cr == 0) break;
                    if (cr > 0) {
                        cmd[cr] = '\0';
                        if (strstr(cmd, "KEY")) force_key = 1;
                    }
                }
            }

            /* Re-read yoffset every frame so double-buffered page flips never show stale/black frames. */
            if (ioctl(fbfd, FBIOGET_VSCREENINFO, &vi) != 0) break;
            size_t base_off = (size_t)vi.yoffset * (size_t)fi.line_length;
            if (base_off + (size_t)h * (size_t)fi.line_length > fb_sz) base_off = 0;
            const uint8_t *base = fb + base_off;

            for (uint32_t y = 0; y < h; y++) {
                convert_row_to_565(base + (size_t)y * (size_t)fi.line_length, cur + (size_t)y * w, w, &vi);
            }

            char magic[4];
            uint32_t plen = build_frame_packet(cur, prev, w, h, force_key, pkt, raw_bytes, magic);
            force_key = 0;
            if (plen > 0) {
                if (send_packet(cli, magic, (uint16_t)w, (uint16_t)h, pkt, plen) != 0) break;
            }

            uint64_t dt = now_ms() - t0;
            if (dt < frame_ms) usleep((useconds_t)((frame_ms - dt) * 1000ULL));
        }

        close(cli);
        fprintf(stderr, "arcadia-mirror: PC disconnected\n");
        fflush(stderr);
    }

    unlink(ARCADIA_MIRROR_PID);
    free(cur); free(prev); free(pkt);
    close(srv); munmap((void *)fb, fb_sz); close(fbfd);
    return 0;
}
#endif

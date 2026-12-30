/* arcadia_screen.c - Native 640x480 USB Second Screen Receiver for R36S (HiChip E3100)
 *
 * Receives ARCZ (RLE-compressed RGB565) or ARCD (raw RGB565) frames over the existing
 * USB network link (TCP port 7474) from Project Arcadia Manager and blits directly to /dev/fb0.
 * Zero extra kernel modules, zero PC display drivers, razor-sharp readable text for chats/docs.
 *
 * Wire format (12-byte little-endian header):
 *   bytes 0..3:  "ARCZ" (RLE RGB565) or "ARCD" (raw RGB565)
 *   bytes 4..5:  uint16_t width  (1..1280)
 *   bytes 6..7:  uint16_t height (1..960)
 *   bytes 8..11: uint32_t payload_len
 *
 * ARCZ payload: repeating 4-byte tuples [uint16_t run_count, uint16_t rgb565_le]
 * Exit cleanly on Hold SELECT + START (or SIGTERM / SIGINT).
 */
#define _GNU_SOURCE
#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <glob.h>
#include <linux/fb.h>
#include <linux/input.h>
#include <net/if.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <poll.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <unistd.h>

#define ARCADIA_SCREEN_PORT 7474
#define MAX_PAYLOAD (2 * 1024 * 1024)

static volatile sig_atomic_t g_stop = 0;
static void on_sig(int s) { (void)s; g_stop = 1; }

static int recv_exact(int fd, uint8_t *buf, size_t n) {
    size_t got = 0;
    while (got < n && !g_stop) {
        ssize_t r = recv(fd, buf + got, n - got, 0);
        if (r > 0) { got += (size_t)r; continue; }
        if (r == 0) return -1;
        if (errno == EINTR) continue;
        return -1;
    }
    return (got == n) ? 0 : -1;
}

static int decode_arcz(const uint8_t *in, size_t in_len, uint16_t *out, size_t out_pixels) {
    size_t ip = 0, op = 0;
    while (ip + 4 <= in_len && op < out_pixels) {
        uint16_t cnt = (uint16_t)in[ip] | ((uint16_t)in[ip + 1] << 8);
        uint16_t px  = (uint16_t)in[ip + 2] | ((uint16_t)in[ip + 3] << 8);
        ip += 4;
        if (cnt == 0) continue;
        if (op + cnt > out_pixels) cnt = (uint16_t)(out_pixels - op);
        for (uint16_t i = 0; i < cnt; i++) out[op++] = px;
    }
    return (op > 0) ? 0 : -1;
}

static void blit_rgb565_to_fb(uint8_t *fb, const struct fb_fix_screeninfo *fi,
                              const struct fb_var_screeninfo *vi,
                              const uint16_t *src, int sw, int sh) {
    int dw = (int)vi->xres, dh = (int)vi->yres, bpp = (int)vi->bits_per_pixel;
    uint8_t *base = fb + (size_t)vi->yoffset * (size_t)fi->line_length;
    int cw = sw < dw ? sw : dw;
    int ch = sh < dh ? sh : dh;
    int ox = (dw - cw) / 2;
    int oy = (dh - ch) / 2;
    for (int y = 0; y < ch; y++) {
        const uint16_t *sr = src + (size_t)y * (size_t)sw;
        if (bpp == 16) {
            uint16_t *dr = (uint16_t *)(base + (size_t)(oy + y) * (size_t)fi->line_length) + ox;
            memcpy(dr, sr, (size_t)cw * 2);
        } else if (bpp == 32) {
            uint32_t *dr = (uint32_t *)(base + (size_t)(oy + y) * (size_t)fi->line_length) + ox;
            for (int x = 0; x < cw; x++) {
                uint16_t p = sr[x];
                uint32_t r = ((p >> 11) & 0x1F) << 3;
                uint32_t g = ((p >> 5)  & 0x3F) << 2;
                uint32_t b = (p & 0x1F) << 3;
                dr[x] = (r << 16) | (g << 8) | b;
            }
        }
    }
}

static int open_inputs(int *fds, int max_n) {
    int n = 0; glob_t gl;
    if (glob("/dev/input/event*", 0, NULL, &gl) != 0) return 0;
    for (size_t i = 0; i < gl.gl_pathc && n < max_n; i++) {
        int fd = open(gl.gl_pathv[i], O_RDONLY | O_NONBLOCK | O_CLOEXEC);
        if (fd >= 0) fds[n++] = fd;
    }
    globfree(&gl);
    return n;
}

static void poll_buttons_and_deck(int *fds, int n, int cli_fd, int *sel, int *st, int *b_pressed) {
    struct input_event ev;
    for (int i = 0; i < n; i++) {
        while (read(fds[i], &ev, sizeof ev) == (ssize_t)sizeof ev) {
            if (ev.type == EV_KEY && ev.value != 2) {
                if (ev.code == KEY_ESC)   *sel = (ev.value != 0);
                if (ev.code == KEY_ENTER) *st  = (ev.value != 0);
                if (ev.code == KEY_LEFTALT && ev.value == 1 && cli_fd < 0) *b_pressed = 1;
                /* While mirroring (cli_fd >= 0), send button presses back over TCP as live Stream Deck triggers! */
                if (cli_fd >= 0 && ev.value == 1) {
                    int tile = -1;
                    switch (ev.code) {
                        case KEY_LEFTCTRL:  tile = 0; break; /* A -> Tile 1 */
                        case KEY_LEFTALT:   tile = 1; break; /* B -> Tile 2 */
                        case KEY_SPACE:     tile = 2; break; /* X -> Tile 3 */
                        case KEY_LEFTSHIFT: tile = 3; break; /* Y -> Tile 4 */
                        case KEY_TAB:       tile = 4; break; /* L1 -> Tile 5 */
                        case KEY_BACKSPACE: tile = 5; break; /* R1 -> Tile 6 */
                        case KEY_PAGEUP:    tile = 6; break; /* L2 -> Tile 7 */
                        case KEY_PAGEDOWN:  tile = 7; break; /* R2 -> Tile 8 */
                        case KEY_UP:        tile = 8; break; /* UP -> Tile 9 */
                        case KEY_DOWN:      tile = 9; break; /* DOWN -> Tile 10 */
                        case KEY_LEFT:      tile = 10; break; /* LEFT -> Tile 11 */
                        case KEY_RIGHT:     tile = 11; break; /* RIGHT -> Tile 12 */
                    }
                    if (tile >= 0) {
                        char msg[16];
                        int ml = snprintf(msg, sizeof msg, "DECK %d\n", tile);
                        if (send(cli_fd, msg, (size_t)ml, MSG_NOSIGNAL) < 0) {}
                    }
                }
            }
        }
    }
}

int main(int argc, char **argv) {
    int port = (argc > 1) ? atoi(argv[1]) : ARCADIA_SCREEN_PORT;
    if (port <= 0 || port > 65535) port = ARCADIA_SCREEN_PORT;
    signal(SIGTERM, on_sig);
    signal(SIGINT, on_sig);
    signal(SIGPIPE, SIG_IGN);

    int fbfd = open("/dev/fb0", O_RDWR);
    if (fbfd < 0) { perror("open /dev/fb0"); return 1; }
    struct fb_fix_screeninfo fi;
    struct fb_var_screeninfo vi;
    if (ioctl(fbfd, FBIOGET_FSCREENINFO, &fi) != 0 || ioctl(fbfd, FBIOGET_VSCREENINFO, &vi) != 0) {
        close(fbfd); return 1;
    }
    size_t fb_sz = fi.smem_len;
    uint8_t *fb = (uint8_t *)mmap(NULL, fb_sz, PROT_READ | PROT_WRITE, MAP_SHARED, fbfd, 0);
    if (fb == MAP_FAILED) { close(fbfd); return 1; }

    int srv = socket(AF_INET, SOCK_STREAM, 0);
    if (srv < 0) { munmap(fb, fb_sz); close(fbfd); return 1; }
    int opt = 1;
    setsockopt(srv, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof opt);
    struct sockaddr_in addr;
    memset(&addr, 0, sizeof addr);
    addr.sin_family = AF_INET;
    addr.sin_port = htons((uint16_t)port);

    /* Never expose TCP :7474 on Wi-Fi/LAN (INADDR_ANY).
     * Bind to explicit IP/interface (argv[2] or ARCADIA_SCREEN_BIND), otherwise
     * auto-bind to the wired USB gadget interface (usb0/rndis0/ncm0/ecm0/usb1),
     * falling back strictly to loopback (127.0.0.1). */
    const char *bind_arg = (argc > 2 && argv[2][0]) ? argv[2] : getenv("ARCADIA_SCREEN_BIND");
    char bound_desc[64];
    int bound_ok = 0;

    if (bind_arg && bind_arg[0]) {
        struct in_addr explicit_ip;
        if (inet_pton(AF_INET, bind_arg, &explicit_ip) == 1) {
            addr.sin_addr = explicit_ip;
            snprintf(bound_desc, sizeof bound_desc, "%s:%d", bind_arg, port);
            bound_ok = 1;
        } else if (strlen(bind_arg) < IFNAMSIZ) {
            if (setsockopt(srv, SOL_SOCKET, SO_BINDTODEVICE, bind_arg, (socklen_t)(strlen(bind_arg) + 1)) == 0) {
                addr.sin_addr.s_addr = htonl(INADDR_ANY);
                snprintf(bound_desc, sizeof bound_desc, "iface=%s:%d", bind_arg, port);
                bound_ok = 1;
            } else {
                perror("SO_BINDTODEVICE");
            }
        }
        if (!bound_ok) {
            fprintf(stderr, "arcadia-screen: failed to bind requested target '%s'\n", bind_arg);
            close(srv); munmap(fb, fb_sz); close(fbfd);
            return 1;
        }
    } else {
        static const char *const usb_ifaces[] = { "usb0", "rndis0", "ncm0", "ecm0", "usb1", NULL };
        for (int i = 0; usb_ifaces[i]; i++) {
            char sys_path[64];
            snprintf(sys_path, sizeof sys_path, "/sys/class/net/%s", usb_ifaces[i]);
            if (access(sys_path, F_OK) == 0 &&
                setsockopt(srv, SOL_SOCKET, SO_BINDTODEVICE, usb_ifaces[i], (socklen_t)(strlen(usb_ifaces[i]) + 1)) == 0) {
                addr.sin_addr.s_addr = htonl(INADDR_ANY);
                snprintf(bound_desc, sizeof bound_desc, "iface=%s:%d", usb_ifaces[i], port);
                bound_ok = 1;
                break;
            }
        }
        if (!bound_ok) {
            addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
            snprintf(bound_desc, sizeof bound_desc, "127.0.0.1:%d (no USB iface found)", port);
        }
    }

    if (bind(srv, (struct sockaddr *)&addr, sizeof addr) != 0 || listen(srv, 2) != 0) {
        perror("bind/listen");
        close(srv); munmap(fb, fb_sz); close(fbfd);
        return 1;
    }

    int ev_fds[8];
    int ev_n = open_inputs(ev_fds, 8);
    int sel = 0, st = 0, b_pressed = 0;

    uint8_t *pay = (uint8_t *)malloc(MAX_PAYLOAD);
    uint16_t *rgb = (uint16_t *)malloc(1280 * 960 * 2);
    if (!pay || !rgb) {
        free(pay); free(rgb);
        close(srv); munmap(fb, fb_sz); close(fbfd);
        return 1;
    }

    fprintf(stderr, "arcadia-screen: listening on %s (%ux%u %ubpp)\n",
            bound_desc, vi.xres, vi.yres, vi.bits_per_pixel);
    fflush(stderr);

    while (!g_stop) {
        poll_buttons_and_deck(ev_fds, ev_n, -1, &sel, &st, &b_pressed);
        if ((sel && st) || b_pressed) break;

        struct pollfd pfd = { .fd = srv, .events = POLLIN };
        if (poll(&pfd, 1, 80) <= 0 || !(pfd.revents & POLLIN)) continue;

        int cli = accept(srv, NULL, NULL);
        if (cli < 0) continue;
        int nd = 1;
        setsockopt(cli, IPPROTO_TCP, TCP_NODELAY, &nd, sizeof nd);
        struct timeval rto = { .tv_sec = 3, .tv_usec = 0 };
        setsockopt(cli, SOL_SOCKET, SO_RCVTIMEO, &rto, sizeof rto);
        fprintf(stderr, "arcadia-screen: PC connected\n");
        fflush(stderr);

        uint8_t hdr[12];
        while (!g_stop) {
            poll_buttons_and_deck(ev_fds, ev_n, cli, &sel, &st, &b_pressed);
            if (sel && st) { g_stop = 1; break; }
            b_pressed = 0;

            struct pollfd cp = { .fd = cli, .events = POLLIN };
            int pr = poll(&cp, 1, 50);
            if (pr == 0) continue;
            if (pr < 0 || !(cp.revents & POLLIN)) break;

            if (recv_exact(cli, hdr, 12) != 0) break;
            int is_rle = !memcmp(hdr, "ARCZ", 4);
            int is_raw = !memcmp(hdr, "ARCD", 4);
            if (!is_rle && !is_raw) break;
            uint16_t w = (uint16_t)hdr[4] | ((uint16_t)hdr[5] << 8);
            uint16_t h = (uint16_t)hdr[6] | ((uint16_t)hdr[7] << 8);
            uint32_t len = (uint32_t)hdr[8] | ((uint32_t)hdr[9] << 8) | ((uint32_t)hdr[10] << 16) | ((uint32_t)hdr[11] << 24);
            if (w == 0 || h == 0 || w > 1280 || h > 960 || len == 0 || len > MAX_PAYLOAD) break;
            if (recv_exact(cli, pay, len) != 0) break;

            if (is_rle) {
                if (decode_arcz(pay, len, rgb, (size_t)w * (size_t)h) == 0)
                    blit_rgb565_to_fb(fb, &fi, &vi, rgb, w, h);
            } else {
                if (len == (uint32_t)w * (uint32_t)h * 2u)
                    blit_rgb565_to_fb(fb, &fi, &vi, (const uint16_t *)pay, w, h);
            }
        }
        close(cli);
        fprintf(stderr, "arcadia-screen: PC disconnected\n");
        fflush(stderr);
    }

    for (int i = 0; i < ev_n; i++) close(ev_fds[i]);
    free(pay); free(rgb);
    close(srv); munmap(fb, fb_sz); close(fbfd);
    return 0;
}

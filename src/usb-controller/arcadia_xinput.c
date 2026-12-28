/* arcadia_xinput.c - Native Xbox 360 Wired Controller (XInput 045E:028E) over Linux FunctionFS.
 *
 * Binds Windows 10/11 built-in xusb22.sys driver with ZERO PC software or third-party drivers!
 * Fixes Rocket League & all modern PC games showing keyboard-only prompts.
 *
 * Physical R36S V2.7 clone notes:
 *   - Clone PCB shares traces between Left Stick <-> D-Pad and Right Stick <-> ABXY (no EV_ABS).
 *   - Inner-left trigger (L2) emits KEY_PAGEUP; inner-right trigger (R2) emits KEY_PAGEDOWN.
 *   - Default mode routes D-Pad/L-Stick to XInput Left Stick (LX/LY) for steering/movement.
 *   - Press FN + SELECT to cycle: STICK (default) -> DPAD -> BOTH.
 */
#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <glob.h>
#include <linux/input.h>
#include <linux/usb/ch9.h>
#include <linux/usb/functionfs.h>
#include <poll.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

static uint64_t now_mono_ms(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000ULL + (uint64_t)(ts.tv_nsec / 1000000L);
}

static volatile sig_atomic_t g_stop = 0;
static void on_sig(int s) { (void)s; g_stop = 1; }

struct __attribute__((packed)) xinput_vendor_desc {
    uint8_t bLength;
    uint8_t bDescriptorType;
    uint8_t data[15];
};

struct __attribute__((packed)) ffs_xinput_descs {
    struct usb_functionfs_descs_head_v2 header;
    uint32_t fs_count;
    uint32_t hs_count;
    struct usb_interface_descriptor fs_intf;
    struct xinput_vendor_desc       fs_vnd;
    struct usb_endpoint_descriptor_no_audio fs_ep_in;
    struct usb_endpoint_descriptor_no_audio fs_ep_out;
    struct usb_interface_descriptor hs_intf;
    struct xinput_vendor_desc       hs_vnd;
    struct usb_endpoint_descriptor_no_audio hs_ep_in;
    struct usb_endpoint_descriptor_no_audio hs_ep_out;
};

static const struct {
    struct usb_functionfs_strings_head header;
    uint16_t code;
    const char str1[21];
} __attribute__((packed)) FFS_STRINGS = {
    .header = {
        .magic = FUNCTIONFS_STRINGS_MAGIC,
        .length = sizeof(FFS_STRINGS),
        .str_count = 1,
        .lang_count = 1,
    },
    .code = 0x0409,
    .str1 = "Xbox 360 Controller",
};

static int write_descriptors(int ep0) {
    struct ffs_xinput_descs d;
    memset(&d, 0, sizeof d);
    d.header.magic = FUNCTIONFS_DESCRIPTORS_MAGIC_V2;
    d.header.length = sizeof(d);
    d.header.flags = FUNCTIONFS_HAS_FS_DESC | FUNCTIONFS_HAS_HS_DESC;
    d.fs_count = 4;
    d.hs_count = 4;

    struct usb_interface_descriptor intf = {
        .bLength = sizeof intf,
        .bDescriptorType = USB_DT_INTERFACE,
        .bInterfaceNumber = 0,
        .bAlternateSetting = 0,
        .bNumEndpoints = 2,
        .bInterfaceClass = 0xFF,    /* Vendor Specific */
        .bInterfaceSubClass = 0x5D, /* Xbox 360 */
        .bInterfaceProtocol = 0x01, /* Gamepad */
        .iInterface = 1,
    };
    /* Official wired Xbox 360 Interface 0 vendor descriptor (17 bytes, type 0x21) */
    struct xinput_vendor_desc vnd = {
        .bLength = 0x11,
        .bDescriptorType = 0x21,
        .data = { 0x10, 0x01, 0x01, 0x25, 0x81, 0x14, 0x03, 0x03, 0x03, 0x04, 0x13, 0x02, 0x08, 0x03, 0x03 },
    };
    struct usb_endpoint_descriptor_no_audio ep_in = {
        .bLength = sizeof ep_in,
        .bDescriptorType = USB_DT_ENDPOINT,
        .bEndpointAddress = 1 | USB_DIR_IN,
        .bmAttributes = USB_ENDPOINT_XFER_INT,
        .wMaxPacketSize = 32,
        .bInterval = 4,
    };
    struct usb_endpoint_descriptor_no_audio ep_out = {
        .bLength = sizeof ep_out,
        .bDescriptorType = USB_DT_ENDPOINT,
        .bEndpointAddress = 2 | USB_DIR_OUT,
        .bmAttributes = USB_ENDPOINT_XFER_INT,
        .wMaxPacketSize = 32,
        .bInterval = 8,
    };

    d.fs_intf = intf; d.fs_vnd = vnd; d.fs_ep_in = ep_in; d.fs_ep_out = ep_out;
    d.hs_intf = intf; d.hs_vnd = vnd; d.hs_ep_in = ep_in; d.hs_ep_out = ep_out;
    d.hs_ep_in.bInterval = 6;
    d.hs_ep_out.bInterval = 7;

    if (write(ep0, &d, sizeof d) < 0) return -1;
    if (write(ep0, &FFS_STRINGS, sizeof FFS_STRINGS) < 0) return -1;
    return 0;
}

typedef struct {
    int fd;
    int ax_min, ax_max, ay_min, ay_max;
    int rx_min, rx_max, ry_min, ry_max;
    int z_min, z_max, rz_min, rz_max;
} EvDev;

static void init_abs_range(int fd, int code, int *mn, int *mx, int def_min, int def_max) {
    struct input_absinfo ai;
    if (ioctl(fd, EVIOCGABS(code), &ai) == 0 && ai.maximum > ai.minimum) {
        *mn = ai.minimum; *mx = ai.maximum;
    } else {
        *mn = def_min; *mx = def_max;
    }
}

static int open_inputs(EvDev *evs, int max_n) {
    int n = 0; glob_t gl;
    if (glob("/dev/input/event*", 0, NULL, &gl) != 0) return 0;
    for (size_t i = 0; i < gl.gl_pathc && n < max_n; i++) {
        int fd = open(gl.gl_pathv[i], O_RDONLY | O_NONBLOCK);
        if (fd < 0) continue;
        evs[n].fd = fd;
        init_abs_range(fd, ABS_X,  &evs[n].ax_min, &evs[n].ax_max, 0, 255);
        init_abs_range(fd, ABS_Y,  &evs[n].ay_min, &evs[n].ay_max, 0, 255);
        init_abs_range(fd, ABS_RX, &evs[n].rx_min, &evs[n].rx_max, 0, 255);
        init_abs_range(fd, ABS_RY, &evs[n].ry_min, &evs[n].ry_max, 0, 255);
        init_abs_range(fd, ABS_Z,  &evs[n].z_min,  &evs[n].z_max,  0, 255);
        init_abs_range(fd, ABS_RZ, &evs[n].rz_min, &evs[n].rz_max, 0, 255);
        n++;
    }
    globfree(&gl);
    return n;
}

static int16_t norm_axis16(int val, int mn, int mx, int invert_y) {
    if (mx <= mn) return 0;
    double mid = (mn + mx) * 0.5, half = (mx - mn) * 0.5;
    double n = (val - mid) / half;
    if (n > -0.10 && n < 0.10) return 0;
    if (n > 1.0) n = 1.0;
    if (n < -1.0) n = -1.0;
    if (invert_y) n = -n;
    return (int16_t)(n * 32767.0);
}

static uint8_t norm_trig8(int val, int mn, int mx) {
    if (mx <= mn) return 0;
    double n = (double)(val - mn) / (double)(mx - mn);
    if (n < 0.04) return 0;
    if (n > 1.0) n = 1.0;
    return (uint8_t)(n * 255.0);
}

static void put_le16(uint8_t *dst, int16_t v) {
    uint16_t u = (uint16_t)v;
    dst[0] = (uint8_t)(u & 0xFF);
    dst[1] = (uint8_t)((u >> 8) & 0xFF);
}

static void handle_setup(int ep0, const struct usb_ctrlrequest *req) {
    uint8_t rt = req->bRequestType;
    uint16_t wlen = req->wLength;
    /* Answer Windows xusb22.sys & MS OS Descriptor vendor polls cleanly so enumeration never stalls */
    if ((rt & USB_TYPE_MASK) == USB_TYPE_VENDOR && (rt & USB_DIR_IN)) {
        if (req->bRequest == 0x01 && req->wValue == 0x0000 && req->wIndex == 0x0004) {
            /* MS OS 1.0 Extended Compat ID Descriptor -> binds Windows built-in xusb22.sys (XUSB10) */
            static const uint8_t ms_compat[40] = {
                0x28, 0x00, 0x00, 0x00, /* dwLength = 40 */
                0x00, 0x01,             /* bcdVersion = 1.00 */
                0x04, 0x00,             /* wIndex = Extended Compat ID */
                0x01,                   /* bCount = 1 function */
                0, 0, 0, 0, 0, 0, 0,    /* reserved */
                0x00,                   /* bFirstInterfaceNumber = 0 */
                0x01,                   /* reserved = 1 */
                'X', 'U', 'S', 'B', '1', '0', 0, 0, /* compatibleID = XUSB10 */
                0, 0, 0, 0, 0, 0, 0, 0, /* subCompatibleID */
                0, 0, 0, 0, 0, 0        /* reserved */
            };
            size_t n = sizeof ms_compat; if (wlen < n) n = wlen;
            if (write(ep0, ms_compat, n) < 0) {}
            return;
        }
        if (req->bRequest == 0x01 && req->wValue == 0x0100) {
            uint8_t caps[20] = { 0x00, 0x14, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00 };
            size_t n = sizeof caps; if (wlen < n) n = wlen;
            if (write(ep0, caps, n) < 0) {}
            return;
        }
        /* Return empty/zero buffer safely for other vendor IN queries */
        uint8_t z[64]; memset(z, 0, sizeof z);
        size_t n = wlen < sizeof z ? wlen : sizeof z;
        if (write(ep0, z, n) < 0) {}
        return;
    }
    if ((rt & USB_TYPE_MASK) == USB_TYPE_VENDOR && !(rt & USB_DIR_IN)) {
        if (wlen > 0) {
            uint8_t sink[64];
            size_t left = wlen;
            while (left > 0) {
                size_t chunk = left > sizeof sink ? sizeof sink : left;
                ssize_t r = read(ep0, sink, chunk);
                if (r <= 0) break;
                left -= (size_t)r;
            }
        } else {
            if (read(ep0, NULL, 0) < 0) {}
        }
        return;
    }
    if (rt & USB_DIR_IN) {
        if (wlen == 0) { if (write(ep0, NULL, 0) < 0) {} }
        else { uint8_t z[64]; memset(z, 0, sizeof z); size_t n = wlen < sizeof z ? wlen : sizeof z; if (write(ep0, z, n) < 0) {} }
    } else {
        if (wlen == 0) { if (read(ep0, NULL, 0) < 0) {} }
        else { uint8_t sink[64]; size_t n = wlen < sizeof sink ? wlen : sizeof sink; if (read(ep0, sink, n) < 0) {} }
    }
}

int main(int argc, char **argv) {
    const char *ffs_dir = argc > 1 ? argv[1] : "/dev/ffs-xinput";
    const char *cmd_fifo = "/run/arcadia-pad/cmd";
    signal(SIGTERM, on_sig); signal(SIGINT, on_sig); signal(SIGPIPE, SIG_IGN);

    mkdir("/run/arcadia-pad", 0700);
    unlink(cmd_fifo);
    mkfifo(cmd_fifo, 0600);
    int cmd_fd = open(cmd_fifo, O_RDWR | O_NONBLOCK | O_CLOEXEC);

    char ep0_path[128], ep1_path[128], ep2_path[128];
    snprintf(ep0_path, sizeof ep0_path, "%s/ep0", ffs_dir);
    snprintf(ep1_path, sizeof ep1_path, "%s/ep1", ffs_dir);
    snprintf(ep2_path, sizeof ep2_path, "%s/ep2", ffs_dir);

    int ep0 = open(ep0_path, O_RDWR | O_CLOEXEC);
    if (ep0 < 0 || write_descriptors(ep0) < 0) { if (ep0 >= 0) close(ep0); return 1; }

    int ep1 = -1, ep2 = -1;
    for (int i = 0; i < 40 && !g_stop; i++) {
        if (ep1 < 0) ep1 = open(ep1_path, O_WRONLY | O_NONBLOCK | O_CLOEXEC);
        if (ep2 < 0) ep2 = open(ep2_path, O_RDONLY | O_NONBLOCK | O_CLOEXEC);
        if (ep1 >= 0 && ep2 >= 0) break;
        usleep(50000);
    }
    if (ep1 < 0 || ep2 < 0) { if (ep1 >= 0) close(ep1); if (ep2 >= 0) close(ep2); close(ep0); return 1; }

    fprintf(stderr, "arcadia-xinput: ready (Xbox 360 Wired XInput 045E:028E)\n");
    fflush(stderr);

    EvDev evs[16];
    int evn = open_inputs(evs, 16);

    int up = 0, dn = 0, lt = 0, rt = 0;
    int phys[11]; /* 0:A 1:B 2:X 3:Y 4:LB 5:RB 6:LT 7:RT 8:Back 9:Start 10:Guide */
    int out_map[11];
    memset(phys, 0, sizeof phys);
    for (int i = 0; i < 11; i++) out_map[i] = i;
    int b_l3 = 0, b_r3 = 0;
    int combo_fired = 0, dpad_mode = 0; /* 0=Left Stick (default), 1=D-Pad, 2=Both */
    int layout_mode = 0;                 /* 0=Xbox (position), 1=Nintendo (label A<->B, X<->Y), 2=PlayStation */
    int turbo_hz = 0;                    /* 0=Off, 5, 10, 15, 20 */
    unsigned int turbo_mask = 0;         /* bitmask of button indices 0..7 with turbo */
    int menu_paused = 0;                 /* 1 while on-console Hold-FN menu is open */
    int has_abs_xy = 0, has_abs_trig = 0;
    int16_t lx = 0, ly = 0, rx = 0, ry = 0;
    uint8_t trig_l = 0, trig_r = 0;
    uint8_t rep[20], last_rep[20];
    memset(rep, 0, sizeof rep);
    memset(last_rep, 0xFF, sizeof last_rep);
    int enabled = 0;
    char cbuf[256]; int clen = 0;

    while (!g_stop) {
        struct pollfd pfds[2] = {
            { .fd = ep0, .events = POLLIN },
            { .fd = ep2, .events = POLLIN },
        };
        if (poll(pfds, 2, 4) > 0) {
            if (pfds[0].revents & POLLIN) {
                struct usb_functionfs_event ev;
                if (read(ep0, &ev, sizeof ev) == (ssize_t)sizeof ev) {
                    if (ev.type == FUNCTIONFS_ENABLE) { enabled = 1; fprintf(stderr, "arcadia-xinput: USB ENABLED\n"); fflush(stderr); }
                    else if (ev.type == FUNCTIONFS_DISABLE || ev.type == FUNCTIONFS_UNBIND) { enabled = 0; fprintf(stderr, "arcadia-xinput: USB disabled\n"); fflush(stderr); }
                    else if (ev.type == FUNCTIONFS_SETUP) handle_setup(ep0, &ev.u.setup);
                }
            }
            if (pfds[1].revents & POLLIN) {
                uint8_t out_pkt[32];
                while (read(ep2, out_pkt, sizeof out_pkt) > 0) {}
            }
        }

        if (cmd_fd >= 0) {
            ssize_t nr = read(cmd_fd, cbuf + clen, sizeof(cbuf) - 1 - (size_t)clen);
            if (nr > 0) {
                clen += (int)nr; cbuf[clen] = '\0';
                char *line = cbuf, *nl;
                while ((nl = strchr(line, '\n')) != NULL) {
                    *nl = '\0';
                    size_t ll = strlen(line);
                    while (ll > 0 && line[ll - 1] == '\r') line[--ll] = '\0';
                    if (!strcmp(line, "DPADMODE STICK")) { dpad_mode = 0; last_rep[0] = 0xFF; }
                    else if (!strcmp(line, "DPADMODE HAT") || !strcmp(line, "DPADMODE DPAD")) { dpad_mode = 1; last_rep[0] = 0xFF; }
                    else if (!strcmp(line, "DPADMODE BOTH")) { dpad_mode = 2; last_rep[0] = 0xFF; }
                    else if (!strcmp(line, "LAYOUT XBOX")) { layout_mode = 0; last_rep[0] = 0xFF; }
                    else if (!strcmp(line, "LAYOUT NINTENDO")) { layout_mode = 1; last_rep[0] = 0xFF; }
                    else if (!strcmp(line, "LAYOUT PS")) { layout_mode = 2; last_rep[0] = 0xFF; }
                    else if (!strcmp(line, "PAUSE 1")) { menu_paused = 1; last_rep[0] = 0xFF; }
                    else if (!strcmp(line, "PAUSE 0")) { menu_paused = 0; last_rep[0] = 0xFF; }
                    else if (!strcmp(line, "RESETMAP")) { for (int m = 0; m < 11; m++) out_map[m] = m; last_rep[0] = 0xFF; }
                    else if (!strncmp(line, "REMAP ", 6)) {
                        int s = -1, d = -1;
                        if (sscanf(line + 6, "%d %d", &s, &d) == 2 && s >= 0 && s < 11 && d >= 0 && d < 11) {
                            out_map[s] = d;
                            last_rep[0] = 0xFF;
                        }
                    } else if (!strncmp(line, "TURBO ", 6)) {
                        int hz = 0; unsigned int mk = 0;
                        if (sscanf(line + 6, "%d %x", &hz, &mk) == 2) {
                            if (hz != 0 && hz != 5 && hz != 10 && hz != 15 && hz != 20) hz = 0;
                            turbo_hz = hz;
                            turbo_mask = mk & 0x0FFFu;
                            last_rep[0] = 0xFF;
                        }
                    }
                    line = nl + 1;
                }
                clen = (int)strlen(line);
                if (clen > 0 && line != cbuf) memmove(cbuf, line, (size_t)clen + 1);
            }
        }

        struct input_event ie;
        for (int i = 0; i < evn; i++) {
            while (read(evs[i].fd, &ie, sizeof ie) == (ssize_t)sizeof ie) {
                if (ie.type == EV_KEY && ie.value != 2) {
                    int v = (ie.value != 0);
                    switch (ie.code) {
                        case KEY_UP:        up = v; break;
                        case KEY_DOWN:      dn = v; break;
                        case KEY_LEFT:      lt = v; break;
                        case KEY_RIGHT:     rt = v; break;
                        /* R36S V2.7 clone keycodes verified on real hardware:
                         *   KEY_PAGEUP = physical L2 (inner left)  -> XInput LT
                         *   KEY_PAGEDOWN = physical R2 (inner right) -> XInput RT */
                        case KEY_LEFTCTRL:  case BTN_SOUTH:  phys[0] = v; break; /* A */
                        case KEY_LEFTALT:   case BTN_EAST:   phys[1] = v; break; /* B */
                        case KEY_SPACE:     case BTN_WEST:   phys[2] = v; break; /* X */
                        case KEY_LEFTSHIFT: case BTN_NORTH:  phys[3] = v; break; /* Y */
                        case KEY_TAB:       case BTN_TL:     phys[4] = v; break; /* LB */
                        case KEY_BACKSPACE: case BTN_TR:     phys[5] = v; break; /* RB */
                        case KEY_PAGEUP:    case BTN_TL2:    phys[6] = v; break; /* L2 / LT (inner left) */
                        case KEY_PAGEDOWN:  case BTN_TR2:    phys[7] = v; break; /* R2 / RT (inner right) */
                        case KEY_ESC:       case BTN_SELECT: phys[8] = v; break; /* Back / Select */
                        case KEY_ENTER:     case BTN_START:  phys[9] = v; break; /* Start */
                        case KEY_MENU:      case KEY_HOME:   case BTN_MODE: phys[10] = v; break; /* Guide / FN */
                        case BTN_THUMBL:                     b_l3 = v; break;
                        case BTN_THUMBR:                     b_r3 = v; break;
                    }
                    if (!phys[10] || !phys[8]) combo_fired = 0;
                    if (phys[10] && phys[8] && !combo_fired && !menu_paused) {
                        dpad_mode = (dpad_mode + 1) % 3;
                        combo_fired = 1;
                        fprintf(stderr, "arcadia-xinput: dpad_mode=%d\n", dpad_mode);
                        fflush(stderr);
                    }
                } else if (ie.type == EV_ABS) {
                    if (ie.code == ABS_X)  { has_abs_xy = 1; lx = norm_axis16(ie.value, evs[i].ax_min, evs[i].ax_max, 0); }
                    if (ie.code == ABS_Y)  { has_abs_xy = 1; ly = norm_axis16(ie.value, evs[i].ay_min, evs[i].ay_max, 1); }
                    if (ie.code == ABS_RX) rx = norm_axis16(ie.value, evs[i].rx_min, evs[i].rx_max, 0);
                    if (ie.code == ABS_RY) ry = norm_axis16(ie.value, evs[i].ry_min, evs[i].ry_max, 1);
                    if (ie.code == ABS_Z)  { has_abs_trig = 1; trig_l = norm_trig8(ie.value, evs[i].z_min, evs[i].z_max); }
                    if (ie.code == ABS_RZ) { has_abs_trig = 1; trig_r = norm_trig8(ie.value, evs[i].rz_min, evs[i].rz_max); }
                }
            }
        }

        memset(rep, 0, sizeof rep);
        rep[0] = 0x00;
        rep[1] = 0x14;
        if (!menu_paused) {
            uint8_t b0 = 0, b1 = 0;
            int out_btn[11];
            memset(out_btn, 0, sizeof out_btn);
            int turbo_phase = 1;
            if (turbo_hz > 0) {
                uint64_t half_ms = (uint64_t)(500 / turbo_hz);
                if (half_ms < 10) half_ms = 10;
                turbo_phase = ((now_mono_ms() / half_ms) & 1ULL) == 0;
            }
            for (int i = 0; i < 11; i++) {
                if (!phys[i]) continue;
                int dst = out_map[i];
                /* Nintendo label mode swaps A<->B (0<->1) and X<->Y (2<->3) to match printed R36S shell */
                if (layout_mode == 1) {
                    if (dst == 0) dst = 1;
                    else if (dst == 1) dst = 0;
                    else if (dst == 2) dst = 3;
                    else if (dst == 3) dst = 2;
                }
                if (turbo_hz > 0 && (turbo_mask & (1u << i)) && !turbo_phase) continue;
                out_btn[dst] = 1;
            }

            int16_t olx = lx, oly = ly;
            if (has_abs_xy || dpad_mode == 1 || dpad_mode == 2) {
                if (up) b0 |= 0x01;
                if (dn) b0 |= 0x02;
                if (lt) b0 |= 0x04;
                if (rt) b0 |= 0x08;
            }
            if (!has_abs_xy && (dpad_mode == 0 || dpad_mode == 2)) {
                olx = (int16_t)((rt - lt) * 32767);
                oly = (int16_t)((up - dn) * 32767); /* XInput +Y is UP! */
            }
            if (out_btn[9])  b0 |= 0x10; /* Start */
            if (out_btn[8])  b0 |= 0x20; /* Back */
            if (b_l3)        b0 |= 0x40;
            if (b_r3)        b0 |= 0x80;

            if (out_btn[4])  b1 |= 0x01; /* LB */
            if (out_btn[5])  b1 |= 0x02; /* RB */
            if (out_btn[10]) b1 |= 0x04; /* Guide */
            if (out_btn[0])  b1 |= 0x10; /* A */
            if (out_btn[1])  b1 |= 0x20; /* B */
            if (out_btn[2])  b1 |= 0x40; /* X */
            if (out_btn[3])  b1 |= 0x80; /* Y */

            rep[2] = b0;
            rep[3] = b1;
            rep[4] = (turbo_hz > 0 && (turbo_mask & (1u << 6))) ? (out_btn[6] ? 255 : 0) : (has_abs_trig ? trig_l : (out_btn[6] ? 255 : 0));
            rep[5] = (turbo_hz > 0 && (turbo_mask & (1u << 7))) ? (out_btn[7] ? 255 : 0) : (has_abs_trig ? trig_r : (out_btn[7] ? 255 : 0));
            put_le16(rep + 6,  olx);
            put_le16(rep + 8,  oly);
            put_le16(rep + 10, rx);
            put_le16(rep + 12, ry);
        }

        if (enabled && memcmp(rep, last_rep, sizeof rep) != 0) {
            if (write(ep1, rep, sizeof rep) == (ssize_t)sizeof rep)
                memcpy(last_rep, rep, sizeof rep);
        }
    }

    for (int i = 0; i < evn; i++) close(evs[i].fd);
    if (cmd_fd >= 0) close(cmd_fd);
    unlink(cmd_fifo);
    close(ep2); close(ep1); close(ep0);
    return 0;
}

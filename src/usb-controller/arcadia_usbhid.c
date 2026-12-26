/* arcadia_usbhid.c - Native plug-and-play USB HID Gamepad over Linux FunctionFS (ffs.hid)
 * Runs on HiChip E3100 (CONFIG_USB_CONFIGFS_F_FS=y) with zero kernel rebuild.
 *
 * Exposes standard USB HID Game Controller (no Windows/Linux/Steam driver required):
 *   - 16 buttons (A, B, X, Y, L1, R1, L2, R2, SELECT, START, FN, L3, R3, ...)
 *   - 8-way D-Pad Hat Switch (0..7, 8 = neutral)
 *   - 4 signed 8-bit analog axes (LX, LY, RX, RY: -127..127)
 *
 * Usage: arcadia-usbhid [/dev/ffs-hid]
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
#include <time.h>
#include <unistd.h>

static volatile sig_atomic_t g_stop = 0;
static void on_sig(int s) { (void)s; g_stop = 1; }

/* Standard USB HID Gamepad Report Descriptor (7-byte IN report):
 *   Byte 0..1: 16 buttons
 *   Byte 2:    Hat switch (0..7, 8 = null/center)
 *   Byte 3..6: X, Y, Z (RX), Rz (RY) signed -127..127
 */
static const uint8_t HID_REPORT_DESC[] = {
    0x05, 0x01,       /* Usage Page (Generic Desktop) */
    0x09, 0x05,       /* Usage (Game Pad) */
    0xA1, 0x01,       /* Collection (Application) */
      /* 16 Buttons */
      0x05, 0x09,     /*   Usage Page (Button) */
      0x19, 0x01,     /*   Usage Minimum (Button 1) */
      0x29, 0x10,     /*   Usage Maximum (Button 16) */
      0x15, 0x00,     /*   Logical Minimum (0) */
      0x25, 0x01,     /*   Logical Maximum (1) */
      0x75, 0x01,     /*   Report Size (1) */
      0x95, 0x10,     /*   Report Count (16) */
      0x81, 0x02,     /*   Input (Data, Variable, Absolute) */
      /* 8-way Hat Switch (4 bits + 4 bits padding) */
      0x05, 0x01,     /*   Usage Page (Generic Desktop) */
      0x09, 0x39,     /*   Usage (Hat switch) */
      0x15, 0x00,     /*   Logical Minimum (0) */
      0x25, 0x07,     /*   Logical Maximum (7) */
      0x35, 0x00,     /*   Physical Minimum (0) */
      0x46, 0x3B, 0x01, /* Physical Maximum (315) */
      0x65, 0x14,     /*   Unit (Eng Rot: Angular Pos) */
      0x75, 0x04,     /*   Report Size (4) */
      0x95, 0x01,     /*   Report Count (1) */
      0x81, 0x42,     /*   Input (Data, Var, Abs, Null State) */
      0x65, 0x00,     /*   Unit (None) */
      0x75, 0x04,     /*   Report Size (4) */
      0x95, 0x01,     /*   Report Count (1) */
      0x81, 0x03,     /*   Input (Constant, Var, Abs) */
      /* 4 Analog Axes: X, Y, Z (RX), Rz (RY) */
      0x09, 0x30,     /*   Usage (X) */
      0x09, 0x31,     /*   Usage (Y) */
      0x09, 0x32,     /*   Usage (Z) */
      0x09, 0x35,     /*   Usage (Rz) */
      0x15, 0x81,     /*   Logical Minimum (-127) */
      0x25, 0x7F,     /*   Logical Maximum (127) */
      0x75, 0x08,     /*   Report Size (8) */
      0x95, 0x04,     /*   Report Count (4) */
      0x81, 0x02,     /*   Input (Data, Var, Abs) */
    0xC0              /* End Collection */
};

struct __attribute__((packed)) hid_class_desc {
    uint8_t  bLength;
    uint8_t  bDescriptorType;    /* 0x21 = HID */
    uint16_t bcdHID;             /* 0x0111 */
    uint8_t  bCountryCode;       /* 0 */
    uint8_t  bNumDescriptors;    /* 1 */
    uint8_t  bReportDescType;    /* 0x22 = Report */
    uint16_t wDescriptorLength;  /* sizeof(HID_REPORT_DESC) */
};

struct __attribute__((packed)) ffs_hid_descs {
    struct usb_functionfs_descs_head_v2 header;
    uint32_t fs_count;
    uint32_t hs_count;
    /* Full-speed */
    struct usb_interface_descriptor fs_intf;
    struct hid_class_desc           fs_hid;
    struct usb_endpoint_descriptor_no_audio fs_ep_in;
    /* High-speed */
    struct usb_interface_descriptor hs_intf;
    struct hid_class_desc           hs_hid;
    struct usb_endpoint_descriptor_no_audio hs_ep_in;
};

static const struct {
    struct usb_functionfs_strings_head header;
    uint16_t code;
    const char str1[12];
} __attribute__((packed)) FFS_STRINGS = {
    .header = {
        .magic = FUNCTIONFS_STRINGS_MAGIC,
        .length = sizeof(FFS_STRINGS),
        .str_count = 1,
        .lang_count = 1,
    },
    .code = 0x0409,
    .str1 = "Arcadia Pad",
};

static int write_descriptors(int ep0) {
    struct ffs_hid_descs d;
    memset(&d, 0, sizeof d);
    d.header.magic = FUNCTIONFS_DESCRIPTORS_MAGIC_V2;
    d.header.length = sizeof(d);
    d.header.flags = FUNCTIONFS_HAS_FS_DESC | FUNCTIONFS_HAS_HS_DESC;
    d.fs_count = 3;
    d.hs_count = 3;

    struct usb_interface_descriptor intf = {
        .bLength = sizeof intf,
        .bDescriptorType = USB_DT_INTERFACE,
        .bInterfaceNumber = 0,
        .bAlternateSetting = 0,
        .bNumEndpoints = 1,
        .bInterfaceClass = 0x03, /* HID */
        .bInterfaceSubClass = 0x00,
        .bInterfaceProtocol = 0x00,
        .iInterface = 1,
    };
    struct hid_class_desc hid = {
        .bLength = sizeof hid,
        .bDescriptorType = 0x21, /* HID descriptor */
        .bcdHID = 0x0111,
        .bCountryCode = 0,
        .bNumDescriptors = 1,
        .bReportDescType = 0x22, /* Report descriptor */
        .wDescriptorLength = (uint16_t)sizeof(HID_REPORT_DESC),
    };
    struct usb_endpoint_descriptor_no_audio ep = {
        .bLength = sizeof ep,
        .bDescriptorType = USB_DT_ENDPOINT,
        .bEndpointAddress = 1 | USB_DIR_IN,
        .bmAttributes = USB_ENDPOINT_XFER_INT,
        .wMaxPacketSize = 8,
        .bInterval = 4,
    };
    d.fs_intf = intf; d.fs_hid = hid; d.fs_ep_in = ep;
    d.hs_intf = intf; d.hs_hid = hid; d.hs_ep_in = ep;
    d.hs_ep_in.bInterval = 6; /* 4ms on HS (2^(6-1) * 125us) */

    if (write(ep0, &d, sizeof d) < 0) {
        fprintf(stderr, "arcadia-usbhid: write descriptors failed: %s\n", strerror(errno));
        return -1;
    }
    if (write(ep0, &FFS_STRINGS, sizeof FFS_STRINGS) < 0) {
        fprintf(stderr, "arcadia-usbhid: write strings failed: %s\n", strerror(errno));
        return -1;
    }
    return 0;
}

typedef struct {
    int fd;
    int ax_min, ax_max, ay_min, ay_max;
    int rx_min, rx_max, ry_min, ry_max;
} EvDev;

static int open_inputs(EvDev *evs, int max_n) {
    int n = 0;
    glob_t gl;
    if (glob("/dev/input/event*", 0, NULL, &gl) != 0) return 0;
    for (size_t i = 0; i < gl.gl_pathc && n < max_n; i++) {
        int fd = open(gl.gl_pathv[i], O_RDONLY | O_NONBLOCK);
        if (fd < 0) continue;
        evs[n].fd = fd;
        struct input_absinfo ai;
        if (ioctl(fd, EVIOCGABS(ABS_X), &ai) == 0 && ai.maximum > ai.minimum) { evs[n].ax_min = ai.minimum; evs[n].ax_max = ai.maximum; }
        else { evs[n].ax_min = 0; evs[n].ax_max = 255; }
        if (ioctl(fd, EVIOCGABS(ABS_Y), &ai) == 0 && ai.maximum > ai.minimum) { evs[n].ay_min = ai.minimum; evs[n].ay_max = ai.maximum; }
        else { evs[n].ay_min = 0; evs[n].ay_max = 255; }
        if (ioctl(fd, EVIOCGABS(ABS_RX), &ai) == 0 && ai.maximum > ai.minimum) { evs[n].rx_min = ai.minimum; evs[n].rx_max = ai.maximum; }
        else { evs[n].rx_min = 0; evs[n].rx_max = 255; }
        if (ioctl(fd, EVIOCGABS(ABS_RY), &ai) == 0 && ai.maximum > ai.minimum) { evs[n].ry_min = ai.minimum; evs[n].ry_max = ai.maximum; }
        else { evs[n].ry_min = 0; evs[n].ry_max = 255; }
        n++;
    }
    globfree(&gl);
    return n;
}

static int8_t norm_axis(int val, int mn, int mx) {
    if (mx <= mn) return 0;
    double mid = (mn + mx) * 0.5;
    double half = (mx - mn) * 0.5;
    double n = (val - mid) / half;
    if (n > -0.10 && n < 0.10) return 0; /* tiny deadzone */
    if (n > 1.0) n = 1.0;
    if (n < -1.0) n = -1.0;
    return (int8_t)(n * 127.0);
}

static uint8_t dpad_to_hat(int up, int dn, int lt, int rt) {
    if (up && rt) return 1;
    if (up && lt) return 7;
    if (dn && rt) return 3;
    if (dn && lt) return 5;
    if (up) return 0;
    if (rt) return 2;
    if (dn) return 4;
    if (lt) return 6;
    return 8; /* neutral */
}

static void handle_setup(int ep0, const struct usb_ctrlrequest *req, const uint8_t *cur_report) {
    uint8_t rt = req->bRequestType;
    uint8_t r = req->bRequest;
    uint16_t wval = req->wValue;
    uint16_t wlen = req->wLength;

    /* GET_DESCRIPTOR (HID Report Descriptor 0x22) */
    if ((rt & USB_DIR_IN) && r == USB_REQ_GET_DESCRIPTOR && (wval >> 8) == 0x22) {
        size_t n = sizeof(HID_REPORT_DESC);
        if (wlen < n) n = wlen;
        if (write(ep0, HID_REPORT_DESC, n) < 0) {}
        return;
    }
    /* GET_DESCRIPTOR (HID Class Descriptor 0x21) */
    if ((rt & USB_DIR_IN) && r == USB_REQ_GET_DESCRIPTOR && (wval >> 8) == 0x21) {
        struct hid_class_desc h = { sizeof h, 0x21, 0x0111, 0, 1, 0x22, (uint16_t)sizeof(HID_REPORT_DESC) };
        size_t n = sizeof h; if (wlen < n) n = wlen;
        if (write(ep0, &h, n) < 0) {}
        return;
    }
    /* HID Class requests */
    if ((rt & USB_TYPE_MASK) == USB_TYPE_CLASS) {
        if ((rt & USB_DIR_IN) && r == 0x01) { /* GET_REPORT */
            size_t n = 7; if (wlen < n) n = wlen;
            if (write(ep0, cur_report, n) < 0) {}
            return;
        }
        if ((rt & USB_DIR_IN) && r == 0x02) { /* GET_IDLE */
            uint8_t z = 0; if (write(ep0, &z, 1) < 0) {} return;
        }
        if ((rt & USB_DIR_IN) && r == 0x03) { /* GET_PROTOCOL */
            uint8_t p = 1; if (write(ep0, &p, 1) < 0) {} return;
        }
        if (!(rt & USB_DIR_IN) && (r == 0x0A || r == 0x0B)) { /* SET_IDLE / SET_PROTOCOL */
            if (read(ep0, NULL, 0) < 0) {}
            return;
        }
    }
    /* Unknown request: stall */
    if (rt & USB_DIR_IN) { if (read(ep0, NULL, 0) < 0) {} }
    else { if (write(ep0, NULL, 0) < 0) {} }
}

int main(int argc, char **argv) {
    const char *ffs_dir = argc > 1 ? argv[1] : "/dev/ffs-hid";
    signal(SIGTERM, on_sig);
    signal(SIGINT, on_sig);
    signal(SIGPIPE, SIG_IGN);

    char ep0_path[128], ep1_path[128];
    snprintf(ep0_path, sizeof ep0_path, "%s/ep0", ffs_dir);
    snprintf(ep1_path, sizeof ep1_path, "%s/ep1", ffs_dir);

    int ep0 = open(ep0_path, O_RDWR | O_CLOEXEC);
    if (ep0 < 0) { fprintf(stderr, "arcadia-usbhid: open %s failed: %s\n", ep0_path, strerror(errno)); return 1; }
    if (write_descriptors(ep0) < 0) { close(ep0); return 1; }

    /* Wait briefly for kernel to create ep1 */
    int ep1 = -1;
    for (int i = 0; i < 40 && !g_stop; i++) {
        ep1 = open(ep1_path, O_WRONLY | O_NONBLOCK | O_CLOEXEC);
        if (ep1 >= 0) break;
        usleep(50000);
    }
    if (ep1 < 0) { fprintf(stderr, "arcadia-usbhid: open %s failed: %s\n", ep1_path, strerror(errno)); close(ep0); return 1; }

    fprintf(stderr, "arcadia-usbhid: ready on %s\n", ffs_dir);
    fflush(stderr);

    EvDev evs[16];
    int evn = open_inputs(evs, 16);

    uint16_t btns = 0;
    int up = 0, dn = 0, lt = 0, rt = 0;
    int8_t lx = 0, ly = 0, rx = 0, ry = 0;
    uint8_t report[7] = {0, 0, 8, 0, 0, 0, 0};
    uint8_t last_sent[7] = {0xFF, 0, 0, 0, 0, 0, 0};
    int enabled = 0;

    while (!g_stop) {
        /* Poll ep0 for USB setup/lifecycle events */
        struct pollfd pfd = { .fd = ep0, .events = POLLIN };
        if (poll(&pfd, 1, 4) > 0 && (pfd.revents & POLLIN)) {
            struct usb_functionfs_event ev;
            ssize_t r = read(ep0, &ev, sizeof ev);
            if (r == (ssize_t)sizeof ev) {
                switch (ev.type) {
                    case FUNCTIONFS_ENABLE:
                        enabled = 1;
                        fprintf(stderr, "arcadia-usbhid: USB ENABLED (connected to PC)\n");
                        fflush(stderr);
                        break;
                    case FUNCTIONFS_DISABLE:
                    case FUNCTIONFS_UNBIND:
                        enabled = 0;
                        fprintf(stderr, "arcadia-usbhid: USB disabled\n");
                        fflush(stderr);
                        break;
                    case FUNCTIONFS_SETUP:
                        handle_setup(ep0, &ev.u.setup, report);
                        break;
                    default: break;
                }
            }
        }

        /* Read all evdev inputs (exact R36S HiChip mapping + gamepad fallbacks) */
        struct input_event ie;
        for (int i = 0; i < evn; i++) {
            while (read(evs[i].fd, &ie, sizeof ie) == (ssize_t)sizeof ie) {
                if (ie.type == EV_KEY && ie.value != 2) {
                    int v = (ie.value != 0);
                    int bit = -1;
                    switch (ie.code) {
                        case KEY_UP:        up = v; break;
                        case KEY_DOWN:      dn = v; break;
                        case KEY_LEFT:      lt = v; break;
                        case KEY_RIGHT:     rt = v; break;
                        case KEY_LEFTCTRL:  case BTN_EAST:   bit = 0; break;  /* A */
                        case KEY_LEFTALT:   case BTN_SOUTH:  bit = 1; break;  /* B */
                        case KEY_SPACE:     case BTN_NORTH:  bit = 2; break;  /* X */
                        case KEY_LEFTSHIFT: case BTN_WEST:   bit = 3; break;  /* Y */
                        case KEY_TAB:       case BTN_TL:     bit = 4; break;  /* L1 */
                        case KEY_BACKSPACE: case BTN_TR:     bit = 5; break;  /* R1 */
                        case KEY_PAGEDOWN:  case BTN_TL2:    bit = 6; break;  /* L2 */
                        case KEY_PAGEUP:    case BTN_TR2:    bit = 7; break;  /* R2 */
                        case KEY_ESC:       case BTN_SELECT: bit = 8; break;  /* SELECT */
                        case KEY_ENTER:     case BTN_START:  bit = 9; break;  /* START */
                        case KEY_MENU:      case BTN_MODE:   bit = 10; break; /* FN */
                        case BTN_THUMBL:                     bit = 11; break; /* L3 */
                        case BTN_THUMBR:                     bit = 12; break; /* R3 */
                    }
                    if (bit >= 0) {
                        if (v) btns |= (uint16_t)(1u << bit);
                        else   btns &= (uint16_t)~(1u << bit);
                    }
                } else if (ie.type == EV_ABS) {
                    if (ie.code == ABS_X)  lx = norm_axis(ie.value, evs[i].ax_min, evs[i].ax_max);
                    if (ie.code == ABS_Y)  ly = norm_axis(ie.value, evs[i].ay_min, evs[i].ay_max);
                    if (ie.code == ABS_RX) rx = norm_axis(ie.value, evs[i].rx_min, evs[i].rx_max);
                    if (ie.code == ABS_RY) ry = norm_axis(ie.value, evs[i].ry_min, evs[i].ry_max);
                }
            }
        }

        report[0] = (uint8_t)(btns & 0xFF);
        report[1] = (uint8_t)((btns >> 8) & 0xFF);
        report[2] = dpad_to_hat(up, dn, lt, rt);
        report[3] = (uint8_t)lx;
        report[4] = (uint8_t)ly;
        report[5] = (uint8_t)rx;
        report[6] = (uint8_t)ry;

        if (enabled && memcmp(report, last_sent, 7) != 0) {
            if (write(ep1, report, 7) == 7) memcpy(last_sent, report, 7);
        }
    }

    for (int i = 0; i < evn; i++) close(evs[i].fd);
    close(ep1);
    close(ep0);
    return 0;
}

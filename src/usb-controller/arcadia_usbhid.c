/* arcadia_usbhid.c - Composite Native USB HID Gamepad + Stream Deck (Keyboard + Media)
 * over Linux FunctionFS (ffs.hid). Zero kernel rebuild, zero PC drivers required!
 *
 * Single interrupt IN endpoint (ep1) using 4 HID Report IDs:
 *   Report ID 1 (10 bytes): Xbox/8BitDo-style Gamepad (16 btns + 8-way hat + LX/LY/RX/RY + LT(Z)/RT(Rz))
 *   Report ID 2 (9 bytes):  Standard Keyboard (modifier byte + reserved + 6 keycodes)
 *   Report ID 3 (3 bytes):  Consumer Control (16-bit media usage: Play/Pause, Next, Prev, Mute, Vol)
 *   Report ID 4 (5 bytes):  Mouse (buttons + rel X + rel Y + scroll wheel) for AutoHotkey-style Deck macros
 *
 * Reads live command FIFO /run/arcadia-pad/cmd:
 *   MODE PAD                 -> resume gamepad reports
 *   MODE DECK                -> pause gamepad reports (sends neutral pad) for Stream Deck mode
 *   DPADMODE STICK|HAT|BOTH  -> control how digital D-Pad maps on clone hardware without EV_ABS sticks
 *   KEY <mod> <hidcode>      -> tap keyboard shortcut (e.g. KEY 0x0A 0x16 = Win+Shift+S)
 *   TYPE <text>              -> type ASCII string cleanly
 *   MEDIA <usage16>          -> tap media/consumer key (e.g. MEDIA 0x00CD = Play/Pause)
 *   CLICK <btnmask>          -> mouse click (1=Left, 2=Right, 4=Middle)
 *   MOVE <dx> <dy>           -> relative mouse move (-127..127 per step, auto-chunked)
 *   SCROLL <dz>              -> mouse wheel scroll (-127..127)
 *   WAIT <ms>                -> pause inside multi-step macro sequence
 *   MACRO <step> ; <step>... -> execute sequence of any commands above (e.g. keys + clicks + delays!)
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
#include <unistd.h>

static volatile sig_atomic_t g_stop = 0;
static void on_sig(int s) { (void)s; g_stop = 1; }

static const uint8_t HID_REPORT_DESC[] = {
    /* ===== Report ID 1: Game Pad ===== */
    0x05, 0x01,       /* Usage Page (Generic Desktop) */
    0x09, 0x05,       /* Usage (Game Pad) */
    0xA1, 0x01,       /* Collection (Application) */
      0x85, 0x01,     /*   Report ID (1) */
      0x05, 0x09,     /*   Usage Page (Button) */
      0x19, 0x01,     /*   Usage Minimum (Button 1) */
      0x29, 0x10,     /*   Usage Maximum (Button 16) */
      0x15, 0x00,     /*   Logical Minimum (0) */
      0x25, 0x01,     /*   Logical Maximum (1) */
      0x75, 0x01,     /*   Report Size (1) */
      0x95, 0x10,     /*   Report Count (16) */
      0x81, 0x02,     /*   Input (Data, Var, Abs) */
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
      0x81, 0x03,     /*   Input (Const, Var, Abs) */
      0x09, 0x30,     /*   Usage (X)  - Left Stick X (-127..127) */
      0x09, 0x31,     /*   Usage (Y)  - Left Stick Y (-127..127) */
      0x09, 0x33,     /*   Usage (Rx) - Right Stick X (-127..127) */
      0x09, 0x34,     /*   Usage (Ry) - Right Stick Y (-127..127) */
      0x15, 0x81,     /*   Logical Minimum (-127) */
      0x25, 0x7F,     /*   Logical Maximum (127) */
      0x75, 0x08,     /*   Report Size (8) */
      0x95, 0x04,     /*   Report Count (4) */
      0x81, 0x02,     /*   Input (Data, Var, Abs) */
      0x09, 0x32,     /*   Usage (Z)  - Left Trigger LT (0..255) */
      0x09, 0x35,     /*   Usage (Rz) - Right Trigger RT (0..255) */
      0x15, 0x00,     /*   Logical Minimum (0) */
      0x26, 0xFF, 0x00, /* Logical Maximum (255) */
      0x75, 0x08,     /*   Report Size (8) */
      0x95, 0x02,     /*   Report Count (2) */
      0x81, 0x02,     /*   Input (Data, Var, Abs) */
    0xC0,             /* End Collection */

    /* ===== Report ID 2: Keyboard (for Stream Deck shortcuts) ===== */
    0x05, 0x01,       /* Usage Page (Generic Desktop) */
    0x09, 0x06,       /* Usage (Keyboard) */
    0xA1, 0x01,       /* Collection (Application) */
      0x85, 0x02,     /*   Report ID (2) */
      0x05, 0x07,     /*   Usage Page (Keyboard/Keypad) */
      0x19, 0xE0,     /*   Usage Minimum (Left Ctrl) */
      0x29, 0xE7,     /*   Usage Maximum (Right GUI) */
      0x15, 0x00,     /*   Logical Minimum (0) */
      0x25, 0x01,     /*   Logical Maximum (1) */
      0x75, 0x01,     /*   Report Size (1) */
      0x95, 0x08,     /*   Report Count (8) */
      0x81, 0x02,     /*   Input (Data, Var, Abs) */
      0x95, 0x01,     /*   Report Count (1) */
      0x75, 0x08,     /*   Report Size (8) */
      0x81, 0x03,     /*   Input (Const) */
      0x95, 0x06,     /*   Report Count (6) */
      0x75, 0x08,     /*   Report Size (8) */
      0x15, 0x00,     /*   Logical Minimum (0) */
      0x25, 0x73,     /*   Logical Maximum (115) */
      0x05, 0x07,     /*   Usage Page (Keyboard/Keypad) */
      0x19, 0x00,     /*   Usage Minimum (0) */
      0x29, 0x73,     /*   Usage Maximum (115) */
      0x81, 0x00,     /*   Input (Data, Array) */
    0xC0,             /* End Collection */

    /* ===== Report ID 3: Consumer Control (Media & Volume keys) ===== */
    0x05, 0x0C,       /* Usage Page (Consumer) */
    0x09, 0x01,       /* Usage (Consumer Control) */
    0xA1, 0x01,       /* Collection (Application) */
      0x85, 0x03,     /*   Report ID (3) */
      0x15, 0x00,     /*   Logical Minimum (0) */
      0x26, 0xFF, 0x03, /* Logical Maximum (0x03FF) */
      0x19, 0x00,     /*   Usage Minimum (0) */
      0x2A, 0xFF, 0x03, /* Usage Maximum (0x03FF) */
      0x75, 0x10,     /*   Report Size (16) */
      0x95, 0x01,     /*   Report Count (1) */
      0x81, 0x00,     /*   Input (Data, Array) */
    0xC0,             /* End Collection */

    /* ===== Report ID 4: Relative Mouse (clicks + move + scroll for Deck macros) ===== */
    0x05, 0x01,       /* Usage Page (Generic Desktop) */
    0x09, 0x02,       /* Usage (Mouse) */
    0xA1, 0x01,       /* Collection (Application) */
      0x85, 0x04,     /*   Report ID (4) */
      0x09, 0x01,     /*   Usage (Pointer) */
      0xA1, 0x00,     /*   Collection (Physical) */
        0x05, 0x09,   /*     Usage Page (Button) */
        0x19, 0x01,   /*     Usage Minimum (1) */
        0x29, 0x03,   /*     Usage Maximum (3) */
        0x15, 0x00,   /*     Logical Minimum (0) */
        0x25, 0x01,   /*     Logical Maximum (1) */
        0x95, 0x03,   /*     Report Count (3) */
        0x75, 0x01,   /*     Report Size (1) */
        0x81, 0x02,   /*     Input (Data, Var, Abs) */
        0x95, 0x01,   /*     Report Count (1) */
        0x75, 0x05,   /*     Report Size (5) */
        0x81, 0x03,   /*     Input (Const) */
        0x05, 0x01,   /*     Usage Page (Generic Desktop) */
        0x09, 0x30,   /*     Usage (X) */
        0x09, 0x31,   /*     Usage (Y) */
        0x09, 0x38,   /*     Usage (Wheel) */
        0x15, 0x81,   /*     Logical Minimum (-127) */
        0x25, 0x7F,   /*     Logical Maximum (127) */
        0x75, 0x08,   /*     Report Size (8) */
        0x95, 0x03,   /*     Report Count (3) */
        0x81, 0x06,   /*     Input (Data, Var, Rel) */
      0xC0,           /*   End Collection */
    0xC0              /* End Collection */
};

struct __attribute__((packed)) hid_class_desc {
    uint8_t  bLength;
    uint8_t  bDescriptorType;
    uint16_t bcdHID;
    uint8_t  bCountryCode;
    uint8_t  bNumDescriptors;
    uint8_t  bReportDescType;
    uint16_t wDescriptorLength;
};

struct __attribute__((packed)) ffs_hid_descs {
    struct usb_functionfs_descs_head_v2 header;
    uint32_t fs_count;
    uint32_t hs_count;
    struct usb_interface_descriptor fs_intf;
    struct hid_class_desc           fs_hid;
    struct usb_endpoint_descriptor_no_audio fs_ep_in;
    struct usb_interface_descriptor hs_intf;
    struct hid_class_desc           hs_hid;
    struct usb_endpoint_descriptor_no_audio hs_ep_in;
};

static const struct {
    struct usb_functionfs_strings_head header;
    uint16_t code;
    const char str1[19];
} __attribute__((packed)) FFS_STRINGS = {
    .header = {
        .magic = FUNCTIONFS_STRINGS_MAGIC,
        .length = sizeof(FFS_STRINGS),
        .str_count = 1,
        .lang_count = 1,
    },
    .code = 0x0409,
    .str1 = "Arcadia Pad & Deck",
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
        .bInterfaceClass = 0x03,
        .bInterfaceSubClass = 0x00,
        .bInterfaceProtocol = 0x00,
        .iInterface = 1,
    };
    struct hid_class_desc hid = {
        .bLength = sizeof hid,
        .bDescriptorType = 0x21,
        .bcdHID = 0x0111,
        .bCountryCode = 0,
        .bNumDescriptors = 1,
        .bReportDescType = 0x22,
        .wDescriptorLength = (uint16_t)sizeof(HID_REPORT_DESC),
    };
    struct usb_endpoint_descriptor_no_audio ep = {
        .bLength = sizeof ep,
        .bDescriptorType = USB_DT_ENDPOINT,
        .bEndpointAddress = 1 | USB_DIR_IN,
        .bmAttributes = USB_ENDPOINT_XFER_INT,
        .wMaxPacketSize = 16,
        .bInterval = 4,
    };
    d.fs_intf = intf; d.fs_hid = hid; d.fs_ep_in = ep;
    d.hs_intf = intf; d.hs_hid = hid; d.hs_ep_in = ep;
    d.hs_ep_in.bInterval = 6;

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

static uint8_t norm_trig(int val, int mn, int mx) {
    if (mx <= mn) return 0;
    double n = (double)(val - mn) / (double)(mx - mn);
    if (n < 0.04) return 0;
    if (n > 1.0) n = 1.0;
    return (uint8_t)(n * 255.0);
}

static int8_t norm_axis(int val, int mn, int mx) {
    if (mx <= mn) return 0;
    double mid = (mn + mx) * 0.5, half = (mx - mn) * 0.5;
    double n = (val - mid) / half;
    if (n > -0.10 && n < 0.10) return 0;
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
    return 8;
}

static int write_ep1_retry(int ep1, const uint8_t *buf, size_t len) {
    for (int i = 0; i < 40; i++) {
        ssize_t w = write(ep1, buf, len);
        if (w == (ssize_t)len) return 0;
        if (w < 0 && errno != EAGAIN && errno != EWOULDBLOCK && errno != EINTR) return -1;
        usleep(2500);
    }
    return -1;
}

static void send_key_tap(int ep1, uint8_t mod, uint8_t code) {
    uint8_t down[9] = { 0x02, mod, 0x00, code, 0, 0, 0, 0, 0 };
    uint8_t up[9]   = { 0x02, 0x00, 0x00, 0, 0, 0, 0, 0, 0 };
    write_ep1_retry(ep1, down, sizeof down);
    usleep(35000);
    write_ep1_retry(ep1, up, sizeof up);
}

static void send_media_tap(int ep1, uint16_t usage) {
    uint8_t down[3] = { 0x03, (uint8_t)(usage & 0xFF), (uint8_t)((usage >> 8) & 0xFF) };
    uint8_t up[3]   = { 0x03, 0x00, 0x00 };
    write_ep1_retry(ep1, down, sizeof down);
    usleep(35000);
    write_ep1_retry(ep1, up, sizeof up);
}

static void send_mouse_click(int ep1, uint8_t btnmask) {
    uint8_t down[5] = { 0x04, (uint8_t)(btnmask & 0x07), 0, 0, 0 };
    uint8_t up[5]   = { 0x04, 0, 0, 0, 0 };
    write_ep1_retry(ep1, down, sizeof down);
    usleep(35000);
    write_ep1_retry(ep1, up, sizeof up);
}

static void send_mouse_move(int ep1, int dx, int dy, int wheel) {
    while (dx != 0 || dy != 0 || wheel != 0) {
        int sx = dx > 127 ? 127 : (dx < -127 ? -127 : dx);
        int sy = dy > 127 ? 127 : (dy < -127 ? -127 : dy);
        int sw = wheel > 127 ? 127 : (wheel < -127 ? -127 : wheel);
        uint8_t r[5] = { 0x04, 0, (uint8_t)(int8_t)sx, (uint8_t)(int8_t)sy, (uint8_t)(int8_t)sw };
        write_ep1_retry(ep1, r, sizeof r);
        dx -= sx; dy -= sy; wheel -= sw;
        if (dx != 0 || dy != 0 || wheel != 0) usleep(8000);
    }
}

static int ascii_to_hid(char ch, uint8_t *mod, uint8_t *code) {
    *mod = 0; *code = 0;
    if (ch >= 'a' && ch <= 'z') { *code = (uint8_t)(0x04 + (ch - 'a')); return 1; }
    if (ch >= 'A' && ch <= 'Z') { *mod = 0x02; *code = (uint8_t)(0x04 + (ch - 'A')); return 1; }
    if (ch >= '1' && ch <= '9') { *code = (uint8_t)(0x1E + (ch - '1')); return 1; }
    if (ch == '0') { *code = 0x27; return 1; }
    switch (ch) {
        case ' ':  *code = 0x2C; return 1;
        case '\t': *code = 0x2B; return 1;
        case '\n': *code = 0x28; return 1;
        case '-':  *code = 0x2D; return 1;
        case '_':  *mod = 0x02; *code = 0x2D; return 1;
        case '=':  *code = 0x2E; return 1;
        case '+':  *mod = 0x02; *code = 0x2E; return 1;
        case '[':  *code = 0x2F; return 1;
        case ']':  *code = 0x30; return 1;
        case '\\': *code = 0x31; return 1;
        case ';':  *code = 0x33; return 1;
        case ':':  *mod = 0x02; *code = 0x33; return 1;
        case '\'': *code = 0x34; return 1;
        case '"':  *mod = 0x02; *code = 0x34; return 1;
        case ',':  *code = 0x36; return 1;
        case '.':  *code = 0x37; return 1;
        case '/':  *code = 0x38; return 1;
        case '?':  *mod = 0x02; *code = 0x38; return 1;
        case '!':  *mod = 0x02; *code = 0x1E; return 1;
        case '@':  *mod = 0x02; *code = 0x1F; return 1;
        case '#':  *mod = 0x02; *code = 0x20; return 1;
        case '$':  *mod = 0x02; *code = 0x21; return 1;
        case '%':  *mod = 0x02; *code = 0x22; return 1;
        case '&':  *mod = 0x02; *code = 0x24; return 1;
        case '*':  *mod = 0x02; *code = 0x25; return 1;
        case '(':  *mod = 0x02; *code = 0x26; return 1;
        case ')':  *mod = 0x02; *code = 0x27; return 1;
    }
    return 0;
}

static void exec_single_cmd(int ep1, const char *step) {
    while (*step == ' ' || *step == '\t') step++;
    if (!strncmp(step, "KEY ", 4)) {
        unsigned int mod = 0, code = 0;
        if (sscanf(step + 4, "%x %x", &mod, &code) == 2)
            send_key_tap(ep1, (uint8_t)mod, (uint8_t)code);
    } else if (!strncmp(step, "MEDIA ", 6)) {
        unsigned int usage = 0;
        if (sscanf(step + 6, "%x", &usage) == 1)
            send_media_tap(ep1, (uint16_t)usage);
    } else if (!strncmp(step, "CLICK ", 6)) {
        unsigned int b = 1;
        if (sscanf(step + 6, "%u", &b) == 1)
            send_mouse_click(ep1, (uint8_t)b);
    } else if (!strncmp(step, "MOVE ", 5)) {
        int dx = 0, dy = 0;
        if (sscanf(step + 5, "%d %d", &dx, &dy) == 2)
            send_mouse_move(ep1, dx, dy, 0);
    } else if (!strncmp(step, "SCROLL ", 7)) {
        int dz = 0;
        if (sscanf(step + 7, "%d", &dz) == 1)
            send_mouse_move(ep1, 0, 0, dz);
    } else if (!strncmp(step, "WAIT ", 5)) {
        int ms = 0;
        if (sscanf(step + 5, "%d", &ms) == 1) {
            if (ms < 0) ms = 0;
            if (ms > 5000) ms = 5000;
            usleep((useconds_t)ms * 1000);
        }
    } else if (!strncmp(step, "TYPE ", 5)) {
        for (const char *p = step + 5; *p; p++) {
            uint8_t mod = 0, code = 0;
            if (ascii_to_hid(*p, &mod, &code)) {
                send_key_tap(ep1, mod, code);
                usleep(12000);
            }
        }
    }
}

static void exec_macro(int ep1, const char *seq) {
    char buf[512];
    snprintf(buf, sizeof buf, "%s", seq ? seq : "");
    char *tok = strtok(buf, ";");
    int guard = 0;
    while (tok && guard++ < 24) {
        exec_single_cmd(ep1, tok);
        tok = strtok(NULL, ";");
    }
}

static void handle_setup(int ep0, const struct usb_ctrlrequest *req, const uint8_t *cur_pad) {
    uint8_t rt = req->bRequestType, r = req->bRequest;
    uint16_t wval = req->wValue, wlen = req->wLength;
    if ((rt & USB_DIR_IN) && r == USB_REQ_GET_DESCRIPTOR && (wval >> 8) == 0x22) {
        size_t n = sizeof(HID_REPORT_DESC); if (wlen < n) n = wlen;
        if (write(ep0, HID_REPORT_DESC, n) < 0) {}
        return;
    }
    if ((rt & USB_DIR_IN) && r == USB_REQ_GET_DESCRIPTOR && (wval >> 8) == 0x21) {
        struct hid_class_desc h = { sizeof h, 0x21, 0x0111, 0, 1, 0x22, (uint16_t)sizeof(HID_REPORT_DESC) };
        size_t n = sizeof h; if (wlen < n) n = wlen;
        if (write(ep0, &h, n) < 0) {}
        return;
    }
    if ((rt & USB_TYPE_MASK) == USB_TYPE_CLASS) {
        if ((rt & USB_DIR_IN) && r == 0x01) {
            uint8_t rid = (uint8_t)(wval & 0xFF);
            if (rid == 2) {
                uint8_t k0[9] = { 0x02, 0 };
                size_t n = sizeof k0; if (wlen < n) n = wlen;
                if (write(ep0, k0, n) < 0) {}
            } else if (rid == 3) {
                uint8_t m0[3] = { 0x03, 0 };
                size_t n = sizeof m0; if (wlen < n) n = wlen;
                if (write(ep0, m0, n) < 0) {}
            } else if (rid == 4) {
                uint8_t mo[5] = { 0x04, 0, 0, 0, 0 };
                size_t n = sizeof mo; if (wlen < n) n = wlen;
                if (write(ep0, mo, n) < 0) {}
            } else {
                size_t n = 10; if (wlen < n) n = wlen;
                if (write(ep0, cur_pad, n) < 0) {}
            }
            return;
        }
        if ((rt & USB_DIR_IN) && r == 0x02) { uint8_t z = 0; if (write(ep0, &z, 1) < 0) {} return; }
        if ((rt & USB_DIR_IN) && r == 0x03) { uint8_t p = 1; if (write(ep0, &p, 1) < 0) {} return; }
        if (!(rt & USB_DIR_IN) && (r == 0x0A || r == 0x0B)) { if (read(ep0, NULL, 0) < 0) {} return; }
    }
    if (rt & USB_DIR_IN) { if (read(ep0, NULL, 0) < 0) {} }
    else { if (write(ep0, NULL, 0) < 0) {} }
}

int main(int argc, char **argv) {
    const char *ffs_dir = argc > 1 ? argv[1] : "/dev/ffs-hid";
    const char *cmd_fifo = "/run/arcadia-pad/cmd";
    signal(SIGTERM, on_sig); signal(SIGINT, on_sig); signal(SIGPIPE, SIG_IGN);

    mkdir("/run/arcadia-pad", 0700);
    unlink(cmd_fifo);
    mkfifo(cmd_fifo, 0600);
    int cmd_fd = open(cmd_fifo, O_RDWR | O_NONBLOCK | O_CLOEXEC);

    char ep0_path[128], ep1_path[128];
    snprintf(ep0_path, sizeof ep0_path, "%s/ep0", ffs_dir);
    snprintf(ep1_path, sizeof ep1_path, "%s/ep1", ffs_dir);

    int ep0 = open(ep0_path, O_RDWR | O_CLOEXEC);
    if (ep0 < 0 || write_descriptors(ep0) < 0) { if (ep0 >= 0) close(ep0); return 1; }

    int ep1 = -1;
    for (int i = 0; i < 40 && !g_stop; i++) {
        ep1 = open(ep1_path, O_WRONLY | O_NONBLOCK | O_CLOEXEC);
        if (ep1 >= 0) break;
        usleep(50000);
    }
    if (ep1 < 0) { close(ep0); return 1; }

    fprintf(stderr, "arcadia-usbhid: ready (composite gamepad + keyboard + media)\n");
    fflush(stderr);

    EvDev evs[16];
    int evn = open_inputs(evs, 16);

    uint16_t btns = 0;
    int up = 0, dn = 0, lt = 0, rt = 0;
    int hat_up = 0, hat_dn = 0, hat_lt = 0, hat_rt = 0;
    int l2_btn = 0, r2_btn = 0;
    int fn_held = 0, sel_held = 0, dpad_combo_fired = 0;
    int has_real_abs_xy = 0, has_real_abs_trig = 0;
    /* dpad_mode: 0 = Left Stick (default: Rocket League / modern PC games), 1 = Hat D-Pad, 2 = Both */
    int dpad_mode = 0;
    int8_t lx = 0, ly = 0, rx = 0, ry = 0;
    uint8_t trig_l = 0, trig_r = 0;
    uint8_t pad_rep[10] = { 0x01, 0, 0, 8, 0, 0, 0, 0, 0, 0 };
    uint8_t last_pad[10] = { 0xFF, 0, 0, 0, 0, 0, 0, 0, 0, 0 };
    int enabled = 0, deck_mode = 0;
    char cbuf[1024];
    int clen = 0;

    while (!g_stop) {
        struct pollfd pfd = { .fd = ep0, .events = POLLIN };
        if (poll(&pfd, 1, 4) > 0 && (pfd.revents & POLLIN)) {
            struct usb_functionfs_event ev;
            if (read(ep0, &ev, sizeof ev) == (ssize_t)sizeof ev) {
                if (ev.type == FUNCTIONFS_ENABLE) { enabled = 1; fprintf(stderr, "arcadia-usbhid: USB ENABLED\n"); fflush(stderr); }
                else if (ev.type == FUNCTIONFS_DISABLE || ev.type == FUNCTIONFS_UNBIND) { enabled = 0; fprintf(stderr, "arcadia-usbhid: USB disabled\n"); fflush(stderr); }
                else if (ev.type == FUNCTIONFS_SETUP) handle_setup(ep0, &ev.u.setup, pad_rep);
            }
        }

        /* Drain Stream Deck commands from FIFO */
        if (cmd_fd >= 0) {
            ssize_t nr = read(cmd_fd, cbuf + clen, sizeof(cbuf) - 1 - (size_t)clen);
            if (nr > 0) {
                clen += (int)nr;
                cbuf[clen] = '\0';
                char *line = cbuf, *nl;
                while ((nl = strchr(line, '\n')) != NULL) {
                    *nl = '\0';
                    size_t ll = strlen(line);
                    while (ll > 0 && line[ll - 1] == '\r') line[--ll] = '\0';
                    if (!strcmp(line, "MODE DECK")) {
                        deck_mode = 1;
                        if (enabled) {
                            uint8_t neut[10] = { 0x01, 0, 0, 8, 0, 0, 0, 0, 0, 0 };
                            write_ep1_retry(ep1, neut, sizeof neut);
                        }
                    } else if (!strcmp(line, "MODE PAD")) {
                        deck_mode = 0;
                        last_pad[0] = 0xFF;
                    } else if (!strcmp(line, "DPADMODE STICK")) {
                        dpad_mode = 0; last_pad[0] = 0xFF;
                    } else if (!strcmp(line, "DPADMODE HAT")) {
                        dpad_mode = 1; last_pad[0] = 0xFF;
                    } else if (!strcmp(line, "DPADMODE BOTH")) {
                        dpad_mode = 2; last_pad[0] = 0xFF;
                    } else if (!strncmp(line, "MACRO ", 6) && enabled) {
                        exec_macro(ep1, line + 6);
                    } else if (enabled && (!strncmp(line, "KEY ", 4) || !strncmp(line, "MEDIA ", 6) ||
                               !strncmp(line, "CLICK ", 6) || !strncmp(line, "MOVE ", 5) ||
                               !strncmp(line, "SCROLL ", 7) || !strncmp(line, "TYPE ", 5) ||
                               !strncmp(line, "WAIT ", 5))) {
                        exec_single_cmd(ep1, line);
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
                    int v = (ie.value != 0), bit = -1;
                    switch (ie.code) {
                        case KEY_UP:        up = v; break; case KEY_DOWN:  dn = v; break;
                        case KEY_LEFT:      lt = v; break; case KEY_RIGHT: rt = v; break;
                        /* Standard Xbox / 8BitDo DirectInput button order:
                         * 1=A, 2=B, 3=X, 4=Y, 5=LB(L1), 6=RB(R1), 7=LT(L2), 8=RT(R2),
                         * 9=Back/Select, 10=Start/Menu, 11=Guide/FN, 12=L3, 13=R3 */
                        case KEY_LEFTCTRL:  case BTN_SOUTH:  bit = 0; break; /* A */
                        case KEY_LEFTALT:   case BTN_EAST:   bit = 1; break; /* B */
                        case KEY_SPACE:     case BTN_WEST:   bit = 2; break; /* X */
                        case KEY_LEFTSHIFT: case BTN_NORTH:  bit = 3; break; /* Y */
                        case KEY_TAB:       case BTN_TL:     bit = 4; break; /* L1 / LB */
                        case KEY_BACKSPACE: case BTN_TR:     bit = 5; break; /* R1 / RB */
                        case KEY_PAGEUP:    case BTN_TL2:    bit = 6; l2_btn = v; break; /* L2 / LT (inner left) */
                        case KEY_PAGEDOWN:  case BTN_TR2:    bit = 7; r2_btn = v; break; /* R2 / RT (inner right) */
                        case KEY_ESC:       case BTN_SELECT: bit = 8; sel_held = v; break;
                        case KEY_ENTER:     case BTN_START:  bit = 9; break;
                        case KEY_MENU:      case KEY_HOME:   case BTN_MODE: bit = 10; fn_held = v; break;
                        case BTN_THUMBL:                     bit = 11; break;
                        case BTN_THUMBR:                     bit = 12; break;
                    }
                    if (!fn_held || !sel_held) dpad_combo_fired = 0;
                    if (fn_held && sel_held && !dpad_combo_fired && !deck_mode) {
                        dpad_mode = (dpad_mode + 1) % 3;
                        dpad_combo_fired = 1;
                        fprintf(stderr, "arcadia-usbhid: dpad_mode=%d\n", dpad_mode);
                        fflush(stderr);
                    }
                    if (bit >= 0) {
                        if (v) btns |= (uint16_t)(1u << bit);
                        else   btns &= (uint16_t)~(1u << bit);
                    }
                } else if (ie.type == EV_ABS) {
                    if (ie.code == ABS_X)  { has_real_abs_xy = 1; lx = norm_axis(ie.value, evs[i].ax_min, evs[i].ax_max); }
                    if (ie.code == ABS_Y)  { has_real_abs_xy = 1; ly = norm_axis(ie.value, evs[i].ay_min, evs[i].ay_max); }
                    if (ie.code == ABS_RX) rx = norm_axis(ie.value, evs[i].rx_min, evs[i].rx_max);
                    if (ie.code == ABS_RY) ry = norm_axis(ie.value, evs[i].ry_min, evs[i].ry_max);
                    if (ie.code == ABS_Z)  { has_real_abs_trig = 1; trig_l = norm_trig(ie.value, evs[i].z_min, evs[i].z_max); }
                    if (ie.code == ABS_RZ) { has_real_abs_trig = 1; trig_r = norm_trig(ie.value, evs[i].rz_min, evs[i].rz_max); }
                    if (ie.code == ABS_HAT0X) { hat_lt = (ie.value < 0); hat_rt = (ie.value > 0); }
                    if (ie.code == ABS_HAT0Y) { hat_up = (ie.value < 0); hat_dn = (ie.value > 0); }
                }
            }
        }

        if (!deck_mode) {
            int8_t out_lx = lx, out_ly = ly;
            uint8_t out_hat = 8;
            if (has_real_abs_xy) {
                /* Genuine analog stick hardware: keep sticks and D-Pad Hat completely separate! */
                out_hat = dpad_to_hat(up || hat_up, dn || hat_dn, lt || hat_lt, rt || hat_rt);
            } else {
                /* Digital-only clone PCB (no EV_ABS): route D-Pad cleanly without conflicting Hat+Stick! */
                if (dpad_mode == 0 || dpad_mode == 2) {
                    out_lx = (int8_t)((rt - lt) * 127);
                    out_ly = (int8_t)((dn - up) * 127);
                }
                if (dpad_mode == 1 || dpad_mode == 2) {
                    out_hat = dpad_to_hat(up || hat_up, dn || hat_dn, lt || hat_lt, rt || hat_rt);
                }
            }
            uint8_t out_lt = has_real_abs_trig ? trig_l : (l2_btn ? 255 : 0);
            uint8_t out_rt = has_real_abs_trig ? trig_r : (r2_btn ? 255 : 0);

            pad_rep[1] = (uint8_t)(btns & 0xFF);
            pad_rep[2] = (uint8_t)((btns >> 8) & 0xFF);
            pad_rep[3] = out_hat;
            pad_rep[4] = (uint8_t)out_lx;
            pad_rep[5] = (uint8_t)out_ly;
            pad_rep[6] = (uint8_t)rx;
            pad_rep[7] = (uint8_t)ry;
            pad_rep[8] = out_lt;
            pad_rep[9] = out_rt;
            if (enabled && memcmp(pad_rep, last_pad, sizeof pad_rep) != 0) {
                if (write(ep1, pad_rep, sizeof pad_rep) == (ssize_t)sizeof pad_rep)
                    memcpy(last_pad, pad_rep, sizeof pad_rep);
            }
        }
    }

    for (int i = 0; i < evn; i++) close(evs[i].fd);
    if (cmd_fd >= 0) close(cmd_fd);
    unlink(cmd_fifo);
    close(ep1); close(ep0);
    return 0;
}

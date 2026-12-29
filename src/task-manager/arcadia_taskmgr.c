/* arcadia_taskmgr.c — Cross-platform 640x480 /dev/fb0 Task Manager & Live Performance Monitor
 * Inspired by Windows 11 Task Manager + Clone K36 Live Monitor.
 * Zero external dependencies — builds for HiChip E3100 (mipsel), Allwinner A33 (armv7hf static),
 * and Rockchip RK3326 (aarch64).
 *
 * Modes:
 *   arcadia-taskmgr                    Live UI (exit with B / SEL+ST / long-press FN)
 *   arcadia-taskmgr --game-pid <pid>   Opened over a paused game (A=Resume, X=End Game -> exit 42)
 *   arcadia-taskmgr --daemon           Background 3-sec FN hold listener (<0.1% CPU)
 *   arcadia-taskmgr --preview <tab> <out.ppm>  Render one sample frame (0..5) to PPM and exit
 */
#include "../native-games/arc_fb.h"
#include <dirent.h>
#include <signal.h>
#include <sys/utsname.h>
#include <sys/wait.h>

#define HIST_LEN 60
#define MAX_PROCS 48
#define EXIT_KILL_GAME 42

/* Palette (Windows 11 Dark Task Manager + Arcadia crisp accents) */
static const AC C_BG      = { 17, 19, 24 };
static const AC C_TOP     = { 24, 27, 34 };
static const AC C_CARD    = { 28, 31, 40 };
static const AC C_CARD_HI = { 38, 43, 56 };
static const AC C_PANEL   = { 22, 25, 32 };
static const AC C_BORDER  = { 52, 58, 72 };
static const AC C_GRID    = { 38, 44, 56 };
static const AC C_TEXT    = { 240, 243, 248 };
static const AC C_MUTED   = { 146, 156, 176 };
static const AC C_CPU     = { 71, 215, 172 };  /* mint */
static const AC C_MEM     = { 77, 171, 247 };  /* blue */
static const AC C_GPU     = { 177, 151, 252 }; /* purple */
static const AC C_BAT     = { 245, 185, 66 };  /* amber */
static const AC C_HEAT    = { 255, 107, 107 }; /* coral */
static const AC C_TASK    = { 92, 214, 255 };  /* cyan */

typedef struct {
    int pid;
    char name[28];
    int rss_kb;
    char state;
} ProcEntry;

typedef struct {
    /* Hardware identity */
    char device_name[48];
    char soc_label[48];
    char kernel[32];
    char governor[24];
    char bat_status[20];
    char bat_name[24];
    char gpu_name[28];
    int ncores;
    /* Live metrics */
    int cpu_pct;
    int cpu_mhz;
    int mem_total_kb;
    int mem_avail_kb;
    int mem_free_kb;
    int mem_cache_kb;
    int swap_total_kb;
    int swap_used_kb;
    int mem_pct;
    int gpu_pct;        /* -1 if sensor unavailable */
    int gpu_mhz;        /* -1 if unavailable */
    int bat_pct;        /* -1 if unavailable */
    int bat_mv;         /* -1 if unavailable */
    int bat_mw;         /* -1 if unavailable (signed) */
    int temp_mc;        /* -1 if unavailable (millidegrees C) */
    int temp_peak_mc;
    int uptime_sec;
    int proc_count;
    float load1;
    /* Previous CPU counters for delta */
    uint64_t prev_total;
    uint64_t prev_idle;
    /* 60-sample ring histories */
    int h_cpu[HIST_LEN];
    int h_mem[HIST_LEN];
    int h_gpu[HIST_LEN];
    int h_bat[HIST_LEN];
    int h_heat[HIST_LEN];
    int h_idx;
    /* Process list */
    ProcEntry procs[MAX_PROCS];
    int nprocs;
} SysMetrics;

static SysMetrics g_m;
static int g_tab = 0; /* 0=CPU 1=MEM 2=GPU 3=BAT 4=HEAT 5=TASKS */
static int g_proc_sel = 0;
static int g_proc_scroll = 0;
static int g_game_pid = 0;
static char g_toast[64] = "";
static uint64_t g_toast_until = 0;

/* Alpha-blend single pixel into g_buf */
static inline void tm_blend(int x, int y, AC c, int alpha) {
    if (x < 0 || x >= AW || y < 0 || y >= AH) return;
    uint32_t bg = g_buf[y * AW + x];
    int br = (bg >> 16) & 255, bgc = (bg >> 8) & 255, bb = bg & 255;
    int r = (br * (255 - alpha) + c.r * alpha) / 255;
    int g = (bgc * (255 - alpha) + c.g * alpha) / 255;
    int b = (bb * (255 - alpha) + c.b * alpha) / 255;
    g_buf[y * AW + x] = ((uint32_t)r << 16) | ((uint32_t)g << 8) | (uint32_t)b;
}

static void tm_line(int x0, int y0, int x1, int y1, AC c, int thick) {
    int dx = abs(x1 - x0), sx = x0 < x1 ? 1 : -1;
    int dy = -abs(y1 - y0), sy = y0 < y1 ? 1 : -1;
    int err = dx + dy;
    for (;;) {
        arc_rect(x0, y0, thick, thick, c);
        if (x0 == x1 && y0 == y1) break;
        int e2 = 2 * err;
        if (e2 >= dy) { err += dy; x0 += sx; }
        if (e2 <= dx) { err += dx; y0 += sy; }
    }
}

static void tm_box(int x, int y, int w, int h, AC fill, AC border) {
    arc_rect(x, y, w, h, border);
    arc_rect(x + 1, y + 1, w - 2, h - 2, fill);
}

static void read_first_line(const char *path, char *out, size_t n) {
    out[0] = 0;
    FILE *f = fopen(path, "r");
    if (!f) return;
    if (fgets(out, (int)n, f)) {
        size_t L = strlen(out);
        while (L > 0 && (out[L - 1] == '\n' || out[L - 1] == '\r' || out[L - 1] == ' ')) out[--L] = 0;
    }
    fclose(f);
}

static int read_first_int(const char *path, int defv) {
    char b[64];
    read_first_line(path, b, sizeof b);
    if (!b[0]) return defv;
    return atoi(b);
}

static void trim_trunc(char *dst, size_t cap, const char *src) {
    size_t i = 0;
    while (src[i] && i + 1 < cap) { dst[i] = src[i]; i++; }
    dst[i] = 0;
}

static void detect_hw(void) {
    struct utsname u;
    if (uname(&u) == 0) snprintf(g_m.kernel, sizeof g_m.kernel, "%.28s", u.release);
    else snprintf(g_m.kernel, sizeof g_m.kernel, "Linux");

    g_m.ncores = (int)sysconf(_SC_NPROCESSORS_ONLN);
    if (g_m.ncores < 1) g_m.ncores = 1;

    snprintf(g_m.device_name, sizeof g_m.device_name, "PROJECT ARCADIA");
    snprintf(g_m.soc_label, sizeof g_m.soc_label, "%dX CPU", g_m.ncores);
    snprintf(g_m.gpu_name, sizeof g_m.gpu_name, "NO SENSOR");

    /* Check console.conf (works across HiChip, RK3326, A33) */
    const char *confs[3] = { "/etc/arcadia/console.conf", "/storage/arcadia/etc/console.conf", "console.conf" };
    for (int i = 0; i < 3; i++) {
        FILE *f = fopen(confs[i], "r");
        if (!f) continue;
        char ln[128];
        while (fgets(ln, sizeof ln, f)) {
            char *eq = strchr(ln, '=');
            if (!eq) continue;
            *eq++ = 0;
            size_t L = strlen(eq);
            while (L > 0 && (eq[L - 1] == '\n' || eq[L - 1] == '\r')) eq[--L] = 0;
            if (!strcmp(ln, "device_name") || !strcmp(ln, "model")) trim_trunc(g_m.device_name, sizeof g_m.device_name, eq);
            else if (!strcmp(ln, "soc")) trim_trunc(g_m.soc_label, sizeof g_m.soc_label, eq);
            else if (!strcmp(ln, "gpu")) trim_trunc(g_m.gpu_name, sizeof g_m.gpu_name, eq);
        }
        fclose(f);
        break;
    }

    /* Fallback detection from device tree / arch */
    char dt[96];
    read_first_line("/proc/device-tree/model", dt, sizeof dt);
    if (strstr(dt, "RK3326") || strstr(dt, "rk3326") || strstr(dt, "R36")) {
        if (!strcmp(g_m.device_name, "PROJECT ARCADIA")) snprintf(g_m.device_name, sizeof g_m.device_name, "R36S RK3326");
        if (strstr(g_m.soc_label, "CPU")) snprintf(g_m.soc_label, sizeof g_m.soc_label, "RK3326 4X A35");
        if (!strcmp(g_m.gpu_name, "NO SENSOR")) snprintf(g_m.gpu_name, sizeof g_m.gpu_name, "MALI-G31 MP2");
    } else if (strstr(dt, "sun8i") || strstr(dt, "A33") || strstr(dt, "a33") || strstr(dt, "GA36")) {
        if (!strcmp(g_m.device_name, "PROJECT ARCADIA")) snprintf(g_m.device_name, sizeof g_m.device_name, "GA36 ALLWINNER A33");
        if (strstr(g_m.soc_label, "CPU")) snprintf(g_m.soc_label, sizeof g_m.soc_label, "A33 4X CORTEX-A7");
        if (!strcmp(g_m.gpu_name, "NO SENSOR")) snprintf(g_m.gpu_name, sizeof g_m.gpu_name, "MALI-400 MP2");
    } else {
        #if defined(__mips__)
        if (!strcmp(g_m.device_name, "PROJECT ARCADIA")) snprintf(g_m.device_name, sizeof g_m.device_name, "R36S V2.7 E3100");
        if (strstr(g_m.soc_label, "CPU")) snprintf(g_m.soc_label, sizeof g_m.soc_label, "HICHIP E3100 74KC");
        if (!strcmp(g_m.gpu_name, "NO SENSOR")) snprintf(g_m.gpu_name, sizeof g_m.gpu_name, "SOFTWARE FB0");
        #endif
    }
    g_m.gpu_pct = -1;
    g_m.gpu_mhz = -1;
    g_m.bat_pct = -1;
    g_m.bat_mv = -1;
    g_m.bat_mw = -1;
    g_m.temp_mc = -1;
    g_m.temp_peak_mc = -1;
}

static int proc_cmp_rss(const void *a, const void *b) {
    return ((const ProcEntry *)b)->rss_kb - ((const ProcEntry *)a)->rss_kb;
}

static void sample_procs(void) {
    DIR *dir = opendir("/proc");
    if (!dir) return;
    int n = 0, total = 0;
    struct dirent *de;
    while ((de = readdir(dir)) != NULL) {
        if (!isdigit((unsigned char)de->d_name[0])) continue;
        total++;
        if (n >= MAX_PROCS) continue;
        int pid = atoi(de->d_name);
        char sp[64];
        snprintf(sp, sizeof sp, "/proc/%d/status", pid);
        FILE *f = fopen(sp, "r");
        if (!f) continue;
        ProcEntry pe;
        memset(&pe, 0, sizeof pe);
        pe.pid = pid;
        pe.state = '?';
        char ln[128];
        while (fgets(ln, sizeof ln, f)) {
            if (!strncmp(ln, "Name:\t", 6)) {
                size_t L = strlen(ln + 6);
                while (L > 0 && (ln[6 + L - 1] == '\n' || ln[6 + L - 1] == '\r')) L--;
                if (L > 22) L = 22;
                memcpy(pe.name, ln + 6, L);
                pe.name[L] = 0;
            } else if (!strncmp(ln, "State:\t", 7)) {
                pe.state = ln[7];
            } else if (!strncmp(ln, "VmRSS:", 6)) {
                pe.rss_kb = atoi(ln + 6);
                break;
            }
        }
        fclose(f);
        if (pe.rss_kb > 0 || pid == g_game_pid) {
            g_m.procs[n++] = pe;
        }
    }
    closedir(dir);
    qsort(g_m.procs, (size_t)n, sizeof(ProcEntry), proc_cmp_rss);
    g_m.nprocs = n;
    g_m.proc_count = total;
    if (g_proc_sel >= g_m.nprocs) g_proc_sel = g_m.nprocs > 0 ? g_m.nprocs - 1 : 0;
}

static void push_hist(int *arr, int val) {
    if (val < 0) val = 0;
    if (val > 100) val = 100;
    arr[g_m.h_idx] = val;
}

static void sample_metrics(void) {
    /* 1. CPU % */
    FILE *f = fopen("/proc/stat", "r");
    if (f) {
        char lbl[16];
        uint64_t u=0, ni=0, s=0, id=0, io=0, irq=0, sirq=0, st=0;
        if (fscanf(f, "%15s %llu %llu %llu %llu %llu %llu %llu %llu",
                   lbl,
                   (unsigned long long *)&u, (unsigned long long *)&ni,
                   (unsigned long long *)&s, (unsigned long long *)&id,
                   (unsigned long long *)&io, (unsigned long long *)&irq,
                   (unsigned long long *)&sirq, (unsigned long long *)&st) >= 5) {
            uint64_t idle = id + io;
            uint64_t tot = u + ni + s + idle + irq + sirq + st;
            uint64_t dt = tot - g_m.prev_total;
            uint64_t di = idle - g_m.prev_idle;
            if (g_m.prev_total > 0 && dt > 0) {
                int pct = (int)((dt - di) * 100ULL / dt);
                if (pct < 0) pct = 0;
                if (pct > 100) pct = 100;
                g_m.cpu_pct = pct;
            }
            g_m.prev_total = tot;
            g_m.prev_idle = idle;
        }
        fclose(f);
    }

    /* CPU freq & governor */
    int khz = read_first_int("/sys/devices/system/cpu/cpu0/cpufreq/scaling_cur_freq", 0);
    if (khz <= 0) khz = read_first_int("/sys/devices/system/cpu/cpufreq/policy0/scaling_cur_freq", 0);
    g_m.cpu_mhz = khz > 0 ? khz / 1000 : 0;
    read_first_line("/sys/devices/system/cpu/cpu0/cpufreq/scaling_governor", g_m.governor, sizeof g_m.governor);
    if (!g_m.governor[0]) snprintf(g_m.governor, sizeof g_m.governor, "DEFAULT");

    /* 2. Memory */
    f = fopen("/proc/meminfo", "r");
    if (f) {
        char ln[128];
        int buffers = 0, cached = 0, sw_free = 0;
        g_m.mem_avail_kb = -1;
        while (fgets(ln, sizeof ln, f)) {
            int val = 0;
            if (sscanf(ln, "MemTotal: %d", &val) == 1) g_m.mem_total_kb = val;
            else if (sscanf(ln, "MemFree: %d", &val) == 1) g_m.mem_free_kb = val;
            else if (sscanf(ln, "MemAvailable: %d", &val) == 1) g_m.mem_avail_kb = val;
            else if (sscanf(ln, "Buffers: %d", &val) == 1) buffers = val;
            else if (sscanf(ln, "Cached: %d", &val) == 1) cached = val;
            else if (sscanf(ln, "SwapTotal: %d", &val) == 1) g_m.swap_total_kb = val;
            else if (sscanf(ln, "SwapFree: %d", &val) == 1) sw_free = val;
        }
        fclose(f);
        g_m.mem_cache_kb = buffers + cached;
        if (g_m.mem_avail_kb < 0) g_m.mem_avail_kb = g_m.mem_free_kb + g_m.mem_cache_kb;
        g_m.swap_used_kb = g_m.swap_total_kb - sw_free;
        if (g_m.swap_used_kb < 0) g_m.swap_used_kb = 0;
        if (g_m.mem_total_kb > 0) {
            int used = g_m.mem_total_kb - g_m.mem_avail_kb;
            if (used < 0) used = 0;
            g_m.mem_pct = (int)((int64_t)used * 100 / g_m.mem_total_kb);
        }
    }

    /* Uptime + load */
    f = fopen("/proc/uptime", "r");
    if (f) { double up = 0; if (fscanf(f, "%lf", &up) == 1) g_m.uptime_sec = (int)up; fclose(f); }
    f = fopen("/proc/loadavg", "r");
    if (f) { float l1 = 0; if (fscanf(f, "%f", &l1) == 1) g_m.load1 = l1; fclose(f); }

    /* 3. GPU load (RK3326 Mali / panfrost / devfreq) */
    g_m.gpu_pct = -1;
    g_m.gpu_mhz = -1;
    static const char *gpu_paths[] = {
        "/sys/class/devfreq/ff400000.gpu/load",
        "/sys/class/misc/mali0/device/utilisation",
        "/sys/class/devfreq/gpu/load",
        NULL
    };
    for (int i = 0; gpu_paths[i]; i++) {
        char b[64];
        read_first_line(gpu_paths[i], b, sizeof b);
        if (b[0]) {
            int v = atoi(b);
            if (v >= 0 && v <= 100) { g_m.gpu_pct = v; break; }
        }
    }
    int ghz = read_first_int("/sys/class/devfreq/ff400000.gpu/cur_freq", 0);
    if (ghz > 0) g_m.gpu_mhz = ghz / 1000000;

    /* 4. Battery */
    g_m.bat_pct = -1;
    g_m.bat_mv = -1;
    g_m.bat_mw = -1;
    g_m.bat_status[0] = 0;
    DIR *ps = opendir("/sys/class/power_supply");
    if (ps) {
        struct dirent *de;
        while ((de = readdir(ps)) != NULL) {
            if (de->d_name[0] == '.') continue;
            char tp[128], tval[32];
            snprintf(tp, sizeof tp, "/sys/class/power_supply/%s/type", de->d_name);
            read_first_line(tp, tval, sizeof tval);
            if (!strcasecmp(tval, "Battery")) {
                char p[160];
                snprintf(g_m.bat_name, sizeof g_m.bat_name, "%.22s", de->d_name);
                snprintf(p, sizeof p, "/sys/class/power_supply/%s/capacity", de->d_name);
                int cap = read_first_int(p, -1);
                if (cap >= 0 && cap <= 100) g_m.bat_pct = cap;
                snprintf(p, sizeof p, "/sys/class/power_supply/%s/status", de->d_name);
                read_first_line(p, g_m.bat_status, sizeof g_m.bat_status);
                snprintf(p, sizeof p, "/sys/class/power_supply/%s/voltage_now", de->d_name);
                int uv = read_first_int(p, -1);
                if (uv > 0) g_m.bat_mv = uv / 1000;
                snprintf(p, sizeof p, "/sys/class/power_supply/%s/current_now", de->d_name);
                int ua = read_first_int(p, 0);
                if (g_m.bat_mv > 0 && ua != 0) g_m.bat_mw = (int)((int64_t)g_m.bat_mv * (ua / 1000) / 1000);
                break;
            }
        }
        closedir(ps);
    }

    /* 5. Thermal */
    int best_t = -1;
    for (int i = 0; i < 6; i++) {
        char p[96];
        snprintf(p, sizeof p, "/sys/class/thermal/thermal_zone%d/temp", i);
        int tv = read_first_int(p, -999);
        if (tv == -999) continue;
        if (tv > 0 && tv < 150) tv *= 1000; /* some sunxi 3.4 kernels report C instead of mC */
        if (tv > best_t && tv < 150000) best_t = tv;
    }
    g_m.temp_mc = best_t;
    if (best_t > g_m.temp_peak_mc) g_m.temp_peak_mc = best_t;

    /* Advance 60-sample history ring */
    g_m.h_idx = (g_m.h_idx + 1) % HIST_LEN;
    push_hist(g_m.h_cpu, g_m.cpu_pct);
    push_hist(g_m.h_mem, g_m.mem_pct);
    push_hist(g_m.h_gpu, g_m.gpu_pct >= 0 ? g_m.gpu_pct : 0);
    push_hist(g_m.h_bat, g_m.bat_pct >= 0 ? g_m.bat_pct : 0);
    int heat_pct = (g_m.temp_mc >= 0) ? (g_m.temp_mc / 1000) : 0; /* 0..100 C maps cleanly */
    push_hist(g_m.h_heat, heat_pct);

    sample_procs();
}

static void draw_graph(int x, int y, int w, int h, const int *hist, AC color, int filled) {
    tm_box(x, y, w, h, C_PANEL, C_BORDER);
    /* Gridlines (25%, 50%, 75%) */
    for (int i = 1; i <= 3; i++) {
        int gy = y + h - (h * i) / 4;
        arc_rect(x + 1, gy, w - 2, 1, C_GRID);
    }
    for (int i = 1; i <= 5; i++) {
        int gx = x + (w * i) / 6;
        arc_rect(gx, y + 1, 1, h - 2, C_GRID);
    }
    int prev_x = -1, prev_y = -1;
    int inner_h = h - 6;
    for (int i = 0; i < HIST_LEN; i++) {
        int idx = (g_m.h_idx + 1 + i) % HIST_LEN;
        int v = hist[idx];
        if (v < 0) v = 0;
        if (v > 100) v = 100;
        int px = x + 3 + (i * (w - 7)) / (HIST_LEN - 1);
        int py = y + h - 3 - (v * inner_h) / 100;
        if (filled && prev_x >= 0) {
            int start_x = (i == 1) ? prev_x : (prev_x + 1);
            for (int fx = start_x; fx <= px; fx++) {
                float t = (px > prev_x) ? (float)(fx - prev_x) / (float)(px - prev_x) : 1.0f;
                int fy = (int)(prev_y + (py - prev_y) * t);
                for (int yy = fy; yy < y + h - 2; yy++) {
                    tm_blend(fx, yy, color, 52);
                }
            }
        }
        if (prev_x >= 0) {
            tm_line(prev_x, prev_y, px, py, color, filled ? 2 : 1);
        }
        prev_x = px;
        prev_y = py;
    }
}

static void draw_stat(int x, int y, const char *label, const char *val, AC vc) {
    arc_text(x, y, label, 1, C_MUTED);
    arc_text(x, y + 13, val, 2, vc);
}

static void draw_sidebar_card(int idx, int y, const char *name, const char *sub, const int *hist, AC col, int has_graph) {
    int active = (g_tab == idx);
    AC bg = active ? C_CARD_HI : C_CARD;
    AC bd = active ? col : C_BORDER;
    tm_box(10, y, 160, 56, bg, bd);
    if (active) arc_rect(10, y, 4, 56, col);
    if (has_graph) {
        draw_graph(18, y + 10, 48, 36, hist, col, 1);
        arc_text(74, y + 12, name, 1, active ? C_TEXT : C_MUTED);
        arc_text(74, y + 28, sub, 2, active ? col : C_TEXT);
    } else {
        arc_text(20, y + 12, name, 1, active ? C_TEXT : C_MUTED);
        arc_text(20, y + 28, sub, 2, active ? col : C_TEXT);
    }
}

static void render_ui(void) {
    arc_rect(0, 0, AW, AH, C_BG);

    /* Header */
    arc_rect(0, 0, AW, 38, C_TOP);
    arc_rect(0, 38, AW, 1, C_BORDER);
    arc_rect(12, 11, 14, 16, C_CPU);
    arc_rect(15, 14, 8, 10, C_TOP);
    arc_text(34, 12, g_m.device_name, 2, C_TEXT);

    char hdr_r[64];
    if (g_game_pid > 0) snprintf(hdr_r, sizeof hdr_r, "PAUSED PID %d", g_game_pid);
    else snprintf(hdr_r, sizeof hdr_r, "KERNEL %.18s", g_m.kernel);
    int hrw = (int)strlen(hdr_r) * 6;
    arc_text(AW - 14 - hrw, 15, hdr_r, 1, g_game_pid > 0 ? C_HEAT : C_MUTED);

    /* Left sidebar: 6 cards */
    char s_cpu[16], s_mem[16], s_gpu[16], s_bat[16], s_heat[16], s_tsk[16];
    snprintf(s_cpu, sizeof s_cpu, "%d%%", g_m.cpu_pct);
    snprintf(s_mem, sizeof s_mem, "%d%%", g_m.mem_pct);
    if (g_m.gpu_pct >= 0) snprintf(s_gpu, sizeof s_gpu, "%d%%", g_m.gpu_pct); else snprintf(s_gpu, sizeof s_gpu, "N/A");
    if (g_m.bat_pct >= 0) snprintf(s_bat, sizeof s_bat, "%d%%", g_m.bat_pct); else snprintf(s_bat, sizeof s_bat, "N/A");
    if (g_m.temp_mc >= 0) snprintf(s_heat, sizeof s_heat, "%dC", g_m.temp_mc / 1000); else snprintf(s_heat, sizeof s_heat, "N/A");
    snprintf(s_tsk, sizeof s_tsk, "%d", g_m.proc_count);

    draw_sidebar_card(0, 50,  "CPU",     s_cpu,  g_m.h_cpu,  C_CPU,  1);
    draw_sidebar_card(1, 114, "MEMORY",  s_mem,  g_m.h_mem,  C_MEM,  1);
    draw_sidebar_card(2, 178, "GPU",     s_gpu,  g_m.h_gpu,  C_GPU,  1);
    draw_sidebar_card(3, 242, "BATTERY", s_bat,  g_m.h_bat,  C_BAT,  1);
    draw_sidebar_card(4, 306, "HEAT",    s_heat, g_m.h_heat, C_HEAT, 1);
    draw_sidebar_card(5, 370, "TASKS",   s_tsk,  NULL,       C_TASK, 0);

    /* Right main pane */
    int rx = 186, rw = AW - rx - 14;
    char buf1[48], buf2[48], buf3[48], buf4[48];
    int hrs = g_m.uptime_sec / 3600, mins = (g_m.uptime_sec % 3600) / 60, secs = g_m.uptime_sec % 60;

    if (g_tab == 0) {
        arc_text(rx, 50, "CPU", 3, C_TEXT);
        arc_text(rx, 80, g_m.soc_label, 1, C_MUTED);
        arc_text(rx + rw - 24, 80, "100%", 1, C_MUTED);
        draw_graph(rx, 94, rw, 196, g_m.h_cpu, C_CPU, 1);
        arc_text(rx, 296, "60S", 1, C_MUTED);
        arc_text_c(rx + rw / 2, 296, s_cpu, 1, C_CPU);
        arc_text(rx + rw - 10, 296, "0S", 1, C_MUTED);

        snprintf(buf1, sizeof buf1, "%d%%", g_m.cpu_pct);
        if (g_m.cpu_mhz > 0) snprintf(buf2, sizeof buf2, "%.2f GHZ", g_m.cpu_mhz / 1000.0);
        else snprintf(buf2, sizeof buf2, "N/A");
        snprintf(buf3, sizeof buf3, "%d CORES", g_m.ncores);
        snprintf(buf4, sizeof buf4, "%d:%02d:%02d", hrs, mins, secs);
        draw_stat(rx,       322, "UTILIZATION", buf1, C_CPU);
        draw_stat(rx + 150, 322, "SPEED",       buf2, C_TEXT);
        draw_stat(rx + 300, 322, "GOVERNOR",    g_m.governor, C_TEXT);
        draw_stat(rx,       368, "TOPOLOGY",    buf3, C_TEXT);
        draw_stat(rx + 150, 368, "PROCESSES",   s_tsk, C_TEXT);
        draw_stat(rx + 300, 368, "UP TIME",     buf4, C_TEXT);
    } else if (g_tab == 1) {
        int tot_mb = g_m.mem_total_kb / 1024;
        int avail_mb = g_m.mem_avail_kb / 1024;
        int used_mb = tot_mb - avail_mb; if (used_mb < 0) used_mb = 0;
        int cache_mb = g_m.mem_cache_kb / 1024;
        int sw_tot = g_m.swap_total_kb / 1024;
        int sw_use = g_m.swap_used_kb / 1024;

        arc_text(rx, 50, "MEMORY", 3, C_TEXT);
        snprintf(buf1, sizeof buf1, "%d / %d MB", used_mb, tot_mb);
        arc_text(rx, 80, buf1, 1, C_MUTED);
        draw_graph(rx, 94, rw, 196, g_m.h_mem, C_MEM, 1);
        arc_text(rx, 296, "60S", 1, C_MUTED);
        arc_text_c(rx + rw / 2, 296, s_mem, 1, C_MEM);
        arc_text(rx + rw - 10, 296, "0S", 1, C_MUTED);

        snprintf(buf1, sizeof buf1, "%d MB", used_mb);
        snprintf(buf2, sizeof buf2, "%d MB", avail_mb);
        snprintf(buf3, sizeof buf3, "%d MB", cache_mb);
        snprintf(buf4, sizeof buf4, "%d/%d MB", sw_use, sw_tot);
        draw_stat(rx,       322, "IN USE",    buf1, C_MEM);
        draw_stat(rx + 150, 322, "AVAILABLE", buf2, C_TEXT);
        draw_stat(rx + 300, 322, "CACHED",    buf3, C_TEXT);
        draw_stat(rx,       368, "SWAP/ZRAM", buf4, C_TEXT);
        snprintf(buf1, sizeof buf1, "%d MB", g_m.mem_free_kb / 1024);
        draw_stat(rx + 150, 368, "FREE",      buf1, C_TEXT);
        snprintf(buf2, sizeof buf2, "%.2f", g_m.load1);
        draw_stat(rx + 300, 368, "LOAD 1M",   buf2, C_TEXT);
    } else if (g_tab == 2) {
        arc_text(rx, 50, "GPU", 3, C_TEXT);
        arc_text(rx, 80, g_m.gpu_name, 1, C_MUTED);
        draw_graph(rx, 94, rw, 196, g_m.h_gpu, C_GPU, 1);
        if (g_m.gpu_pct < 0) arc_text_c(rx + rw / 2, 186, "NO SYSFS GPU LOAD SENSOR", 1, C_MUTED);
        snprintf(buf1, sizeof buf1, g_m.gpu_pct >= 0 ? "%d%%" : "N/A", g_m.gpu_pct);
        snprintf(buf2, sizeof buf2, g_m.gpu_mhz > 0 ? "%d MHZ" : "N/A", g_m.gpu_mhz);
        draw_stat(rx,       322, "UTILIZATION", buf1, C_GPU);
        draw_stat(rx + 150, 322, "CLOCK",       buf2, C_TEXT);
        draw_stat(rx + 300, 322, "DEVICE",      g_m.gpu_name, C_TEXT);
    } else if (g_tab == 3) {
        arc_text(rx, 50, "BATTERY", 3, C_TEXT);
        arc_text(rx, 80, g_m.bat_name[0] ? g_m.bat_name : "NO BATTERY NODE", 1, C_MUTED);
        draw_graph(rx, 94, rw, 196, g_m.h_bat, C_BAT, 1);
        snprintf(buf1, sizeof buf1, g_m.bat_pct >= 0 ? "%d%%" : "N/A", g_m.bat_pct);
        snprintf(buf2, sizeof buf2, g_m.bat_mv > 0 ? "%.2f V" : "N/A", g_m.bat_mv / 1000.0);
        snprintf(buf3, sizeof buf3, g_m.bat_mw != -1 ? "%.2f W" : "N/A", g_m.bat_mw / 1000.0);
        draw_stat(rx,       322, "CHARGE",  buf1, C_BAT);
        draw_stat(rx + 150, 322, "STATUS",  g_m.bat_status[0] ? g_m.bat_status : "UNKNOWN", C_TEXT);
        draw_stat(rx + 300, 322, "VOLTAGE", buf2, C_TEXT);
        draw_stat(rx,       368, "POWER",   buf3, C_TEXT);
    } else if (g_tab == 4) {
        arc_text(rx, 50, "HEAT", 3, C_TEXT);
        arc_text(rx, 80, "THERMAL ZONES (0-100C)", 1, C_MUTED);
        draw_graph(rx, 94, rw, 196, g_m.h_heat, C_HEAT, 1);
        if (g_m.temp_mc < 0) arc_text_c(rx + rw / 2, 186, "NO THERMAL SENSOR", 1, C_MUTED);
        snprintf(buf1, sizeof buf1, g_m.temp_mc >= 0 ? "%.1f C" : "N/A", g_m.temp_mc / 1000.0);
        snprintf(buf2, sizeof buf2, g_m.temp_peak_mc >= 0 ? "%.1f C" : "N/A", g_m.temp_peak_mc / 1000.0);
        const char *cond = (g_m.temp_mc < 0) ? "UNKNOWN" : (g_m.temp_mc >= 75000 ? "HOT" : (g_m.temp_mc >= 58000 ? "WARM" : "COOL"));
        draw_stat(rx,       322, "CURRENT", buf1, C_HEAT);
        draw_stat(rx + 150, 322, "PEAK",    buf2, C_TEXT);
        draw_stat(rx + 300, 322, "STATUS",  cond, (g_m.temp_mc >= 75000) ? C_HEAT : C_CPU);
    } else {
        /* Tab 5: Live Processes / End Task */
        arc_text(rx, 50, "RUNNING TASKS", 2, C_TEXT);
        arc_text(rx + 8, 76, "PID     PROCESS                 MEM", 1, C_MUTED);
        arc_rect(rx, 89, rw, 1, C_BORDER);
        int rows = 11;
        if (g_proc_sel < g_proc_scroll) g_proc_scroll = g_proc_sel;
        if (g_proc_sel >= g_proc_scroll + rows) g_proc_scroll = g_proc_sel - rows + 1;
        for (int i = 0; i < rows && (g_proc_scroll + i) < g_m.nprocs; i++) {
            int idx = g_proc_scroll + i;
            ProcEntry *pe = &g_m.procs[idx];
            int ry = 96 + i * 28;
            int sel = (idx == g_proc_sel);
            int is_game = (g_game_pid > 0 && pe->pid == g_game_pid);
            if (sel) tm_box(rx, ry, rw, 25, C_CARD_HI, is_game ? C_HEAT : C_TASK);
            char mstr[16];
            if (pe->rss_kb >= 1024) snprintf(mstr, sizeof mstr, "%4d MB", pe->rss_kb / 1024);
            else snprintf(mstr, sizeof mstr, "%4d KB", pe->rss_kb);
            char row[64];
            snprintf(row, sizeof row, "%-6d  %-20.20s  %s", pe->pid, pe->name, mstr);
            arc_text(rx + 8, ry + 7, row, 1, is_game ? C_HEAT : (sel ? C_TEXT : C_MUTED));
        }
        arc_text(rx, 412, "L/R OR D-PAD SELECT   X END TASK", 1, C_TASK);
    }

    /* Toast banner */
    if (g_toast[0] && arc_ms() < g_toast_until) {
        tm_box(190, 410, 430, 26, C_CARD_HI, C_BAT);
        arc_text_c(405, 418, g_toast, 1, C_TEXT);
    }

    /* Footer */
    arc_rect(0, 444, AW, 36, C_TOP);
    arc_rect(0, 444, AW, 1, C_BORDER);
    if (g_game_pid > 0)
        arc_text(14, 458, "UP/DN TAB   A RESUME GAME   X END GAME   B CLOSE", 1, C_MUTED);
    else if (g_tab == 5)
        arc_text(14, 458, "UP/DN TASK   L1/R1 TAB   X END TASK   B/HOLD FN EXIT", 1, C_MUTED);
    else
        arc_text(14, 458, "UP/DN TAB   L1/R1 SWITCH   B / HOLD FN CLOSE", 1, C_MUTED);
}

static void show_toast(const char *msg) {
    snprintf(g_toast, sizeof g_toast, "%.62s", msg);
    g_toast_until = arc_ms() + 1800;
}

static int run_ui(void) {
    uint64_t next_sample = 0;
    uint64_t fn_down = 0;
    int fn_held = 0;
    int ret = 0;

    sample_metrics();
    usleep(120000);
    sample_metrics();

    for (;;) {
        uint64_t now = arc_ms();
        g_p_up = g_p_dn = g_p_lt = g_p_rt = 0;
        g_p_a = g_p_b = g_p_x = g_p_y = g_p_st = 0;
        g_p_l1 = g_p_r1 = g_p_l2 = g_p_r2 = 0;

        struct input_event ev;
        for (int i = 0; i < g_evn; i++) {
            while (read(g_ev[i], &ev, sizeof ev) == (ssize_t)sizeof ev) {
                if (ev.type == EV_KEY && ev.value != 2) {
                    int pr = (ev.value == 1);
                    if (ev.code == KEY_MENU || ev.code == BTN_MODE) {
                        fn_held = (ev.value != 0);
                        if (pr) fn_down = now;
                        else fn_down = 0;
                    } else if (ev.code == KEY_UP) { if (pr) g_p_up = 1; }
                    else if (ev.code == KEY_DOWN) { if (pr) g_p_dn = 1; }
                    else if (ev.code == KEY_TAB || ev.code == BTN_TL) { if (pr) g_p_l1 = 1; }
                    else if (ev.code == KEY_BACKSPACE || ev.code == BTN_TR) { if (pr) g_p_r1 = 1; }
                    else if (ev.code == KEY_LEFTCTRL || ev.code == KEY_Z || ev.code == BTN_EAST) { if (pr) g_p_a = 1; }
                    else if (ev.code == KEY_LEFTALT || ev.code == KEY_X || ev.code == BTN_SOUTH || ev.code == KEY_ESC) { if (pr) g_p_b = 1; }
                    else if (ev.code == KEY_SPACE || ev.code == KEY_A || ev.code == BTN_NORTH) { if (pr) g_p_x = 1; }
                }
            }
        }

        /* Close or return */
        if (g_p_b || g_p_a) { ret = 0; break; }
        if (fn_held && fn_down > 0 && now - fn_down >= 1500) { ret = 0; break; }

        /* Navigation */
        if (g_tab == 5) {
            if (g_p_up && g_proc_sel > 0) g_proc_sel--;
            if (g_p_dn && g_proc_sel + 1 < g_m.nprocs) g_proc_sel++;
            if (g_p_l1) g_tab = 4;
            if (g_p_r1) g_tab = 0;
        } else {
            if (g_p_up) g_tab = (g_tab + 5) % 6;
            if (g_p_dn) g_tab = (g_tab + 1) % 6;
            if (g_p_l1) g_tab = (g_tab + 5) % 6;
            if (g_p_r1) g_tab = (g_tab + 1) % 6;
        }

        /* End Task / End Game */
        if (g_p_x) {
            if (g_game_pid > 0 && g_tab != 5) {
                ret = EXIT_KILL_GAME;
                break;
            } else if (g_tab == 5 && g_proc_sel < g_m.nprocs) {
                int target = g_m.procs[g_proc_sel].pid;
                if (target <= 1 || target == getpid() || target == getppid()) {
                    show_toast("PROTECTED SYSTEM PROCESS");
                } else if (target == g_game_pid) {
                    ret = EXIT_KILL_GAME;
                    break;
                } else {
                    kill(target, SIGTERM);
                    show_toast("SENT SIGTERM TO PROCESS");
                    sample_procs();
                }
            }
        }

        if (now >= next_sample) {
            sample_metrics();
            next_sample = now + 1000;
        }
        render_ui();
        arc_present();
        usleep(50000);
    }
    return ret;
}

static void run_daemon(void) {
    uint64_t fn_down = 0;
    int fn_held = 0, fired = 0, chord = 0;
    for (;;) {
        uint64_t now = arc_ms();
        struct input_event ev;
        for (int i = 0; i < g_evn; i++) {
            while (read(g_ev[i], &ev, sizeof ev) == (ssize_t)sizeof ev) {
                if (ev.type == EV_KEY && ev.value != 2) {
                    if (ev.code == KEY_MENU || ev.code == BTN_MODE) {
                        if (ev.value == 1) { fn_held = 1; fn_down = now; chord = 0; fired = 0; }
                        else { fn_held = 0; fn_down = 0; chord = 0; fired = 0; }
                    } else if (ev.value == 1 && fn_held) {
                        chord = 1;
                    }
                }
            }
        }
        if (fn_held && !chord && !fired && fn_down > 0 && now - fn_down >= 3000) {
            fired = 1;
            run_ui();
        }
        usleep(50000);
    }
}

int main(int argc, char **argv) {
    int daemon_mode = 0;
    int preview_tab = -1;
    const char *preview_out = NULL;

    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--daemon")) daemon_mode = 1;
        else if (!strcmp(argv[i], "--game-pid") && i + 1 < argc) g_game_pid = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--preview") && i + 2 < argc) {
            preview_tab = atoi(argv[++i]);
            preview_out = argv[++i];
        }
    }

    memset(&g_m, 0, sizeof g_m);
    detect_hw();

    if (preview_tab >= 0 && preview_out) {
        /* Seed realistic 60s curve from real host metrics for clean preview render */
        sample_metrics();
        for (int i = 0; i < HIST_LEN; i++) {
            g_m.h_idx = i;
            g_m.h_cpu[i] = (g_m.cpu_pct + 12 + (i % 13 == 0 ? 22 : (i % 7) * 2)) % 68;
            g_m.h_mem[i] = g_m.mem_pct > 0 ? g_m.mem_pct : 44;
            g_m.h_gpu[i] = (g_m.gpu_pct >= 0) ? g_m.gpu_pct : 0;
            g_m.h_bat[i] = (g_m.bat_pct >= 0) ? g_m.bat_pct : 86;
            g_m.h_heat[i] = (g_m.temp_mc >= 0) ? g_m.temp_mc / 1000 : 41;
        }
        if (g_m.cpu_pct == 0) g_m.cpu_pct = 24;
        if (g_m.cpu_mhz == 0) g_m.cpu_mhz = 1200;
        g_tab = (preview_tab >= 0 && preview_tab <= 5) ? preview_tab : 0;
        render_ui();
        arc_dump_ppm(preview_out);
        return 0;
    }

    arc_init();
    int rc = 0;
    if (daemon_mode) run_daemon();
    else rc = run_ui();
    arc_shutdown();
    return rc;
}

/*
 * Project Arcadia — N64-Only Lightweight Watchdog Launcher (n64_watchdog.c)
 *
 * Strictly for HiChip E3100 N64 sessions (does NOT affect arcadia-home or other consoles).
 * Frees arcadia-home's entire RSS (wallpapers, icon/cover caches, font atlas) while N64 runs:
 *   1. Optionally drops Linux page/dentry/inode caches (/proc/sys/vm/drop_caches = 3)
 *   2. Optionally pauses idle USB MTP (usb-mtp.sh off) and restores it on exit
 *   3. Exports N64 runtime knobs (dual-res 320x240/240x180, dynamic 24 FPS, AUDIO_OFF)
 *   4. Launches the N64 binary directly via fork() + execv()
 *   5. Monitors /dev/input/event* for SELECT+START (120 ms hold debounce):
 *        sends SIGTERM first (1.5s grace to flush saves), then SIGKILL if stuck
 *   6. execv()s arcadia-home right back cleanly on exit
 *
 * Zero external dependencies, no fonts/images/heap allocations.
 */
#define _DEFAULT_SOURCE
#define _POSIX_C_SOURCE 200809L

#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#ifdef __linux__
#include <dirent.h>
#include <linux/input.h>
#include <poll.h>
#endif

#define MAX_EV_FDS   16
#define HOLD_MS      120u
#define TERM_GRACE_MS 1500u

#ifndef N64WD_SELFTEST
static volatile sig_atomic_t g_got_sig = 0;

static void on_sig(int s) { g_got_sig = (sig_atomic_t)s; }

static uint64_t now_ms(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000ULL + (uint64_t)(ts.tv_nsec / 1000000L);
}

static void drop_caches_safe(void) {
#ifdef __linux__
    sync();
    int fd = open("/proc/sys/vm/drop_caches", O_WRONLY | O_CLOEXEC);
    if (fd >= 0) {
        ssize_t n = write(fd, "3\n", 2);
        (void)n;
        close(fd);
    }
#endif
}

static void run_mtp_cmd(const char *arg) {
#ifdef __linux__
    const char *mtp = "/usr/local/lib/nzeus/usbmtp/usb-mtp.sh";
    if (access(mtp, R_OK) != 0) return;
    pid_t p = fork();
    if (p == 0) {
        execl("/bin/sh", "sh", mtp, arg, (char *)NULL);
        _exit(127);
    }
    if (p > 0) {
        int st = 0;
        waitpid(p, &st, 0);
    }
#else
    (void)arg;
#endif
}

static void terminate_child(pid_t pid) {
    uint64_t deadline;
    int st = 0;
    if (pid <= 0) return;
    kill(pid, SIGTERM);
    deadline = now_ms() + TERM_GRACE_MS;
    while (now_ms() < deadline) {
        if (waitpid(pid, &st, WNOHANG) != 0) return;
        struct timespec req = { 0, 25000000L }; /* 25 ms */
        nanosleep(&req, NULL);
    }
    kill(pid, SIGKILL);
    waitpid(pid, &st, 0);
}

#ifdef __linux__
static int open_input_fds(int fds[MAX_EV_FDS]) {
    DIR *d = opendir("/dev/input");
    struct dirent *de;
    int count = 0;
    if (!d) return 0;
    while ((de = readdir(d)) != NULL && count < MAX_EV_FDS) {
        char path[64];
        int fd;
        if (strncmp(de->d_name, "event", 5) != 0) continue;
        snprintf(path, sizeof(path), "/dev/input/%s", de->d_name);
        fd = open(path, O_RDONLY | O_NONBLOCK | O_CLOEXEC);
        if (fd >= 0) fds[count++] = fd;
    }
    closedir(d);
    return count;
}

static void close_input_fds(int fds[MAX_EV_FDS], int count) {
    int i;
    for (i = 0; i < count; i++) close(fds[i]);
}
#endif

static void usage(const char *prog) {
    fprintf(stderr,
        "Usage: %s [--drop-caches] [--pause-mtp] [--audio-off] [--home PATH] -- <game-bin> [args...]\n"
        "N64-only lightweight watchdog: frees arcadia-home RSS while keeping SELECT+START exit.\n",
        prog);
}
#endif

/* Pure chord hold check (shared with self-test). */
int n64wd_chord_triggered(int sel_held, int start_held, uint64_t tnow, uint64_t *chord_start_ms) {
    if (sel_held && start_held) {
        if (*chord_start_ms == 0) *chord_start_ms = tnow;
        return (tnow - *chord_start_ms) >= HOLD_MS;
    }
    *chord_start_ms = 0;
    return 0;
}

#ifdef N64WD_SELFTEST
int main(void) {
    uint64_t cs = 0;
    if (n64wd_chord_triggered(1, 0, 1000, &cs) != 0) return 1;
    if (n64wd_chord_triggered(1, 1, 1000, &cs) != 0) return 2;
    if (n64wd_chord_triggered(1, 1, 1090, &cs) != 0) return 3;
    if (n64wd_chord_triggered(1, 1, 1125, &cs) != 1) return 4;
    if (n64wd_chord_triggered(0, 1, 1200, &cs) != 0 || cs != 0) return 5;
    printf("PASS: n64_watchdog chord debounce (120 ms hold)\n");
    return 0;
}
#else
int main(int argc, char **argv) {
    int do_drop_caches = 0;
    int do_pause_mtp = 0;
    int do_audio_off = 0;
    const char *home_bin = NULL;
    int cmd_idx = -1;
    int i;
    pid_t child;
    int st = 0;

    for (i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--")) { cmd_idx = i + 1; break; }
        else if (!strcmp(argv[i], "--drop-caches")) do_drop_caches = 1;
        else if (!strcmp(argv[i], "--pause-mtp")) do_pause_mtp = 1;
        else if (!strcmp(argv[i], "--audio-off")) do_audio_off = 1;
        else if (!strcmp(argv[i], "--home") && i + 1 < argc) home_bin = argv[++i];
        else { usage(argv[0]); return 2; }
    }
    if (cmd_idx < 0 || cmd_idx >= argc) { usage(argv[0]); return 2; }

    signal(SIGTERM, on_sig);
    signal(SIGINT, on_sig);

    /* Free memory strictly for this N64 session */
    if (do_pause_mtp) run_mtp_cmd("off");
    if (do_drop_caches) drop_caches_safe();

    /* Export locked/default N64 LAB runtime environment */
    setenv("ARCADIA_N64_RES_DEFAULT", "320x240", 1);
    setenv("ARCADIA_N64_RES_ALT", "240x180", 1);
    setenv("ARCADIA_N64_FPS_DEFAULT", "24", 1);
    setenv("ARCADIA_N64_AUDIO_OFF", do_audio_off ? "1" : "0", 1);

    child = fork();
    if (child < 0) {
        if (do_pause_mtp) run_mtp_cmd("on");
        perror("fork");
        return 1;
    }
    if (child == 0) {
        execv(argv[cmd_idx], &argv[cmd_idx]);
        perror("execv game");
        _exit(127);
    }

#ifdef __linux__
    {
        int ev_fds[MAX_EV_FDS];
        int ev_n = open_input_fds(ev_fds);
        struct pollfd pfds[MAX_EV_FDS];
        int sel_held = 0, st_held = 0;
        uint64_t chord_start = 0;

        for (i = 0; i < ev_n; i++) {
            pfds[i].fd = ev_fds[i];
            pfds[i].events = POLLIN;
        }

        while (waitpid(child, &st, WNOHANG) == 0) {
            int pr;
            if (g_got_sig) { terminate_child(child); break; }
            if (ev_n > 0) {
                pr = poll(pfds, (nfds_t)ev_n, 40);
                if (pr > 0) {
                    for (i = 0; i < ev_n; i++) {
                        struct input_event ev;
                        if (!(pfds[i].revents & POLLIN)) continue;
                        while (read(ev_fds[i], &ev, sizeof(ev)) == (ssize_t)sizeof(ev)) {
                            if (ev.type == EV_KEY && ev.value != 2) {
                                if (ev.code == KEY_ESC) sel_held = (ev.value != 0);
                                if (ev.code == KEY_ENTER) st_held = (ev.value != 0);
                            }
                        }
                    }
                }
            } else {
                struct timespec req = { 0, 50000000L };
                nanosleep(&req, NULL);
            }
            if (n64wd_chord_triggered(sel_held, st_held, now_ms(), &chord_start)) {
                terminate_child(child);
                break;
            }
        }
        close_input_fds(ev_fds, ev_n);
    }
#else
    waitpid(child, &st, 0);
#endif

    if (do_pause_mtp) run_mtp_cmd("on");

    if (home_bin && access(home_bin, X_OK) == 0) {
        char *hargv[] = { (char *)home_bin, NULL };
        execv(home_bin, hargv);
    }
    return WIFEXITED(st) ? WEXITSTATUS(st) : 0;
}
#endif

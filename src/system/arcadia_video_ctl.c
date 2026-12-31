/*
 * Project Arcadia — Zero-Python Video Control Bridge (arcadia_video_ctl.c)
 *
 * Replaces slow/heavy python3 nzeus-video-input.py during MPlayer playback:
 *   - Saves ~15 MB RAM + eliminates Python GC pauses on 128 MB E3100 (reduces frame drops)
 *   - Hold-to-fast-forward: RIGHT / R1 / R2 sends immediate seek +10s, repeats every 250 ms
 *   - Hold-to-rewind:       LEFT  / L1 / L2 sends immediate seek -10s, repeats every 250 ms
 *   - A / START:            toggle pause
 *   - B / SELECT+START:     clean quit (lets MPlayer flush final timestamp for Continue Watching)
 *   - VOL+ / VOL-:          live volume +10 / -10 directly to MPlayer FIFO
 */
#define _POSIX_C_SOURCE 200809L

#include <dirent.h>
#include <fcntl.h>
#include <linux/input.h>
#include <poll.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#define MAX_EV_FDS   16
#define SEEK_REP_MS  250u
#define SEEK_HOLD_MS 220u

static volatile sig_atomic_t g_stop = 0;
static void on_sig(int s) { (void)s; g_stop = 1; }

static uint64_t now_ms(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000ULL + (uint64_t)(ts.tv_nsec / 1000000L);
}

static void send_cmd(int fifo_fd, const char *cmd) {
    if (fifo_fd < 0 || !cmd) return;
    size_t len = strlen(cmd);
    ssize_t n = write(fifo_fd, cmd, len);
    (void)n;
}

static int open_inputs(int fds[MAX_EV_FDS]) {
    DIR *d = opendir("/dev/input");
    struct dirent *de;
    int n = 0;
    if (!d) return 0;
    while ((de = readdir(d)) != NULL && n < MAX_EV_FDS) {
        char path[64];
        int fd;
        if (strncmp(de->d_name, "event", 5) != 0) continue;
        snprintf(path, sizeof(path), "/dev/input/%s", de->d_name);
        fd = open(path, O_RDONLY | O_NONBLOCK | O_CLOEXEC);
        if (fd >= 0) fds[n++] = fd;
    }
    closedir(d);
    return n;
}

int main(int argc, char **argv) {
    const char *fifo_path;
    int fifo_fd = -1;
    int ev_fds[MAX_EV_FDS];
    struct pollfd pfds[MAX_EV_FDS];
    int ev_n, i;
    int sel_held = 0, st_held = 0;
    int seek_dir = 0; /* -1 = back, +1 = fwd */
    int seek_key = 0;
    uint64_t seek_next_ms = 0;
    int vol_dir = 0;
    uint64_t vol_next_ms = 0;
    int rc = 0;

    if (argc < 2) {
        fprintf(stderr, "Usage: %s <mplayer-fifo>\n", argv[0]);
        return 2;
    }
    fifo_path = argv[1];
    signal(SIGTERM, on_sig);
    signal(SIGINT, on_sig);
    signal(SIGPIPE, SIG_IGN);

    /* Wait briefly for MPlayer to open the read end of the FIFO. */
    for (i = 0; i < 40 && !g_stop; i++) {
        fifo_fd = open(fifo_path, O_WRONLY | O_NONBLOCK);
        if (fifo_fd >= 0) break;
        struct timespec req = { 0, 50000000L };
        nanosleep(&req, NULL);
    }
    if (fifo_fd < 0) return 1;

    ev_n = open_inputs(ev_fds);
    for (i = 0; i < ev_n; i++) {
        pfds[i].fd = ev_fds[i];
        pfds[i].events = POLLIN;
    }

    while (!g_stop) {
        uint64_t tnow = now_ms();
        int timeout = (seek_dir != 0 || vol_dir != 0) ? 40 : 80;
        if (ev_n > 0 && poll(pfds, (nfds_t)ev_n, timeout) > 0) {
            for (i = 0; i < ev_n; i++) {
                struct input_event ev;
                if (!(pfds[i].revents & POLLIN)) continue;
                while (read(ev_fds[i], &ev, sizeof(ev)) == (ssize_t)sizeof(ev)) {
                    int c, down;
                    if (ev.type != EV_KEY || ev.value == 2) continue;
                    c = ev.code;
                    down = (ev.value != 0);
                    tnow = now_ms();

                    if (c == KEY_ESC) sel_held = down;
                    else if (c == KEY_ENTER) {
                        st_held = down;
                        if (down && !sel_held) send_cmd(fifo_fd, "pause\n");
                    } else if (c == KEY_LEFTCTRL && down) {
                        send_cmd(fifo_fd, "pause\n");
                    } else if (c == KEY_LEFTALT && down) {
                        send_cmd(fifo_fd, "quit\n");
                        g_stop = 1;
                        rc = 0;
                        break;
                    } else if (c == KEY_RIGHT || c == KEY_BACKSPACE || c == KEY_PAGEDOWN) {
                        if (down) {
                            send_cmd(fifo_fd, "seek +10 0\n");
                            seek_dir = 1;
                            seek_key = c;
                            seek_next_ms = tnow + SEEK_HOLD_MS;
                        } else if (seek_key == c) {
                            seek_dir = 0;
                            seek_key = 0;
                        }
                    } else if (c == KEY_LEFT || c == KEY_TAB || c == KEY_PAGEUP) {
                        if (down) {
                            send_cmd(fifo_fd, "seek -10 0\n");
                            seek_dir = -1;
                            seek_key = c;
                            seek_next_ms = tnow + SEEK_HOLD_MS;
                        } else if (seek_key == c) {
                            seek_dir = 0;
                            seek_key = 0;
                        }
                    } else if (c == KEY_VOLUMEUP) {
                        if (down) {
                            send_cmd(fifo_fd, "volume +10\n");
                            vol_dir = 1;
                            vol_next_ms = tnow + 240;
                        } else if (vol_dir == 1) {
                            vol_dir = 0;
                        }
                    } else if (c == KEY_VOLUMEDOWN) {
                        if (down) {
                            send_cmd(fifo_fd, "volume -10\n");
                            vol_dir = -1;
                            vol_next_ms = tnow + 240;
                        } else if (vol_dir == -1) {
                            vol_dir = 0;
                        }
                    }
                    if (sel_held && st_held) {
                        send_cmd(fifo_fd, "quit\n");
                        g_stop = 1;
                        rc = 0;
                        break;
                    }
                }
            }
        } else if (ev_n == 0) {
            struct timespec req = { 0, 50000000L };
            nanosleep(&req, NULL);
        }

        tnow = now_ms();
        if (!g_stop && seek_dir != 0 && tnow >= seek_next_ms) {
            send_cmd(fifo_fd, seek_dir > 0 ? "seek +10 0\n" : "seek -10 0\n");
            seek_next_ms = tnow + SEEK_REP_MS;
        }
        if (!g_stop && vol_dir != 0 && tnow >= vol_next_ms) {
            send_cmd(fifo_fd, vol_dir > 0 ? "volume +10\n" : "volume -10\n");
            vol_next_ms = tnow + 140;
        }
    }

    for (i = 0; i < ev_n; i++) close(ev_fds[i]);
    if (fifo_fd >= 0) close(fifo_fd);
    return rc;
}

/* 2048.c - Native pure-C 2048 for Arcadia OS (640x480 /dev/fb0) */
#include "arc_fb.h"

static int b[4][4];
static int score = 0, best = 0, over = 0;

static void spawn_tile(void) {
    int ex[16], ey[16], n = 0;
    for (int y = 0; y < 4; y++)
        for (int x = 0; x < 4; x++)
            if (!b[y][x]) { ex[n] = x; ey[n] = y; n++; }
    if (!n) return;
    int k = rand() % n;
    b[ey[k]][ex[k]] = (rand() % 10 == 0) ? 4 : 2;
}

static void reset_game(void) {
    memset(b, 0, sizeof b);
    score = 0; over = 0;
    spawn_tile(); spawn_tile();
}

static int can_move(void) {
    for (int y = 0; y < 4; y++)
        for (int x = 0; x < 4; x++) {
            if (!b[y][x]) return 1;
            if (x < 3 && b[y][x] == b[y][x + 1]) return 1;
            if (y < 3 && b[y][x] == b[y + 1][x]) return 1;
        }
    return 0;
}

static int slide_line(int *ln) {
    int tmp[4] = {0}, out[4] = {0}, m = 0, o = 0, moved = 0;
    for (int i = 0; i < 4; i++) if (ln[i]) tmp[m++] = ln[i];
    for (int i = 0; i < m; i++) {
        if (i + 1 < m && tmp[i] == tmp[i + 1]) {
            out[o++] = tmp[i] * 2;
            score += tmp[i] * 2;
            i++;
        } else out[o++] = tmp[i];
    }
    for (int i = 0; i < 4; i++) {
        if (ln[i] != out[i]) moved = 1;
        ln[i] = out[i];
    }
    return moved;
}

static void do_move(int dir) {
    if (over) return;
    int moved = 0, ln[4];
    if (dir == 0) { /* left */
        for (int y = 0; y < 4; y++) { for (int x = 0; x < 4; x++) ln[x] = b[y][x]; moved |= slide_line(ln); for (int x = 0; x < 4; x++) b[y][x] = ln[x]; }
    } else if (dir == 1) { /* right */
        for (int y = 0; y < 4; y++) { for (int x = 0; x < 4; x++) ln[x] = b[y][3 - x]; moved |= slide_line(ln); for (int x = 0; x < 4; x++) b[y][3 - x] = ln[x]; }
    } else if (dir == 2) { /* up */
        for (int x = 0; x < 4; x++) { for (int y = 0; y < 4; y++) ln[y] = b[y][x]; moved |= slide_line(ln); for (int y = 0; y < 4; y++) b[y][x] = ln[y]; }
    } else { /* down */
        for (int x = 0; x < 4; x++) { for (int y = 0; y < 4; y++) ln[y] = b[3 - y][x]; moved |= slide_line(ln); for (int y = 0; y < 4; y++) b[3 - y][x] = ln[y]; }
    }
    if (moved) {
        if (score > best) { best = score; arc_save_best("2048", best); }
        spawn_tile();
        if (!can_move()) over = 1;
    }
}

static AC tile_col(int v) {
    switch (v) {
        case 0:    return g_dark ? (AC){56, 56, 68} : (AC){212, 206, 194};
        case 2:    return (AC){255, 248, 224};
        case 4:    return (AC){255, 232, 160};
        case 8:    return (AC){255, 178, 102};
        case 16:   return (AC){255, 134, 88};
        case 32:   return (AC){255, 102, 102};
        case 64:   return (AC){236, 72, 92};
        case 128:  return (AC){78, 205, 196};
        case 256:  return (AC){56, 189, 248};
        case 512:  return (AC){167, 139, 250};
        case 1024: return (AC){163, 230, 53};
        default:   return (AC){255, 224, 71};
    }
}

int main(void) {
    arc_init();
    best = arc_load_best("2048");
    reset_game();
    while (!g_quit) {
        arc_poll();
        if (g_p_lt) do_move(0);
        if (g_p_rt) do_move(1);
        if (g_p_up) do_move(2);
        if (g_p_dn) do_move(3);
        if (g_p_a && over) reset_game();
        if (g_p_x) reset_game();

        AC bg = g_dark ? (AC){20, 20, 26} : (AC){255, 251, 240};
        AC ink = g_dark ? (AC){245, 242, 235} : (AC){17, 17, 17};
        AC board = g_dark ? (AC){34, 34, 42} : (AC){17, 17, 17};
        arc_clear(bg);

        arc_text(36, 26, "2048", 5, ink);
        arc_text(36, 72, "NATIVE C PORT", 1, (AC){10, 185, 230});

        arc_rrect(36, 114, 150, 62, 10, g_dark ? (AC){40, 40, 50} : (AC){255, 224, 71});
        arc_text(50, 124, "SCORE", 1, g_dark ? (AC){200, 200, 200} : (AC){17, 17, 17});
        char sbuf[24]; snprintf(sbuf, sizeof sbuf, "%d", score);
        arc_text(50, 142, sbuf, 3, g_dark ? (AC){255, 255, 255} : (AC){17, 17, 17});

        arc_rrect(36, 190, 150, 62, 10, g_dark ? (AC){40, 40, 50} : (AC){78, 205, 196});
        arc_text(50, 200, "BEST", 1, g_dark ? (AC){200, 200, 200} : (AC){17, 17, 17});
        snprintf(sbuf, sizeof sbuf, "%d", best);
        arc_text(50, 218, sbuf, 3, g_dark ? (AC){255, 255, 255} : (AC){17, 17, 17});

        arc_text(36, 300, "D-PAD: SLIDE", 1, ink);
        arc_text(36, 320, "X: NEW GAME", 1, ink);
        arc_text(36, 340, "SEL+ST: EXIT", 1, ink);

        int bx = 224, by = 36, cell = 90, gap = 10;
        arc_rrect(bx - 12, by - 12, cell * 4 + gap * 3 + 24, cell * 4 + gap * 3 + 24, 14, board);
        for (int y = 0; y < 4; y++) {
            for (int x = 0; x < 4; x++) {
                int v = b[y][x];
                int tx = bx + x * (cell + gap), ty = by + y * (cell + gap);
                arc_rrect(tx, ty, cell, cell, 9, tile_col(v));
                if (v) {
                    snprintf(sbuf, sizeof sbuf, "%d", v);
                    int sc = v >= 1000 ? 2 : (v >= 100 ? 3 : 4);
                    AC tc = (v <= 4 || v >= 1024) ? (AC){17, 17, 17} : (AC){255, 255, 255};
                    arc_text_c(tx + cell / 2, ty + cell / 2 - (7 * sc) / 2, sbuf, sc, tc);
                }
            }
        }
        if (over) {
            arc_rrect(250, 195, 340, 90, 12, (AC){255, 107, 107});
            arc_text_c(420, 212, "GAME OVER", 3, (AC){17, 17, 17});
            arc_text_c(420, 252, "PRESS A TO RETRY", 2, (AC){17, 17, 17});
        }
        arc_present();
        usleep(16000);
    }
    arc_shutdown();
    return 0;
}

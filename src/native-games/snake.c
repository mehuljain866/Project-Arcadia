/* snake.c - Native pure-C Arcade Snake (640x480 /dev/fb0) */
#include "arc_fb.h"

#define SW 30
#define SH 20
static int sx[SW * SH], sy[SW * SH], slen, dx, dy, ndx, ndy;
static int fx, fy, score, best, over, wrap = 1;

static void spawn_food(void) {
    for (int t = 0; t < 200; t++) {
        int x = rand() % SW, y = rand() % SH, hit = 0;
        for (int i = 0; i < slen; i++) if (sx[i] == x && sy[i] == y) { hit = 1; break; }
        if (!hit) { fx = x; fy = y; return; }
    }
}

static void reset_s(void) {
    slen = 4; dx = 1; dy = 0; ndx = 1; ndy = 0; score = 0; over = 0;
    for (int i = 0; i < slen; i++) { sx[i] = 10 - i; sy[i] = 10; }
    spawn_food();
}

int main(void) {
    arc_init();
    best = arc_load_best("snake");
    reset_s();
    uint64_t next_tick = arc_ms() + 130;
    while (!g_quit) {
        uint64_t now = arc_ms();
        arc_poll();
        if (over) {
            if (g_p_a || g_p_st) reset_s();
        } else {
            if (g_p_up && dy == 0) { ndx = 0; ndy = -1; }
            if (g_p_dn && dy == 0) { ndx = 0; ndy = 1; }
            if (g_p_lt && dx == 0) { ndx = -1; ndy = 0; }
            if (g_p_rt && dx == 0) { ndx = 1; ndy = 0; }
            if (g_p_x) wrap = !wrap;
            if (now >= next_tick) {
                int sp = 125 - (score / 5) * 6; if (sp < 58) sp = 58;
                next_tick = now + (uint64_t)sp;
                dx = ndx; dy = ndy;
                int nx = sx[0] + dx, ny = sy[0] + dy;
                if (wrap) { nx = (nx + SW) % SW; ny = (ny + SH) % SH; }
                else if (nx < 0 || nx >= SW || ny < 0 || ny >= SH) over = 1;
                if (!over) {
                    for (int i = 0; i < slen - 1; i++) if (sx[i] == nx && sy[i] == ny) over = 1;
                }
                if (!over) {
                    for (int i = slen; i > 0; i--) { sx[i] = sx[i - 1]; sy[i] = sy[i - 1]; }
                    sx[0] = nx; sy[0] = ny;
                    if (nx == fx && ny == fy) {
                        if (slen < SW * SH - 1) slen++;
                        score++;
                        if (score > best) { best = score; arc_save_best("snake", best); }
                        spawn_food();
                    }
                }
            }
        }
        AC bg = g_dark ? (AC){20,20,26} : (AC){255,251,240};
        AC ink = g_dark ? (AC){245,242,235} : (AC){17,17,17};
        arc_clear(bg);
        char buf[64];
        snprintf(buf, sizeof buf, "SNAKE   SCORE %d   BEST %d   %s", score, best, wrap ? "WRAP" : "WALL");
        arc_text(22, 16, buf, 2, ink);
        int ox = 20, oy = 48, cs = 20;
        arc_rrect(ox - 6, oy - 6, SW * cs + 12, SH * cs + 12, 10, (AC){24,28,36});
        for (int y = 0; y < SH; y++)
            for (int x = 0; x < SW; x++)
                if ((x + y) & 1) arc_rect(ox + x * cs, oy + y * cs, cs, cs, (AC){30,36,46});
        arc_circle(ox + fx * cs + cs / 2, oy + fy * cs + cs / 2, cs / 2 - 2, (AC){255,96,96});
        for (int i = slen - 1; i >= 0; i--) {
            AC c = i == 0 ? (AC){163,230,53} : (AC){78,205,150};
            arc_rrect(ox + sx[i] * cs + 1, oy + sy[i] * cs + 1, cs - 2, cs - 2, 5, c);
        }
        arc_text(22, 460, "X: WRAP/WALL   SEL+ST: EXIT", 1, ink);
        if (over) {
            arc_rrect(170, 190, 300, 94, 12, (AC){255,107,107});
            arc_text_c(320, 206, "GAME OVER", 3, (AC){17,17,17});
            arc_text_c(320, 246, "PRESS A TO RETRY", 2, (AC){17,17,17});
        }
        arc_present();
        usleep(16000);
    }
    arc_shutdown();
    return 0;
}

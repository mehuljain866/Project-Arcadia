/* mines.c - Native pure-C Minesweeper (640x480 /dev/fb0) */
#include "arc_fb.h"

#define MW 10
#define MH 8
#define MINES 12
static int mine[MH][MW], rev[MH][MW], flg[MH][MW], adj[MH][MW];
static int cx, cy, state, first_move, flags; /* state: 0 play, 1 win, 2 lose */

static void place_mines(int sx, int sy) {
    int placed = 0;
    while (placed < MINES) {
        int x = rand() % MW, y = rand() % MH;
        if (mine[y][x] || (abs(x - sx) <= 1 && abs(y - sy) <= 1)) continue;
        mine[y][x] = 1; placed++;
    }
    for (int y = 0; y < MH; y++)
        for (int x = 0; x < MW; x++) {
            int c = 0;
            for (int dy = -1; dy <= 1; dy++)
                for (int dx = -1; dx <= 1; dx++) {
                    int nx = x + dx, ny = y + dy;
                    if (nx >= 0 && nx < MW && ny >= 0 && ny < MH && mine[ny][nx]) c++;
                }
            adj[y][x] = c;
        }
}

static void reset_m(void) {
    memset(mine, 0, sizeof mine); memset(rev, 0, sizeof rev); memset(flg, 0, sizeof flg); memset(adj, 0, sizeof adj);
    cx = MW / 2; cy = MH / 2; state = 0; first_move = 1; flags = 0;
}

static void reveal(int x, int y) {
    if (x < 0 || x >= MW || y < 0 || y >= MH || rev[y][x] || flg[y][x]) return;
    rev[y][x] = 1;
    if (mine[y][x]) { state = 2; return; }
    if (adj[y][x] == 0)
        for (int dy = -1; dy <= 1; dy++)
            for (int dx = -1; dx <= 1; dx++)
                if (dx || dy) reveal(x + dx, y + dy);
}

static void check_win(void) {
    if (state) return;
    int hidden = 0;
    for (int y = 0; y < MH; y++)
        for (int x = 0; x < MW; x++)
            if (!rev[y][x]) hidden++;
    if (hidden == MINES) state = 1;
}

int main(void) {
    arc_init();
    reset_m();
    static const AC NCOL[9] = {
        {0,0,0},{56,120,240},{34,158,82},{226,64,72},{118,68,188},{172,56,48},{28,158,162},{17,17,17},{110,110,110}
    };
    while (!g_quit) {
        arc_poll();
        if (state) {
            if (g_p_a || g_p_st) reset_m();
        } else {
            if (g_p_lt && cx > 0) cx--;
            if (g_p_rt && cx < MW - 1) cx++;
            if (g_p_up && cy > 0) cy--;
            if (g_p_dn && cy < MH - 1) cy++;
            if (g_p_a && !flg[cy][cx]) {
                if (first_move) { place_mines(cx, cy); first_move = 0; }
                reveal(cx, cy); check_win();
            }
            if (g_p_x && !rev[cy][cx]) {
                flg[cy][cx] = !flg[cy][cx];
                flags += flg[cy][cx] ? 1 : -1;
            }
        }
        AC bg = g_dark ? (AC){20,20,26} : (AC){255,251,240};
        AC ink = g_dark ? (AC){245,242,235} : (AC){17,17,17};
        arc_clear(bg);
        char buf[64];
        snprintf(buf, sizeof buf, "MINESWEEPER   MINES %d   FLAGS %d", MINES, flags);
        arc_text(44, 22, buf, 2, ink);
        int cs = 46, gap = 4, ox = 72, oy = 64;
        for (int y = 0; y < MH; y++)
            for (int x = 0; x < MW; x++) {
                int tx = ox + x * (cs + gap), ty = oy + y * (cs + gap);
                AC c = rev[y][x]
                    ? (mine[y][x] ? (AC){255,107,107} : (g_dark ? (AC){42,42,52} : (AC){235,232,224}))
                    : (flg[y][x] ? (AC){255,224,71} : (g_dark ? (AC){74,74,90} : (AC){78,205,196}));
                arc_rrect(tx, ty, cs, cs, 6, c);
                if (x == cx && y == cy && !state) {
                    arc_rect(tx, ty, cs, 3, (AC){17,17,17});
                    arc_rect(tx, ty + cs - 3, cs, 3, (AC){17,17,17});
                    arc_rect(tx, ty, 3, cs, (AC){17,17,17});
                    arc_rect(tx + cs - 3, ty, 3, cs, (AC){17,17,17});
                }
                if (rev[y][x] && mine[y][x]) arc_circle(tx + cs / 2, ty + cs / 2, 11, (AC){17,17,17});
                else if (rev[y][x] && adj[y][x] > 0) {
                    snprintf(buf, sizeof buf, "%d", adj[y][x]);
                    arc_text_c(tx + cs / 2, ty + 12, buf, 3, NCOL[adj[y][x]]);
                } else if (flg[y][x]) arc_text_c(tx + cs / 2, ty + 12, "F", 3, (AC){17,17,17});
            }
        arc_text(44, 456, "A: REVEAL   X: FLAG   SEL+ST: EXIT", 1, ink);
        if (state) {
            arc_rrect(160, 196, 320, 90, 12, state == 1 ? (AC){163,230,53} : (AC){255,107,107});
            arc_text_c(320, 212, state == 1 ? "YOU WIN!" : "BOOM!", 3, (AC){17,17,17});
            arc_text_c(320, 250, "PRESS A TO RETRY", 2, (AC){17,17,17});
        }
        arc_present();
        usleep(20000);
    }
    arc_shutdown();
    return 0;
}

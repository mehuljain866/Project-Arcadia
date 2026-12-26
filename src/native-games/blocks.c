/* blocks.c - Native pure-C Tetris-style Arcadia Blocks (640x480 /dev/fb0) */
#include "arc_fb.h"

#define GW 10
#define GH 20
static int grid[GH][GW];
static const uint16_t PIECES[7][4] = {
    {0x0F00, 0x2222, 0x00F0, 0x4444}, /* I */
    {0x8E00, 0x6440, 0x0E20, 0x44C0}, /* J */
    {0x2E00, 0x4460, 0x0E80, 0xC440}, /* L */
    {0x6600, 0x6600, 0x6600, 0x6600}, /* O */
    {0x6C00, 0x4620, 0x06C0, 0x8C40}, /* S */
    {0x4E00, 0x4640, 0x0E40, 0x4C40}, /* T */
    {0xC600, 0x2640, 0x0C60, 0x4C80}, /* Z */
};
static const AC PCOL[7] = {
    {56,189,248},{72,110,240},{255,158,64},{255,224,71},{78,205,126},{167,139,250},{255,107,107}
};

static int px, py, pt, pr, nxt, score, best, lines, level, over;
static uint64_t next_drop;

static int fits(int x, int y, int t, int r) {
    uint16_t m = PIECES[t][r];
    for (int i = 0; i < 4; i++)
        for (int j = 0; j < 4; j++)
            if (m & (0x8000 >> (i * 4 + j))) {
                int gx = x + j, gy = y + i;
                if (gx < 0 || gx >= GW || gy >= GH) return 0;
                if (gy >= 0 && grid[gy][gx]) return 0;
            }
    return 1;
}

static void spawn(void) {
    pt = nxt; nxt = rand() % 7; pr = 0; px = 3; py = -1;
    if (!fits(px, py, pt, pr)) over = 1;
}

static void reset_g(void) {
    memset(grid, 0, sizeof grid);
    score = 0; lines = 0; level = 1; over = 0;
    nxt = rand() % 7; spawn();
    next_drop = arc_ms() + 600;
}

static void lock_piece(void) {
    uint16_t m = PIECES[pt][pr];
    for (int i = 0; i < 4; i++)
        for (int j = 0; j < 4; j++)
            if (m & (0x8000 >> (i * 4 + j))) {
                int gy = py + i, gx = px + j;
                if (gy >= 0 && gy < GH && gx >= 0 && gx < GW) grid[gy][gx] = pt + 1;
            }
    int cl = 0;
    for (int y = GH - 1; y >= 0; y--) {
        int full = 1;
        for (int x = 0; x < GW; x++) if (!grid[y][x]) full = 0;
        if (full) {
            cl++;
            for (int k = y; k > 0; k--) memcpy(grid[k], grid[k - 1], sizeof grid[0]);
            memset(grid[0], 0, sizeof grid[0]);
            y++;
        }
    }
    if (cl) {
        static const int pts[5] = {0, 100, 300, 500, 800};
        score += pts[cl] * level;
        lines += cl;
        level = 1 + lines / 10;
        if (score > best) { best = score; arc_save_best("blocks", best); }
    }
    spawn();
}

int main(void) {
    arc_init();
    best = arc_load_best("blocks");
    reset_g();
    uint64_t next_lr = 0;
    while (!g_quit) {
        uint64_t now = arc_ms();
        arc_poll();
        if (over) {
            if (g_p_a || g_p_st) reset_g();
        } else {
            if (g_p_lt || (g_in_lt && now >= next_lr)) { if (fits(px - 1, py, pt, pr)) px--; next_lr = now + (g_p_lt ? 220 : 75); }
            if (g_p_rt || (g_in_rt && now >= next_lr)) { if (fits(px + 1, py, pt, pr)) px++; next_lr = now + (g_p_rt ? 220 : 75); }
            if (g_p_a || g_p_up) { int nr = (pr + 1) & 3; if (fits(px, py, pt, nr)) pr = nr; }
            if (g_p_b) { int nr = (pr + 3) & 3; if (fits(px, py, pt, nr)) pr = nr; }
            if (g_p_y || g_p_x) { while (fits(px, py + 1, pt, pr)) { py++; score += 2; } lock_piece(); if (score > best) { best = score; arc_save_best("blocks", best); } next_drop = now + 200; }
            uint64_t iv = (uint64_t)(g_in_dn ? 45 : (650 - (level > 12 ? 12 : level - 1) * 45));
            if (now >= next_drop) {
                next_drop = now + iv;
                if (fits(px, py + 1, pt, pr)) py++;
                else lock_piece();
            }
        }

        AC bg = g_dark ? (AC){20,20,26} : (AC){255,251,240};
        AC ink = g_dark ? (AC){245,242,235} : (AC){17,17,17};
        arc_clear(bg);
        int cell = 21, ox = 215, oy = 30;
        arc_rrect(ox - 8, oy - 8, GW * cell + 16, GH * cell + 16, 10, (AC){17,17,22});
        for (int y = 0; y < GH; y++)
            for (int x = 0; x < GW; x++) {
                AC c = grid[y][x] ? PCOL[grid[y][x] - 1] : (AC){32,32,42};
                arc_rect(ox + x * cell + 1, oy + y * cell + 1, cell - 2, cell - 2, c);
            }
        /* Ghost + active piece */
        int gy = py;
        while (fits(px, gy + 1, pt, pr)) gy++;
        uint16_t m = PIECES[pt][pr];
        for (int i = 0; i < 4; i++)
            for (int j = 0; j < 4; j++)
                if (m & (0x8000 >> (i * 4 + j))) {
                    if (gy + i >= 0) arc_rect(ox + (px + j) * cell + 4, oy + (gy + i) * cell + 4, cell - 8, cell - 8, (AC){90,90,110});
                    if (py + i >= 0) arc_rect(ox + (px + j) * cell + 1, oy + (py + i) * cell + 1, cell - 2, cell - 2, PCOL[pt]);
                }

        /* Side info */
        char buf[32];
        arc_text(28, 36, "BLOCKS", 3, ink);
        arc_rrect(28, 86, 160, 56, 8, (AC){255,224,71});
        arc_text(40, 94, "SCORE", 1, (AC){17,17,17});
        snprintf(buf, sizeof buf, "%d", score); arc_text(40, 112, buf, 2, (AC){17,17,17});
        arc_rrect(28, 156, 160, 56, 8, (AC){78,205,196});
        arc_text(40, 164, "BEST", 1, (AC){17,17,17});
        snprintf(buf, sizeof buf, "%d", best); arc_text(40, 182, buf, 2, (AC){17,17,17});
        snprintf(buf, sizeof buf, "LINES %d", lines); arc_text(28, 236, buf, 2, ink);
        snprintf(buf, sizeof buf, "LEVEL %d", level); arc_text(28, 264, buf, 2, ink);

        arc_text(460, 36, "NEXT", 2, ink);
        arc_rrect(460, 62, 120, 100, 10, (AC){17,17,22});
        uint16_t nm = PIECES[nxt][0];
        for (int i = 0; i < 4; i++)
            for (int j = 0; j < 4; j++)
                if (nm & (0x8000 >> (i * 4 + j)))
                    arc_rect(476 + j * 22, 82 + i * 22, 20, 20, PCOL[nxt]);

        arc_text(456, 220, "A/B: ROTATE", 1, ink);
        arc_text(456, 240, "X/Y: DROP", 1, ink);
        arc_text(456, 260, "DN: FAST", 1, ink);
        arc_text(456, 280, "SEL+ST: EXIT", 1, ink);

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

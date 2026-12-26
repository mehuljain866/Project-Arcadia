/* breaker.c - Native pure-C Brick Breaker (640x480 /dev/fb0) */
#include "arc_fb.h"

#define BR 6
#define BC 10
static int bricks[BR][BC], score, best, lives, stage, launched, over;
static float p_x, b_x, b_y, b_vx, b_vy;
static const AC BCOL[BR] = {
    {255,107,107},{255,168,76},{255,224,71},{163,230,53},{78,205,196},{167,139,250}
};

static void load_stage(void) {
    for (int r = 0; r < BR; r++)
        for (int c = 0; c < BC; c++)
            bricks[r][c] = (stage % 2 == 1) ? 1 : (((r + c) % 2 == 0) ? 1 : 0);
    launched = 0;
    p_x = 270; b_x = 320; b_y = 420; b_vx = 3.2f; b_vy = -4.2f;
}

static void reset_b(void) {
    score = 0; lives = 3; stage = 1; over = 0;
    load_stage();
}

int main(void) {
    arc_init();
    best = arc_load_best("breaker");
    reset_b();
    while (!g_quit) {
        arc_poll();
        if (over) {
            if (g_p_a || g_p_st) reset_b();
        } else {
            if (g_in_lt || g_ax < 0) p_x -= 7.0f;
            if (g_in_rt || g_ax > 0) p_x += 7.0f;
            if (p_x < 24) p_x = 24;
            if (p_x > 516) p_x = 516;
            if (!launched) {
                b_x = p_x + 50; b_y = 422;
                if (g_p_a || g_p_up) { launched = 1; b_vx = (rand() & 1 ? 3.2f : -3.2f); b_vy = -4.4f - stage * 0.3f; }
            } else {
                b_x += b_vx; b_y += b_vy;
                if (b_x < 28) { b_x = 28; b_vx = -b_vx; }
                if (b_x > 612) { b_x = 612; b_vx = -b_vx; }
                if (b_y < 58) { b_y = 58; b_vy = -b_vy; }
                if (b_y >= 428 && b_y <= 446 && b_x >= p_x - 6 && b_x <= p_x + 106 && b_vy > 0) {
                    float off = (b_x - (p_x + 50)) / 50.0f;
                    b_vx = off * 5.6f; b_vy = -b_vy; b_y = 427;
                }
                int left = 0;
                for (int r = 0; r < BR; r++) {
                    for (int c = 0; c < BC; c++) {
                        if (!bricks[r][c]) continue;
                        left++;
                        int rx = 30 + c * 58, ry = 80 + r * 28;
                        if (b_x >= rx - 6 && b_x <= rx + 58 && b_y >= ry - 6 && b_y <= ry + 28) {
                            bricks[r][c] = 0; left--;
                            b_vy = -b_vy;
                            score += 50;
                            if (score > best) { best = score; arc_save_best("breaker", best); }
                            goto after_hit;
                        }
                    }
                }
                after_hit:
                if (left == 0) { stage++; load_stage(); }
                if (b_y > 476) {
                    lives--;
                    if (lives <= 0) over = 1;
                    else launched = 0;
                }
            }
        }
        AC bg = g_dark ? (AC){20,20,26} : (AC){255,251,240};
        AC ink = g_dark ? (AC){245,242,235} : (AC){17,17,17};
        arc_clear(bg);
        char buf[64];
        snprintf(buf, sizeof buf, "BRICK BREAKER  SCORE %d  BEST %d  LIVES %d", score, best, lives);
        arc_text(22, 18, buf, 2, ink);
        arc_rrect(20, 48, 600, 412, 10, (AC){20,22,30});
        for (int r = 0; r < BR; r++)
            for (int c = 0; c < BC; c++)
                if (bricks[r][c]) arc_rrect(30 + c * 58, 80 + r * 28, 52, 22, 5, BCOL[r]);
        arc_rrect((int)p_x, 434, 100, 14, 7, (AC){56,189,248});
        arc_circle((int)b_x, (int)b_y, 7, (AC){255,224,71});
        if (!launched && !over) arc_text_c(320, 320, "PRESS A TO LAUNCH", 2, (AC){245,242,235});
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

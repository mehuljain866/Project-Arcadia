/* skyhop.c - Native pure-C one-button Sky Hop arcade game (640x480 /dev/fb0) */
#include "arc_fb.h"

#define NP 4
static float by, bvy, px[NP];
static int pg[NP], scored[NP], score, best, started, over;

static void reset_h(void) {
    by = 220; bvy = 0; score = 0; started = 0; over = 0;
    for (int i = 0; i < NP; i++) {
        px[i] = 480 + i * 210;
        pg[i] = 110 + rand() % 190;
        scored[i] = 0;
    }
}

int main(void) {
    arc_init();
    best = arc_load_best("skyhop");
    reset_h();
    while (!g_quit) {
        arc_poll();
        if (g_p_a || g_p_up) {
            if (over) reset_h();
            else { started = 1; bvy = -7.6f; }
        }
        if (started && !over) {
            bvy += 0.42f; by += bvy;
            if (by < 14) { by = 14; bvy = 0; }
            if (by > 426) over = 1;
            for (int i = 0; i < NP; i++) {
                px[i] -= 3.6f;
                if (px[i] < -70) { px[i] += NP * 210; pg[i] = 110 + rand() % 190; scored[i] = 0; }
                if (!scored[i] && px[i] + 54 < 160) {
                    scored[i] = 1; score++;
                    if (score > best) { best = score; arc_save_best("skyhop", best); }
                }
                if (160 + 14 > px[i] && 160 - 14 < px[i] + 54) {
                    if (by - 14 < pg[i] || by + 14 > pg[i] + 132) over = 1;
                }
            }
        }
        AC sky = g_dark ? (AC){24,28,44} : (AC){56,189,248};
        arc_clear(sky);
        arc_rect(0, 440, AW, 40, (AC){163,230,53});
        arc_rect(0, 440, AW, 6, (AC){17,17,17});
        for (int i = 0; i < NP; i++) {
            arc_rect((int)px[i], 0, 54, pg[i], (AC){78,205,126});
            arc_rect((int)px[i] - 4, pg[i] - 18, 62, 18, (AC){58,175,102});
            int bot = pg[i] + 132;
            arc_rect((int)px[i], bot, 54, 440 - bot, (AC){78,205,126});
            arc_rect((int)px[i] - 4, bot, 62, 18, (AC){58,175,102});
        }
        arc_circle(160, (int)by, 15, (AC){17,17,17});
        arc_circle(160, (int)by, 12, (AC){255,224,71});
        arc_circle(165, (int)by - 3, 3, (AC){17,17,17});
        arc_rect(170, (int)by + 1, 9, 5, (AC){255,107,107});

        char buf[32];
        snprintf(buf, sizeof buf, "%d", score);
        arc_text_c(320, 26, buf, 4, (AC){255,255,255});
        snprintf(buf, sizeof buf, "BEST %d", best);
        arc_text(22, 18, buf, 2, (AC){255,255,255});
        if (!started) arc_text_c(320, 170, "PRESS A TO HOP", 3, (AC){255,255,255});
        if (over) {
            arc_rrect(170, 186, 300, 94, 12, (AC){255,107,107});
            arc_text_c(320, 202, "GAME OVER", 3, (AC){17,17,17});
            arc_text_c(320, 242, "PRESS A TO RETRY", 2, (AC){17,17,17});
        }
        arc_text(20, 454, "A / UP: HOP     SEL+ST: EXIT", 1, (AC){17,17,17});
        arc_present();
        usleep(16000);
    }
    arc_shutdown();
    return 0;
}

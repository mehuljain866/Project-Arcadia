/* skybounce.c - Sky Bounce: pure-C 60 FPS vertical spring-jumper with power-ups & ALSA SFX */
#include "arc_fb.h"
#include "arc_audio.h"
#include <math.h>

#define NP 18
typedef struct { float x, y, vx; int type; int broken; int spring; int jet; } Plat; /* 0=normal,1=moving,2=fragile */

static float px, py, pvx, pvy, cam_y, max_h, jet_t;
static int score, best, state;
static Plat plats[NP];

static void reset_sb(int go) {
    px = 320; py = 360; pvx = 0; pvy = -12.0f; cam_y = 0; max_h = 0; jet_t = 0; score = 0;
    plats[0] = (Plat){ 270, 420, 0, 0, 0, 0, 0 };
    for (int i = 1; i < NP; i++) {
        float y = 420 - i * 48.0f;
        int t = (i > 4 && (rand() % 6 == 0)) ? 1 : (i > 6 && (rand() % 7 == 0) ? 2 : 0);
        plats[i] = (Plat){ (float)(40 + rand() % 480), y, t == 1 ? ((rand() & 1) ? 2.1f : -2.1f) : 0, t, 0, (rand() % 9 == 0), (i > 8 && rand() % 22 == 0) };
    }
    state = go ? 1 : 0;
}

static void sb_step(float dt, int lt, int rt, float ax) {
    float move = ax != 0 ? ax * 6.8f : (lt ? -6.2f : (rt ? 6.2f : 0));
    pvx += (move - pvx) * 0.35f;
    px += pvx;
    if (px < -12) px = AW + 12;
    if (px > AW + 12) px = -12;

    if (jet_t > 0) { jet_t -= dt; pvy = -15.5f; arc_engine(210, 0.06f); }
    else { pvy += 0.44f; arc_engine(0, 0); }
    float prev_y = py;
    py += pvy;

    for (int i = 0; i < NP; i++) {
        if (plats[i].type == 1) {
            plats[i].x += plats[i].vx;
            if (plats[i].x < 16 || plats[i].x > AW - 96) plats[i].vx = -plats[i].vx;
        }
        if (plats[i].broken) continue;
        if (pvy > 0 && prev_y + 18 <= plats[i].y + 8 && py + 18 >= plats[i].y &&
            px + 14 > plats[i].x && px - 14 < plats[i].x + 80) {
            if (plats[i].type == 2) { plats[i].broken = 1; arc_sfx(SFX_BREAK); }
            else if (plats[i].jet) { plats[i].jet = 0; jet_t = 1.6f; arc_sfx(SFX_POWER); }
            else if (plats[i].spring) { pvy = -19.2f; arc_sfx(SFX_LEVELUP); }
            else { pvy = -12.4f; arc_sfx(SFX_JUMP); }
        }
    }

    if (py < cam_y + 200) cam_y = py - 200;
    float h = -cam_y * 0.25f;
    if (h > max_h) { max_h = h; score = (int)max_h; if (score > best) { best = score; arc_save_best("skybounce", best); } }

    /* Recycle platforms below screen */
    float top_y = plats[0].y;
    for (int i = 1; i < NP; i++) if (plats[i].y < top_y) top_y = plats[i].y;
    for (int i = 0; i < NP; i++) {
        if (plats[i].y > cam_y + AH + 30) {
            float gap = 46.0f + fminf(score * 0.04f, 34.0f);
            int t = (score > 10 && rand() % 5 == 0) ? 1 : (score > 20 && rand() % 6 == 0 ? 2 : 0);
            plats[i] = (Plat){ (float)(26 + rand() % (AW - 120)), top_y - gap, t == 1 ? ((rand() & 1) ? 2.4f : -2.4f) : 0, t, 0, (rand() % 8 == 0), (rand() % 24 == 0) };
            top_y = plats[i].y;
        }
    }
    if (py > cam_y + AH + 30) { state = 2; arc_engine(0, 0); arc_sfx(SFX_BOOM); }
}

static void sb_draw(void) {
    AC bg = g_dark ? (AC){22, 26, 36} : (AC){248, 244, 232};
    AC gr = g_dark ? (AC){36, 42, 58} : (AC){224, 218, 200};
    arc_clear(bg);
    int goff = ((int)-cam_y) % 32;
    for (int y = goff; y < AH; y += 32) arc_rect(0, y, AW, 1, gr);
    for (int x = 0; x < AW; x += 32) arc_rect(x, 0, 1, AH, gr);

    for (int i = 0; i < NP; i++) {
        if (plats[i].broken) continue;
        int sy = (int)(plats[i].y - cam_y);
        if (sy < -24 || sy > AH + 24) continue;
        AC pc = plats[i].type == 1 ? (AC){56, 178, 238} : (plats[i].type == 2 ? (AC){196, 130, 82} : (AC){84, 204, 88});
        arc_rrect((int)plats[i].x, sy, 80, 15, 6, (AC){17, 17, 17});
        arc_rrect((int)plats[i].x + 2, sy + 2, 76, 11, 5, pc);
        if (plats[i].spring) arc_rrect((int)plats[i].x + 28, sy - 8, 24, 10, 3, (AC){255, 198, 42});
        if (plats[i].jet) arc_rrect((int)plats[i].x + 30, sy - 16, 20, 18, 4, (AC){255, 86, 86});
    }

    int sy = (int)(py - cam_y);
    if (jet_t > 0) arc_rrect((int)px - 20, sy - 6, 12, 24, 4, (AC){255, 100, 40});
    arc_circle((int)px, sy, 18, (AC){17, 17, 17});
    arc_circle((int)px, sy, 15, (AC){163, 230, 53});
    arc_rect((int)px - 10, sy + 11, 6, 8, (AC){17, 17, 17});
    arc_rect((int)px + 4, sy + 11, 6, 8, (AC){17, 17, 17});
    arc_circle((int)px - 5, sy - 4, 3, (AC){17, 17, 17});
    arc_circle((int)px + 5, sy - 4, 3, (AC){17, 17, 17});

    char buf[40];
    snprintf(buf, sizeof buf, "%d", score);
    arc_text_c(320, 16, buf, 4, g_dark ? (AC){255, 255, 255} : (AC){17, 17, 17});
    snprintf(buf, sizeof buf, "BEST %d", best);
    arc_text(20, 18, buf, 2, (AC){10, 185, 230});

    if (state == 0) {
        arc_rrect(150, 148, 340, 140, 14, (AC){20, 24, 34});
        arc_text_c(320, 170, "SKY BOUNCE", 4, (AC){163, 230, 53});
        arc_text_c(320, 224, "L/R OR STICK: STEER", 2, (AC){255, 255, 255});
        arc_text_c(320, 256, "PRESS A TO JUMP", 2, (AC){255, 224, 71});
    } else if (state == 2) {
        arc_rrect(160, 160, 320, 126, 14, (AC){20, 24, 34});
        arc_text_c(320, 180, "FELL OFF!", 4, (AC){255, 95, 95});
        arc_text_c(320, 234, "PRESS A TO RETRY", 2, (AC){163, 230, 53});
    }
    arc_text(18, 454, "L/R: STEER   A: START/RETRY   SEL+ST: EXIT", 1, g_dark ? (AC){200, 206, 218} : (AC){45, 45, 45});
}

int main(int argc, char **argv) {
    if (argc >= 3 && !strcmp(argv[1], "--preview")) {
        reset_sb(1);
        for (int i = 0; i < 65; i++) sb_step(0.016f, 0, (i % 30) < 12, 0);
        sb_draw(); arc_dump_ppm(argv[2]); return 0;
    }
    arc_init(); arc_audio_init(); best = arc_load_best("skybounce"); reset_sb(0);
    while (!g_quit) {
        arc_poll();
        if (state == 0 && (g_p_a || g_p_up)) { reset_sb(1); arc_sfx(SFX_JUMP); }
        else if (state == 1) sb_step(0.016f, g_in_lt, g_in_rt, fabsf(g_lx) > 0.15f ? g_lx : 0);
        else if (state == 2 && (g_p_a || g_p_up)) { reset_sb(1); arc_sfx(SFX_JUMP); }
        sb_draw(); arc_present(); arc_audio_pump(); usleep(15000);
    }
    arc_engine(0, 0); arc_audio_shutdown(); arc_shutdown();
    return 0;
}

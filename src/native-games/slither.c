/* slither.c - Slither Arena: pure-C 60 FPS offline arena snake battle with AI bots & ALSA SFX */
#include "arc_fb.h"
#include "arc_audio.h"
#include <math.h>

#define WORLD_R 920.0f
#define MAX_SNAKES 10
#define MAX_SEG 96
#define MAX_ORB 150

typedef struct {
    int alive, is_player, len, boost;
    float x[MAX_SEG], y[MAX_SEG], ang;
    AC col;
} Snake;
typedef struct { float x, y; int val, active; AC col; } Orb;

static Snake sn[MAX_SNAKES];
static Orb orbs[MAX_ORB];
static float cam_x, cam_y;
static int state, best, kills;

static AC pal(int i) {
    static const AC P[8] = {
        {10, 185, 230}, {255, 90, 90}, {163, 230, 53}, {255, 214, 58},
        {182, 118, 255}, {255, 138, 60}, {68, 224, 192}, {255, 108, 196}
    };
    return P[i & 7];
}

static void spawn_orb(float x, float y, int val, AC c) {
    for (int i = 0; i < MAX_ORB; i++) {
        if (!orbs[i].active) { orbs[i] = (Orb){ x, y, val, 1, c }; return; }
    }
}

static void spawn_snake(int i, int is_p) {
    float a = (float)(rand() % 360) * 0.017453f;
    float r = is_p ? 0.0f : (180.0f + (float)(rand() % 560));
    float sx = cosf(a) * r, sy = sinf(a) * r;
    sn[i].alive = 1; sn[i].is_player = is_p; sn[i].len = is_p ? 14 : (10 + rand() % 18);
    sn[i].ang = (float)(rand() % 360) * 0.017453f; sn[i].boost = 0;
    sn[i].col = is_p ? (AC){10, 185, 230} : pal(i + 1);
    for (int k = 0; k < MAX_SEG; k++) { sn[i].x[k] = sx - cosf(sn[i].ang) * k * 8.0f; sn[i].y[k] = sy - sinf(sn[i].ang) * k * 8.0f; }
}

static void reset_sl(int go) {
    kills = 0;
    memset(orbs, 0, sizeof orbs);
    for (int i = 0; i < 110; i++) {
        float a = (float)(rand() % 360) * 0.017453f;
        float r = sqrtf((float)(rand() % 1000) / 1000.0f) * (WORLD_R - 60.0f);
        spawn_orb(cosf(a) * r, sinf(a) * r, 1, pal(rand()));
    }
    spawn_snake(0, 1);
    for (int i = 1; i < MAX_SNAKES; i++) spawn_snake(i, 0);
    cam_x = sn[0].x[0]; cam_y = sn[0].y[0];
    state = go ? 1 : 0;
}

static void sl_step(float dt) {
    (void)dt;
    for (int i = 0; i < MAX_SNAKES; i++) {
        if (!sn[i].alive) {
            if (!sn[i].is_player && (rand() % 100 == 0)) spawn_snake(i, 0);
            continue;
        }
        if (sn[i].is_player) {
            if (fabsf(g_lx) > 0.25f || fabsf(g_ly) > 0.25f) {
                float targ = atan2f(g_ly, g_lx);
                float d = targ - sn[i].ang;
                while (d > 3.14159f) d -= 6.28318f;
                while (d < -3.14159f) d += 6.28318f;
                sn[i].ang += d * 0.22f;
            } else {
                if (g_in_lt) sn[i].ang -= 0.095f;
                if (g_in_rt) sn[i].ang += 0.095f;
            }
            sn[i].boost = (g_in_a && sn[i].len > 8);
        } else {
            /* AI: seek nearest orb, avoid arena border */
            float d2c = sn[i].x[0] * sn[i].x[0] + sn[i].y[0] * sn[i].y[0];
            float want = sn[i].ang;
            if (d2c > (WORLD_R - 140.0f) * (WORLD_R - 140.0f)) want = atan2f(-sn[i].y[0], -sn[i].x[0]);
            else {
                float bd = 1e9f;
                for (int o = 0; o < MAX_ORB; o++) if (orbs[o].active) {
                    float dx = orbs[o].x - sn[i].x[0], dy = orbs[o].y - sn[i].y[0];
                    float d2 = dx * dx + dy * dy;
                    if (d2 < bd) { bd = d2; want = atan2f(dy, dx); }
                }
            }
            float d = want - sn[i].ang;
            while (d > 3.14159f) d -= 6.28318f;
            while (d < -3.14159f) d += 6.28318f;
            sn[i].ang += (d > 0.07f ? 0.07f : (d < -0.07f ? -0.07f : d));
            sn[i].boost = 0;
        }
        float spd = sn[i].boost ? 4.8f : 2.9f;
        if (sn[i].boost && (rand() % 10 == 0)) {
            int tail = sn[i].len - 1;
            spawn_orb(sn[i].x[tail], sn[i].y[tail], 1, sn[i].col);
            if (sn[i].len > 8) sn[i].len--;
            if (sn[i].is_player) arc_sfx(SFX_BOOST);
        }
        float nx = sn[i].x[0] + cosf(sn[i].ang) * spd;
        float ny = sn[i].y[0] + sinf(sn[i].ang) * spd;
        for (int k = sn[i].len - 1; k > 0; k--) { sn[i].x[k] = sn[i].x[k - 1]; sn[i].y[k] = sn[i].y[k - 1]; }
        sn[i].x[0] = nx; sn[i].y[0] = ny;

        /* Border crash */
        if (nx * nx + ny * ny > WORLD_R * WORLD_R) {
            sn[i].alive = 0;
            for (int k = 0; k < sn[i].len; k += 2) spawn_orb(sn[i].x[k], sn[i].y[k], 2, sn[i].col);
            if (sn[i].is_player) { state = 2; arc_sfx(SFX_BOOM); }
            continue;
        }
        /* Eat orbs */
        for (int o = 0; o < MAX_ORB; o++) if (orbs[o].active) {
            float dx = orbs[o].x - nx, dy = orbs[o].y - ny;
            if (dx * dx + dy * dy < 20 * 20) {
                orbs[o].active = 0;
                if (sn[i].len < MAX_SEG) sn[i].len += orbs[o].val > 1 ? 2 : 1;
                if (sn[i].len > MAX_SEG) sn[i].len = MAX_SEG;
                if (sn[i].is_player) {
                    arc_sfx(SFX_EAT);
                    if (sn[i].len > best) { best = sn[i].len; arc_save_best("slither", best); }
                }
            }
        }
        /* Head-to-body collisions */
        for (int j = 0; j < MAX_SNAKES; j++) {
            if (j == i || !sn[j].alive) continue;
            for (int k = 0; k < sn[j].len; k += 2) {
                float dx = sn[j].x[k] - nx, dy = sn[j].y[k] - ny;
                if (dx * dx + dy * dy < 15 * 15) {
                    sn[i].alive = 0;
                    for (int m = 0; m < sn[i].len; m += 2) spawn_orb(sn[i].x[m], sn[i].y[m], 2, sn[i].col);
                    if (sn[j].is_player) { kills++; arc_sfx(SFX_LEVELUP); }
                    if (sn[i].is_player) { state = 2; arc_sfx(SFX_BOOM); }
                    break;
                }
            }
            if (!sn[i].alive) break;
        }
    }
    /* Replenish ambient orbs */
    int cnt = 0; for (int o = 0; o < MAX_ORB; o++) if (orbs[o].active) cnt++;
    while (cnt < 95) {
        float a = (float)(rand() % 360) * 0.017453f;
        float r = sqrtf((float)(rand() % 1000) / 1000.0f) * (WORLD_R - 60.0f);
        spawn_orb(cosf(a) * r, sinf(a) * r, 1, pal(rand())); cnt++;
    }
    cam_x += (sn[0].x[0] - cam_x) * 0.14f;
    cam_y += (sn[0].y[0] - cam_y) * 0.14f;
}

static void sl_draw(void) {
    AC bg = g_dark ? (AC){16, 18, 26} : (AC){28, 34, 48};
    AC gr = g_dark ? (AC){26, 30, 42} : (AC){42, 50, 68};
    arc_clear(bg);
    int gx = -((int)cam_x % 44), gy = -((int)cam_y % 44);
    for (int x = gx; x < AW; x += 44) arc_rect(x, 0, 1, AH, gr);
    for (int y = gy; y < AH; y += 44) arc_rect(0, y, AW, 1, gr);

    /* Orbs */
    for (int o = 0; o < MAX_ORB; o++) if (orbs[o].active) {
        int sx = (int)(orbs[o].x - cam_x) + AW / 2;
        int sy = (int)(orbs[o].y - cam_y) + AH / 2;
        if (sx < -12 || sx > AW + 12 || sy < -12 || sy > AH + 12) continue;
        arc_circle(sx, sy, orbs[o].val > 1 ? 8 : 5, orbs[o].col);
    }
    /* Snakes */
    for (int i = 0; i < MAX_SNAKES; i++) if (sn[i].alive) {
        for (int k = sn[i].len - 1; k >= 0; k--) {
            int sx = (int)(sn[i].x[k] - cam_x) + AW / 2;
            int sy = (int)(sn[i].y[k] - cam_y) + AH / 2;
            if (sx < -18 || sx > AW + 18 || sy < -18 || sy > AH + 18) continue;
            int r = k == 0 ? 11 : 9;
            arc_circle(sx, sy, r + 1, (AC){17, 17, 17});
            arc_circle(sx, sy, r - 1, sn[i].col);
        }
        int hx = (int)(sn[i].x[0] - cam_x) + AW / 2;
        int hy = (int)(sn[i].y[0] - cam_y) + AH / 2;
        float ca = cosf(sn[i].ang), sa = sinf(sn[i].ang);
        arc_circle(hx + (int)(ca * 4 - sa * 4), hy + (int)(sa * 4 + ca * 4), 2, (AC){255, 255, 255});
        arc_circle(hx + (int)(ca * 4 + sa * 4), hy + (int)(sa * 4 - ca * 4), 2, (AC){255, 255, 255});
    }
    /* Minimap */
    int mx = AW - 56, my = 56, mr = 42;
    arc_circle(mx, my, mr, (AC){20, 24, 34});
    for (int i = 0; i < MAX_SNAKES; i++) if (sn[i].alive) {
        int bx = mx + (int)(sn[i].x[0] / WORLD_R * (mr - 4));
        int by = my + (int)(sn[i].y[0] / WORLD_R * (mr - 4));
        arc_circle(bx, by, sn[i].is_player ? 3 : 2, sn[i].is_player ? (AC){255, 255, 255} : sn[i].col);
    }

    char buf[48];
    snprintf(buf, sizeof buf, "LEN %d  KO %d", sn[0].len, kills);
    arc_text(18, 16, buf, 2, (AC){255, 255, 255});
    snprintf(buf, sizeof buf, "BEST %d", best);
    arc_text(18, 40, buf, 2, (AC){10, 185, 230});

    if (state == 0) {
        arc_rrect(130, 148, 380, 148, 14, (AC){20, 24, 34});
        arc_text_c(320, 168, "SLITHER ARENA", 4, (AC){10, 185, 230});
        arc_text_c(320, 222, "STICK / L+R: STEER  A: BOOST", 2, (AC){255, 255, 255});
        arc_text_c(320, 256, "PRESS A TO PLAY", 2, (AC){163, 230, 53});
    } else if (state == 2) {
        arc_rrect(150, 154, 340, 134, 14, (AC){20, 24, 34});
        arc_text_c(320, 174, "ELIMINATED", 4, (AC){255, 95, 95});
        snprintf(buf, sizeof buf, "LEN %d   KO %d", sn[0].len, kills);
        arc_text_c(320, 222, buf, 2, (AC){255, 255, 255});
        arc_text_c(320, 254, "PRESS A TO RETRY", 2, (AC){163, 230, 53});
    }
    arc_text(18, 454, "STICK/LR: STEER   A: BOOST   SEL+ST: EXIT", 1, (AC){210, 220, 235});
}

int main(int argc, char **argv) {
    if (argc >= 3 && !strcmp(argv[1], "--preview")) {
        reset_sl(1);
        for (int i = 0; i < 80; i++) sl_step(0.016f);
        sl_draw(); arc_dump_ppm(argv[2]); return 0;
    }
    arc_init(); arc_audio_init(); best = arc_load_best("slither"); reset_sl(0);
    while (!g_quit) {
        arc_poll();
        if (state == 0 && (g_p_a || g_p_st)) { reset_sl(1); arc_sfx(SFX_LEVELUP); }
        else if (state == 1) sl_step(0.016f);
        else if (state == 2 && (g_p_a || g_p_st)) { reset_sl(1); arc_sfx(SFX_LEVELUP); }
        sl_draw(); arc_present(); arc_audio_pump(); usleep(15000);
    }
    arc_audio_shutdown(); arc_shutdown();
    return 0;
}

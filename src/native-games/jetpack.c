/* jetpack.c - Jetpack Run: pure-C 60 FPS side-scrolling jetpack arcade with ALSA SFX */
#include "arc_fb.h"
#include "arc_audio.h"
#include <math.h>

#define MAX_ZAP 8
#define MAX_COIN 48
#define MAX_RK 4
#define MAX_PT 48
#define FLR_Y 424
#define CEIL_Y 46

typedef struct { float x, y, len; int ang; int active; } Zap;      /* ang: 0=horiz, 1=vert, 2=diag */
typedef struct { float x, y; int active; } Coin;
typedef struct { float x, y, warn_t; int active, launched; } Rocket;
typedef struct { float x, y, vx, vy, life; AC c; } Pt;

static float py, pvy, dist, speed, scroll_x, shield_t, invuln_t;
static int state, coins, bank, best, has_shield; /* 0=title,1=play,2=over,3=shop */
static int up_mag, up_shd, up_bst, shop_sel;
static Zap zaps[MAX_ZAP];
static Coin cns[MAX_COIN];
static Rocket rks[MAX_RK];
static Pt pts[MAX_PT];
static float zap_cd, coin_cd, rk_cd, shd_cd, sx_shd, sy_shd;
static int shd_pick;

static void save_jp(void) {
    mkdir("/data/arcadia", 0755);
    FILE *f = fopen("/data/arcadia/jetpack.sav", "w");
    if (!f) return;
    fprintf(f, "%d %d %d %d %d\n", best, bank, up_mag, up_shd, up_bst);
    fclose(f);
}
static void load_jp(void) {
    FILE *f = fopen("/data/arcadia/jetpack.sav", "r");
    if (!f) return;
    if (fscanf(f, "%d %d %d %d %d", &best, &bank, &up_mag, &up_shd, &up_bst) != 5) {}
    fclose(f);
}

static void emit_pt(float x, float y, float vx, float vy, float life, AC c) {
    for (int i = 0; i < MAX_PT; i++) {
        if (pts[i].life <= 0) { pts[i] = (Pt){x, y, vx, vy, life, c}; return; }
    }
}

static void reset_jp(int go_play) {
    py = 260; pvy = 0; dist = 0; coins = 0; scroll_x = 0;
    speed = 4.6f + up_bst * 0.3f;
    has_shield = (up_shd > 0); shield_t = 0; invuln_t = 0;
    zap_cd = 0.8f; coin_cd = 0.4f; rk_cd = 3.5f; shd_cd = 10.0f; shd_pick = 0;
    memset(zaps, 0, sizeof zaps); memset(cns, 0, sizeof cns);
    memset(rks, 0, sizeof rks); memset(pts, 0, sizeof pts);
    state = go_play ? 1 : 0;
}

static void spawn_coins(void) {
    int pattern = rand() % 3;
    float bx = AW + 30.0f, by = 120.0f + (float)(rand() % 210);
    int n = 6 + rand() % 6;
    for (int i = 0; i < n; i++) {
        for (int k = 0; k < MAX_COIN; k++) {
            if (!cns[k].active) {
                float ox = i * 28.0f;
                float oy = (pattern == 0) ? 0.0f : (pattern == 1 ? sinf(i * 0.65f) * 42.0f : (i - n * 0.5f) * 14.0f);
                float yy = by + oy;
                if (yy < CEIL_Y + 26) yy = CEIL_Y + 26;
                if (yy > FLR_Y - 26) yy = FLR_Y - 26;
                cns[k] = (Coin){ bx + ox, yy, 1 };
                break;
            }
        }
    }
}

static void draw_line_thick(int x0, int y0, int x1, int y1, int r, AC c) {
    int steps = abs(x1 - x0) > abs(y1 - y0) ? abs(x1 - x0) : abs(y1 - y0);
    if (steps < 1) steps = 1;
    for (int i = 0; i <= steps; i += 2) {
        int x = x0 + ((x1 - x0) * i) / steps;
        int y = y0 + ((y1 - y0) * i) / steps;
        arc_circle(x, y, r, c);
    }
}

static void jp_step(float dt, int thrust) {
    scroll_x += speed;
    dist += speed * 0.14f;
    if (speed < 9.2f) speed += dt * 0.09f;
    if (invuln_t > 0) invuln_t -= dt;

    if (thrust) {
        pvy -= 0.78f;
        if (pvy < -8.2f) pvy = -8.2f;
        emit_pt(132, py + 16, -2.5f - (rand() % 20) * 0.1f, 3.0f + (rand() % 20) * 0.1f, 0.22f, (AC){255, 200, 50});
        emit_pt(132, py + 16, -1.5f, 4.5f, 0.16f, (AC){255, 95, 40});
        arc_engine(95.0f + fabsf(pvy) * 9.0f, 0.07f);
    } else {
        pvy += 0.46f;
        if (pvy > 8.6f) pvy = 8.6f;
        arc_engine(0, 0);
    }
    py += pvy;
    if (py < CEIL_Y + 18) { py = CEIL_Y + 18; if (pvy < 0) pvy = 0; }
    if (py > FLR_Y - 18) { py = FLR_Y - 18; if (pvy > 0) pvy = 0; }

    /* Spawns */
    zap_cd -= dt;
    if (zap_cd <= 0) {
        for (int i = 0; i < MAX_ZAP; i++) if (!zaps[i].active) {
            zaps[i].active = 1;
            zaps[i].x = AW + 40;
            zaps[i].ang = rand() % 3;
            zaps[i].len = 86 + rand() % 56;
            zaps[i].y = CEIL_Y + 62 + rand() % (FLR_Y - CEIL_Y - 130);
            break;
        }
        zap_cd = 1.15f + (rand() % 90) * 0.01f - (speed - 4.6f) * 0.06f;
        if (zap_cd < 0.72f) zap_cd = 0.72f;
    }
    coin_cd -= dt;
    if (coin_cd <= 0) { spawn_coins(); coin_cd = 2.0f + (rand() % 120) * 0.01f; }

    rk_cd -= dt;
    if (rk_cd <= 0 && dist > 30) {
        for (int i = 0; i < MAX_RK; i++) if (!rks[i].active) {
            rks[i] = (Rocket){ AW - 24, py, 1.1f, 1, 0 };
            arc_sfx(SFX_CLICK);
            break;
        }
        rk_cd = 3.2f + (rand() % 200) * 0.01f - (speed - 4.6f) * 0.16f;
        if (rk_cd < 1.5f) rk_cd = 1.5f;
    }

    shd_cd -= dt;
    if (shd_cd <= 0 && !shd_pick && !has_shield) {
        shd_pick = 1; sx_shd = AW + 30; sy_shd = 120 + rand() % 220; shd_cd = 18.0f;
    }

    /* Update zaps */
    for (int i = 0; i < MAX_ZAP; i++) {
        if (!zaps[i].active) continue;
        zaps[i].x -= speed;
        if (zaps[i].x < -160) { zaps[i].active = 0; continue; }
        float hl = zaps[i].len * 0.5f;
        float dx = zaps[i].ang == 1 ? 0 : (zaps[i].ang == 0 ? hl : hl * 0.707f);
        float dy = zaps[i].ang == 0 ? 0 : (zaps[i].ang == 1 ? hl : hl * 0.707f);
        float x0 = zaps[i].x - dx, y0 = zaps[i].y - dy;
        float x1 = zaps[i].x + dx, y1 = zaps[i].y + dy;
        float vx = x1 - x0, vy = y1 - y0, l2 = vx * vx + vy * vy;
        float t = l2 > 1 ? ((146 - x0) * vx + (py - y0) * vy) / l2 : 0;
        if (t < 0) t = 0; if (t > 1) t = 1;
        float cx = x0 + vx * t - 146, cy = y0 + vy * t - py;
        if (invuln_t <= 0 && cx * cx + cy * cy < 20 * 20) {
            if (has_shield) { has_shield = 0; invuln_t = 1.0f; zaps[i].active = 0; arc_sfx(SFX_HIT); }
            else { arc_sfx(SFX_BOOM); arc_engine(0, 0); state = 2; if ((int)dist > best) best = (int)dist; bank += coins; save_jp(); }
        }
    }

    /* Coins with Magnet upgrade */
    float mag_r = 38.0f + up_mag * 26.0f;
    for (int i = 0; i < MAX_COIN; i++) {
        if (!cns[i].active) continue;
        cns[i].x -= speed;
        float dx = 146 - cns[i].x, dy = py - cns[i].y;
        float d2 = dx * dx + dy * dy;
        if (up_mag > 0 && d2 < mag_r * mag_r && d2 > 4) {
            float d = sqrtf(d2);
            cns[i].x += dx / d * 7.5f; cns[i].y += dy / d * 7.5f;
        }
        if (d2 < 24 * 24) {
            cns[i].active = 0; coins++;
            arc_sfx(SFX_COIN);
            emit_pt(cns[i].x, cns[i].y, 0, -2, 0.25f, (AC){255, 232, 80});
        } else if (cns[i].x < -20) cns[i].active = 0;
    }

    /* Shield pickup */
    if (shd_pick) {
        sx_shd -= speed;
        float dx = 146 - sx_shd, dy = py - sy_shd;
        if (dx * dx + dy * dy < 28 * 28) { shd_pick = 0; has_shield = 1; arc_sfx(SFX_POWER); }
        else if (sx_shd < -30) shd_pick = 0;
    }

    /* Rockets */
    for (int i = 0; i < MAX_RK; i++) {
        if (!rks[i].active) continue;
        if (!rks[i].launched) {
            rks[i].warn_t -= dt;
            rks[i].y += (py - rks[i].y) * 0.08f;
            if (rks[i].warn_t <= 0) { rks[i].launched = 1; rks[i].x = AW + 20; arc_sfx(SFX_BOOST); }
        } else {
            rks[i].x -= speed * 2.1f;
            emit_pt(rks[i].x + 24, rks[i].y, 2.0f, (rand() % 10 - 5) * 0.2f, 0.18f, (AC){220, 224, 232});
            float dx = 146 - rks[i].x, dy = py - rks[i].y;
            if (invuln_t <= 0 && dx * dx + dy * dy < 24 * 24) {
                rks[i].active = 0;
                if (has_shield) { has_shield = 0; invuln_t = 1.0f; arc_sfx(SFX_HIT); }
                else { arc_sfx(SFX_BOOM); arc_engine(0, 0); state = 2; if ((int)dist > best) best = (int)dist; bank += coins; save_jp(); }
            }
            if (rks[i].x < -60) rks[i].active = 0;
        }
    }

    for (int i = 0; i < MAX_PT; i++) {
        if (pts[i].life <= 0) continue;
        pts[i].x += pts[i].vx; pts[i].y += pts[i].vy; pts[i].life -= dt;
    }
}

static void jp_draw(void) {
    /* High-contrast sci-fi lab backdrop */
    AC wall = g_dark ? (AC){26, 30, 42} : (AC){42, 54, 72};
    AC pnl  = g_dark ? (AC){36, 42, 58} : (AC){56, 70, 94};
    AC win  = g_dark ? (AC){52, 74, 108} : (AC){92, 134, 178};
    arc_clear(wall);
    int off = ((int)scroll_x) % 160;
    for (int x = -off; x < AW + 160; x += 160) {
        arc_rect(x + 12, CEIL_Y + 14, 136, 120, pnl);
        arc_rect(x + 26, CEIL_Y + 28, 108, 72, win);
        arc_rect(x + 26, CEIL_Y + 62, 108, 4, wall);
        arc_rect(x + 12, 220, 136, 190, pnl);
        arc_rect(x + 74, 220, 12, 190, wall);
        arc_rect(x + 30, 310, 26, 20, (AC){240, 190, 56});
    }
    /* Ceiling & floor */
    arc_rect(0, 0, AW, CEIL_Y, (AC){18, 22, 30});
    arc_rect(0, CEIL_Y - 5, AW, 5, (AC){10, 185, 230});
    arc_rect(0, FLR_Y, AW, AH - FLR_Y, (AC){30, 34, 42});
    arc_rect(0, FLR_Y, AW, 6, (AC){255, 198, 42});
    int foff = ((int)scroll_x) % 48;
    for (int x = -foff; x < AW + 48; x += 48) arc_rect(x, FLR_Y, 18, 6, (AC){17, 17, 17});

    /* Coins */
    for (int i = 0; i < MAX_COIN; i++) if (cns[i].active) {
        arc_circle((int)cns[i].x, (int)cns[i].y, 9, (AC){17, 17, 17});
        arc_circle((int)cns[i].x, (int)cns[i].y, 7, (AC){255, 220, 48});
        arc_rect((int)cns[i].x - 1, (int)cns[i].y - 4, 3, 8, (AC){255, 250, 180});
    }
    /* Shield pickup */
    if (shd_pick) {
        arc_circle((int)sx_shd, (int)sy_shd, 15, (AC){10, 185, 230});
        arc_circle((int)sx_shd, (int)sy_shd, 10, (AC){220, 250, 255});
    }
    /* Zappers */
    int flicker = ((int)(dist * 4.0f)) & 1;
    for (int i = 0; i < MAX_ZAP; i++) if (zaps[i].active) {
        float hl = zaps[i].len * 0.5f;
        float dx = zaps[i].ang == 1 ? 0 : (zaps[i].ang == 0 ? hl : hl * 0.707f);
        float dy = zaps[i].ang == 0 ? 0 : (zaps[i].ang == 1 ? hl : hl * 0.707f);
        int x0 = (int)(zaps[i].x - dx), y0 = (int)(zaps[i].y - dy);
        int x1 = (int)(zaps[i].x + dx), y1 = (int)(zaps[i].y + dy);
        draw_line_thick(x0, y0, x1, y1, 7, (AC){255, 110, 20});
        draw_line_thick(x0, y0, x1, y1, 3, flicker ? (AC){255, 250, 140} : (AC){255, 185, 50});
        arc_circle(x0, y0, 11, (AC){28, 30, 36}); arc_circle(x0, y0, 7, (AC){255, 90, 40});
        arc_circle(x1, y1, 11, (AC){28, 30, 36}); arc_circle(x1, y1, 7, (AC){255, 90, 40});
    }
    /* Rockets */
    for (int i = 0; i < MAX_RK; i++) if (rks[i].active) {
        if (!rks[i].launched) {
            arc_rrect(AW - 56, (int)rks[i].y - 18, 42, 36, 8, (AC){240, 48, 48});
            arc_text_c(AW - 35, (int)rks[i].y - 10, "!", 3, (AC){255, 255, 255});
        } else {
            int rx = (int)rks[i].x, ry = (int)rks[i].y;
            arc_rrect(rx - 18, ry - 9, 40, 18, 7, (AC){225, 55, 55});
            arc_rect(rx + 12, ry - 13, 12, 26, (AC){40, 44, 52});
            arc_circle(rx - 18, ry, 7, (AC){255, 224, 71});
        }
    }
    /* Particles */
    for (int i = 0; i < MAX_PT; i++) if (pts[i].life > 0) {
        arc_circle((int)pts[i].x, (int)pts[i].y, 4, pts[i].c);
    }
    /* Runner + Jetpack */
    int rx = 146, ry = (int)py;
    if (has_shield) arc_circle(rx, ry, 28, (AC){10, 185, 230});
    arc_rrect(rx - 20, ry - 10, 12, 24, 4, (AC){90, 96, 110}); /* jetpack */
    arc_rrect(rx - 9, ry - 12, 20, 26, 5, (AC){236, 240, 248}); /* suit */
    arc_rect(rx - 5, ry + 14, 6, 8, (AC){40, 44, 56});
    arc_rect(rx + 3, ry + 14, 6, 8, (AC){40, 44, 56});
    arc_circle(rx + 1, ry - 16, 10, (AC){255, 210, 170}); /* head */
    arc_rect(rx - 9, ry - 26, 20, 7, (AC){230, 50, 50}); /* bandana */
    arc_circle(rx + 6, ry - 17, 2, (AC){17, 17, 17});

    /* HUD */
    char buf[48];
    snprintf(buf, sizeof buf, "%dM", (int)dist);
    arc_text(20, 14, buf, 3, (AC){255, 255, 255});
    snprintf(buf, sizeof buf, "COINS %d", coins);
    arc_text(200, 18, buf, 2, (AC){255, 224, 71});
    snprintf(buf, sizeof buf, "BEST %dM", best);
    arc_text(440, 18, buf, 2, (AC){130, 220, 255});

    if (state == 0) {
        arc_rrect(130, 130, 380, 165, 14, (AC){20, 24, 34});
        arc_text_c(320, 152, "JETPACK RUN", 4, (AC){255, 224, 71});
        arc_text_c(320, 206, "HOLD A / UP: THRUST", 2, (AC){255, 255, 255});
        arc_text_c(320, 238, "X: UPGRADES   BANK:", 2, (AC){10, 185, 230});
        snprintf(buf, sizeof buf, "%d COINS", bank);
        arc_text_c(320, 266, buf, 2, (AC){255, 224, 71});
    } else if (state == 2) {
        arc_rrect(140, 128, 360, 176, 14, (AC){20, 24, 34});
        arc_text_c(320, 148, "CRASHED!", 4, (AC){255, 95, 95});
        snprintf(buf, sizeof buf, "DIST %dM  +%d COINS", (int)dist, coins);
        arc_text_c(320, 198, buf, 2, (AC){255, 255, 255});
        arc_text_c(320, 232, "A: PLAY AGAIN", 2, (AC){163, 230, 53});
        arc_text_c(320, 264, "X: UPGRADE SHOP", 2, (AC){10, 185, 230});
    } else if (state == 3) {
        arc_rrect(100, 92, 440, 260, 14, (AC){20, 24, 34});
        arc_text_c(320, 112, "GEAR SHOP", 3, (AC){255, 224, 71});
        snprintf(buf, sizeof buf, "BANK: %d COINS", bank);
        arc_text_c(320, 146, buf, 2, (AC){163, 230, 53});
        const char *names[3] = { "COIN MAGNET", "START SHIELD", "TURBO BOOST" };
        int lvls[3] = { up_mag, up_shd, up_bst };
        for (int i = 0; i < 3; i++) {
            int y = 186 + i * 48;
            int cost = 25 + lvls[i] * 35;
            arc_rrect(128, y, 384, 40, 8, i == shop_sel ? (AC){10, 185, 230} : (AC){42, 48, 64});
            snprintf(buf, sizeof buf, "%s LV%d  (%dC)", names[i], lvls[i], cost);
            arc_text(146, y + 12, buf, 2, i == shop_sel ? (AC){17, 17, 17} : (AC){255, 255, 255});
        }
        arc_text_c(320, 330, "A: BUY   B: BACK", 1, (AC){190, 200, 215});
    }
    arc_text(18, 448, "A/UP: THRUST   X: SHOP   SEL+ST: EXIT", 1, (AC){255, 255, 255});
}

int main(int argc, char **argv) {
    if (argc >= 3 && !strcmp(argv[1], "--preview")) {
        reset_jp(1);
        for (int i = 0; i < 160; i++) jp_step(0.016f, (i % 45) < 18);
        jp_draw();
        arc_dump_ppm(argv[2]);
        return 0;
    }
    arc_init(); arc_audio_init(); load_jp(); reset_jp(0);
    while (!g_quit) {
        arc_poll();
        if (state == 0) {
            if (g_p_a || g_p_up) { reset_jp(1); arc_sfx(SFX_JUMP); }
            if (g_p_x) { state = 3; shop_sel = 0; arc_sfx(SFX_CLICK); }
        } else if (state == 1) {
            jp_step(0.016f, g_in_a || g_in_up || g_ly < -0.45f);
        } else if (state == 2) {
            arc_engine(0, 0);
            if (g_p_a || g_p_up) { reset_jp(1); arc_sfx(SFX_JUMP); }
            if (g_p_x) { state = 3; shop_sel = 0; arc_sfx(SFX_CLICK); }
        } else if (state == 3) {
            if (g_p_up && shop_sel > 0) shop_sel--;
            if (g_p_dn && shop_sel < 2) shop_sel++;
            if (g_p_b) state = 0;
            if (g_p_a) {
                int *lv = shop_sel == 0 ? &up_mag : (shop_sel == 1 ? &up_shd : &up_bst);
                int cost = 25 + (*lv) * 35;
                if (*lv < 5 && bank >= cost) { bank -= cost; (*lv)++; save_jp(); arc_sfx(SFX_LEVELUP); }
                else arc_sfx(SFX_HIT);
            }
        }
        jp_draw();
        arc_present();
        arc_audio_pump();
        usleep(15000);
    }
    arc_engine(0, 0); arc_audio_shutdown(); arc_shutdown();
    return 0;
}

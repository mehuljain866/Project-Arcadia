/* hilldrive.c - Hill Drive: pure-C 60 FPS 2D physics hill-climb racer with upgrades & ALSA SFX */
#include "arc_fb.h"
#include "arc_audio.h"
#include <math.h>

#define MAX_HC 64
typedef struct { float x; int taken; } Item;

static float car_x, car_y, car_vx, car_vy, car_ang, car_omega, fuel, max_fuel, cam_x;
static float air_rot, air_t, dist_m, best_m, last_coin_x, last_fuel_x;
static int state, coins, bank, up_eng, up_sus, up_tir, up_fue, shop_sel, airborne, flips;
static char banner[40];
static float banner_t;
static Item hcoins[MAX_HC], hfuels[16];

static void save_hd(void) {
    mkdir("/data/arcadia", 0755);
    FILE *f = fopen("/data/arcadia/hilldrive.sav", "w");
    if (!f) return;
    fprintf(f, "%d %d %d %d %d %d\n", (int)best_m, bank, up_eng, up_sus, up_tir, up_fue);
    fclose(f);
}
static void load_hd(void) {
    FILE *f = fopen("/data/arcadia/hilldrive.sav", "r");
    if (!f) return;
    int bm = 0;
    if (fscanf(f, "%d %d %d %d %d %d", &bm, &bank, &up_eng, &up_sus, &up_tir, &up_fue) == 6) best_m = (float)bm;
    fclose(f);
}

static float terrain_h(float wx) {
    if (wx < 0) return 350.0f;
    float amp = 26.0f + fminf(wx * 0.018f, 68.0f);
    return 350.0f - sinf(wx * 0.0085f) * amp - sinf(wx * 0.021f + 0.7f) * (amp * 0.34f)
           - cosf(wx * 0.0037f) * (amp * 0.42f);
}
static float terrain_slope(float wx) {
    return (terrain_h(wx + 4.0f) - terrain_h(wx - 4.0f)) / 8.0f;
}

static void reset_hd(int go_play) {
    car_x = 120; car_y = terrain_h(120) - 24; car_vx = 0; car_vy = 0;
    car_ang = 0; car_omega = 0;
    max_fuel = 100.0f + up_fue * 22.0f; fuel = max_fuel;
    cam_x = 0; dist_m = 0; coins = 0; flips = 0; air_rot = 0; air_t = 0; airborne = 0;
    banner[0] = '\0'; banner_t = 0;
    last_coin_x = 240; last_fuel_x = 900;
    memset(hcoins, 0, sizeof hcoins); memset(hfuels, 0, sizeof hfuels);
    for (int i = 0; i < 40; i++) { hcoins[i].x = 260 + i * 52; hcoins[i].taken = 0; }
    last_coin_x = 260 + 40 * 52;
    for (int i = 0; i < 10; i++) { hfuels[i].x = 900 + i * 850; hfuels[i].taken = 0; }
    last_fuel_x = 900 + 10 * 850;
    state = go_play ? 1 : 0;
}

static void hd_step(float dt, int gas, int brk) {
    if (banner_t > 0) banner_t -= dt;
    /* Keep items populated ahead */
    for (int i = 0; i < MAX_HC; i++) {
        if (hcoins[i].taken || hcoins[i].x < car_x - 320) {
            hcoins[i].x = last_coin_x + 56.0f + (rand() % 30);
            hcoins[i].taken = 0; last_coin_x = hcoins[i].x;
        }
    }
    for (int i = 0; i < 16; i++) {
        if (hfuels[i].taken || hfuels[i].x < car_x - 400) {
            hfuels[i].x = last_fuel_x + 760.0f + (rand() % 180);
            hfuels[i].taken = 0; last_fuel_x = hfuels[i].x;
        }
    }

    float wb = 28.0f; /* half wheelbase */
    float ca = cosf(car_ang), sa = sinf(car_ang);
    float rx = car_x - ca * wb, ry = car_y - sa * wb + 18.0f;
    float fx = car_x + ca * wb, fy = car_y + sa * wb + 18.0f;
    float gr = terrain_h(rx), gf = terrain_h(fx);
    int r_on = (ry >= gr - 4.0f), f_on = (fy >= gf - 4.0f);
    int grounded = r_on || f_on;

    /* Fuel drain */
    float drain = (gas || brk) ? 4.8f : 1.7f;
    fuel -= drain * dt;
    if (fuel <= 0) {
        fuel = 0;
        if (fabsf(car_vx) < 0.35f) {
            state = 2; bank += coins; if (dist_m > best_m) best_m = dist_m; save_hd();
            snprintf(banner, sizeof banner, "OUT OF FUEL!"); banner_t = 99;
            arc_engine(0, 0); arc_sfx(SFX_HIT); return;
        }
        gas = 0; brk = 0;
    }

    float accel = 0.22f + up_eng * 0.045f + up_tir * 0.025f;
    float maxv  = 7.2f + up_eng * 0.9f;
    if (grounded) {
        if (airborne && air_t > 0.45f) {
            int bonus = (int)(air_t * 15.0f) + flips * 80;
            coins += bonus;
            snprintf(banner, sizeof banner, flips > 0 ? "FLIP! +%dC" : "AIR TIME +%dC", bonus);
            banner_t = 1.6f; arc_sfx(SFX_LEVELUP);
        }
        airborne = 0; air_t = 0; air_rot = 0; flips = 0;
        float sl = (terrain_slope(rx) + terrain_slope(fx)) * 0.5f;
        float target_ang = atanf(sl);
        car_omega += (target_ang - car_ang) * (0.16f + up_sus * 0.025f);
        car_omega *= 0.72f;
        car_vx += sinf(target_ang) * 0.22f; /* gravity along slope */
        if (gas) car_vx += accel;
        if (brk) car_vx -= accel * 0.85f;
        car_vx *= (0.985f - (0.008f - up_tir * 0.0012f));
        if (car_vx > maxv) car_vx = maxv;
        if (car_vx < -4.2f) car_vx = -4.2f;
        float gy = (gr + gf) * 0.5f - 21.0f;
        if (car_y > gy) { car_y = gy; if (car_vy > 0) car_vy = -car_vy * (0.18f - up_sus * 0.02f); }
        else car_vy += 0.36f;
    } else {
        airborne = 1; air_t += dt;
        car_vy += 0.30f;
        if (gas) car_omega -= 0.008f; /* wheelie / backflip torque */
        if (brk) car_omega += 0.008f; /* nose down / frontflip */
        car_omega *= 0.96f;
        air_rot += fabsf(car_omega);
        if (air_rot >= 5.6f) { air_rot -= 5.6f; flips++; }
    }

    car_x += car_vx; if (car_x < 40) { car_x = 40; if (car_vx < 0) car_vx = 0; }
    car_y += car_vy;
    car_ang += car_omega;
    if (car_ang > 3.14159f) car_ang -= 6.28318f;
    if (car_ang < -3.14159f) car_ang += 6.28318f;

    /* Roof crash check */
    float hy = car_y - cosf(car_ang) * 20.0f;
    if (grounded && fabsf(car_ang) > 2.15f && hy >= terrain_h(car_x) - 6.0f) {
        state = 2; bank += coins; if (dist_m > best_m) best_m = dist_m; save_hd();
        snprintf(banner, sizeof banner, "FLIPPED OVER!"); banner_t = 99;
        arc_engine(0, 0); arc_sfx(SFX_BOOM); return;
    }

    float cur_m = (car_x - 120.0f) * 0.08f;
    if (cur_m > dist_m) dist_m = cur_m;
    cam_x = car_x - 200.0f;

    /* Engine audio */
    arc_engine(58.0f + fabsf(car_vx) * 18.0f + (gas ? 24.0f : 0.0f), gas ? 0.08f : 0.03f);

    /* Pickups */
    for (int i = 0; i < MAX_HC; i++) {
        if (hcoins[i].taken) continue;
        float cy = terrain_h(hcoins[i].x) - 24.0f;
        float dx = hcoins[i].x - car_x, dy = cy - car_y;
        if (dx * dx + dy * dy < 32 * 32) { hcoins[i].taken = 1; coins += 5; arc_sfx(SFX_COIN); }
    }
    for (int i = 0; i < 16; i++) {
        if (hfuels[i].taken) continue;
        float fy2 = terrain_h(hfuels[i].x) - 22.0f;
        float dx = hfuels[i].x - car_x, dy = fy2 - car_y;
        if (dx * dx + dy * dy < 36 * 36) { hfuels[i].taken = 1; fuel = max_fuel; arc_sfx(SFX_POWER); snprintf(banner, sizeof banner, "FULL FUEL!"); banner_t = 1.2f; }
    }
}

static void hd_draw(void) {
    AC sky = g_dark ? (AC){20, 26, 44} : (AC){96, 186, 250};
    arc_clear(sky);
    /* Distant rolling mountains */
    AC mtn = g_dark ? (AC){36, 48, 72} : (AC){132, 200, 232};
    for (int x = 0; x < AW; x += 4) {
        int mh = 250 + (int)(sinf((x + cam_x * 0.25f) * 0.009f) * 42.0f);
        arc_rect(x, mh, 4, AH - mh, mtn);
    }
    /* Foreground dirt + grass hills */
    AC dirt = (AC){138, 86, 46}, grass = (AC){72, 182, 62};
    for (int x = 0; x < AW; x += 2) {
        int gy = (int)terrain_h(x + cam_x);
        arc_rect(x, gy, 2, AH - gy, dirt);
        arc_rect(x, gy, 2, 10, grass);
    }
    /* Coins & fuel cans */
    for (int i = 0; i < MAX_HC; i++) if (!hcoins[i].taken) {
        int sx = (int)(hcoins[i].x - cam_x);
        if (sx < -20 || sx > AW + 20) continue;
        int sy = (int)terrain_h(hcoins[i].x) - 24;
        arc_circle(sx, sy, 10, (AC){17, 17, 17});
        arc_circle(sx, sy, 8, (AC){255, 220, 48});
    }
    for (int i = 0; i < 16; i++) if (!hfuels[i].taken) {
        int sx = (int)(hfuels[i].x - cam_x);
        if (sx < -30 || sx > AW + 30) continue;
        int sy = (int)terrain_h(hfuels[i].x) - 34;
        arc_rrect(sx - 12, sy, 24, 28, 4, (AC){232, 42, 42});
        arc_rect(sx - 6, sy - 6, 12, 6, (AC){40, 44, 52});
        arc_text_c(sx, sy + 8, "F", 2, (AC){255, 255, 255});
    }

    /* Car (chassis + driver + 2 suspension wheels) */
    int sx = (int)(car_x - cam_x), sy = (int)car_y;
    float ca = cosf(car_ang), sa = sinf(car_ang);
    int rwx = sx - (int)(ca * 26.0f), rwy = sy - (int)(sa * 26.0f) + 14;
    int fwx = sx + (int)(ca * 26.0f), fwy = sy + (int)(sa * 26.0f) + 14;
    arc_rrect(sx - 34, sy - 8, 68, 20, 6, (AC){235, 58, 48});
    arc_rrect(sx - 14, sy - 22, 24, 16, 5, (AC){250, 220, 175}); /* driver */
    arc_rect(sx - 15, sy - 26, 28, 7, (AC){255, 224, 71}); /* cap */
    arc_circle(rwx, rwy, 13, (AC){17, 17, 17}); arc_circle(rwx, rwy, 6, (AC){190, 198, 212});
    arc_circle(fwx, fwy, 13, (AC){17, 17, 17}); arc_circle(fwx, fwy, 6, (AC){190, 198, 212});

    /* HUD */
    char buf[48];
    arc_rrect(16, 14, 168, 22, 6, (AC){20, 24, 34});
    int fw = (int)(156.0f * (fuel / max_fuel)); if (fw < 0) fw = 0;
    arc_rect(22, 18, fw, 14, fuel < 25 ? (AC){255, 70, 70} : (AC){74, 218, 102});
    arc_text(26, 21, "FUEL", 1, (AC){17, 17, 17});
    snprintf(buf, sizeof buf, "%dM", (int)dist_m);
    arc_text_c(320, 14, buf, 3, (AC){255, 255, 255});
    snprintf(buf, sizeof buf, "COINS %d", coins);
    arc_text(470, 18, buf, 2, (AC){255, 224, 71});

    if (banner_t > 0 && banner[0]) arc_text_c(320, 62, banner, 3, (AC){255, 224, 71});

    if (state == 0) {
        arc_rrect(130, 120, 380, 170, 14, (AC){20, 24, 34});
        arc_text_c(320, 140, "HILL DRIVE", 4, (AC){255, 224, 71});
        arc_text_c(320, 194, "A/RIGHT: GAS   B/LEFT: BRAKE", 2, (AC){255, 255, 255});
        arc_text_c(320, 226, "X: GARAGE UPGRADES", 2, (AC){10, 185, 230});
        snprintf(buf, sizeof buf, "BEST %dM  BANK %dC", (int)best_m, bank);
        arc_text_c(320, 256, buf, 2, (AC){163, 230, 53});
    } else if (state == 2) {
        arc_rrect(140, 120, 360, 180, 14, (AC){20, 24, 34});
        arc_text_c(320, 140, banner[0] ? banner : "RUN OVER", 3, (AC){255, 95, 95});
        snprintf(buf, sizeof buf, "%dM   +%d COINS", (int)dist_m, coins);
        arc_text_c(320, 186, buf, 2, (AC){255, 255, 255});
        arc_text_c(320, 222, "A: DRIVE AGAIN", 2, (AC){163, 230, 53});
        arc_text_c(320, 256, "X: GARAGE UPGRADES", 2, (AC){10, 185, 230});
    } else if (state == 3) {
        arc_rrect(96, 80, 448, 290, 14, (AC){20, 24, 34});
        arc_text_c(320, 98, "GARAGE", 3, (AC){255, 224, 71});
        snprintf(buf, sizeof buf, "BANK: %d COINS", bank);
        arc_text_c(320, 130, buf, 2, (AC){163, 230, 53});
        const char *ns[4] = { "ENGINE", "SUSPENSION", "TIRES", "FUEL TANK" };
        int lv[4] = { up_eng, up_sus, up_tir, up_fue };
        for (int i = 0; i < 4; i++) {
            int y = 166 + i * 44;
            int cost = 30 + lv[i] * 40;
            arc_rrect(124, y, 392, 38, 8, i == shop_sel ? (AC){10, 185, 230} : (AC){42, 48, 64});
            snprintf(buf, sizeof buf, "%s LV%d  (%dC)", ns[i], lv[i], cost);
            arc_text(142, y + 12, buf, 2, i == shop_sel ? (AC){17, 17, 17} : (AC){255, 255, 255});
        }
        arc_text_c(320, 346, "A: BUY   B: BACK", 1, (AC){190, 200, 215});
    }
    arc_text(18, 452, "A/RT: GAS   B/LT: BRAKE   X: GARAGE   SEL+ST: EXIT", 1, (AC){255, 255, 255});
}

int main(int argc, char **argv) {
    if (argc >= 3 && !strcmp(argv[1], "--preview")) {
        reset_hd(1);
        for (int i = 0; i < 140; i++) hd_step(0.016f, 1, 0);
        hd_draw();
        arc_dump_ppm(argv[2]);
        return 0;
    }
    arc_init(); arc_audio_init(); load_hd(); reset_hd(0);
    while (!g_quit) {
        arc_poll();
        if (state == 0) {
            if (g_p_a || g_p_rt) { reset_hd(1); arc_sfx(SFX_BOOST); }
            if (g_p_x) { state = 3; shop_sel = 0; arc_sfx(SFX_CLICK); }
        } else if (state == 1) {
            hd_step(0.016f, g_in_a || g_in_rt || g_lx > 0.45f, g_in_b || g_in_lt || g_lx < -0.45f);
        } else if (state == 2) {
            arc_engine(0, 0);
            if (g_p_a || g_p_rt) reset_hd(1);
            if (g_p_x) { state = 3; shop_sel = 0; }
        } else if (state == 3) {
            if (g_p_up && shop_sel > 0) shop_sel--;
            if (g_p_dn && shop_sel < 3) shop_sel++;
            if (g_p_b) state = 0;
            if (g_p_a) {
                int *lv = shop_sel == 0 ? &up_eng : (shop_sel == 1 ? &up_sus : (shop_sel == 2 ? &up_tir : &up_fue));
                int cost = 30 + (*lv) * 40;
                if (*lv < 5 && bank >= cost) { bank -= cost; (*lv)++; save_hd(); arc_sfx(SFX_LEVELUP); }
                else arc_sfx(SFX_HIT);
            }
        }
        hd_draw();
        arc_present();
        arc_audio_pump();
        usleep(15000);
    }
    arc_engine(0, 0); arc_audio_shutdown(); arc_shutdown();
    return 0;
}

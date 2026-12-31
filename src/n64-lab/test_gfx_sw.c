#include "gfx_sw_fbdev.h"

#include <stdio.h>
#include <stdlib.h>
#include <time.h>

static void fail(const char *msg) {
    fprintf(stderr, "FAIL: %s\n", msg);
    exit(1);
}

static void make_checker_tex(uint16_t *buf, int size) {
    int y, x;
    int sh = (size == 32) ? 3 : 2;
    for (y = 0; y < size; y++) {
        for (x = 0; x < size; x++) {
            int chk = ((x >> sh) ^ (y >> sh)) & 1;
            buf[y * size + x] = chk ? sw3d_rgb565(250, 210, 60) : sw3d_rgb565(40, 120, 220);
        }
    }
}

int main(void) {
    static sw3d_ctx_t ctx;
    uint16_t tex_hi[32 * 32];
    uint16_t tex_lo[16 * 16];
    sw3d_tex_pair_t pair;
    sw3d_frameskip_t fs;
    uint16_t bg = sw3d_rgb565(12, 16, 24);
    uint16_t near_col = sw3d_rgb565(255, 64, 64);
    uint16_t far_col = sw3d_rgb565(64, 255, 64);
    sw3d_vert_t v0, v1, v2;
    int i, text_fg_hits = 0, text_out_hits = 0;
    uint16_t fg = sw3d_rgb565(255, 255, 255);
    uint16_t outline = sw3d_rgb565(0, 0, 0);
    clock_t t0, t1;
    double ms_hi, ms_lo;

    sw3d_init(&ctx);
    if (ctx.res != SW3D_RES_320X240 || ctx.w != 320 || ctx.h != 240)
        fail("default resolution must be 320x240");

    make_checker_tex(tex_hi, 32);
    make_checker_tex(tex_lo, 16);
    pair.hi = (sw3d_tex_t){ tex_hi, 31, 5 };
    pair.lo = (sw3d_tex_t){ tex_lo, 15, 4 };

    /* 1. Default 320x240 Z-occlusion + dual-res texture selection */
    if (sw3d_pick_tex(&ctx, &pair)->mask != 31) fail("320x240 mode should select 32x32 half-scale texture");
    sw3d_clear(&ctx, bg);
    v0 = (sw3d_vert_t){ 80,  40, 20000, 0, 0, far_col };
    v1 = (sw3d_vert_t){ 240, 40, 20000, 0, 0, far_col };
    v2 = (sw3d_vert_t){ 160, 200, 20000, 0, 0, far_col };
    sw3d_draw_tri(&ctx, &v0, &v1, &v2, NULL, 0);

    v0 = (sw3d_vert_t){ 110, 70, 10000, 0, 0, near_col };
    v1 = (sw3d_vert_t){ 210, 70, 10000, 0, 0, near_col };
    v2 = (sw3d_vert_t){ 160, 170, 10000, 0, 0, near_col };
    sw3d_draw_tri(&ctx, &v0, &v1, &v2, NULL, 0);

    if (ctx.color[110 * ctx.w + 160] != near_col) fail("320x240 closer triangle did not occlude farther one");
    if (ctx.color[50 * ctx.w + 160] != far_col) fail("320x240 farther triangle missing outside overlap");

    /* Exact 2x upscale check (pixel (160,110) -> (320,220) and (321,221)) */
    sw3d_upscale_to_out(&ctx);
    if (ctx.out565[220 * SW3D_OUT_W + 320] != near_col || ctx.out565[221 * SW3D_OUT_W + 321] != near_col)
        fail("exact 2x upscale mismatch for 320x240");

    /* 2. Far-clip test (z=40000 beyond 50% => 32767) */
    v0 = (sw3d_vert_t){ 10, 10, 40000, 0, 0, near_col };
    v1 = (sw3d_vert_t){ 50, 10, 40000, 0, 0, near_col };
    v2 = (sw3d_vert_t){ 30, 50, 40000, 0, 0, near_col };
    sw3d_draw_tri(&ctx, &v0, &v1, &v2, NULL, 0);
    if (ctx.tris_clipped != 1) fail("far-clip plane did not reject z=40000 triangle");

    /* 3. On-the-fly toggle to 240x180 turbo mode + quarter texture selection */
    if (sw3d_toggle_res(&ctx) != SW3D_RES_240X180 || ctx.w != 240 || ctx.h != 180)
        fail("toggle to 240x180 failed");
    if (sw3d_pick_tex(&ctx, &pair)->mask != 15) fail("240x180 mode should select 16x16 quarter-scale texture");
    sw3d_clear(&ctx, bg);
    v0 = (sw3d_vert_t){ 10, 100, 8000, 0, 0, 0 };
    v1 = (sw3d_vert_t){ 90, 100, 8000, 16 << 8, 0, 0 };
    v2 = (sw3d_vert_t){ 50, 170, 8000, 8 << 8, 16 << 8, 0 };
    sw3d_draw_tri(&ctx, &v0, &v1, &v2, sw3d_pick_tex(&ctx, &pair), 0);
    if (ctx.color[125 * ctx.w + 50] == bg) fail("240x180 textured triangle wrote no pixel");

    /* 4. Split-layer native 640x480 bold outlined text */
    sw3d_upscale_to_out(&ctx);
    sw3d_draw_text_outlined(&ctx, 20, 20, 2, "320X240 / 24FPS OK", fg, outline);
    for (i = 0; i < 640 * 80; i++) {
        if (ctx.out565[i] == fg) text_fg_hits++;
        if (ctx.out565[i] == outline) text_out_hits++;
    }
    if (text_fg_hits < 100 || text_out_hits < 100) fail("native 640x480 outlined text missing");

    /* 5. Default 24 FPS + dynamic runtime FPS cap adjustment */
    sw3d_fs_init(&fs, SW3D_TARGET_FPS, SW3D_MAX_FRAMESKIP);
    if (fs.target_fps != 24) fail("default target FPS must be 24");
    if (sw3d_fs_should_draw(&fs, 100000) != 0) fail("overdue frame 1 should skip at 24 FPS");
    if (sw3d_fs_should_draw(&fs, 100000) != 0) fail("overdue frame 2 should skip at 24 FPS");
    if (sw3d_fs_should_draw(&fs, 100000) != 1) fail("frame 3 must draw (max_skip=2)");
    sw3d_fs_set_target_fps(&fs, 30);
    if (fs.target_fps != 30 || fs.target_frame_us != 33333u) fail("dynamic FPS cap update to 30 failed");
    sw3d_fs_set_target_fps(&fs, 15);
    if (fs.target_fps != 15 || fs.target_frame_us != 66666u) fail("dynamic FPS cap update to 15 failed");

    /* 6. Dual-mode benchmark: 200 frames at 320x240 vs 240x180 */
    sw3d_set_res(&ctx, SW3D_RES_320X240);
    t0 = clock();
    for (i = 0; i < 200; i++) {
        int t;
        sw3d_clear(&ctx, bg);
        for (t = 0; t < 16; t++) {
            int ox = (t % 4) * 72 + 12;
            int oy = (t / 4) * 54 + 8;
            v0 = (sw3d_vert_t){ ox, oy, 12000, 0, 0, 0 };
            v1 = (sw3d_vert_t){ ox + 58, oy, 12000, 32 << 8, 0, 0 };
            v2 = (sw3d_vert_t){ ox + 29, oy + 46, 12000, 16 << 8, 32 << 8, 0 };
            sw3d_draw_tri(&ctx, &v0, &v1, &v2, sw3d_pick_tex(&ctx, &pair), 0);
        }
        sw3d_upscale_to_out(&ctx);
        sw3d_draw_text_outlined(&ctx, 16, 16, 2, "FPS 24  320X240", fg, outline);
    }
    t1 = clock();
    ms_hi = (double)(t1 - t0) * 1000.0 / (double)CLOCKS_PER_SEC / 200.0;

    sw3d_set_res(&ctx, SW3D_RES_240X180);
    t0 = clock();
    for (i = 0; i < 200; i++) {
        int t;
        sw3d_clear(&ctx, bg);
        for (t = 0; t < 16; t++) {
            int ox = (t % 4) * 52 + 12;
            int oy = (t / 4) * 40 + 8;
            v0 = (sw3d_vert_t){ ox, oy, 12000, 0, 0, 0 };
            v1 = (sw3d_vert_t){ ox + 44, oy, 12000, 16 << 8, 0, 0 };
            v2 = (sw3d_vert_t){ ox + 22, oy + 36, 12000, 8 << 8, 16 << 8, 0 };
            sw3d_draw_tri(&ctx, &v0, &v1, &v2, sw3d_pick_tex(&ctx, &pair), 0);
        }
        sw3d_upscale_to_out(&ctx);
        sw3d_draw_text_outlined(&ctx, 16, 16, 2, "FPS 24  240X180", fg, outline);
    }
    t1 = clock();
    ms_lo = (double)(t1 - t0) * 1000.0 / (double)CLOCKS_PER_SEC / 200.0;

    printf("PASS: 320x240 default, 2x upscale, live toggle->240x180, dual-res tex, far-clip, 640x480 text (fg=%d out=%d), dynamic 24/30/15 FPS\n",
           text_fg_hits, text_out_hits);
    printf("BENCH (host PC, 200f x 16 tris): 320x240=%.3f ms/f | 240x180=%.3f ms/f | ctx=%.1f KB\n",
           ms_hi, ms_lo, (double)sizeof(ctx) / 1024.0);
    return 0;
}

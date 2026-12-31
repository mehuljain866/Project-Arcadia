#include "gfx_sw_fbdev.h"

#include <stdio.h>
#include <stdlib.h>
#include <time.h>

static void fail(const char *msg) {
    fprintf(stderr, "FAIL: %s\n", msg);
    exit(1);
}

static uint16_t make_checker_tex(uint16_t *buf) {
    int y, x;
    for (y = 0; y < 16; y++) {
        for (x = 0; x < 16; x++) {
            int chk = ((x >> 2) ^ (y >> 2)) & 1;
            buf[y * 16 + x] = chk ? sw3d_rgb565(250, 210, 60) : sw3d_rgb565(40, 120, 220);
        }
    }
    return 15;
}

int main(void) {
    static sw3d_ctx_t ctx;
    uint16_t tex_px[16 * 16];
    sw3d_tex_t tex;
    sw3d_frameskip_t fs;
    uint16_t bg = sw3d_rgb565(12, 16, 24);
    uint16_t near_col = sw3d_rgb565(255, 64, 64);
    uint16_t far_col = sw3d_rgb565(64, 255, 64);
    sw3d_vert_t v0, v1, v2;
    int i, text_fg_hits = 0, text_out_hits = 0;
    uint16_t fg = sw3d_rgb565(255, 255, 255);
    uint16_t outline = sw3d_rgb565(0, 0, 0);
    clock_t t0, t1;
    double ms_per_frame;

    sw3d_init(&ctx);
    tex.pixels = tex_px;
    tex.mask = make_checker_tex(tex_px);
    tex.shift = 4;

    /* 1. Z-occlusion test: draw far green quad, then closer red triangle overlapping center */
    sw3d_clear(&ctx, bg);
    v0 = (sw3d_vert_t){ 60,  30, 20000, 0, 0, far_col };
    v1 = (sw3d_vert_t){ 180, 30, 20000, 0, 0, far_col };
    v2 = (sw3d_vert_t){ 120, 150, 20000, 0, 0, far_col };
    sw3d_draw_tri(&ctx, &v0, &v1, &v2, NULL, 0);

    v0 = (sw3d_vert_t){ 80,  50, 10000, 0, 0, near_col };
    v1 = (sw3d_vert_t){ 160, 50, 10000, 0, 0, near_col };
    v2 = (sw3d_vert_t){ 120, 130, 10000, 0, 0, near_col };
    sw3d_draw_tri(&ctx, &v0, &v1, &v2, NULL, 0);

    if (ctx.color[80 * SW3D_W + 120] != near_col) fail("closer triangle did not occlude farther one");
    if (ctx.color[38 * SW3D_W + 120] != far_col) fail("background farther triangle missing outside overlap");

    /* 2. Far-clip test: triangle entirely beyond 50% (z=32767) must be clipped */
    v0 = (sw3d_vert_t){ 10, 10, 40000, 0, 0, near_col };
    v1 = (sw3d_vert_t){ 50, 10, 40000, 0, 0, near_col };
    v2 = (sw3d_vert_t){ 30, 50, 40000, 0, 0, near_col };
    sw3d_draw_tri(&ctx, &v0, &v1, &v2, NULL, 0);
    if (ctx.tris_clipped != 1) fail("far-clip plane did not reject z=40000 triangle");
    if (ctx.color[20 * SW3D_W + 30] != bg) fail("far-clipped triangle wrote pixels");

    /* 3. Textured triangle test (nearest-neighbor RGB565, zero runtime decode) */
    v0 = (sw3d_vert_t){ 10, 100, 8000, 0, 0, 0 };
    v1 = (sw3d_vert_t){ 90, 100, 8000, 16 << 8, 0, 0 };
    v2 = (sw3d_vert_t){ 50, 170, 8000, 8 << 8, 16 << 8, 0 };
    sw3d_draw_tri(&ctx, &v0, &v1, &v2, &tex, 0);
    if (ctx.color[125 * SW3D_W + 50] == bg) fail("textured triangle wrote no pixel at interior");

    /* 4. Split-layer upscale + crisp 640x480 outlined text test */
    sw3d_upscale_to_out(&ctx);
    sw3d_draw_text_outlined(&ctx, 20, 20, 2, "E3100 N64 LAB OK", fg, outline);
    for (i = 0; i < 640 * 80; i++) {
        if (ctx.out565[i] == fg) text_fg_hits++;
        if (ctx.out565[i] == outline) text_out_hits++;
    }
    if (text_fg_hits < 100 || text_out_hits < 100) fail("native 640x480 outlined text missing");

    /* 5. Auto-frameskip test: 20 FPS target, max_skip=2 */
    sw3d_fs_init(&fs, 20, 2);
    if (sw3d_fs_should_draw(&fs, 120000) != 0) fail("first overdue frame should skip");
    if (sw3d_fs_should_draw(&fs, 120000) != 0) fail("second overdue frame should skip");
    if (sw3d_fs_should_draw(&fs, 120000) != 1) fail("third frame must draw (max_skip=2)");

    /* 6. Micro-benchmark: 200 frames of 16 textured tris + upscale + HUD text */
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
            sw3d_draw_tri(&ctx, &v0, &v1, &v2, &tex, 0);
        }
        sw3d_upscale_to_out(&ctx);
        sw3d_draw_text_outlined(&ctx, 16, 16, 2, "FPS 20  240X180", fg, outline);
    }
    t1 = clock();
    ms_per_frame = (double)(t1 - t0) * 1000.0 / (double)CLOCKS_PER_SEC / 200.0;

    printf("PASS: Z-occlude, far-clip, textured tri, 640x480 text (fg=%d out=%d), frameskip\n",
           text_fg_hits, text_out_hits);
    printf("BENCH (host PC, 200 frames x 16 tris + upscale + text): %.3f ms/frame | ctx=%.1f KB\n",
           ms_per_frame, (double)sizeof(ctx) / 1024.0);
    return 0;
}

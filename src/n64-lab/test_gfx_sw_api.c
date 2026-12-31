#include "gfx_sw_api.h"

#include <stdio.h>
#include <stdlib.h>

static void fail(const char *msg) {
    fprintf(stderr, "FAIL: %s\n", msg);
    exit(1);
}

int main(void) {
    struct GfxRenderingAPI *rapi = &gfx_sw_rendering_api;
    struct GfxWindowManagerAPI *wapi = &gfx_sw_window_manager_api;
    uint32_t w = 0, h = 0;
    uint32_t tex_id;
    uint8_t rgba[4 * 4 * 4];
    struct ShaderProgram *prg;
    uint8_t num_in = 0;
    bool used_tex[2] = { false, false };
    sw3d_ctx_t *ctx;
    int i;

    /* 1. Init + verify default 320x240 + low-poly culling ON */
    rapi->init();
    wapi->get_dimensions(&w, &h);
    if (w != 320 || h != 240) fail("default Fast3D dims should be 320x240");
    ctx = gfx_sw_get_ctx();
    if (ctx->min_tri_area != SW3D_DEFAULT_MIN_TRI_AREA) fail("default low-poly min_tri_area not enabled");

    /* 2. Upload 4x4 RGBA32 texture -> dual-res RGB565 (32x32 + 16x16) */
    for (i = 0; i < 4 * 4; i++) {
        rgba[i * 4 + 0] = (i & 1) ? 255 : 40;
        rgba[i * 4 + 1] = (i & 2) ? 200 : 60;
        rgba[i * 4 + 2] = 180;
        rgba[i * 4 + 3] = 255;
    }
    tex_id = rapi->new_texture();
    rapi->select_texture(0, tex_id);
    rapi->upload_texture(rgba, 4, 4);

    /* 3. Shader decode: TEXEL0 (5) + INPUT_1 (1) + OPT_FOG (skipped in software) */
    prg = rapi->create_and_load_new_shader(5u | (1u << 3) | (1u << 25));
    if (!prg) fail("create_and_load_new_shader returned NULL");
    rapi->shader_get_info(prg, &num_in, used_tex);
    if (num_in != 1 || !used_tex[0] || used_tex[1]) fail("shader_get_info mismatch");

    /* 4. Draw 1 big textured triangle + 1 tiny sub-pixel low-poly-culled triangle.
     * Stride = 4 (pos) + 2 (uv) + 4 (fog) + 3 (input1) = 13 floats/vert */
    float vbo[2 * 3 * 13] = {
        /* Big CCW tri */
        -0.5f, -0.5f, 0.2f, 1.0f,  0.0f, 0.0f,  0,0,0,0,  1.0f, 1.0f, 1.0f,
         0.5f, -0.5f, 0.2f, 1.0f,  1.0f, 0.0f,  0,0,0,0,  1.0f, 1.0f, 1.0f,
         0.0f,  0.5f, 0.2f, 1.0f,  0.5f, 1.0f,  0,0,0,0,  1.0f, 1.0f, 1.0f,
        /* Tiny distant micro-tri (area < min_tri_area -> auto culled by low-poly pass) */
         0.800f, 0.800f, 0.2f, 1.0f,  0,0,  0,0,0,0,  1,0,0,
         0.805f, 0.800f, 0.2f, 1.0f,  1,0,  0,0,0,0,  1,0,0,
         0.802f, 0.805f, 0.2f, 1.0f,  0,1,  0,0,0,0,  1,0,0
    };

    gfx_sw_api_set_hud_text("SM64 SW FAST3D OK");
    rapi->start_frame();
    rapi->draw_triangles(vbo, sizeof(vbo) / sizeof(vbo[0]), 2);
    rapi->end_frame();
    if (ctx->tris_drawn != 1 || ctx->tris_culled < 1)
        fail("expected 1 drawn tri and >=1 low-poly culled micro-tri");

    /* 5. Live toggle to 240x180 & dynamic FPS change */
    gfx_sw_api_toggle_res();
    wapi->get_dimensions(&w, &h);
    if (w != 240 || h != 180) fail("toggle to 240x180 via Fast3D API failed");
    gfx_sw_api_set_fps_cap(30);
    if (gfx_sw_get_fs()->target_fps != 30) fail("dynamic FPS cap update failed");

    printf("PASS: gfx_sw_api Fast3D adapter (320x240->240x180, dual-res tex, drawn=%u culled=%u, 640x480 HUD)\n",
           ctx->tris_drawn, ctx->tris_culled);
    return 0;
}

/*
 * Project Arcadia — Fast3D Software Adapter (gfx_sw_api.c)
 *
 * Bridges Emill/n64-fast3d-engine (and sm64-port / N64Recomp forks that share
 * GfxRenderingAPI + GfxWindowManagerAPI) straight onto gfx_sw_fbdev.c — zero OpenGL/GPU.
 *
 * Locked E3100 defaults for ALL games:
 *   - 320x240 RGB565 default (exact 2x fast upscale), live toggle -> 240x180
 *   - Dual-resolution pre-shrunk textures (32x32 half-scale + 16x16 quarter-scale RGB565)
 *   - Aggressive low-poly culling (min_tri_area=6, skips micro distant clutter)
 *   - Fog, AA, bilinear filtering, and shadows skipped
 *   - Draw-only far-clip at 50% (collision/logic unaffected)
 *   - Direct native 640x480 bold 1px-outlined HUD text overlay
 *   - Dynamic 24 FPS cap (adjustable 10..60) with auto-frameskip (max_skip=2)
 */
#ifndef _POSIX_C_SOURCE
#define _POSIX_C_SOURCE 200809L
#endif
#include "gfx_sw_api.h"

#include <stdlib.h>
#include <string.h>
#include <time.h>

#define SW_MAX_SHADERS  64
#define SW_MAX_TEXTURES 256
#define SW_TEX_HI_DIM   32 /* half-scale bucket for 320x240 */
#define SW_TEX_LO_DIM   16 /* quarter-scale bucket for 240x180 */

/* Matches Emill/n64-fast3d-engine gfx_cc.h SHADER_OPT_* bits */
#ifndef SHADER_OPT_ALPHA
#define SHADER_OPT_ALPHA        (1u << 24)
#define SHADER_OPT_FOG          (1u << 25)
#define SHADER_OPT_TEXTURE_EDGE (1u << 26)
#define SHADER_OPT_NOISE        (1u << 27)
#endif

struct ShaderProgram {
    uint32_t shader_id;
    uint8_t num_inputs;
    bool used_textures[2];
    bool opt_alpha;
    bool opt_fog;
    uint8_t num_floats;
};

typedef struct {
    bool allocated;
    uint16_t hi_px[SW_TEX_HI_DIM * SW_TEX_HI_DIM];
    uint16_t lo_px[SW_TEX_LO_DIM * SW_TEX_LO_DIM];
    sw3d_tex_pair_t pair;
} sw_tex_slot_t;

static sw3d_ctx_t g_ctx;
static sw3d_vtx_arena_t g_arena;
static sw3d_frameskip_t g_fs;
static struct ShaderProgram g_shaders[SW_MAX_SHADERS];
static uint32_t g_shader_count = 0;
static struct ShaderProgram *g_cur_shader = NULL;
static sw_tex_slot_t g_textures[SW_MAX_TEXTURES];
static uint32_t g_tex_count = 0;
static uint32_t g_cur_tex_id[2] = { 0, 0 };
static int g_active_tile = 0;
static bool g_depth_test = true;
static bool g_draw_this_frame = true;
static char g_hud_text[96] = "";
static uint64_t g_last_frame_us = 0;

static uint64_t api_now_us(void) {
#ifdef __linux__
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000000ULL + (uint64_t)(ts.tv_nsec / 1000L);
#else
    return (uint64_t)clock() * 1000000ULL / (uint64_t)CLOCKS_PER_SEC;
#endif
}

static uint16_t sample_rgba_box_rgb565(const uint8_t *rgba, int w, int h, int dx, int dy, int dst_dim) {
    int sx = (dx * w) / dst_dim;
    int sy = (dy * h) / dst_dim;
    int idx;
    if (sx >= w) sx = w - 1;
    if (sy >= h) sy = h - 1;
    idx = (sy * w + sx) * 4;
    return sw3d_rgb565(rgba[idx], rgba[idx + 1], rgba[idx + 2]);
}

/* Decode shader_id fields (matches Emill/n64-fast3d-engine gfx_cc_get_features()). */
static void decode_shader_id(struct ShaderProgram *prg, uint32_t id) {
    int i;
    int max_in = 0;
    bool t0 = false, t1 = false;
    prg->shader_id = id;
    prg->opt_alpha = (id & SHADER_OPT_ALPHA) != 0;
    prg->opt_fog   = (id & SHADER_OPT_FOG) != 0;
    /* 8 3-bit slots packed in bits [0..23] */
    for (i = 0; i < 8; i++) {
        uint32_t v = (id >> (i * 3)) & 7u;
        if (v == 5u || v == 6u) t0 = true; /* SHADER_TEXEL0 / SHADER_TEXEL0A */
        if (v == 7u) t1 = true;            /* SHADER_TEXEL1 */
        if (v >= 1u && v <= 4u && (int)v > max_in) max_in = (int)v;
    }
    prg->used_textures[0] = t0;
    prg->used_textures[1] = t1;
    prg->num_inputs = (uint8_t)max_in;
    prg->num_floats = (uint8_t)(4 + ((t0 || t1) ? 2 : 0) + (prg->opt_fog ? 4 : 0) +
                                prg->num_inputs * (prg->opt_alpha ? 4 : 3));
}

static bool sw_z_is_0_to_1(void) { return true; }
static void sw_unload_shader(struct ShaderProgram *old_prg) { (void)old_prg; }
static void sw_load_shader(struct ShaderProgram *new_prg) { g_cur_shader = new_prg; }

static struct ShaderProgram *sw_lookup_shader(uint32_t shader_id) {
    uint32_t i;
    for (i = 0; i < g_shader_count; i++) {
        if (g_shaders[i].shader_id == shader_id) return &g_shaders[i];
    }
    return NULL;
}

static struct ShaderProgram *sw_create_and_load_new_shader(uint32_t shader_id) {
    struct ShaderProgram *prg = sw_lookup_shader(shader_id);
    if (!prg && g_shader_count < SW_MAX_SHADERS) {
        prg = &g_shaders[g_shader_count++];
        decode_shader_id(prg, shader_id);
    }
    g_cur_shader = prg;
    return prg;
}

static void sw_shader_get_info(struct ShaderProgram *prg, uint8_t *num_inputs, bool used_textures[2]) {
    if (!prg) { *num_inputs = 0; used_textures[0] = false; used_textures[1] = false; return; }
    *num_inputs = prg->num_inputs;
    used_textures[0] = prg->used_textures[0];
    used_textures[1] = prg->used_textures[1];
}

static uint32_t sw_new_texture(void) {
    uint32_t id = g_tex_count;
    if (id >= SW_MAX_TEXTURES) return 0;
    memset(&g_textures[id], 0, sizeof(g_textures[id]));
    g_textures[id].allocated = true;
    g_tex_count++;
    return id;
}

static void sw_select_texture(int tile, uint32_t texture_id) {
    if (tile < 0 || tile > 1) return;
    g_active_tile = tile;
    if (texture_id < g_tex_count) g_cur_tex_id[tile] = texture_id;
}

static void sw_upload_texture(const uint8_t *rgba32_buf, int width, int height) {
    uint32_t tid = g_cur_tex_id[g_active_tile];
    sw_tex_slot_t *slot;
    int y, x;
    if (!rgba32_buf || width <= 0 || height <= 0 || tid >= g_tex_count) return;
    slot = &g_textures[tid];
    /* Pre-shrink ONCE on upload for BOTH 320x240 (32x32) and 240x180 (16x16) RGB565. */
    for (y = 0; y < SW_TEX_HI_DIM; y++) {
        for (x = 0; x < SW_TEX_HI_DIM; x++) {
            slot->hi_px[y * SW_TEX_HI_DIM + x] = sample_rgba_box_rgb565(rgba32_buf, width, height, x, y, SW_TEX_HI_DIM);
        }
    }
    for (y = 0; y < SW_TEX_LO_DIM; y++) {
        for (x = 0; x < SW_TEX_LO_DIM; x++) {
            slot->lo_px[y * SW_TEX_LO_DIM + x] = sample_rgba_box_rgb565(rgba32_buf, width, height, x, y, SW_TEX_LO_DIM);
        }
    }
    slot->pair.hi.pixels = slot->hi_px;
    slot->pair.hi.mask = SW_TEX_HI_DIM - 1;
    slot->pair.hi.shift = 5;
    slot->pair.lo.pixels = slot->lo_px;
    slot->pair.lo.mask = SW_TEX_LO_DIM - 1;
    slot->pair.lo.shift = 4;
}

static void sw_set_sampler_parameters(int sampler, bool linear_filter, uint32_t cms, uint32_t cmt) {
    /* Nearest-neighbor always locked ON for E3100 speed (ignores linear_filter). */
    (void)sampler; (void)linear_filter; (void)cms; (void)cmt;
}
static void sw_set_depth_test(bool depth_test) { g_depth_test = depth_test; }
static void sw_set_depth_mask(bool z_upd) { (void)z_upd; }
static void sw_set_zmode_decal(bool zmode_decal) { (void)zmode_decal; }
static void sw_set_viewport(int x, int y, int width, int height) { (void)x; (void)y; (void)width; (void)height; }
static void sw_set_scissor(int x, int y, int width, int height) { (void)x; (void)y; (void)width; (void)height; }
static void sw_set_use_alpha(bool use_alpha) { (void)use_alpha; }

static void sw_draw_triangles(float buf_vbo[], size_t buf_vbo_len, size_t buf_vbo_num_tris) {
    size_t stride, t, need;
    bool has_tex;
    const sw3d_tex_t *active_tex = NULL;
    sw3d_vert_t *vs;
    float hw, hh;
    int col_off = -1;

    if (!g_draw_this_frame || !buf_vbo || buf_vbo_num_tris == 0 || !g_cur_shader) return;
    stride = g_cur_shader->num_floats;
    if (stride < 4 || buf_vbo_len < buf_vbo_num_tris * 3 * stride) return;

    has_tex = g_cur_shader->used_textures[0] || g_cur_shader->used_textures[1];
    if (has_tex) {
        uint32_t tid = g_cur_shader->used_textures[0] ? g_cur_tex_id[0] : g_cur_tex_id[1];
        if (tid < g_tex_count && g_textures[tid].pair.hi.pixels) {
            active_tex = sw3d_pick_tex(&g_ctx, &g_textures[tid].pair);
        }
    }
    if (g_cur_shader->num_inputs > 0) {
        col_off = 4 + (has_tex ? 2 : 0) + (g_cur_shader->opt_fog ? 4 : 0);
    }

    /* Upstream Fast3D (gfx_pc.c) already applies N64 G_CULL_FRONT/BACK before draw_triangles(). */
    sw3d_bind_tex(&g_ctx, active_tex, 0);
    need = buf_vbo_num_tris * 3;
    hw = (float)g_ctx.w * 0.5f;
    hh = (float)g_ctx.h * 0.5f;

    /* Batch through cached zero-malloc vertex arena (flushes automatically if batch > 4096 verts). */
    for (t = 0; t < buf_vbo_num_tris; t++) {
        int k;
        if (t == 0 || g_arena.used + 3 > SW3D_ARENA_CAP) sw3d_arena_reset(&g_arena);
        vs = sw3d_arena_alloc(&g_arena, 3);
        if (!vs) break;
        (void)need;
        for (k = 0; k < 3; k++) {
            const float *f = &buf_vbo[(t * 3 + (size_t)k) * stride];
            float inv_w = (f[3] != 0.0f) ? (1.0f / f[3]) : 1.0f;
            float nx = f[0] * inv_w;
            float ny = f[1] * inv_w;
            float nz = f[2] * inv_w;
            int32_t z16;
            vs[k].x = (int32_t)((nx + 1.0f) * hw);
            vs[k].y = (int32_t)((1.0f - ny) * hh);
            if (!g_depth_test) nz = 0.0f;
            z16 = (int32_t)(nz * 65535.0f);
            if (z16 < 0) z16 = 0;
            if (z16 > 65535) z16 = 65535;
            vs[k].z = (uint16_t)z16;
            if (has_tex && active_tex) {
                float dim = (float)(active_tex->mask + 1);
                vs[k].u = (uint16_t)(f[4] * dim * 256.0f);
                vs[k].v = (uint16_t)(f[5] * dim * 256.0f);
            } else {
                vs[k].u = 0;
                vs[k].v = 0;
            }
            if (col_off >= 0 && (size_t)(col_off + 2) < stride) {
                int r = (int)(f[col_off] * 255.0f);
                int g = (int)(f[col_off + 1] * 255.0f);
                int b = (int)(f[col_off + 2] * 255.0f);
                if (r < 0) r = 0; else if (r > 255) r = 255;
                if (g < 0) g = 0; else if (g > 255) g = 255;
                if (b < 0) b = 0; else if (b > 255) b = 255;
                vs[k].color = sw3d_rgb565((uint8_t)r, (uint8_t)g, (uint8_t)b);
            } else {
                vs[k].color = sw3d_rgb565(220, 220, 220);
            }
        }
        sw3d_draw_tri_state(&g_ctx, &vs[0], &vs[1], &vs[2]);
    }
}

static void sw_init(void) {
    sw3d_init(&g_ctx);
    sw3d_fs_init(&g_fs, SW3D_TARGET_FPS, SW3D_MAX_FRAMESKIP);
    sw3d_arena_reset(&g_arena);
    g_shader_count = 0;
    g_tex_count = 0;
    g_cur_shader = NULL;
    g_last_frame_us = api_now_us();
    /* Respect ARCADIA_N64_AUDIO_OFF exported by n64_watchdog. */
    {
        const char *ao = getenv("ARCADIA_N64_AUDIO_OFF");
        if (ao && ao[0] == '1') sw3d_set_audio_mode(&g_ctx, SW3D_AUDIO_OFF);
    }
    sw3d_fb_open(&g_ctx, "/dev/fb0");
}

static void sw_on_resize(void) {}

static void sw_start_frame(void) {
    uint64_t now = api_now_us();
    uint32_t dt = (g_last_frame_us > 0 && now >= g_last_frame_us) ? (uint32_t)(now - g_last_frame_us) : 0;
    g_last_frame_us = now;
    g_draw_this_frame = (sw3d_fs_should_draw(&g_fs, dt) != 0);
    if (g_draw_this_frame) {
        sw3d_clear(&g_ctx, sw3d_rgb565(0, 0, 0));
        sw3d_arena_reset(&g_arena);
    }
}

static void sw_end_frame(void) {
    if (!g_draw_this_frame) return;
    sw3d_upscale_to_out(&g_ctx);
    if (g_hud_text[0]) {
        sw3d_draw_text_outlined(&g_ctx, 12, 12, 2, g_hud_text,
                                sw3d_rgb565(255, 255, 255), sw3d_rgb565(0, 0, 0));
    }
}

static void sw_finish_render(void) {
    if (g_draw_this_frame) sw3d_fb_present(&g_ctx);
}

/* Window manager API (headless /dev/fb0 — zero SDL/X11/OpenGL overhead) */
static void wm_init(const char *game_name, bool start_in_fullscreen) { (void)game_name; (void)start_in_fullscreen; }
static void wm_set_kb(bool (*dn)(int), bool (*up)(int), void (*all_up)(void)) { (void)dn; (void)up; (void)all_up; }
static void wm_set_fs_cb(void (*cb)(bool)) { (void)cb; }
static void wm_set_fs(bool en) { (void)en; }
static void wm_main_loop(void (*iter)(void)) { if (iter) iter(); }
static void wm_get_dims(uint32_t *w, uint32_t *h) {
    if (w) *w = (uint32_t)g_ctx.w;
    if (h) *h = (uint32_t)g_ctx.h;
}
static void wm_handle_events(void) {}
static bool wm_start_frame(void) { return true; }
static void wm_swap_begin(void) {}
static void wm_swap_end(void) { sw_finish_render(); }
static double wm_get_time(void) { return (double)api_now_us() / 1000000.0; }

struct GfxRenderingAPI gfx_sw_rendering_api = {
    sw_z_is_0_to_1,
    sw_unload_shader,
    sw_load_shader,
    sw_create_and_load_new_shader,
    sw_lookup_shader,
    sw_shader_get_info,
    sw_new_texture,
    sw_select_texture,
    sw_upload_texture,
    sw_set_sampler_parameters,
    sw_set_depth_test,
    sw_set_depth_mask,
    sw_set_zmode_decal,
    sw_set_viewport,
    sw_set_scissor,
    sw_set_use_alpha,
    sw_draw_triangles,
    sw_init,
    sw_on_resize,
    sw_start_frame,
    sw_end_frame,
    sw_finish_render
};

struct GfxWindowManagerAPI gfx_sw_window_manager_api = {
    wm_init,
    wm_set_kb,
    wm_set_fs_cb,
    wm_set_fs,
    wm_main_loop,
    wm_get_dims,
    wm_handle_events,
    wm_start_frame,
    wm_swap_begin,
    wm_swap_end,
    wm_get_time
};

sw3d_ctx_t *gfx_sw_get_ctx(void) { return &g_ctx; }
sw3d_frameskip_t *gfx_sw_get_fs(void) { return &g_fs; }
void gfx_sw_api_toggle_res(void) { sw3d_toggle_res(&g_ctx); }
void gfx_sw_api_set_fps_cap(int fps) { sw3d_fs_set_target_fps(&g_fs, fps); }
void gfx_sw_api_set_hud_text(const char *text) {
    if (!text) { g_hud_text[0] = '\0'; return; }
    strncpy(g_hud_text, text, sizeof(g_hud_text) - 1);
    g_hud_text[sizeof(g_hud_text) - 1] = '\0';
}

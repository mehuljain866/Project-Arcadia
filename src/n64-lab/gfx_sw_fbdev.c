/*
 * Project Arcadia — N64 LAB Phase 1 Software Fast3D Backend (gfx_sw_fbdev.c)
 *
 * Pure C99, zero external dependencies, MIPS 74Kc-friendly inner loops:
 *   - Default 320x240 internal RGB565 + 16-bit Z-buffer (exact 2x fast upscale to 640x480)
 *   - Runtime on-the-fly toggle to 240x180 turbo mode (7.1x fewer px) with dual-res texture pairs
 *   - Pure 32-bit incremental edge/Z/U/V stepping (no 64-bit multiplies inside pixel loop!)
 *   - L1 cache prefetch hints (__builtin_prefetch) ahead of upcoming texel rows
 *   - State-change tracking cache + zero-malloc vertex arena (from low-end sm64-port forks)
 *   - Draw-only far-clip plane (default 50%; collision/logic unaffected)
 *   - Split-layer bold 1px-outlined 640x480 bitmap text (faster & sharper than non-integer UI scale)
 *   - Fixed-timestep auto-frameskip helper (default 24 FPS, dynamically adjustable 10..60 FPS)
 *   - Audio mode switch: ASYNC_11K / ASYNC_8K / AUDIO_OFF (DaedalusX64 trick)
 *   - Optional Linux /dev/fb0 output
 *
 * Recommended MIPS 74Kc GCC build flags:
 *   -O3 -march=74kc -mdspr2 -mno-check-zero-division -ffast-math -flto
 *   (Fallback if toolchain lacks DSPR2: -O3 -march=mips32r2 -mtune=74kc -ffast-math -flto)
 */
#include "gfx_sw_fbdev.h"

#include <string.h>

#ifdef __linux__
#include <fcntl.h>
#include <linux/fb.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <unistd.h>
#endif

#if defined(__GNUC__) || defined(__clang__)
#define SW3D_PREFETCH(addr) __builtin_prefetch((addr), 0, 1)
#else
#define SW3D_PREFETCH(addr) ((void)(addr))
#endif

/* Compact 5x7 ASCII bitmap font (0x20..0x7F) rendered bold + 1px outlined on native 640x480. */
static const uint8_t s_font5x7[96][5] = {
    {0x00,0x00,0x00,0x00,0x00}, /*   */ {0x00,0x00,0x5F,0x00,0x00}, /* ! */
    {0x00,0x07,0x00,0x07,0x00}, /* " */ {0x14,0x7F,0x14,0x7F,0x14}, /* # */
    {0x24,0x2A,0x7F,0x2A,0x12}, /* $ */ {0x23,0x13,0x08,0x64,0x62}, /* % */
    {0x36,0x49,0x55,0x22,0x50}, /* & */ {0x00,0x05,0x03,0x00,0x00}, /* ' */
    {0x00,0x1C,0x22,0x41,0x00}, /* ( */ {0x00,0x41,0x22,0x1C,0x00}, /* ) */
    {0x14,0x08,0x3E,0x08,0x14}, /* * */ {0x08,0x08,0x3E,0x08,0x08}, /* + */
    {0x00,0x50,0x30,0x00,0x00}, /* , */ {0x08,0x08,0x08,0x08,0x08}, /* - */
    {0x00,0x60,0x60,0x00,0x00}, /* . */ {0x20,0x10,0x08,0x04,0x02}, /* / */
    {0x3E,0x51,0x49,0x45,0x3E}, /* 0 */ {0x00,0x42,0x7F,0x40,0x00}, /* 1 */
    {0x42,0x61,0x51,0x49,0x46}, /* 2 */ {0x21,0x41,0x45,0x4B,0x31}, /* 3 */
    {0x18,0x14,0x12,0x7F,0x10}, /* 4 */ {0x27,0x45,0x45,0x45,0x39}, /* 5 */
    {0x3C,0x4A,0x49,0x49,0x30}, /* 6 */ {0x01,0x71,0x09,0x05,0x03}, /* 7 */
    {0x36,0x49,0x49,0x49,0x36}, /* 8 */ {0x06,0x49,0x49,0x29,0x1E}, /* 9 */
    {0x00,0x36,0x36,0x00,0x00}, /* : */ {0x00,0x56,0x36,0x00,0x00}, /* ; */
    {0x08,0x14,0x22,0x41,0x00}, /* < */ {0x14,0x14,0x14,0x14,0x14}, /* = */
    {0x00,0x41,0x22,0x14,0x08}, /* > */ {0x02,0x01,0x51,0x09,0x06}, /* ? */
    {0x32,0x49,0x79,0x41,0x3E}, /* @ */ {0x7E,0x11,0x11,0x11,0x7E}, /* A */
    {0x7F,0x49,0x49,0x49,0x36}, /* B */ {0x3E,0x41,0x41,0x41,0x22}, /* C */
    {0x7F,0x41,0x41,0x22,0x1C}, /* D */ {0x7F,0x49,0x49,0x49,0x41}, /* E */
    {0x7F,0x09,0x09,0x09,0x01}, /* F */ {0x3E,0x41,0x49,0x49,0x7A}, /* G */
    {0x7F,0x08,0x08,0x08,0x7F}, /* H */ {0x00,0x41,0x7F,0x41,0x00}, /* I */
    {0x20,0x40,0x41,0x3F,0x01}, /* J */ {0x7F,0x08,0x14,0x22,0x41}, /* K */
    {0x7F,0x40,0x40,0x40,0x40}, /* L */ {0x7F,0x02,0x0C,0x02,0x7F}, /* M */
    {0x7F,0x04,0x08,0x10,0x7F}, /* N */ {0x3E,0x41,0x41,0x41,0x3E}, /* O */
    {0x7F,0x09,0x09,0x09,0x06}, /* P */ {0x3E,0x41,0x51,0x21,0x5E}, /* Q */
    {0x7F,0x09,0x19,0x29,0x46}, /* R */ {0x46,0x49,0x49,0x49,0x31}, /* S */
    {0x01,0x01,0x7F,0x01,0x01}, /* T */ {0x3F,0x40,0x40,0x40,0x3F}, /* U */
    {0x1F,0x20,0x40,0x20,0x1F}, /* V */ {0x3F,0x40,0x38,0x40,0x3F}, /* W */
    {0x63,0x14,0x08,0x14,0x63}, /* X */ {0x07,0x08,0x70,0x08,0x07}, /* Y */
    {0x61,0x51,0x49,0x45,0x43}, /* Z */ {0x00,0x7F,0x41,0x41,0x00}, /* [ */
    {0x02,0x04,0x08,0x10,0x20}, /* \ */ {0x00,0x41,0x41,0x7F,0x00}, /* ] */
    {0x04,0x02,0x01,0x02,0x04}, /* ^ */ {0x40,0x40,0x40,0x40,0x40}, /* _ */
    {0x00,0x01,0x02,0x04,0x00}, /* ` */ {0x20,0x54,0x54,0x54,0x78}, /* a */
    {0x7F,0x48,0x44,0x44,0x38}, /* b */ {0x38,0x44,0x44,0x44,0x20}, /* c */
    {0x38,0x44,0x44,0x48,0x7F}, /* d */ {0x38,0x54,0x54,0x54,0x18}, /* e */
    {0x08,0x7E,0x09,0x01,0x02}, /* f */ {0x0C,0x52,0x52,0x52,0x3E}, /* g */
    {0x7F,0x08,0x04,0x04,0x78}, /* h */ {0x00,0x44,0x7D,0x40,0x00}, /* i */
    {0x20,0x40,0x44,0x3D,0x00}, /* j */ {0x7F,0x10,0x28,0x44,0x00}, /* k */
    {0x00,0x41,0x7F,0x40,0x00}, /* l */ {0x7C,0x04,0x18,0x04,0x78}, /* m */
    {0x7C,0x08,0x04,0x04,0x78}, /* n */ {0x38,0x44,0x44,0x44,0x38}, /* o */
    {0x7C,0x14,0x14,0x14,0x08}, /* p */ {0x08,0x14,0x14,0x18,0x7C}, /* q */
    {0x7C,0x08,0x04,0x04,0x08}, /* r */ {0x48,0x54,0x54,0x54,0x20}, /* s */
    {0x04,0x3F,0x44,0x40,0x20}, /* t */ {0x3C,0x40,0x40,0x20,0x7C}, /* u */
    {0x1C,0x20,0x40,0x20,0x1C}, /* v */ {0x3C,0x40,0x30,0x40,0x3C}, /* w */
    {0x44,0x28,0x10,0x28,0x44}, /* x */ {0x0C,0x50,0x50,0x50,0x3C}, /* y */
    {0x44,0x64,0x54,0x4C,0x44}, /* z */ {0x00,0x08,0x36,0x41,0x00}, /* { */
    {0x00,0x00,0x7F,0x00,0x00}, /* | */ {0x00,0x41,0x36,0x08,0x00}, /* } */
    {0x10,0x08,0x08,0x10,0x08}, /* ~ */ {0x7F,0x41,0x41,0x41,0x7F}  /* DEL */
};

void sw3d_set_res(sw3d_ctx_t *ctx, sw3d_res_t res) {
    int i;
    ctx->res = res;
    if (res == SW3D_RES_240X180) {
        ctx->w = SW3D_LO_W;
        ctx->h = SW3D_LO_H;
        ctx->min_tri_area = 4;
    } else {
        ctx->res = SW3D_RES_320X240;
        ctx->w = SW3D_MAX_W;
        ctx->h = SW3D_MAX_H;
        ctx->min_tri_area = SW3D_DEFAULT_MIN_TRI_AREA;
    }
    for (i = 0; i < SW3D_OUT_W; i++) {
        ctx->lut_x[i] = (uint16_t)((i * ctx->w) / SW3D_OUT_W);
    }
    for (i = 0; i < SW3D_OUT_H; i++) {
        ctx->lut_y[i] = (uint16_t)((i * ctx->h) / SW3D_OUT_H);
    }
}

sw3d_res_t sw3d_toggle_res(sw3d_ctx_t *ctx) {
    sw3d_set_res(ctx, ctx->res == SW3D_RES_320X240 ? SW3D_RES_240X180 : SW3D_RES_320X240);
    return ctx->res;
}

void sw3d_init(sw3d_ctx_t *ctx) {
    memset(ctx, 0, sizeof(*ctx));
    ctx->fb_fd = -1;
    ctx->state.audio_mode = SW3D_AUDIO_ASYNC_11K;
    sw3d_set_far_clip_pct(ctx, SW3D_DEFAULT_FAR_CLIP_PCT);
    sw3d_set_res(ctx, SW3D_RES_320X240);
}

void sw3d_set_far_clip_pct(sw3d_ctx_t *ctx, int pct) {
    if (pct < 10) pct = 10;
    if (pct > 100) pct = 100;
    ctx->far_clip_z = (uint16_t)((65535u * (uint32_t)pct) / 100u);
}

void sw3d_set_min_tri_area(sw3d_ctx_t *ctx, int32_t min_area) {
    if (min_area < 0) min_area = 0;
    ctx->min_tri_area = min_area;
}

void sw3d_set_audio_mode(sw3d_ctx_t *ctx, sw3d_audio_mode_t mode) {
    if (mode > SW3D_AUDIO_OFF) mode = SW3D_AUDIO_ASYNC_11K;
    ctx->state.audio_mode = mode;
}

void sw3d_bind_tex(sw3d_ctx_t *ctx, const sw3d_tex_t *tex, int cull_backface) {
    if (ctx->state.bound_tex == tex && ctx->state.cull_backface == cull_backface) {
        ctx->state.state_hits++;
        return;
    }
    ctx->state.bound_tex = tex;
    ctx->state.cull_backface = cull_backface;
    ctx->state.state_changes++;
}

void sw3d_clear(sw3d_ctx_t *ctx, uint16_t rgb565) {
    uint32_t pair = (uint32_t)rgb565 | ((uint32_t)rgb565 << 16);
    uint32_t *c32 = (uint32_t *)ctx->color;
    size_t px = (size_t)ctx->w * (size_t)ctx->h;
    size_t n = px / 2;
    size_t i;
    for (i = 0; i < n; i++) c32[i] = pair;
    memset(ctx->zbuf, 0xFF, px * sizeof(uint16_t));
    ctx->tris_submitted = 0;
    ctx->tris_clipped = 0;
    ctx->tris_culled = 0;
    ctx->tris_drawn = 0;
}

static inline int32_t edge_fn(int32_t ax, int32_t ay, int32_t bx, int32_t by, int32_t px, int32_t py) {
    return (px - ax) * (by - ay) - (py - ay) * (bx - ax);
}

static inline int32_t imin3(int32_t a, int32_t b, int32_t c) {
    int32_t m = a < b ? a : b;
    return m < c ? m : c;
}

static inline int32_t imax3(int32_t a, int32_t b, int32_t c) {
    int32_t m = a > b ? a : b;
    return m > c ? m : c;
}

void sw3d_draw_tri(sw3d_ctx_t *ctx,
                   const sw3d_vert_t *v0,
                   const sw3d_vert_t *v1,
                   const sw3d_vert_t *v2,
                   const sw3d_tex_t *tex,
                   int cull_backface) {
    int32_t area;
    int32_t min_x, max_x, min_y, max_y;
    int32_t x, y;
    int32_t w0_dx, w1_dx, w2_dx;
    int32_t w0_dy, w1_dy, w2_dy;
    int32_t w0_row, w1_row, w2_row;
    /* 16.16 fixed-point incremental Z/U/V gradients (eliminates 64-bit multiplies in pixel loop!) */
    int32_t z_row, z_dx, z_dy;
    int32_t u_row = 0, u_dx = 0, u_dy = 0;
    int32_t vv_row = 0, vv_dx = 0, vv_dy = 0;
    uint16_t flat_col = v0->color;
    int has_tex = (tex && tex->pixels);
    int drew_any = 0;

    ctx->tris_submitted++;

    /* Draw-only visual far-clip: discard triangles whose nearest vertex is beyond far_clip_z. */
    if (v0->z > ctx->far_clip_z && v1->z > ctx->far_clip_z && v2->z > ctx->far_clip_z) {
        ctx->tris_clipped++;
        return;
    }

    area = edge_fn(v0->x, v0->y, v1->x, v1->y, v2->x, v2->y);
    if (area == 0 || (cull_backface && area < 0)) {
        ctx->tris_culled++;
        return;
    }
    if (area < 0) {
        const sw3d_vert_t *tmp = v1;
        v1 = v2;
        v2 = tmp;
        area = -area;
    }
    /* Low-poly optimization ON by default: skip sub-pixel/micro distant detail triangles. */
    if (area < ctx->min_tri_area) {
        ctx->tris_culled++;
        return;
    }

    min_x = imin3(v0->x, v1->x, v2->x);
    max_x = imax3(v0->x, v1->x, v2->x);
    min_y = imin3(v0->y, v1->y, v2->y);
    max_y = imax3(v0->y, v1->y, v2->y);

    if (max_x < 0 || min_x >= ctx->w || max_y < 0 || min_y >= ctx->h) {
        ctx->tris_clipped++;
        return;
    }
    if (min_x < 0) min_x = 0;
    if (max_x >= ctx->w) max_x = ctx->w - 1;
    if (min_y < 0) min_y = 0;
    if (max_y >= ctx->h) max_y = ctx->h - 1;

    /* d/dx edge_fn(a, b, p) = b.y - a.y; d/dy edge_fn(a, b, p) = a.x - b.x */
    w0_dx = v2->y - v1->y; w0_dy = v1->x - v2->x;
    w1_dx = v0->y - v2->y; w1_dy = v2->x - v0->x;
    w2_dx = v1->y - v0->y; w2_dy = v0->x - v1->x;

    w0_row = edge_fn(v1->x, v1->y, v2->x, v2->y, min_x, min_y);
    w1_row = edge_fn(v2->x, v2->y, v0->x, v0->y, min_x, min_y);
    w2_row = edge_fn(v0->x, v0->y, v1->x, v1->y, min_x, min_y);

    /* Compute per-triangle 16.16 Z and UV linear gradients ONCE per triangle (exact even for full-screen tris). */
    z_row = (int32_t)((((int64_t)w0_row * v0->z + (int64_t)w1_row * v1->z + (int64_t)w2_row * v2->z) << 16) / (int64_t)area);
    z_dx  = (int32_t)((((int64_t)w0_dx  * v0->z + (int64_t)w1_dx  * v1->z + (int64_t)w2_dx  * v2->z) << 16) / (int64_t)area);
    z_dy  = (int32_t)((((int64_t)w0_dy  * v0->z + (int64_t)w1_dy  * v1->z + (int64_t)w2_dy  * v2->z) << 16) / (int64_t)area);

    if (has_tex) {
        /* v->u/v are already 8.8 fixed, so << 8 gives exact 16.16 texel coordinates. */
        u_row  = (int32_t)((((int64_t)w0_row * v0->u + (int64_t)w1_row * v1->u + (int64_t)w2_row * v2->u) << 8) / (int64_t)area);
        u_dx   = (int32_t)((((int64_t)w0_dx  * v0->u + (int64_t)w1_dx  * v1->u + (int64_t)w2_dx  * v2->u) << 8) / (int64_t)area);
        u_dy   = (int32_t)((((int64_t)w0_dy  * v0->u + (int64_t)w1_dy  * v1->u + (int64_t)w2_dy  * v2->u) << 8) / (int64_t)area);
        vv_row = (int32_t)((((int64_t)w0_row * v0->v + (int64_t)w1_row * v1->v + (int64_t)w2_row * v2->v) << 8) / (int64_t)area);
        vv_dx  = (int32_t)((((int64_t)w0_dx  * v0->v + (int64_t)w1_dx  * v1->v + (int64_t)w2_dx  * v2->v) << 8) / (int64_t)area);
        vv_dy  = (int32_t)((((int64_t)w0_dy  * v0->v + (int64_t)w1_dy  * v1->v + (int64_t)w2_dy  * v2->v) << 8) / (int64_t)area);
        /* Hint MIPS 74Kc L1 cache for the texture base before scanline loop. */
        SW3D_PREFETCH(tex->pixels);
    }

    for (y = min_y; y <= max_y; y++) {
        int32_t w0 = w0_row, w1 = w1_row, w2 = w2_row;
        int32_t zp = z_row;
        int32_t up = u_row, vp = vv_row;
        size_t row_off = (size_t)y * (size_t)ctx->w;
        uint16_t *c_row = ctx->color + row_off;
        uint16_t *z_row_ptr = ctx->zbuf + row_off;

        if (has_tex) {
            uint32_t mask = tex->mask;
            uint8_t shift = tex->shift;
            const uint16_t *tpx = tex->pixels;
            /* Prefetch upcoming texture row into L1 to reduce miss stalls on 74Kc. */
            SW3D_PREFETCH(tpx + ((((uint32_t)(vp >> 16)) & mask) << shift));
            for (x = min_x; x <= max_x; x++) {
                if ((w0 | w1 | w2) >= 0) {
                    int32_t zi = zp >> 16;
                    if (zi >= 0 && (uint32_t)zi <= ctx->far_clip_z && (uint16_t)zi < z_row_ptr[x]) {
                        uint32_t tx = ((uint32_t)(up >> 16)) & mask;
                        uint32_t ty = ((uint32_t)(vp >> 16)) & mask;
                        z_row_ptr[x] = (uint16_t)zi;
                        c_row[x] = tpx[(ty << shift) | tx];
                        drew_any = 1;
                    }
                }
                w0 += w0_dx; w1 += w1_dx; w2 += w2_dx;
                zp += z_dx;  up += u_dx;  vp += vv_dx;
            }
            u_row += u_dy;
            vv_row += vv_dy;
        } else {
            for (x = min_x; x <= max_x; x++) {
                if ((w0 | w1 | w2) >= 0) {
                    int32_t zi = zp >> 16;
                    if (zi >= 0 && (uint32_t)zi <= ctx->far_clip_z && (uint16_t)zi < z_row_ptr[x]) {
                        z_row_ptr[x] = (uint16_t)zi;
                        c_row[x] = flat_col;
                        drew_any = 1;
                    }
                }
                w0 += w0_dx; w1 += w1_dx; w2 += w2_dx;
                zp += z_dx;
            }
        }
        w0_row += w0_dy; w1_row += w1_dy; w2_row += w2_dy;
        z_row += z_dy;
    }

    if (drew_any) ctx->tris_drawn++;
}

void sw3d_draw_tri_state(sw3d_ctx_t *ctx,
                         const sw3d_vert_t *v0,
                         const sw3d_vert_t *v1,
                         const sw3d_vert_t *v2) {
    sw3d_draw_tri(ctx, v0, v1, v2, ctx->state.bound_tex, ctx->state.cull_backface);
}

void sw3d_upscale_to_out(sw3d_ctx_t *ctx) {
    int y, x;
    if (ctx->res == SW3D_RES_320X240) {
        /* Exact 2x integer fast path (320x240 -> 640x480) with zero LUT lookups. */
        for (y = 0; y < SW3D_MAX_H; y++) {
            const uint16_t *src = ctx->color + (size_t)y * SW3D_MAX_W;
            uint32_t *d0 = (uint32_t *)(ctx->out565 + (size_t)(y * 2) * SW3D_OUT_W);
            uint32_t *d1 = (uint32_t *)(ctx->out565 + (size_t)(y * 2 + 1) * SW3D_OUT_W);
            if (y + 1 < SW3D_MAX_H) SW3D_PREFETCH(src + SW3D_MAX_W);
            for (x = 0; x < SW3D_MAX_W; x++) {
                uint32_t p = src[x];
                uint32_t pair = p | (p << 16);
                d0[x] = pair;
                d1[x] = pair;
            }
        }
        return;
    }
    for (y = 0; y < SW3D_OUT_H; y++) {
        const uint16_t *src = ctx->color + (size_t)ctx->lut_y[y] * (size_t)ctx->w;
        uint16_t *dst = ctx->out565 + (size_t)y * SW3D_OUT_W;
        for (x = 0; x < SW3D_OUT_W; x++) {
            dst[x] = src[ctx->lut_x[x]];
        }
    }
}

void sw3d_draw_rect_out(sw3d_ctx_t *ctx, int x, int y, int w, int h, uint16_t rgb565) {
    int yy, xx;
    int x0 = x < 0 ? 0 : x;
    int y0 = y < 0 ? 0 : y;
    int x1 = x + w > SW3D_OUT_W ? SW3D_OUT_W : x + w;
    int y1 = y + h > SW3D_OUT_H ? SW3D_OUT_H : y + h;
    for (yy = y0; yy < y1; yy++) {
        uint16_t *row = ctx->out565 + (size_t)yy * SW3D_OUT_W;
        for (xx = x0; xx < x1; xx++) row[xx] = rgb565;
    }
}

static void draw_glyph_px(sw3d_ctx_t *ctx, int px, int py, int scale, uint16_t col) {
    sw3d_draw_rect_out(ctx, px, py, scale, scale, col);
}

void sw3d_draw_text_outlined(sw3d_ctx_t *ctx, int x, int y, int scale,
                             const char *text, uint16_t fg565, uint16_t outline565) {
    const char *p;
    int cx = x, cy = y;
    if (!text) return;
    if (scale < 1) scale = 1;

    for (p = text; *p; p++) {
        unsigned char ch = (unsigned char)*p;
        int col, row;
        if (ch == '\n') { cx = x; cy += 9 * scale; continue; }
        if (ch < 32 || ch > 127) ch = '?';
        for (col = 0; col < 5; col++) {
            uint8_t bits = s_font5x7[ch - 32][col];
            for (row = 0; row < 7; row++) {
                if (bits & (1u << row)) {
                    int gx = cx + col * scale;
                    int gy = cy + row * scale;
                    sw3d_draw_rect_out(ctx, gx - 1, gy - 1, scale + 2, scale + 2, outline565);
                }
            }
        }
        cx += 6 * scale;
    }

    cx = x;
    cy = y;
    for (p = text; *p; p++) {
        unsigned char ch = (unsigned char)*p;
        int col, row;
        if (ch == '\n') { cx = x; cy += 9 * scale; continue; }
        if (ch < 32 || ch > 127) ch = '?';
        for (col = 0; col < 5; col++) {
            uint8_t bits = s_font5x7[ch - 32][col];
            for (row = 0; row < 7; row++) {
                if (bits & (1u << row)) {
                    draw_glyph_px(ctx, cx + col * scale, cy + row * scale, scale, fg565);
                }
            }
        }
        cx += 6 * scale;
    }
}

void sw3d_fs_set_target_fps(sw3d_frameskip_t *fs, int target_fps) {
    if (target_fps < 10) target_fps = 10;
    if (target_fps > 60) target_fps = 60;
    fs->target_fps = target_fps;
    fs->target_frame_us = 1000000u / (uint32_t)target_fps;
}

void sw3d_fs_init(sw3d_frameskip_t *fs, int target_fps, int max_skip) {
    if (max_skip < 0) max_skip = 0;
    if (max_skip > 6) max_skip = 6;
    memset(fs, 0, sizeof(*fs));
    sw3d_fs_set_target_fps(fs, target_fps > 0 ? target_fps : SW3D_TARGET_FPS);
    fs->max_skip = (uint8_t)max_skip;
}

int sw3d_fs_should_draw(sw3d_frameskip_t *fs, uint32_t elapsed_us) {
    fs->accum_us += elapsed_us;
    if (fs->accum_us > fs->target_frame_us * 2u && fs->skipped_streak < fs->max_skip) {
        fs->accum_us -= fs->target_frame_us;
        fs->skipped_streak++;
        fs->total_skipped++;
        return 0;
    }
    if (fs->accum_us >= fs->target_frame_us) {
        fs->accum_us -= fs->target_frame_us;
    } else {
        fs->accum_us = 0;
    }
    fs->skipped_streak = 0;
    fs->total_drawn++;
    return 1;
}

#ifdef __linux__
int sw3d_fb_open(sw3d_ctx_t *ctx, const char *fb_path) {
    struct fb_var_screeninfo vinfo;
    struct fb_fix_screeninfo finfo;
    const char *path = fb_path ? fb_path : "/dev/fb0";
    ctx->fb_fd = open(path, O_RDWR);
    if (ctx->fb_fd < 0) return -1;
    if (ioctl(ctx->fb_fd, FBIOGET_FSCREENINFO, &finfo) < 0 ||
        ioctl(ctx->fb_fd, FBIOGET_VSCREENINFO, &vinfo) < 0) {
        close(ctx->fb_fd);
        ctx->fb_fd = -1;
        return -1;
    }
    ctx->fb_bpp = (int)vinfo.bits_per_pixel;
    ctx->fb_size = (size_t)finfo.smem_len;
    ctx->fb_map = (uint8_t *)mmap(NULL, ctx->fb_size, PROT_READ | PROT_WRITE, MAP_SHARED, ctx->fb_fd, 0);
    if (ctx->fb_map == MAP_FAILED) {
        ctx->fb_map = NULL;
        close(ctx->fb_fd);
        ctx->fb_fd = -1;
        return -1;
    }
    return 0;
}

int sw3d_fb_present(sw3d_ctx_t *ctx) {
    size_t i, count = (size_t)SW3D_OUT_W * SW3D_OUT_H;
    if (!ctx->fb_map) return -1;
    if (ctx->fb_bpp == 16) {
        memcpy(ctx->fb_map, ctx->out565, count * 2);
        return 0;
    }
    if (ctx->fb_bpp == 32) {
        uint32_t *dst = (uint32_t *)ctx->fb_map;
        for (i = 0; i < count; i++) {
            uint16_t c = ctx->out565[i];
            uint32_t r = (uint32_t)((c >> 11) & 0x1F) * 255u / 31u;
            uint32_t g = (uint32_t)((c >> 5) & 0x3F) * 255u / 63u;
            uint32_t b = (uint32_t)(c & 0x1F) * 255u / 31u;
            dst[i] = 0xFF000000u | (r << 16) | (g << 8) | b;
        }
        return 0;
    }
    return -1;
}

void sw3d_fb_close(sw3d_ctx_t *ctx) {
    if (ctx->fb_map) {
        munmap(ctx->fb_map, ctx->fb_size);
        ctx->fb_map = NULL;
    }
    if (ctx->fb_fd >= 0) {
        close(ctx->fb_fd);
        ctx->fb_fd = -1;
    }
}
#else
int sw3d_fb_open(sw3d_ctx_t *ctx, const char *fb_path) { (void)ctx; (void)fb_path; return -1; }
int sw3d_fb_present(sw3d_ctx_t *ctx) { (void)ctx; return -1; }
void sw3d_fb_close(sw3d_ctx_t *ctx) { (void)ctx; }
#endif

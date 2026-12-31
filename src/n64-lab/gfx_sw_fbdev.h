#ifndef ARCADIA_GFX_SW_FBDEV_H
#define ARCADIA_GFX_SW_FBDEV_H

#include <stdint.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Maximum internal 3D buffer (320x240 default = 4.0x fewer px, exact 2x upscale to 640x480) */
#define SW3D_MAX_W 320
#define SW3D_MAX_H 240

/* Turbo fallback resolution (240x180 = 7.1x fewer px) */
#define SW3D_LO_W 240
#define SW3D_LO_H 180

/* Native display output (direct split-layer HUD & text stays crisp here with zero extra scale pass) */
#define SW3D_OUT_W 640
#define SW3D_OUT_H 480

/* Locked / default E3100 settings */
#define SW3D_DEFAULT_FAR_CLIP_PCT 50
#define SW3D_DEFAULT_MIN_TRI_AREA 6  /* Low-poly micro-tri cull (twice screen-space area; ~3 px^2) */
#define SW3D_TARGET_FPS           24
#define SW3D_MAX_FRAMESKIP        2

/* Fixed cached vertex arena capacity (no per-frame malloc/free on small MIPS L1/L2 caches) */
#define SW3D_ARENA_CAP 4096

typedef enum {
    SW3D_RES_320X240 = 0, /* Default: 320x240 (exact 2x upscale, half-scale RGB565 textures) */
    SW3D_RES_240X180 = 1  /* Turbo:   240x180 (7.1x fewer px, quarter-scale RGB565 textures) */
} sw3d_res_t;

typedef enum {
    SW3D_AUDIO_ASYNC_11K = 0, /* Default: async approximate integer 11 kHz mono */
    SW3D_AUDIO_ASYNC_8K  = 1, /* Ultra-light: async 8 kHz mono */
    SW3D_AUDIO_OFF       = 2  /* Turbo (DaedalusX64 trick): skip RSP audio mixing completely */
} sw3d_audio_mode_t;

typedef struct {
    int32_t x, y;      /* screen-space pixels in [0..ctx->w, 0..ctx->h] */
    uint16_t z;        /* 0 = near, 65535 = far */
    uint16_t u, v;     /* 8.8 fixed texel coordinates */
    uint16_t color;    /* RGB565 vertex/flat color */
} sw3d_vert_t;

typedef struct {
    const uint16_t *pixels; /* RGB565 row-major, power-of-2 square */
    uint16_t mask;          /* size - 1 (e.g. 31 for 32x32, 15 for 16x16) */
    uint8_t shift;          /* log2(size) (e.g. 5 for 32x32, 4 for 16x16) */
} sw3d_tex_t;

/* Dual-resolution pre-shrunk texture pair so toggling 320x240 <-> 240x180 requires zero reload. */
typedef struct {
    sw3d_tex_t hi; /* Half-scale RGB565 for 320x240 (default) */
    sw3d_tex_t lo; /* Quarter-scale RGB565 for 240x180 (turbo) */
} sw3d_tex_pair_t;

/* Cache-friendly zero-malloc vertex arena (borrowed from low-end sm64-port PSP/3DS forks). */
typedef struct {
#if defined(__GNUC__) || defined(__clang__)
    sw3d_vert_t verts[SW3D_ARENA_CAP] __attribute__((aligned(64)));
#else
    sw3d_vert_t verts[SW3D_ARENA_CAP];
#endif
    uint32_t used;
} sw3d_vtx_arena_t;

/* Minimal state-change cache to avoid redundant texture/state switches across triangles. */
typedef struct {
    const sw3d_tex_t *bound_tex;
    int cull_backface;
    sw3d_audio_mode_t audio_mode;
    uint32_t state_hits;
    uint32_t state_changes;
} sw3d_state_t;

typedef struct {
    uint16_t color[SW3D_MAX_W * SW3D_MAX_H]; /* 153.6 KB internal RGB565 color buffer */
    uint16_t zbuf[SW3D_MAX_W * SW3D_MAX_H];  /* 153.6 KB internal 16-bit depth buffer */
    uint16_t out565[SW3D_OUT_W * SW3D_OUT_H]; /* 614.4 KB native 640x480 RGB565 output */
    uint16_t lut_x[SW3D_OUT_W];              /* nearest-neighbor X map (used for 240x180 mode) */
    uint16_t lut_y[SW3D_OUT_H];              /* nearest-neighbor Y map (used for 240x180 mode) */
    sw3d_res_t res;                          /* active internal resolution */
    int32_t w, h;                            /* active internal width/height (320x240 or 240x180) */
    uint16_t far_clip_z;                     /* draw-only clip threshold (default 50% => 32767) */
    int32_t min_tri_area;                    /* low-poly cull: skip tiny distant tris (0 = off) */
    sw3d_state_t state;                      /* state-change tracking cache */
    uint32_t tris_submitted;
    uint32_t tris_clipped;
    uint32_t tris_culled;
    uint32_t tris_drawn;
    int fb_fd;                               /* -1 if headless */
    uint8_t *fb_map;
    size_t fb_size;
    int fb_bpp;
} sw3d_ctx_t;

typedef struct {
    uint32_t target_frame_us;  /* 41666 us for 24 FPS default */
    int target_fps;            /* dynamically adjustable at runtime (10..60) */
    uint32_t accum_us;
    uint8_t max_skip;
    uint8_t skipped_streak;
    uint32_t total_drawn;
    uint32_t total_skipped;
} sw3d_frameskip_t;

static inline uint16_t sw3d_rgb565(uint8_t r, uint8_t g, uint8_t b) {
    return (uint16_t)(((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3));
}

static inline const sw3d_tex_t *sw3d_pick_tex(const sw3d_ctx_t *ctx, const sw3d_tex_pair_t *pair) {
    if (!pair) return NULL;
    return (ctx->res == SW3D_RES_240X180 && pair->lo.pixels) ? &pair->lo : &pair->hi;
}

static inline void sw3d_arena_reset(sw3d_vtx_arena_t *a) { a->used = 0; }

static inline sw3d_vert_t *sw3d_arena_alloc(sw3d_vtx_arena_t *a, uint32_t count) {
    sw3d_vert_t *ptr;
    if (count > SW3D_ARENA_CAP || a->used > SW3D_ARENA_CAP - count) return NULL;
    ptr = &a->verts[a->used];
    a->used += count;
    return ptr;
}

void sw3d_init(sw3d_ctx_t *ctx);
void sw3d_set_res(sw3d_ctx_t *ctx, sw3d_res_t res);
sw3d_res_t sw3d_toggle_res(sw3d_ctx_t *ctx);
void sw3d_set_far_clip_pct(sw3d_ctx_t *ctx, int pct);
void sw3d_set_min_tri_area(sw3d_ctx_t *ctx, int32_t min_area);
void sw3d_set_audio_mode(sw3d_ctx_t *ctx, sw3d_audio_mode_t mode);
void sw3d_bind_tex(sw3d_ctx_t *ctx, const sw3d_tex_t *tex, int cull_backface);
void sw3d_clear(sw3d_ctx_t *ctx, uint16_t rgb565);

/* Affine RGB565 triangle: pure 32-bit incremental stepping + L1 texel prefetch + 16-bit Z-buffer. */
void sw3d_draw_tri(sw3d_ctx_t *ctx,
                   const sw3d_vert_t *v0,
                   const sw3d_vert_t *v1,
                   const sw3d_vert_t *v2,
                   const sw3d_tex_t *tex,
                   int cull_backface);

/* Uses currently bound state (texture + cull flag) from sw3d_bind_tex(). */
void sw3d_draw_tri_state(sw3d_ctx_t *ctx,
                         const sw3d_vert_t *v0,
                         const sw3d_vert_t *v1,
                         const sw3d_vert_t *v2);

/* Nearest-neighbor upscale to native 640x480 (exact 2x fast path for 320x240, LUT for 240x180). */
void sw3d_upscale_to_out(sw3d_ctx_t *ctx);

/* Split-layer native 640x480 bold 1px-outlined text rendered AFTER upscaling so text stays crisp. */
void sw3d_draw_text_outlined(sw3d_ctx_t *ctx, int x, int y, int scale,
                             const char *text, uint16_t fg565, uint16_t outline565);

/* Solid UI box on native 640x480 layer (for HUD / dialogue backing). */
void sw3d_draw_rect_out(sw3d_ctx_t *ctx, int x, int y, int w, int h, uint16_t rgb565);

/* Fixed-timestep auto-frameskip helper with runtime-adjustable FPS cap. */
void sw3d_fs_init(sw3d_frameskip_t *fs, int target_fps, int max_skip);
void sw3d_fs_set_target_fps(sw3d_frameskip_t *fs, int target_fps);
int sw3d_fs_should_draw(sw3d_frameskip_t *fs, uint32_t elapsed_us);

/* Linux /dev/fb0 presenter (no-op returning -1 on non-Linux hosts). */
int sw3d_fb_open(sw3d_ctx_t *ctx, const char *fb_path);
int sw3d_fb_present(sw3d_ctx_t *ctx);
void sw3d_fb_close(sw3d_ctx_t *ctx);

#ifdef __cplusplus
}
#endif

#endif /* ARCADIA_GFX_SW_FBDEV_H */

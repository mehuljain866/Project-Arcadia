#ifndef ARCADIA_GFX_SW_FBDEV_H
#define ARCADIA_GFX_SW_FBDEV_H

#include <stdint.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Internal 3D buffer (7.1x fewer pixels than 640x480) */
#define SW3D_W 240
#define SW3D_H 180

/* Native display output (split-layer HUD & text stays crisp here) */
#define SW3D_OUT_W 640
#define SW3D_OUT_H 480

/* Locked E3100 defaults */
#define SW3D_DEFAULT_FAR_CLIP_PCT 50
#define SW3D_TARGET_FPS           20
#define SW3D_MAX_FRAMESKIP        2

typedef struct {
    int32_t x, y;      /* screen-space pixels in [0..SW3D_W, 0..SW3D_H] (16.16 fixed or int) */
    uint16_t z;        /* 0 = near, 65535 = far */
    uint16_t u, v;     /* 8.8 fixed texel coordinates */
    uint16_t color;    /* RGB565 vertex/flat color */
} sw3d_vert_t;

typedef struct {
    const uint16_t *pixels; /* RGB565 row-major, power-of-2 square */
    uint16_t mask;          /* size - 1 (e.g. 15 for 16x16, 31 for 32x32) */
    uint8_t shift;          /* log2(size) (e.g. 4 for 16x16, 5 for 32x32) */
} sw3d_tex_t;

typedef struct {
    uint16_t color[SW3D_W * SW3D_H];   /* 86.4 KB internal RGB565 color buffer */
    uint16_t zbuf[SW3D_W * SW3D_H];    /* 86.4 KB internal 16-bit depth buffer */
    uint16_t out565[SW3D_OUT_W * SW3D_OUT_H]; /* 614.4 KB native 640x480 RGB565 output */
    uint16_t lut_x[SW3D_OUT_W];        /* nearest-neighbor X map */
    uint16_t lut_y[SW3D_OUT_H];        /* nearest-neighbor Y map */
    uint16_t far_clip_z;               /* draw-only clip threshold (default 50% => 32767) */
    uint32_t tris_submitted;
    uint32_t tris_clipped;
    uint32_t tris_culled;
    uint32_t tris_drawn;
    int fb_fd;                         /* -1 if headless */
    uint8_t *fb_map;
    size_t fb_size;
    int fb_bpp;
} sw3d_ctx_t;

typedef struct {
    uint32_t target_frame_us;  /* 50000 us for 20 FPS */
    uint32_t accum_us;
    uint8_t max_skip;
    uint8_t skipped_streak;
    uint32_t total_drawn;
    uint32_t total_skipped;
} sw3d_frameskip_t;

static inline uint16_t sw3d_rgb565(uint8_t r, uint8_t g, uint8_t b) {
    return (uint16_t)(((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3));
}

void sw3d_init(sw3d_ctx_t *ctx);
void sw3d_set_far_clip_pct(sw3d_ctx_t *ctx, int pct);
void sw3d_clear(sw3d_ctx_t *ctx, uint16_t rgb565);

/* Affine RGB565 triangle with 16-bit Z-buffer and draw-only far-clip (tex may be NULL for flat shade). */
void sw3d_draw_tri(sw3d_ctx_t *ctx,
                   const sw3d_vert_t *v0,
                   const sw3d_vert_t *v1,
                   const sw3d_vert_t *v2,
                   const sw3d_tex_t *tex,
                   int cull_backface);

/* Nearest-neighbor integer upscale from 240x180 RGB565 to native 640x480 RGB565. */
void sw3d_upscale_to_out(sw3d_ctx_t *ctx);

/* Split-layer native 640x480 bold 1px-outlined text rendered AFTER upscaling so text stays crisp. */
void sw3d_draw_text_outlined(sw3d_ctx_t *ctx, int x, int y, int scale,
                             const char *text, uint16_t fg565, uint16_t outline565);

/* Optional filled translucent-free UI box on native 640x480 layer (for HUD / dialogue backing). */
void sw3d_draw_rect_out(sw3d_ctx_t *ctx, int x, int y, int w, int h, uint16_t rgb565);

/* Fixed-timestep auto-frameskip helper (decouples logic & audio clock from slow raster frames). */
void sw3d_fs_init(sw3d_frameskip_t *fs, int target_fps, int max_skip);
/* Returns 1 if this frame should be rendered, 0 if skipped to keep real-time game speed. */
int sw3d_fs_should_draw(sw3d_frameskip_t *fs, uint32_t elapsed_us);

/* Linux /dev/fb0 presenter (no-op returning -1 on non-Linux hosts). */
int sw3d_fb_open(sw3d_ctx_t *ctx, const char *fb_path);
int sw3d_fb_present(sw3d_ctx_t *ctx);
void sw3d_fb_close(sw3d_ctx_t *ctx);

#ifdef __cplusplus
}
#endif

#endif /* ARCADIA_GFX_SW_FBDEV_H */

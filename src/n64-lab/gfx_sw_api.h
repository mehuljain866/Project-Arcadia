#ifndef ARCADIA_GFX_SW_API_H
#define ARCADIA_GFX_SW_API_H

#include "gfx_sw_fbdev.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* Matches Emill/n64-fast3d-engine master headers exactly when compiled standalone. */
#ifdef ARCADIA_USE_FAST3D_HEADERS
#include "gfx_rendering_api.h"
#include "gfx_window_manager_api.h"
#include "gfx_cc.h"
#else
struct ShaderProgram;

struct GfxRenderingAPI {
    bool (*z_is_from_0_to_1)(void);
    void (*unload_shader)(struct ShaderProgram *old_prg);
    void (*load_shader)(struct ShaderProgram *new_prg);
    struct ShaderProgram *(*create_and_load_new_shader)(uint32_t shader_id);
    struct ShaderProgram *(*lookup_shader)(uint32_t shader_id);
    void (*shader_get_info)(struct ShaderProgram *prg, uint8_t *num_inputs, bool used_textures[2]);
    uint32_t (*new_texture)(void);
    void (*select_texture)(int tile, uint32_t texture_id);
    void (*upload_texture)(const uint8_t *rgba32_buf, int width, int height);
    void (*set_sampler_parameters)(int sampler, bool linear_filter, uint32_t cms, uint32_t cmt);
    void (*set_depth_test)(bool depth_test);
    void (*set_depth_mask)(bool z_upd);
    void (*set_zmode_decal)(bool zmode_decal);
    void (*set_viewport)(int x, int y, int width, int height);
    void (*set_scissor)(int x, int y, int width, int height);
    void (*set_use_alpha)(bool use_alpha);
    void (*draw_triangles)(float buf_vbo[], size_t buf_vbo_len, size_t buf_vbo_num_tris);
    void (*init)(void);
    void (*on_resize)(void);
    void (*start_frame)(void);
    void (*end_frame)(void);
    void (*finish_render)(void);
};

struct GfxWindowManagerAPI {
    void (*init)(const char *game_name, bool start_in_fullscreen);
    void (*set_keyboard_callbacks)(bool (*on_key_down)(int scancode), bool (*on_key_up)(int scancode), void (*on_all_keys_up)(void));
    void (*set_fullscreen_changed_callback)(void (*on_fullscreen_changed)(bool is_now_fullscreen));
    void (*set_fullscreen)(bool enable);
    void (*main_loop)(void (*run_one_game_iter)(void));
    void (*get_dimensions)(uint32_t *width, uint32_t *height);
    void (*handle_events)(void);
    bool (*start_frame)(void);
    void (*swap_buffers_begin)(void);
    void (*swap_buffers_end)(void);
    double (*get_time)(void);
};
#endif

#ifdef __cplusplus
extern "C" {
#endif

extern struct GfxRenderingAPI gfx_sw_rendering_api;
extern struct GfxWindowManagerAPI gfx_sw_window_manager_api;

/* Runtime controls for game hotkeys / HUD / tests. */
sw3d_ctx_t *gfx_sw_get_ctx(void);
sw3d_frameskip_t *gfx_sw_get_fs(void);
void gfx_sw_api_toggle_res(void);
void gfx_sw_api_set_fps_cap(int fps);
void gfx_sw_api_set_hud_text(const char *text);

#ifdef __cplusplus
}
#endif

#endif /* ARCADIA_GFX_SW_API_H */

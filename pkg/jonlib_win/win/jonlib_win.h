#ifndef JONLIB_WIN_H
#define JONLIB_WIN_H

#include <stddef.h>
#include <stdint.h>

#define JONLIB_WIN_SA(cond, name) typedef char jonlib_win_sa_##name[(cond) ? 1 : -1]

#ifdef __cplusplus
extern "C" {
#endif

typedef struct JonlibWinVertex2D {
    float px;
    float py;
    float u;
    float v;
    uint32_t rgba;
} JonlibWinVertex2D;

JONLIB_WIN_SA(sizeof(JonlibWinVertex2D) == 20, vertex2d_20);

typedef struct JonlibWinVertex3D {
    float px;
    float py;
    float pz;
    float nx;
    float ny;
    float nz;
    float u;
    float v;
    uint32_t rgba;
} JonlibWinVertex3D;

JONLIB_WIN_SA(sizeof(JonlibWinVertex3D) == 36, vertex3d_36);

typedef struct JonlibWinDrawCmd {
    uint32_t first_index;
    uint32_t index_count;
    uint32_t tex_slot;
    uint32_t tex_gen;
} JonlibWinDrawCmd;

JONLIB_WIN_SA(sizeof(JonlibWinDrawCmd) == 16, drawcmd_16);

typedef struct JonlibWinUniforms2D {
    float viewport_w;
    float viewport_h;
    float pad0;
    float pad1;
} JonlibWinUniforms2D;

JONLIB_WIN_SA(sizeof(JonlibWinUniforms2D) == 16, uniforms2d_16);

typedef struct JonlibWinUniforms3D {
    float mvp[16];
    float camera_pos[4];
    float ambient[4];
    float mat_albedo[4];
    float mat_pbr[4];
    float mat_emissive[4];
    float l0_pos_kind[4];
    float l0_dir_range[4];
    float l0_color_int[4];
    float l0_cone[4];
    float l1_pos_kind[4];
    float l1_dir_range[4];
    float l1_color_int[4];
    float l1_cone[4];
    float l2_pos_kind[4];
    float l2_dir_range[4];
    float l2_color_int[4];
    float l2_cone[4];
    float l3_pos_kind[4];
    float l3_dir_range[4];
    float l3_color_int[4];
    float l3_cone[4];
} JonlibWinUniforms3D;

JONLIB_WIN_SA(sizeof(JonlibWinUniforms3D) == 400, uniforms3d_400);

typedef struct JonlibWinEnvShadowUniforms {
    float light_vp[16];
    float shadow_params[4];
    float sky_zenith[4];
    float sky_horizon[4];
    float sky_ground[4];
    float sun_dir_ibl[4];
} JonlibWinEnvShadowUniforms;

JONLIB_WIN_SA(sizeof(JonlibWinEnvShadowUniforms) == 144, env_shadow_144);

typedef struct JonlibWinSkyboxUniforms {
    float inv_vp[16];
    float cam_pos[4];
} JonlibWinSkyboxUniforms;

JONLIB_WIN_SA(sizeof(JonlibWinSkyboxUniforms) == 80, skybox_u_80);

typedef struct JonlibWinInstance3D {
    float model[16];
    float tint[4];
} JonlibWinInstance3D;

JONLIB_WIN_SA(sizeof(JonlibWinInstance3D) == 80, instance3d_80);

typedef struct JonlibWinEvent {
    uint32_t kind;
    uint32_t code;
    float a;
    float b;
} JonlibWinEvent;

JONLIB_WIN_SA(sizeof(JonlibWinEvent) == 16, event_16);

typedef struct JonlibWinGamepad {
    uint32_t connected;
    uint8_t buttons[16];
    float axes[6];
    uint8_t name[64];
} JonlibWinGamepad;

JONLIB_WIN_SA(sizeof(JonlibWinGamepad) == 108, gamepad_108);

uint64_t jonlib_win_offscreen_create(uint32_t w, uint32_t h);
uint64_t jonlib_win_window_create(const char *title, uint32_t w, uint32_t h);
void jonlib_win_destroy(uint64_t handle);
uint32_t jonlib_win_width(uint64_t handle);
uint32_t jonlib_win_height(uint64_t handle);
uint64_t jonlib_win_now_ns(void);
int32_t jonlib_win_d3d_is_active(uint64_t handle);
int32_t jonlib_win_d3d_is_warp(uint64_t handle);
uint32_t jonlib_win_poll_events(uint64_t handle, JonlibWinEvent *out_events, size_t cap);
uint32_t jonlib_win_poll_gamepads(JonlibWinGamepad *out_pads, size_t cap);

uint64_t jonlib_win_tex_create(uint64_t handle, uint32_t w, uint32_t h, const uint8_t *rgba, size_t len);
int32_t jonlib_win_tex_update(uint64_t handle, uint32_t slot, uint32_t gen, const uint8_t *rgba, size_t len);
int32_t jonlib_win_tex_update_rec(uint64_t handle, uint32_t slot, uint32_t gen, uint32_t x, uint32_t y, uint32_t w, uint32_t h, const uint8_t *rgba, size_t len);
void jonlib_win_tex_set_filter(uint64_t handle, uint32_t slot, uint32_t gen, uint32_t filter);
void jonlib_win_tex_set_wrap(uint64_t handle, uint32_t slot, uint32_t gen, uint32_t wrap);
int32_t jonlib_win_tex_gen_mipmaps(uint64_t handle, uint32_t slot, uint32_t gen);
int32_t jonlib_win_tex_destroy(uint64_t handle, uint32_t slot, uint32_t gen);
int32_t jonlib_win_tex_valid(uint64_t handle, uint32_t slot, uint32_t gen);

uint64_t jonlib_win_rt_create(uint64_t handle, uint32_t w, uint32_t h);
uint64_t jonlib_win_rt_create_msaa(uint64_t handle, uint32_t w, uint32_t h, uint32_t samples);
uint64_t jonlib_win_rt_tex_packed(uint64_t handle, uint32_t rt_slot, uint32_t rt_gen);
int32_t jonlib_win_rt_destroy(uint64_t handle, uint32_t rt_slot, uint32_t rt_gen);
int32_t jonlib_win_rt_valid(uint64_t handle, uint32_t rt_slot, uint32_t rt_gen);
int32_t jonlib_win_rt_begin(uint64_t handle, uint32_t rt_slot, uint32_t rt_gen);
int32_t jonlib_win_rt_end(uint64_t handle);
void jonlib_win_rt_pop_discard(uint64_t handle);

void jonlib_win_set_blend_mode(uint64_t handle, uint32_t mode);
void jonlib_win_set_scissor(uint64_t handle, int32_t enabled, int32_t x, int32_t y, int32_t w, int32_t h);
void jonlib_win_set_cursor_visible(uint64_t handle, int32_t visible);
void jonlib_win_set_title(uint64_t handle, const char *title);
void jonlib_win_toggle_fullscreen(uint64_t handle);
int32_t jonlib_win_clear_active(uint64_t handle, uint8_t r, uint8_t g, uint8_t b, uint8_t a);
int32_t jonlib_win_offscreen_readback(uint64_t handle, uint8_t *out_rgba, size_t out_len);
uint64_t jonlib_win_shader_create(uint64_t handle, const uint8_t *hlsl_src, size_t hlsl_len);
int32_t jonlib_win_shader_destroy(uint64_t handle, uint32_t slot, uint32_t gen);
int32_t jonlib_win_shader_draw(
    uint64_t handle,
    uint32_t slot,
    uint32_t gen,
    const uint8_t *frame_bytes,
    size_t frame_len,
    const uint8_t *params_bytes,
    size_t params_len,
    int32_t has_dst,
    float dst_x,
    float dst_y,
    float dst_w,
    float dst_h
);
int32_t jonlib_win_shader_draw_tex(
    uint64_t handle,
    uint32_t slot,
    uint32_t gen,
    uint32_t tex_slot,
    uint32_t tex_gen,
    const uint8_t *frame_bytes,
    size_t frame_len,
    const uint8_t *params_bytes,
    size_t params_len,
    int32_t has_dst,
    float dst_x,
    float dst_y,
    float dst_w,
    float dst_h
);
int32_t jonlib_win_begin_frame(uint64_t handle, uint8_t r, uint8_t g, uint8_t b, uint8_t a);
int32_t jonlib_win_submit_batch(
    uint64_t handle,
    const JonlibWinVertex2D *verts,
    size_t vert_count,
    const uint32_t *indices,
    size_t index_count,
    const JonlibWinDrawCmd *cmds,
    size_t cmd_count
);
int32_t jonlib_win_submit_batch_3d(
    uint64_t handle,
    const JonlibWinVertex3D *verts,
    size_t vert_count,
    const uint32_t *indices,
    size_t index_count,
    const JonlibWinDrawCmd *cmds,
    size_t cmd_count,
    const JonlibWinUniforms3D *uniforms
);
int32_t jonlib_win_shadow_begin(
    uint64_t handle,
    uint32_t map_size,
    const JonlibWinEnvShadowUniforms *env
);
int32_t jonlib_win_shadow_end(uint64_t handle);
void jonlib_win_shadow_clear(uint64_t handle);
void jonlib_win_set_env_3d(uint64_t handle, const JonlibWinEnvShadowUniforms *env);
void jonlib_win_set_material_maps(
    uint64_t handle,
    uint32_t normal_slot,
    uint32_t normal_gen,
    uint32_t mr_slot,
    uint32_t mr_gen,
    uint32_t em_slot,
    uint32_t em_gen
);
int32_t jonlib_win_draw_skybox_3d(
    uint64_t handle,
    const JonlibWinSkyboxUniforms *sky_u,
    const JonlibWinEnvShadowUniforms *env
);
int32_t jonlib_win_submit_batch_3d_inst(
    uint64_t handle,
    const JonlibWinVertex3D *verts,
    size_t vert_count,
    const uint32_t *indices,
    size_t index_count,
    const JonlibWinDrawCmd *cmds,
    size_t cmd_count,
    const JonlibWinInstance3D *instances,
    size_t instance_count,
    const JonlibWinUniforms3D *uniforms
);
int32_t jonlib_win_end_frame(uint64_t handle);

uint64_t jonlib_win_audio_create(uint32_t sample_rate, int32_t headless_null);
void jonlib_win_audio_destroy(uint64_t handle);
uint32_t jonlib_win_audio_push(uint64_t handle, const float *pcm, size_t sample_count);
uint32_t jonlib_win_audio_pull_test(uint64_t handle, float *out_pcm, size_t sample_count);
uint32_t jonlib_win_audio_queued_frames(uint64_t handle);
int32_t jonlib_win_audio_is_live(uint64_t handle);

#ifdef __cplusplus
}
#endif

#endif // JONLIB_WIN_H

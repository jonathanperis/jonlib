#ifndef FLETCH_WIN_H
#define FLETCH_WIN_H

#include <stddef.h>
#include <stdint.h>

#define FLETCH_WIN_SA(cond, name) typedef char fletch_win_sa_##name[(cond) ? 1 : -1]

#ifdef __cplusplus
extern "C" {
#endif

typedef struct FletchWinVertex2D {
    float px;
    float py;
    float u;
    float v;
    uint32_t rgba;
} FletchWinVertex2D;

FLETCH_WIN_SA(sizeof(FletchWinVertex2D) == 20, vertex2d_20);

typedef struct FletchWinVertex3D {
    float px;
    float py;
    float pz;
    float nx;
    float ny;
    float nz;
    float u;
    float v;
    uint32_t rgba;
} FletchWinVertex3D;

FLETCH_WIN_SA(sizeof(FletchWinVertex3D) == 36, vertex3d_36);

typedef struct FletchWinDrawCmd {
    uint32_t first_index;
    uint32_t index_count;
    uint32_t tex_slot;
    uint32_t tex_gen;
} FletchWinDrawCmd;

FLETCH_WIN_SA(sizeof(FletchWinDrawCmd) == 16, drawcmd_16);

typedef struct FletchWinUniforms2D {
    float viewport_w;
    float viewport_h;
    float pad0;
    float pad1;
} FletchWinUniforms2D;

FLETCH_WIN_SA(sizeof(FletchWinUniforms2D) == 16, uniforms2d_16);

typedef struct FletchWinUniforms3D {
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
} FletchWinUniforms3D;

FLETCH_WIN_SA(sizeof(FletchWinUniforms3D) == 400, uniforms3d_400);

typedef struct FletchWinEnvShadowUniforms {
    float light_vp[16];
    float shadow_params[4];
    float sky_zenith[4];
    float sky_horizon[4];
    float sky_ground[4];
    float sun_dir_ibl[4];
} FletchWinEnvShadowUniforms;

FLETCH_WIN_SA(sizeof(FletchWinEnvShadowUniforms) == 144, env_shadow_144);

typedef struct FletchWinExt3DUniforms {
    float pbr_ext[4];
    float sss_color_wrap[4];
    float fog_color_mode[4];
    float fog_params[4];
    float fog_height[4];
    float light_vp1[16];
    float csm_params[4];
    float extra_meta[4];
    float extra_lights[48][4];
} FletchWinExt3DUniforms;

FLETCH_WIN_SA(sizeof(FletchWinExt3DUniforms) == 944, ext3d_944);

typedef struct FletchWinShader3DScene {
    float vp[16];
    float model[16];
    float light_vp[16];
    float camera_pos[4];
    float light_dir[4];
    float light_color[4];
    float fog_color[4];
    float fog_params[4];
    float env_params[4];
    float rig_lights[12][4];
} FletchWinShader3DScene;

FLETCH_WIN_SA(sizeof(FletchWinShader3DScene) == 480, shader3d_scene_480);

typedef struct FletchWinSkyboxUniforms {
    float inv_vp[16];
    float cam_pos[4];
} FletchWinSkyboxUniforms;

FLETCH_WIN_SA(sizeof(FletchWinSkyboxUniforms) == 80, skybox_u_80);

typedef struct FletchWinInstance3D {
    float model[16];
    float tint[4];
} FletchWinInstance3D;

FLETCH_WIN_SA(sizeof(FletchWinInstance3D) == 80, instance3d_80);

typedef struct FletchWinEvent {
    uint32_t kind;
    uint32_t code;
    float a;
    float b;
} FletchWinEvent;

FLETCH_WIN_SA(sizeof(FletchWinEvent) == 16, event_16);

typedef struct FletchWinGamepad {
    uint32_t connected;
    uint8_t buttons[16];
    float axes[6];
    uint8_t name[64];
} FletchWinGamepad;

FLETCH_WIN_SA(sizeof(FletchWinGamepad) == 108, gamepad_108);

uint64_t fletch_win_offscreen_create(uint32_t w, uint32_t h);
uint64_t fletch_win_window_create(const char *title, uint32_t w, uint32_t h);
void fletch_win_destroy(uint64_t handle);
uint32_t fletch_win_width(uint64_t handle);
uint32_t fletch_win_height(uint64_t handle);
uint64_t fletch_win_now_ns(void);
int32_t fletch_win_d3d_is_active(uint64_t handle);
int32_t fletch_win_d3d_is_warp(uint64_t handle);
uint32_t fletch_win_poll_events(uint64_t handle, FletchWinEvent *out_events, size_t cap);
uint32_t fletch_win_poll_gamepads(FletchWinGamepad *out_pads, size_t cap);
int32_t fletch_win_set_gamepad_vibration(uint64_t handle, uint32_t pad, float left_motor, float right_motor, float duration_sec);

uint64_t fletch_win_tex_create(uint64_t handle, uint32_t w, uint32_t h, const uint8_t *rgba, size_t len);
int32_t fletch_win_supports_compressed_texture(uint64_t handle, uint32_t fmt);
uint64_t fletch_win_tex_create_compressed(uint64_t handle, uint32_t w, uint32_t h, uint32_t fmt, uint32_t mip_count, const uint8_t *mip_bytes, size_t total_len, const uint64_t *mip_offsets, size_t offsets_len, const uint64_t *mip_sizes, size_t sizes_len);
int32_t fletch_win_tex_update(uint64_t handle, uint32_t slot, uint32_t gen, const uint8_t *rgba, size_t len);
int32_t fletch_win_tex_update_rec(uint64_t handle, uint32_t slot, uint32_t gen, uint32_t x, uint32_t y, uint32_t w, uint32_t h, const uint8_t *rgba, size_t len);
void fletch_win_tex_set_filter(uint64_t handle, uint32_t slot, uint32_t gen, uint32_t filter);
void fletch_win_tex_set_wrap(uint64_t handle, uint32_t slot, uint32_t gen, uint32_t wrap);
int32_t fletch_win_tex_gen_mipmaps(uint64_t handle, uint32_t slot, uint32_t gen);
int32_t fletch_win_tex_destroy(uint64_t handle, uint32_t slot, uint32_t gen);
int32_t fletch_win_tex_valid(uint64_t handle, uint32_t slot, uint32_t gen);

uint64_t fletch_win_rt_create(uint64_t handle, uint32_t w, uint32_t h);
uint64_t fletch_win_rt_create_msaa(uint64_t handle, uint32_t w, uint32_t h, uint32_t samples);
uint64_t fletch_win_rt_create_ex(uint64_t handle, uint32_t w, uint32_t h, uint32_t samples, int32_t hdr);
uint64_t fletch_win_rt_tex_packed(uint64_t handle, uint32_t rt_slot, uint32_t rt_gen);
uint64_t fletch_win_rt_depth_tex_packed(uint64_t handle, uint32_t rt_slot, uint32_t rt_gen);
int32_t fletch_win_rt_copy_depth(uint64_t handle, uint32_t src_slot, uint32_t src_gen, uint32_t dst_slot, uint32_t dst_gen);
int32_t fletch_win_rt_destroy(uint64_t handle, uint32_t rt_slot, uint32_t rt_gen);
int32_t fletch_win_rt_valid(uint64_t handle, uint32_t rt_slot, uint32_t rt_gen);
int32_t fletch_win_rt_begin(uint64_t handle, uint32_t rt_slot, uint32_t rt_gen);
int32_t fletch_win_rt_end(uint64_t handle);
void fletch_win_rt_pop_discard(uint64_t handle);

void fletch_win_set_blend_mode(uint64_t handle, uint32_t mode);
void fletch_win_set_scissor(uint64_t handle, int32_t enabled, int32_t x, int32_t y, int32_t w, int32_t h);
void fletch_win_set_cursor_visible(uint64_t handle, int32_t visible);
void fletch_win_set_cursor_locked(uint64_t handle, int32_t locked);
void fletch_win_set_mouse_cursor(uint64_t handle, uint32_t cursor_id);
float fletch_win_backing_scale(uint64_t handle);
void fletch_win_set_title(uint64_t handle, const char *title);
void fletch_win_set_size(uint64_t handle, uint32_t w, uint32_t h);
void fletch_win_toggle_fullscreen(uint64_t handle);
int32_t fletch_win_clear_active(uint64_t handle, uint8_t r, uint8_t g, uint8_t b, uint8_t a);
int32_t fletch_win_offscreen_readback(uint64_t handle, uint8_t *out_rgba, size_t out_len);
uint64_t fletch_win_shader_create(uint64_t handle, const uint8_t *hlsl_src, size_t hlsl_len);
int32_t fletch_win_shader_destroy(uint64_t handle, uint32_t slot, uint32_t gen);
int32_t fletch_win_shader_draw(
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
int32_t fletch_win_shader_draw_tex(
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
int32_t fletch_win_shader_draw_tex_depth(
    uint64_t handle,
    uint32_t slot,
    uint32_t gen,
    uint32_t tex_slot,
    uint32_t tex_gen,
    uint32_t depth_slot,
    uint32_t depth_gen,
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
int32_t fletch_win_begin_frame(uint64_t handle, uint8_t r, uint8_t g, uint8_t b, uint8_t a);
int32_t fletch_win_submit_batch(
    uint64_t handle,
    const FletchWinVertex2D *verts,
    size_t vert_count,
    const uint32_t *indices,
    size_t index_count,
    const FletchWinDrawCmd *cmds,
    size_t cmd_count
);
int32_t fletch_win_submit_batch_3d(
    uint64_t handle,
    const FletchWinVertex3D *verts,
    size_t vert_count,
    const uint32_t *indices,
    size_t index_count,
    const FletchWinDrawCmd *cmds,
    size_t cmd_count,
    const FletchWinUniforms3D *uniforms
);
int32_t fletch_win_shadow_begin(
    uint64_t handle,
    uint32_t map_size,
    const FletchWinEnvShadowUniforms *env
);
int32_t fletch_win_shadow_end(uint64_t handle);
void fletch_win_shadow_clear(uint64_t handle);
void fletch_win_set_env_3d(uint64_t handle, const FletchWinEnvShadowUniforms *env);
void fletch_win_set_ext_3d(uint64_t handle, const FletchWinExt3DUniforms *ext);
int32_t fletch_win_begin_shadow_cascade_3d(
    uint64_t handle,
    uint32_t cascade,
    uint32_t map_size,
    const FletchWinEnvShadowUniforms *env
);
uint64_t fletch_win_shader3d_create(uint64_t handle, const uint8_t *hlsl_src, size_t hlsl_len);
int32_t fletch_win_shader3d_destroy(uint64_t handle, uint32_t slot, uint32_t gen);
int32_t fletch_win_set_custom_shader_3d(
    uint64_t handle,
    uint32_t slot,
    uint32_t gen,
    uint32_t aux_tex_slot,
    uint32_t aux_tex_gen,
    const FletchWinShader3DScene *scene,
    const uint8_t *params_ptr,
    size_t params_len
);
void fletch_win_set_custom_shader_3d_slot(
    uint64_t handle,
    uint32_t slot_idx,
    uint32_t tex_slot,
    uint32_t tex_gen
);
void fletch_win_clear_custom_shader_3d(uint64_t handle);
void fletch_win_set_material_maps(
    uint64_t handle,
    uint32_t normal_slot,
    uint32_t normal_gen,
    uint32_t mr_slot,
    uint32_t mr_gen,
    uint32_t em_slot,
    uint32_t em_gen
);
int32_t fletch_win_draw_skybox_3d(
    uint64_t handle,
    const FletchWinSkyboxUniforms *sky_u,
    const FletchWinEnvShadowUniforms *env
);
int32_t fletch_win_submit_batch_3d_inst(
    uint64_t handle,
    const FletchWinVertex3D *verts,
    size_t vert_count,
    const uint32_t *indices,
    size_t index_count,
    const FletchWinDrawCmd *cmds,
    size_t cmd_count,
    const FletchWinInstance3D *instances,
    size_t instance_count,
    const FletchWinUniforms3D *uniforms
);
uint64_t fletch_win_mesh_create(
    uint64_t handle,
    const FletchWinVertex3D *verts,
    size_t vert_count,
    const uint32_t *indices,
    size_t index_count
);
int32_t fletch_win_mesh_destroy(uint64_t handle, uint32_t slot, uint32_t gen);
int32_t fletch_win_mesh_valid(uint64_t handle, uint32_t slot, uint32_t gen);
int32_t fletch_win_submit_mesh_3d(
    uint64_t handle,
    uint32_t mesh_slot,
    uint32_t mesh_gen,
    uint32_t tex_slot,
    uint32_t tex_gen,
    const FletchWinInstance3D *instances,
    size_t instance_count,
    const FletchWinUniforms3D *uniforms
);
int32_t fletch_win_end_frame(uint64_t handle);

uint64_t fletch_win_audio_create(uint32_t sample_rate, int32_t headless_null);
void fletch_win_audio_destroy(uint64_t handle);
uint32_t fletch_win_audio_push(uint64_t handle, const float *pcm, size_t sample_count);
uint32_t fletch_win_audio_pull_test(uint64_t handle, float *out_pcm, size_t sample_count);
uint32_t fletch_win_audio_queued_frames(uint64_t handle);
int32_t fletch_win_audio_is_live(uint64_t handle);

int32_t fletch_win_clipboard_get(uint8_t *out_utf8, size_t cap);
int32_t fletch_win_clipboard_set(const uint8_t *utf8, size_t len);
int32_t fletch_win_file_dialog(
    int32_t is_save,
    const char *title,
    const char *default_dir,
    const char *default_name,
    const char *filter_spec,
    uint8_t *out_utf8,
    size_t cap
);
int32_t fletch_win_file_dialog_begin(
    int32_t is_save,
    const char *title,
    const char *default_dir,
    const char *default_name,
    const char *filter_spec
);
int32_t fletch_win_file_dialog_poll(uint8_t *out_utf8, size_t cap, int32_t *out_status, size_t out_status_len);
int32_t fletch_win_shell_open_url(const char *url);
int32_t fletch_win_app_data_dir(const char *app_name, uint8_t *out_utf8, size_t cap);
int32_t fletch_win_poll_dropped_file(uint64_t handle, uint8_t *out_utf8, size_t cap);
int32_t fletch_win_get_ime_preedit(uint64_t handle, uint8_t *out_utf8, size_t cap, uint32_t *cursor_out, size_t cursor_out_len);
uint64_t fletch_win_tex_create_srgb(uint64_t handle, uint32_t w, uint32_t h, const uint8_t *rgba, size_t len);
void fletch_win_tex_set_anisotropy(uint64_t handle, uint32_t slot, uint32_t gen, uint32_t max_anisotropy);
void fletch_win_set_render_state_3d(uint64_t handle, uint32_t depth_test, uint32_t depth_write, uint32_t cull_mode);
int32_t fletch_win_mesh_update(
    uint64_t handle,
    uint32_t slot,
    uint32_t gen,
    const FletchWinVertex3D *verts,
    size_t vert_count,
    const uint32_t *indices,
    size_t index_count
);

#ifdef __cplusplus
}
#endif

#endif // FLETCH_WIN_H

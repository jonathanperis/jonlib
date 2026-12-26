#ifndef FLETCH_LINUX_H
#define FLETCH_LINUX_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct FletchLinuxVertex2D {
    float px;
    float py;
    float u;
    float v;
    uint32_t rgba;
} FletchLinuxVertex2D;

_Static_assert(sizeof(FletchLinuxVertex2D) == 20, "FletchLinuxVertex2D must be 20 bytes");

typedef struct FletchLinuxVertex3D {
    float px;
    float py;
    float pz;
    float nx;
    float ny;
    float nz;
    float u;
    float v;
    uint32_t rgba;
} FletchLinuxVertex3D;

_Static_assert(sizeof(FletchLinuxVertex3D) == 36, "FletchLinuxVertex3D must be 36 bytes");

typedef struct FletchLinuxDrawCmd {
    uint32_t first_index;
    uint32_t index_count;
    uint32_t tex_slot;
    uint32_t tex_gen;
} FletchLinuxDrawCmd;

_Static_assert(sizeof(FletchLinuxDrawCmd) == 16, "FletchLinuxDrawCmd must be 16 bytes");

typedef struct FletchLinuxUniforms3D {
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
} FletchLinuxUniforms3D;

_Static_assert(sizeof(FletchLinuxUniforms3D) == 400, "FletchLinuxUniforms3D must be 400 bytes");

typedef struct FletchLinuxEnvShadowUniforms {
    float light_vp[16];
    float shadow_params[4];
    float sky_zenith[4];
    float sky_horizon[4];
    float sky_ground[4];
    float sun_dir_ibl[4];
} FletchLinuxEnvShadowUniforms;

_Static_assert(sizeof(FletchLinuxEnvShadowUniforms) == 144, "FletchLinuxEnvShadowUniforms must be 144 bytes");

typedef struct FletchLinuxExt3DUniforms {
    float pbr_ext[4];
    float sss_color_wrap[4];
    float fog_color_mode[4];
    float fog_params[4];
    float fog_height[4];
    float light_vp1[16];
    float csm_params[4];
    float extra_meta[4];
    float extra_lights[48][4];
} FletchLinuxExt3DUniforms;

_Static_assert(sizeof(FletchLinuxExt3DUniforms) == 944, "FletchLinuxExt3DUniforms must be 944 bytes");

typedef struct FletchLinuxShader3DScene {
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
} FletchLinuxShader3DScene;

_Static_assert(sizeof(FletchLinuxShader3DScene) == 480, "FletchLinuxShader3DScene must be 480 bytes");

typedef struct FletchLinuxSkyboxUniforms {
    float inv_vp[16];
    float cam_pos[4];
} FletchLinuxSkyboxUniforms;

_Static_assert(sizeof(FletchLinuxSkyboxUniforms) == 80, "FletchLinuxSkyboxUniforms must be 80 bytes");

typedef struct FletchLinuxInstance3D {
    float model[16];
    float tint[4];
} FletchLinuxInstance3D;

_Static_assert(sizeof(FletchLinuxInstance3D) == 80, "FletchLinuxInstance3D must be 80 bytes");

typedef struct FletchLinuxEvent {
    uint32_t kind;
    uint32_t code;
    float a;
    float b;
} FletchLinuxEvent;

_Static_assert(sizeof(FletchLinuxEvent) == 16, "FletchLinuxEvent must be 16 bytes");

uint64_t fletch_linux_offscreen_create(uint32_t w, uint32_t h);
uint64_t fletch_linux_window_create(const char *title, uint32_t w, uint32_t h);
void fletch_linux_window_destroy(uint64_t handle);
uint32_t fletch_linux_width(uint64_t handle);
uint32_t fletch_linux_height(uint64_t handle);
uint64_t fletch_linux_now_ns(void);
typedef struct FletchLinuxGamepad {
    uint32_t connected;
    uint8_t buttons[16];
    float axes[6];
    uint8_t name[64];
} FletchLinuxGamepad;

_Static_assert(sizeof(FletchLinuxGamepad) == 108, "FletchLinuxGamepad must be 108 bytes");

uint32_t fletch_linux_poll_events(uint64_t handle, FletchLinuxEvent *out_events, size_t cap);
uint32_t fletch_linux_poll_gamepads(uint64_t handle, FletchLinuxGamepad *out_pads, size_t cap);
int32_t fletch_linux_set_gamepad_vibration(uint64_t handle, uint32_t pad, float left_motor, float right_motor, float duration_sec);
int32_t fletch_linux_vk_is_active(uint64_t handle);
uint64_t fletch_linux_tex_create(uint64_t handle, uint32_t w, uint32_t h, const uint8_t *rgba, size_t len);
uint64_t fletch_linux_tex_create_srgb(uint64_t handle, uint32_t w, uint32_t h, const uint8_t *rgba, size_t len);
int32_t fletch_linux_supports_compressed_texture(uint64_t handle, uint32_t fmt);
uint64_t fletch_linux_tex_create_compressed(uint64_t handle, uint32_t w, uint32_t h, uint32_t fmt, uint32_t mip_count, const uint8_t *mip_bytes, size_t total_len, const uint64_t *mip_offsets, size_t offsets_len, const uint64_t *mip_sizes, size_t sizes_len);
int32_t fletch_linux_tex_update(uint64_t handle, uint32_t slot, uint32_t gen, const uint8_t *rgba, size_t len);
int32_t fletch_linux_tex_update_rec(uint64_t handle, uint32_t slot, uint32_t gen, uint32_t x, uint32_t y, uint32_t w, uint32_t h, const uint8_t *rgba, size_t len);
void fletch_linux_tex_set_filter(uint64_t handle, uint32_t slot, uint32_t gen, uint32_t filter);
void fletch_linux_tex_set_wrap(uint64_t handle, uint32_t slot, uint32_t gen, uint32_t wrap);
void fletch_linux_tex_set_anisotropy(uint64_t handle, uint32_t slot, uint32_t gen, uint32_t aniso);
int32_t fletch_linux_tex_gen_mipmaps(uint64_t handle, uint32_t slot, uint32_t gen);
int32_t fletch_linux_tex_destroy(uint64_t handle, uint32_t slot, uint32_t gen);
int32_t fletch_linux_tex_valid(uint64_t handle, uint32_t slot, uint32_t gen);
uint64_t fletch_linux_rt_create(uint64_t handle, uint32_t w, uint32_t h);
uint64_t fletch_linux_rt_create_msaa(uint64_t handle, uint32_t w, uint32_t h, uint32_t samples);
uint64_t fletch_linux_rt_create_ex(uint64_t handle, uint32_t w, uint32_t h, uint32_t samples, int32_t hdr);
uint64_t fletch_linux_rt_tex_packed(uint64_t handle, uint32_t rt_slot, uint32_t rt_gen);
uint64_t fletch_linux_rt_depth_tex_packed(uint64_t handle, uint32_t rt_slot, uint32_t rt_gen);
int32_t fletch_linux_rt_copy_depth(uint64_t handle, uint32_t src_slot, uint32_t src_gen, uint32_t dst_slot, uint32_t dst_gen);
int32_t fletch_linux_rt_destroy(uint64_t handle, uint32_t rt_slot, uint32_t rt_gen);
int32_t fletch_linux_rt_valid(uint64_t handle, uint32_t rt_slot, uint32_t rt_gen);
int32_t fletch_linux_rt_begin(uint64_t handle, uint32_t rt_slot, uint32_t rt_gen);
int32_t fletch_linux_rt_end(uint64_t handle);
void fletch_linux_rt_pop_discard(uint64_t handle);
void fletch_linux_set_blend_mode(uint64_t handle, uint32_t mode);
void fletch_linux_set_render_state_3d(uint64_t handle, uint32_t depth_test, uint32_t depth_write, uint32_t cull_mode);
void fletch_linux_set_scissor(uint64_t handle, int32_t enabled, int32_t x, int32_t y, int32_t w, int32_t h);
int32_t fletch_linux_clear_active(uint64_t handle, uint8_t r, uint8_t g, uint8_t b, uint8_t a);
int32_t fletch_linux_offscreen_readback(uint64_t handle, uint8_t *out_rgba, size_t out_len);
int32_t fletch_linux_has_swapchain(uint64_t handle);
uint64_t fletch_linux_shader_create(uint64_t handle, const uint8_t *glsl_src, size_t glsl_len);
int32_t fletch_linux_shader_destroy(uint64_t handle, uint32_t slot, uint32_t gen);
int32_t fletch_linux_shader_draw(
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
int32_t fletch_linux_shader_draw_tex(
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
int32_t fletch_linux_shader_draw_tex_depth(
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
int32_t fletch_linux_begin_frame(uint64_t handle, uint8_t r, uint8_t g, uint8_t b, uint8_t a);
int32_t fletch_linux_submit_batch(
    uint64_t handle,
    const FletchLinuxVertex2D *verts,
    size_t vert_count,
    const uint32_t *indices,
    size_t index_count,
    const FletchLinuxDrawCmd *cmds,
    size_t cmd_count
);
int32_t fletch_linux_submit_batch_3d(
    uint64_t handle,
    const FletchLinuxVertex3D *verts,
    size_t vert_count,
    const uint32_t *indices,
    size_t index_count,
    const FletchLinuxDrawCmd *cmds,
    size_t cmd_count,
    const FletchLinuxUniforms3D *uniforms
);
int32_t fletch_linux_shadow_begin(
    uint64_t handle,
    uint32_t map_size,
    const FletchLinuxEnvShadowUniforms *env
);
int32_t fletch_linux_shadow_end(uint64_t handle);
void fletch_linux_shadow_clear(uint64_t handle);
void fletch_linux_set_env_3d(uint64_t handle, const FletchLinuxEnvShadowUniforms *env);
void fletch_linux_set_ext_3d(uint64_t handle, const FletchLinuxExt3DUniforms *ext);
int32_t fletch_linux_begin_shadow_cascade_3d(
    uint64_t handle,
    uint32_t cascade,
    uint32_t map_size,
    const FletchLinuxEnvShadowUniforms *env
);
uint64_t fletch_linux_shader3d_create(
    uint64_t handle,
    const uint8_t *vs_src,
    size_t vs_len,
    const uint8_t *vsi_src,
    size_t vsi_len,
    const uint8_t *fs_src,
    size_t fs_len
);
int32_t fletch_linux_shader3d_destroy(uint64_t handle, uint32_t slot, uint32_t gen);
int32_t fletch_linux_set_custom_shader_3d(
    uint64_t handle,
    uint32_t slot,
    uint32_t gen,
    uint32_t aux_tex_slot,
    uint32_t aux_tex_gen,
    const FletchLinuxShader3DScene *scene,
    const uint8_t *params_ptr,
    size_t params_len
);
void fletch_linux_set_custom_shader_3d_slot(
    uint64_t handle,
    uint32_t slot_idx,
    uint32_t tex_slot,
    uint32_t tex_gen
);
void fletch_linux_clear_custom_shader_3d(uint64_t handle);
void fletch_linux_set_material_maps(
    uint64_t handle,
    uint32_t normal_slot,
    uint32_t normal_gen,
    uint32_t mr_slot,
    uint32_t mr_gen,
    uint32_t em_slot,
    uint32_t em_gen
);
int32_t fletch_linux_draw_skybox_3d(
    uint64_t handle,
    const FletchLinuxSkyboxUniforms *sky_u,
    const FletchLinuxEnvShadowUniforms *env
);
int32_t fletch_linux_submit_batch_3d_inst(
    uint64_t handle,
    const FletchLinuxVertex3D *verts,
    size_t vert_count,
    const uint32_t *indices,
    size_t index_count,
    const FletchLinuxDrawCmd *cmds,
    size_t cmd_count,
    const FletchLinuxInstance3D *instances,
    size_t instance_count,
    const FletchLinuxUniforms3D *uniforms
);
uint64_t fletch_linux_mesh_create(
    uint64_t handle,
    const FletchLinuxVertex3D *verts,
    size_t vert_count,
    const uint32_t *indices,
    size_t index_count
);
int32_t fletch_linux_mesh_update(
    uint64_t handle,
    uint32_t slot,
    uint32_t gen,
    const FletchLinuxVertex3D *verts,
    size_t vert_count,
    const uint32_t *indices,
    size_t index_count
);
int32_t fletch_linux_mesh_destroy(uint64_t handle, uint32_t slot, uint32_t gen);
int32_t fletch_linux_mesh_valid(uint64_t handle, uint32_t slot, uint32_t gen);
int32_t fletch_linux_submit_mesh_3d(
    uint64_t handle,
    uint32_t mesh_slot,
    uint32_t mesh_gen,
    uint32_t tex_slot,
    uint32_t tex_gen,
    const FletchLinuxInstance3D *instances,
    size_t instance_count,
    const FletchLinuxUniforms3D *uniforms
);
int32_t fletch_linux_end_frame(uint64_t handle);

uint64_t fletch_linux_audio_create(uint32_t sample_rate, int32_t headless_null);
void fletch_linux_audio_destroy(uint64_t handle);
uint32_t fletch_linux_audio_push(uint64_t handle, const float *pcm, size_t sample_count);
uint32_t fletch_linux_audio_pull_test(uint64_t handle, float *out_pcm, size_t sample_count);
uint32_t fletch_linux_audio_queued_frames(uint64_t handle);
int32_t fletch_linux_audio_is_live(uint64_t handle);
int32_t fletch_linux_has_wayland(void);
int32_t fletch_linux_has_x11(void);
int32_t fletch_linux_has_vulkan(void);
int32_t fletch_linux_has_pulse(void);
int32_t fletch_linux_has_alsa(void);
uint32_t fletch_linux_window_backend(uint64_t handle);
uint32_t fletch_linux_vulkan_devices(uint64_t handle);

int32_t fletch_linux_clipboard_get(uint8_t *out_utf8, size_t cap);
int32_t fletch_linux_clipboard_set(const uint8_t *utf8, size_t len);
int32_t fletch_linux_file_dialog(
    int32_t is_save,
    const char *title,
    const char *default_dir,
    const char *default_name,
    const char *filter_spec,
    uint8_t *out_utf8,
    size_t cap
);
int32_t fletch_linux_file_dialog_begin(
    int32_t is_save,
    const char *title,
    const char *default_dir,
    const char *default_name,
    const char *filter_spec
);
int32_t fletch_linux_file_dialog_poll(uint8_t *out_utf8, size_t cap, int32_t *out_status, size_t out_status_len);
int32_t fletch_linux_format_dialog_filter(int32_t kind, const char *filter_spec, uint8_t *out_utf8, size_t cap);
int32_t fletch_linux_decode_uri_list(const uint8_t *in_bytes, size_t in_len, uint8_t *out_utf8, size_t cap);
void fletch_linux_set_mouse_cursor(uint64_t handle, uint32_t cursor_id);
void fletch_linux_set_cursor_hidden(uint64_t handle, int32_t hidden);
void fletch_linux_set_cursor_locked(uint64_t handle, int32_t locked);
void fletch_linux_set_title(uint64_t handle, const char *title);
void fletch_linux_set_size(uint64_t handle, uint32_t w, uint32_t h);
void fletch_linux_toggle_fullscreen(uint64_t handle);
float fletch_linux_backing_scale(uint64_t handle);
int32_t fletch_linux_shell_open_url(const char *url);
int32_t fletch_linux_app_data_dir(const char *app_name, uint8_t *out_utf8, size_t cap);
int32_t fletch_linux_poll_dropped_file(uint64_t handle, uint8_t *out_utf8, size_t cap);
int32_t fletch_linux_get_ime_preedit(uint64_t handle, uint8_t *out_utf8, size_t cap, uint32_t *cursor_out, size_t cursor_out_len);

#ifdef __cplusplus
}
#endif

#endif // FLETCH_LINUX_H

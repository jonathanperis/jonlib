#ifndef FLETCH_MAC_H
#define FLETCH_MAC_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct FletchVertex2D {
    float px;
    float py;
    float u;
    float v;
    uint8_t r;
    uint8_t g;
    uint8_t b;
    uint8_t a;
} FletchVertex2D;

_Static_assert(sizeof(FletchVertex2D) == 20, "FletchVertex2D must match fletch.Vertex2D (20 bytes)");
_Static_assert(_Alignof(FletchVertex2D) == 4, "FletchVertex2D alignment must be 4");
_Static_assert(offsetof(FletchVertex2D, px) == 0, "px offset");
_Static_assert(offsetof(FletchVertex2D, py) == 4, "py offset");
_Static_assert(offsetof(FletchVertex2D, u) == 8, "u offset");
_Static_assert(offsetof(FletchVertex2D, v) == 12, "v offset");
_Static_assert(offsetof(FletchVertex2D, r) == 16, "r offset");
_Static_assert(offsetof(FletchVertex2D, g) == 17, "g offset");
_Static_assert(offsetof(FletchVertex2D, b) == 18, "b offset");
_Static_assert(offsetof(FletchVertex2D, a) == 19, "a offset");

typedef struct FletchDrawCmd {
    uint32_t first_index;
    uint32_t index_count;
    uint32_t tex_slot;
    uint32_t tex_gen;
} FletchDrawCmd;

_Static_assert(sizeof(FletchDrawCmd) == 16, "FletchDrawCmd must be 16 bytes");
_Static_assert(_Alignof(FletchDrawCmd) == 4, "FletchDrawCmd alignment must be 4");

typedef struct FletchUniforms {
    float viewport_w;
    float viewport_h;
    float pad0;
    float pad1;
} FletchUniforms;

_Static_assert(sizeof(FletchUniforms) == 16, "FletchUniforms must be 16 bytes");

typedef struct FletchVertex3D {
    float px;
    float py;
    float pz;
    float nx;
    float ny;
    float nz;
    float u;
    float v;
    uint8_t r;
    uint8_t g;
    uint8_t b;
    uint8_t a;
} FletchVertex3D;

_Static_assert(sizeof(FletchVertex3D) == 36, "FletchVertex3D must match fletch.Vertex3D (36 bytes)");
_Static_assert(_Alignof(FletchVertex3D) == 4, "FletchVertex3D alignment must be 4");

typedef struct FletchUniforms3D {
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
} FletchUniforms3D;

_Static_assert(sizeof(FletchUniforms3D) == 400, "FletchUniforms3D must be 400 bytes");

typedef struct FletchEnvShadowUniforms {
    float light_vp[16];
    float shadow_params[4];
    float sky_zenith[4];
    float sky_horizon[4];
    float sky_ground[4];
    float sun_dir_ibl[4];
} FletchEnvShadowUniforms;

_Static_assert(sizeof(FletchEnvShadowUniforms) == 144, "FletchEnvShadowUniforms must be 144 bytes");

typedef struct FletchExt3DUniforms {
    float pbr_ext[4];
    float sss_color_wrap[4];
    float fog_color_mode[4];
    float fog_params[4];
    float fog_height[4];
    float light_vp1[16];
    float csm_params[4];
    float extra_meta[4];
    float extra_lights[48][4];
} FletchExt3DUniforms;

_Static_assert(sizeof(FletchExt3DUniforms) == 944, "FletchExt3DUniforms must be 944 bytes");

typedef struct FletchShader3DScene {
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
} FletchShader3DScene;

_Static_assert(sizeof(FletchShader3DScene) == 480, "FletchShader3DScene must be 480 bytes");

typedef struct FletchInstance3D {
    float model[16];
    float tint[4];
} FletchInstance3D;

_Static_assert(sizeof(FletchInstance3D) == 80, "FletchInstance3D must be 80 bytes");

typedef struct FletchMacEvent {
    uint32_t kind;
    uint32_t code;
    float a;
    float b;
} FletchMacEvent;

_Static_assert(sizeof(FletchMacEvent) == 16, "FletchMacEvent must be 16 bytes");

enum {
    FLETCH_EV_KEY_DOWN = 1,
    FLETCH_EV_KEY_UP = 2,
    FLETCH_EV_MOUSE_DOWN = 3,
    FLETCH_EV_MOUSE_UP = 4,
    FLETCH_EV_MOUSE_MOVE = 5,
    FLETCH_EV_MOUSE_WHEEL = 6,
    FLETCH_EV_RESIZE = 7,
    FLETCH_EV_CLOSE = 8,
    FLETCH_EV_KEY_REPEAT = 9,
    FLETCH_EV_CHAR = 10,
};

uint64_t fletch_mac_offscreen_create(uint32_t w, uint32_t h);
uint64_t fletch_mac_window_create(const char *title, uint32_t w, uint32_t h);
void fletch_mac_destroy(uint64_t handle);

uint32_t fletch_mac_width(uint64_t handle);
uint32_t fletch_mac_height(uint64_t handle);
float fletch_mac_scale(uint64_t handle);
uint64_t fletch_mac_now_ns(void);
void fletch_mac_set_cursor_hidden(uint64_t handle, int32_t hidden);
void fletch_mac_set_cursor_locked(uint64_t handle, int32_t locked);
void fletch_mac_set_mouse_cursor(uint64_t handle, uint32_t cursor_id);
void fletch_mac_toggle_fullscreen(uint64_t handle);
void fletch_mac_set_title(uint64_t handle, const char *title);
void fletch_mac_set_size(uint64_t handle, uint32_t w, uint32_t h);

typedef struct FletchMacGamepad {
    uint32_t connected;
    uint8_t buttons[16];
    float axes[6];
    uint8_t name[64];
} FletchMacGamepad;

_Static_assert(sizeof(FletchMacGamepad) == 108, "FletchMacGamepad must be 108 bytes");

uint32_t fletch_mac_poll_events(uint64_t handle, FletchMacEvent *out_events, size_t cap);
uint32_t fletch_mac_poll_gamepads(FletchMacGamepad *out_pads, size_t cap);
int32_t fletch_mac_set_gamepad_vibration(uint64_t handle, uint32_t pad, float left_motor, float right_motor, float duration_sec);

uint64_t fletch_mac_tex_create(
    uint64_t handle,
    uint32_t w,
    uint32_t h,
    const uint8_t *rgba,
    size_t len
);
int32_t fletch_mac_supports_compressed_texture(uint64_t handle, uint32_t fmt);
uint64_t fletch_mac_tex_create_compressed(
    uint64_t handle,
    uint32_t w,
    uint32_t h,
    uint32_t fmt,
    uint32_t mip_count,
    const uint8_t *mip_bytes,
    size_t total_len,
    const uint64_t *mip_offsets,
    size_t offsets_len,
    const uint64_t *mip_sizes,
    size_t sizes_len
);
int32_t fletch_mac_tex_update(
    uint64_t handle,
    uint32_t slot,
    uint32_t gen,
    const uint8_t *rgba,
    size_t len
);
int32_t fletch_mac_tex_update_rec(
    uint64_t handle,
    uint32_t slot,
    uint32_t gen,
    uint32_t x,
    uint32_t y,
    uint32_t w,
    uint32_t h,
    const uint8_t *rgba,
    size_t len
);
void fletch_mac_tex_set_filter(uint64_t handle, uint32_t slot, uint32_t gen, uint32_t filter);
void fletch_mac_tex_set_wrap(uint64_t handle, uint32_t slot, uint32_t gen, uint32_t wrap);
int32_t fletch_mac_tex_gen_mipmaps(uint64_t handle, uint32_t slot, uint32_t gen);
int32_t fletch_mac_tex_destroy(uint64_t handle, uint32_t slot, uint32_t gen);
int32_t fletch_mac_tex_valid(uint64_t handle, uint32_t slot, uint32_t gen);

uint64_t fletch_mac_rt_create(uint64_t handle, uint32_t w, uint32_t h);
uint64_t fletch_mac_rt_create_msaa(uint64_t handle, uint32_t w, uint32_t h, uint32_t samples);
uint64_t fletch_mac_rt_create_ex(uint64_t handle, uint32_t w, uint32_t h, uint32_t samples, int32_t hdr);
uint64_t fletch_mac_rt_tex_packed(uint64_t handle, uint32_t rt_slot, uint32_t rt_gen);
uint64_t fletch_mac_rt_depth_tex_packed(uint64_t handle, uint32_t rt_slot, uint32_t rt_gen);
int32_t fletch_mac_rt_copy_depth(uint64_t handle, uint32_t src_slot, uint32_t src_gen, uint32_t dst_slot, uint32_t dst_gen);
int32_t fletch_mac_rt_destroy(uint64_t handle, uint32_t rt_slot, uint32_t rt_gen);
int32_t fletch_mac_rt_valid(uint64_t handle, uint32_t rt_slot, uint32_t rt_gen);
int32_t fletch_mac_rt_begin(uint64_t handle, uint32_t rt_slot, uint32_t rt_gen);
int32_t fletch_mac_rt_end(uint64_t handle);
void fletch_mac_rt_pop_discard(uint64_t handle);
void fletch_mac_abort_frame(uint64_t handle);

uint64_t fletch_mac_shader_create(uint64_t handle, const uint8_t *msl_src, size_t msl_len);
int32_t fletch_mac_shader_destroy(uint64_t handle, uint32_t slot, uint32_t gen);
int32_t fletch_mac_shader_draw(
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
    float dst_h,
    float time_sec,
    float seed
);
int32_t fletch_mac_shader_draw_tex(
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
    float dst_h,
    float time_sec,
    float seed
);
int32_t fletch_mac_shader_draw_tex_depth(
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
    float dst_h,
    float time_sec,
    float seed
);

void fletch_mac_set_blend_mode(uint64_t handle, uint32_t mode);
void fletch_mac_set_scissor(uint64_t handle, int32_t enabled, int32_t x, int32_t y, int32_t w, int32_t h);
int32_t fletch_mac_clear_active(uint64_t handle, uint8_t r, uint8_t g, uint8_t b, uint8_t a);

int32_t fletch_mac_begin_frame(uint64_t handle, uint8_t r, uint8_t g, uint8_t b, uint8_t a);
void fletch_mac_set_camera_2d(
    uint64_t handle,
    float target_x,
    float target_y,
    float offset_x,
    float offset_y,
    float zoom,
    float rot_sin,
    float rot_cos
);
void fletch_mac_clear_camera_2d(uint64_t handle);
void fletch_mac_clear_2d(uint64_t handle);
int32_t fletch_mac_push_triangle_2d(
    uint64_t handle,
    const FletchVertex2D *v0,
    const FletchVertex2D *v1,
    const FletchVertex2D *v2,
    uint32_t tex_slot,
    uint32_t tex_gen
);
int32_t fletch_mac_push_quad_2d(
    uint64_t handle,
    const FletchVertex2D *v0,
    const FletchVertex2D *v1,
    const FletchVertex2D *v2,
    const FletchVertex2D *v3,
    uint32_t tex_slot,
    uint32_t tex_gen
);
int32_t fletch_mac_push_mesh_2d(
    uint64_t handle,
    const FletchVertex2D *verts,
    size_t vert_count,
    const uint32_t *indices,
    size_t index_count,
    uint32_t tex_slot,
    uint32_t tex_gen
);
int32_t fletch_mac_flush_2d(uint64_t handle);
int32_t fletch_mac_submit_batch(
    uint64_t handle,
    const FletchVertex2D *verts,
    size_t vert_count,
    const uint32_t *indices,
    size_t index_count,
    const FletchDrawCmd *cmds,
    size_t cmd_count
);
int32_t fletch_mac_submit_batch_3d(
    uint64_t handle,
    const FletchVertex3D *verts,
    size_t vert_count,
    const uint32_t *indices,
    size_t index_count,
    const FletchDrawCmd *cmds,
    size_t cmd_count,
    const FletchUniforms3D *uniforms
);
int32_t fletch_mac_shadow_begin(
    uint64_t handle,
    uint32_t map_size,
    const FletchEnvShadowUniforms *env
);
int32_t fletch_mac_shadow_end(uint64_t handle);
void fletch_mac_shadow_clear(uint64_t handle);
void fletch_mac_set_env_3d(uint64_t handle, const FletchEnvShadowUniforms *env);
void fletch_mac_set_ext_3d(uint64_t handle, const FletchExt3DUniforms *ext);
int32_t fletch_mac_begin_shadow_cascade_3d(
    uint64_t handle,
    uint32_t cascade,
    uint32_t map_size,
    const FletchEnvShadowUniforms *env
);
uint64_t fletch_mac_shader3d_create(uint64_t handle, const uint8_t *msl_src, size_t msl_len);
int32_t fletch_mac_shader3d_destroy(uint64_t handle, uint32_t slot, uint32_t gen);
int32_t fletch_mac_set_custom_shader_3d(
    uint64_t handle,
    uint32_t slot,
    uint32_t gen,
    uint32_t aux_tex_slot,
    uint32_t aux_tex_gen,
    const FletchShader3DScene *scene,
    const uint8_t *params_ptr,
    size_t params_len
);
void fletch_mac_set_custom_shader_3d_slot(
    uint64_t handle,
    uint32_t slot_idx,
    uint32_t tex_slot,
    uint32_t tex_gen
);
void fletch_mac_clear_custom_shader_3d(uint64_t handle);
int32_t fletch_mac_tex_is_valid(uint64_t handle, uint32_t slot, uint32_t gen);
void fletch_mac_set_material_maps(
    uint64_t handle,
    uint32_t normal_slot,
    uint32_t normal_gen,
    uint32_t mr_slot,
    uint32_t mr_gen,
    uint32_t em_slot,
    uint32_t em_gen
);
typedef struct FletchSkyboxUniforms {
    float inv_vp[16];
    float cam_pos[4];
} FletchSkyboxUniforms;

_Static_assert(sizeof(FletchSkyboxUniforms) == 80, "FletchSkyboxUniforms must be 80 bytes");

int32_t fletch_mac_draw_skybox_3d(
    uint64_t handle,
    const FletchSkyboxUniforms *sky_u,
    const FletchEnvShadowUniforms *env
);
int32_t fletch_mac_submit_batch_3d_inst(
    uint64_t handle,
    const FletchVertex3D *verts,
    size_t vert_count,
    const uint32_t *indices,
    size_t index_count,
    const FletchDrawCmd *cmds,
    size_t cmd_count,
    const FletchInstance3D *instances,
    size_t instance_count,
    const FletchUniforms3D *uniforms
);
uint64_t fletch_mac_mesh_create(
    uint64_t handle,
    const FletchVertex3D *verts,
    size_t vert_count,
    const uint32_t *indices,
    size_t index_count
);
int32_t fletch_mac_mesh_destroy(uint64_t handle, uint32_t slot, uint32_t gen);
int32_t fletch_mac_mesh_valid(uint64_t handle, uint32_t slot, uint32_t gen);
int32_t fletch_mac_submit_mesh_3d(
    uint64_t handle,
    uint32_t mesh_slot,
    uint32_t mesh_gen,
    uint32_t tex_slot,
    uint32_t tex_gen,
    const FletchInstance3D *instances,
    size_t instance_count,
    const FletchUniforms3D *uniforms
);
int32_t fletch_mac_end_frame(uint64_t handle);
int32_t fletch_mac_offscreen_readback(uint64_t handle, uint8_t *out_rgba, size_t out_len);
int32_t fletch_mac_window_readback(uint64_t handle, uint8_t *out_rgba, size_t out_len);

uint64_t fletch_mac_audio_create(uint32_t sample_rate, int32_t headless_null);
void fletch_mac_audio_destroy(uint64_t handle);
int32_t fletch_mac_audio_is_live(uint64_t handle);
uint32_t fletch_mac_audio_push(uint64_t handle, const float *pcm, size_t sample_count);
uint32_t fletch_mac_audio_pull_test(uint64_t handle, float *out_pcm, size_t sample_count);
uint32_t fletch_mac_audio_queued_frames(uint64_t handle);

int32_t fletch_mac_clipboard_get(uint8_t *out_utf8, size_t cap);
int32_t fletch_mac_clipboard_set(const uint8_t *utf8, size_t len);
int32_t fletch_mac_file_dialog(
    int32_t is_save,
    const char *title,
    const char *default_dir,
    const char *default_name,
    const char *filter_spec,
    uint8_t *out_utf8,
    size_t cap
);
int32_t fletch_mac_file_dialog_begin(
    int32_t is_save,
    const char *title,
    const char *default_dir,
    const char *default_name,
    const char *filter_spec
);
int32_t fletch_mac_file_dialog_poll(uint8_t *out_utf8, size_t cap, int32_t *out_status, size_t out_status_len);
int32_t fletch_mac_shell_open_url(const char *url);
int32_t fletch_mac_app_data_dir(const char *app_name, uint8_t *out_utf8, size_t cap);
int32_t fletch_mac_poll_dropped_file(uint64_t handle, uint8_t *out_utf8, size_t cap);
int32_t fletch_mac_get_ime_preedit(uint64_t handle, uint8_t *out_utf8, size_t cap, uint32_t *cursor_out, size_t cursor_out_len);
uint64_t fletch_mac_tex_create_srgb(
    uint64_t handle,
    uint32_t w,
    uint32_t h,
    const uint8_t *rgba,
    size_t len
);
void fletch_mac_tex_set_anisotropy(uint64_t handle, uint32_t slot, uint32_t gen, uint32_t max_anisotropy);
void fletch_mac_set_render_state_3d(uint64_t handle, uint32_t depth_test, uint32_t depth_write, uint32_t cull_mode);
int32_t fletch_mac_mesh_update(
    uint64_t handle,
    uint32_t slot,
    uint32_t gen,
    const FletchVertex3D *verts,
    size_t vert_count,
    const uint32_t *indices,
    size_t index_count
);

#ifdef __cplusplus
}
#endif

#endif // FLETCH_MAC_H

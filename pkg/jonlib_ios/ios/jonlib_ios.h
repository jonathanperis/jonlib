#ifndef JONLIB_IOS_H
#define JONLIB_IOS_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct JonlibVertex2D {
    float px;
    float py;
    float u;
    float v;
    uint8_t r;
    uint8_t g;
    uint8_t b;
    uint8_t a;
} JonlibVertex2D;

_Static_assert(sizeof(JonlibVertex2D) == 20, "JonlibVertex2D must match jonlib.Vertex2D (20 bytes)");
_Static_assert(_Alignof(JonlibVertex2D) == 4, "JonlibVertex2D alignment must be 4");
_Static_assert(offsetof(JonlibVertex2D, px) == 0, "px offset");
_Static_assert(offsetof(JonlibVertex2D, py) == 4, "py offset");
_Static_assert(offsetof(JonlibVertex2D, u) == 8, "u offset");
_Static_assert(offsetof(JonlibVertex2D, v) == 12, "v offset");
_Static_assert(offsetof(JonlibVertex2D, r) == 16, "r offset");
_Static_assert(offsetof(JonlibVertex2D, g) == 17, "g offset");
_Static_assert(offsetof(JonlibVertex2D, b) == 18, "b offset");
_Static_assert(offsetof(JonlibVertex2D, a) == 19, "a offset");

typedef struct JonlibDrawCmd {
    uint32_t first_index;
    uint32_t index_count;
    uint32_t tex_slot;
    uint32_t tex_gen;
} JonlibDrawCmd;

_Static_assert(sizeof(JonlibDrawCmd) == 16, "JonlibDrawCmd must be 16 bytes");
_Static_assert(_Alignof(JonlibDrawCmd) == 4, "JonlibDrawCmd alignment must be 4");

typedef struct JonlibUniforms {
    float viewport_w;
    float viewport_h;
    float pad0;
    float pad1;
} JonlibUniforms;

_Static_assert(sizeof(JonlibUniforms) == 16, "JonlibUniforms must be 16 bytes");

typedef struct JonlibVertex3D {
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
} JonlibVertex3D;

_Static_assert(sizeof(JonlibVertex3D) == 36, "JonlibVertex3D must match jonlib.Vertex3D (36 bytes)");
_Static_assert(_Alignof(JonlibVertex3D) == 4, "JonlibVertex3D alignment must be 4");

typedef struct JonlibUniforms3D {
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
} JonlibUniforms3D;

_Static_assert(sizeof(JonlibUniforms3D) == 400, "JonlibUniforms3D must be 400 bytes");

typedef struct JonlibEnvShadowUniforms {
    float light_vp[16];
    float shadow_params[4];
    float sky_zenith[4];
    float sky_horizon[4];
    float sky_ground[4];
    float sun_dir_ibl[4];
} JonlibEnvShadowUniforms;

_Static_assert(sizeof(JonlibEnvShadowUniforms) == 144, "JonlibEnvShadowUniforms must be 144 bytes");

typedef struct JonlibInstance3D {
    float model[16];
    float tint[4];
} JonlibInstance3D;

_Static_assert(sizeof(JonlibInstance3D) == 80, "JonlibInstance3D must be 80 bytes");

typedef struct JonlibIosEvent {
    uint32_t kind;
    uint32_t code;
    float a;
    float b;
} JonlibIosEvent;

_Static_assert(sizeof(JonlibIosEvent) == 16, "JonlibIosEvent must be 16 bytes");

enum {
    JONLIB_IOS_EV_KEY_DOWN = 1,
    JONLIB_IOS_EV_KEY_UP = 2,
    JONLIB_IOS_EV_MOUSE_DOWN = 3,
    JONLIB_IOS_EV_MOUSE_UP = 4,
    JONLIB_IOS_EV_MOUSE_MOVE = 5,
    JONLIB_IOS_EV_MOUSE_WHEEL = 6,
    JONLIB_IOS_EV_RESIZE = 7,
    JONLIB_IOS_EV_CLOSE = 8,
    JONLIB_IOS_EV_KEY_REPEAT = 9,
    JONLIB_IOS_EV_CHAR = 10,
    JONLIB_IOS_EV_TOUCH_DOWN = 11,
    JONLIB_IOS_EV_TOUCH_UP = 12,
    JONLIB_IOS_EV_TOUCH_MOVE = 13,
    JONLIB_IOS_EV_TOUCH_CANCEL = 14,
};

uint64_t jonlib_ios_offscreen_create(uint32_t w, uint32_t h);
uint64_t jonlib_ios_app_create(uint32_t w, uint32_t h);
uint64_t jonlib_ios_window_create(const char *title, uint32_t w, uint32_t h);
void jonlib_ios_destroy(uint64_t handle);

uint32_t jonlib_ios_width(uint64_t handle);
uint32_t jonlib_ios_height(uint64_t handle);
float jonlib_ios_scale(uint64_t handle);
uint64_t jonlib_ios_now_ns(void);
void jonlib_ios_set_cursor_hidden(uint64_t handle, int32_t hidden);
void jonlib_ios_set_cursor_locked(uint64_t handle, int32_t locked);
void jonlib_ios_toggle_fullscreen(uint64_t handle);
void jonlib_ios_set_title(uint64_t handle, const char *title);
void jonlib_ios_set_size(uint64_t handle, uint32_t w, uint32_t h);

typedef struct JonlibIosGamepad {
    uint32_t connected;
    uint8_t buttons[16];
    float axes[6];
    uint8_t name[64];
} JonlibIosGamepad;

_Static_assert(sizeof(JonlibIosGamepad) == 108, "JonlibIosGamepad must be 108 bytes");

uint32_t jonlib_ios_poll_events(uint64_t handle, JonlibIosEvent *out_events, size_t cap);
uint32_t jonlib_ios_poll_gamepads(JonlibIosGamepad *out_pads, size_t cap);

uint64_t jonlib_ios_tex_create(
    uint64_t handle,
    uint32_t w,
    uint32_t h,
    const uint8_t *rgba,
    size_t len
);
int32_t jonlib_ios_tex_update(
    uint64_t handle,
    uint32_t slot,
    uint32_t gen,
    const uint8_t *rgba,
    size_t len
);
int32_t jonlib_ios_tex_update_rec(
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
void jonlib_ios_tex_set_filter(uint64_t handle, uint32_t slot, uint32_t gen, uint32_t filter);
void jonlib_ios_tex_set_wrap(uint64_t handle, uint32_t slot, uint32_t gen, uint32_t wrap);
int32_t jonlib_ios_tex_gen_mipmaps(uint64_t handle, uint32_t slot, uint32_t gen);
int32_t jonlib_ios_tex_destroy(uint64_t handle, uint32_t slot, uint32_t gen);
int32_t jonlib_ios_tex_valid(uint64_t handle, uint32_t slot, uint32_t gen);

uint64_t jonlib_ios_rt_create(uint64_t handle, uint32_t w, uint32_t h);
uint64_t jonlib_ios_rt_create_msaa(uint64_t handle, uint32_t w, uint32_t h, uint32_t samples);
uint64_t jonlib_ios_rt_tex_packed(uint64_t handle, uint32_t rt_slot, uint32_t rt_gen);
int32_t jonlib_ios_rt_destroy(uint64_t handle, uint32_t rt_slot, uint32_t rt_gen);
int32_t jonlib_ios_rt_valid(uint64_t handle, uint32_t rt_slot, uint32_t rt_gen);
int32_t jonlib_ios_rt_begin(uint64_t handle, uint32_t rt_slot, uint32_t rt_gen);
int32_t jonlib_ios_rt_end(uint64_t handle);
void jonlib_ios_rt_pop_discard(uint64_t handle);
void jonlib_ios_abort_frame(uint64_t handle);

uint64_t jonlib_ios_shader_create(uint64_t handle, const uint8_t *msl_src, size_t msl_len);
int32_t jonlib_ios_shader_destroy(uint64_t handle, uint32_t slot, uint32_t gen);
int32_t jonlib_ios_shader_draw(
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
int32_t jonlib_ios_shader_draw_tex(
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

void jonlib_ios_set_blend_mode(uint64_t handle, uint32_t mode);
void jonlib_ios_set_scissor(uint64_t handle, int32_t enabled, int32_t x, int32_t y, int32_t w, int32_t h);
int32_t jonlib_ios_clear_active(uint64_t handle, uint8_t r, uint8_t g, uint8_t b, uint8_t a);

int32_t jonlib_ios_begin_frame(uint64_t handle, uint8_t r, uint8_t g, uint8_t b, uint8_t a);
void jonlib_ios_set_camera_2d(
    uint64_t handle,
    float target_x,
    float target_y,
    float offset_x,
    float offset_y,
    float zoom,
    float rot_sin,
    float rot_cos
);
void jonlib_ios_clear_camera_2d(uint64_t handle);
void jonlib_ios_clear_2d(uint64_t handle);
int32_t jonlib_ios_push_triangle_2d(
    uint64_t handle,
    const JonlibVertex2D *v0,
    const JonlibVertex2D *v1,
    const JonlibVertex2D *v2,
    uint32_t tex_slot,
    uint32_t tex_gen
);
int32_t jonlib_ios_push_quad_2d(
    uint64_t handle,
    const JonlibVertex2D *v0,
    const JonlibVertex2D *v1,
    const JonlibVertex2D *v2,
    const JonlibVertex2D *v3,
    uint32_t tex_slot,
    uint32_t tex_gen
);
int32_t jonlib_ios_push_mesh_2d(
    uint64_t handle,
    const JonlibVertex2D *verts,
    size_t vert_count,
    const uint32_t *indices,
    size_t index_count,
    uint32_t tex_slot,
    uint32_t tex_gen
);
int32_t jonlib_ios_flush_2d(uint64_t handle);
int32_t jonlib_ios_submit_batch(
    uint64_t handle,
    const JonlibVertex2D *verts,
    size_t vert_count,
    const uint32_t *indices,
    size_t index_count,
    const JonlibDrawCmd *cmds,
    size_t cmd_count
);
int32_t jonlib_ios_submit_batch_3d(
    uint64_t handle,
    const JonlibVertex3D *verts,
    size_t vert_count,
    const uint32_t *indices,
    size_t index_count,
    const JonlibDrawCmd *cmds,
    size_t cmd_count,
    const JonlibUniforms3D *uniforms
);
int32_t jonlib_ios_shadow_begin(
    uint64_t handle,
    uint32_t map_size,
    const JonlibEnvShadowUniforms *env
);
int32_t jonlib_ios_shadow_end(uint64_t handle);
void jonlib_ios_shadow_clear(uint64_t handle);
void jonlib_ios_set_env_3d(uint64_t handle, const JonlibEnvShadowUniforms *env);
int32_t jonlib_ios_tex_is_valid(uint64_t handle, uint32_t slot, uint32_t gen);
void jonlib_ios_set_material_maps(
    uint64_t handle,
    uint32_t normal_slot,
    uint32_t normal_gen,
    uint32_t mr_slot,
    uint32_t mr_gen,
    uint32_t em_slot,
    uint32_t em_gen
);
typedef struct JonlibSkyboxUniforms {
    float inv_vp[16];
    float cam_pos[4];
} JonlibSkyboxUniforms;

_Static_assert(sizeof(JonlibSkyboxUniforms) == 80, "JonlibSkyboxUniforms must be 80 bytes");

int32_t jonlib_ios_draw_skybox_3d(
    uint64_t handle,
    const JonlibSkyboxUniforms *sky_u,
    const JonlibEnvShadowUniforms *env
);
int32_t jonlib_ios_submit_batch_3d_inst(
    uint64_t handle,
    const JonlibVertex3D *verts,
    size_t vert_count,
    const uint32_t *indices,
    size_t index_count,
    const JonlibDrawCmd *cmds,
    size_t cmd_count,
    const JonlibInstance3D *instances,
    size_t instance_count,
    const JonlibUniforms3D *uniforms
);
int32_t jonlib_ios_end_frame(uint64_t handle);
int32_t jonlib_ios_offscreen_readback(uint64_t handle, uint8_t *out_rgba, size_t out_len);
int32_t jonlib_ios_window_readback(uint64_t handle, uint8_t *out_rgba, size_t out_len);

uint64_t jonlib_ios_audio_create(uint32_t sample_rate, int32_t headless_null);
void jonlib_ios_audio_destroy(uint64_t handle);
int32_t jonlib_ios_audio_is_live(uint64_t handle);
uint32_t jonlib_ios_audio_push(uint64_t handle, const float *pcm, size_t sample_count);
uint32_t jonlib_ios_audio_pull_test(uint64_t handle, float *out_pcm, size_t sample_count);
uint32_t jonlib_ios_audio_queued_frames(uint64_t handle);

#ifdef __cplusplus
}
#endif

#endif // JONLIB_IOS_H

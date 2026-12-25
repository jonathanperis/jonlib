#ifndef JONLIB_ANDROID_H
#define JONLIB_ANDROID_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct JonlibAndroidVertex2D {
    float px;
    float py;
    float u;
    float v;
    uint32_t rgba;
} JonlibAndroidVertex2D;

_Static_assert(sizeof(JonlibAndroidVertex2D) == 20, "JonlibAndroidVertex2D must be 20 bytes");

typedef struct JonlibAndroidVertex3D {
    float px;
    float py;
    float pz;
    float nx;
    float ny;
    float nz;
    float u;
    float v;
    uint32_t rgba;
} JonlibAndroidVertex3D;

_Static_assert(sizeof(JonlibAndroidVertex3D) == 36, "JonlibAndroidVertex3D must be 36 bytes");

typedef struct JonlibAndroidDrawCmd {
    uint32_t first_index;
    uint32_t index_count;
    uint32_t tex_slot;
    uint32_t tex_gen;
} JonlibAndroidDrawCmd;

_Static_assert(sizeof(JonlibAndroidDrawCmd) == 16, "JonlibAndroidDrawCmd must be 16 bytes");

typedef struct JonlibAndroidUniforms3D {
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
} JonlibAndroidUniforms3D;

_Static_assert(sizeof(JonlibAndroidUniforms3D) == 400, "JonlibAndroidUniforms3D must be 400 bytes");

typedef struct JonlibAndroidEnvShadowUniforms {
    float light_vp[16];
    float shadow_params[4];
    float sky_zenith[4];
    float sky_horizon[4];
    float sky_ground[4];
    float sun_dir_ibl[4];
} JonlibAndroidEnvShadowUniforms;

_Static_assert(sizeof(JonlibAndroidEnvShadowUniforms) == 144, "JonlibAndroidEnvShadowUniforms must be 144 bytes");

typedef struct JonlibAndroidSkyboxUniforms {
    float inv_vp[16];
    float cam_pos[4];
} JonlibAndroidSkyboxUniforms;

_Static_assert(sizeof(JonlibAndroidSkyboxUniforms) == 80, "JonlibAndroidSkyboxUniforms must be 80 bytes");

typedef struct JonlibAndroidInstance3D {
    float model[16];
    float tint[4];
} JonlibAndroidInstance3D;

_Static_assert(sizeof(JonlibAndroidInstance3D) == 80, "JonlibAndroidInstance3D must be 80 bytes");

typedef struct JonlibAndroidEvent {
    uint32_t kind;
    uint32_t code;
    float a;
    float b;
} JonlibAndroidEvent;

_Static_assert(sizeof(JonlibAndroidEvent) == 16, "JonlibAndroidEvent must be 16 bytes");

uint64_t jonlib_android_offscreen_create(uint32_t w, uint32_t h);
uint64_t jonlib_android_app_create(uint32_t w, uint32_t h);
void jonlib_android_app_destroy(uint64_t handle);
uint64_t jonlib_android_window_create(const char *title, uint32_t w, uint32_t h);
void jonlib_android_window_destroy(uint64_t handle);
uint32_t jonlib_android_width(uint64_t handle);
uint32_t jonlib_android_height(uint64_t handle);
uint64_t jonlib_android_now_ns(void);
typedef struct JonlibAndroidGamepad {
    uint32_t connected;
    uint8_t buttons[16];
    float axes[6];
    uint8_t name[64];
} JonlibAndroidGamepad;

_Static_assert(sizeof(JonlibAndroidGamepad) == 108, "JonlibAndroidGamepad must be 108 bytes");

uint32_t jonlib_android_poll_events(uint64_t handle, JonlibAndroidEvent *out_events, size_t cap);
uint32_t jonlib_android_poll_gamepads(uint64_t handle, JonlibAndroidGamepad *out_pads, size_t cap);
int32_t jonlib_android_vk_is_active(uint64_t handle);
uint64_t jonlib_android_tex_create(uint64_t handle, uint32_t w, uint32_t h, const uint8_t *rgba, size_t len);
int32_t jonlib_android_tex_update(uint64_t handle, uint32_t slot, uint32_t gen, const uint8_t *rgba, size_t len);
int32_t jonlib_android_tex_update_rec(uint64_t handle, uint32_t slot, uint32_t gen, uint32_t x, uint32_t y, uint32_t w, uint32_t h, const uint8_t *rgba, size_t len);
void jonlib_android_tex_set_filter(uint64_t handle, uint32_t slot, uint32_t gen, uint32_t filter);
void jonlib_android_tex_set_wrap(uint64_t handle, uint32_t slot, uint32_t gen, uint32_t wrap);
int32_t jonlib_android_tex_gen_mipmaps(uint64_t handle, uint32_t slot, uint32_t gen);
int32_t jonlib_android_tex_destroy(uint64_t handle, uint32_t slot, uint32_t gen);
int32_t jonlib_android_tex_valid(uint64_t handle, uint32_t slot, uint32_t gen);
uint64_t jonlib_android_rt_create(uint64_t handle, uint32_t w, uint32_t h);
uint64_t jonlib_android_rt_create_msaa(uint64_t handle, uint32_t w, uint32_t h, uint32_t samples);
uint64_t jonlib_android_rt_tex_packed(uint64_t handle, uint32_t rt_slot, uint32_t rt_gen);
int32_t jonlib_android_rt_destroy(uint64_t handle, uint32_t rt_slot, uint32_t rt_gen);
int32_t jonlib_android_rt_valid(uint64_t handle, uint32_t rt_slot, uint32_t rt_gen);
int32_t jonlib_android_rt_begin(uint64_t handle, uint32_t rt_slot, uint32_t rt_gen);
int32_t jonlib_android_rt_end(uint64_t handle);
void jonlib_android_rt_pop_discard(uint64_t handle);
void jonlib_android_set_blend_mode(uint64_t handle, uint32_t mode);
void jonlib_android_set_scissor(uint64_t handle, int32_t enabled, int32_t x, int32_t y, int32_t w, int32_t h);
int32_t jonlib_android_clear_active(uint64_t handle, uint8_t r, uint8_t g, uint8_t b, uint8_t a);
int32_t jonlib_android_offscreen_readback(uint64_t handle, uint8_t *out_rgba, size_t out_len);
int32_t jonlib_android_has_swapchain(uint64_t handle);
uint64_t jonlib_android_shader_create(uint64_t handle, const uint8_t *glsl_src, size_t glsl_len);
int32_t jonlib_android_shader_destroy(uint64_t handle, uint32_t slot, uint32_t gen);
int32_t jonlib_android_shader_draw(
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
int32_t jonlib_android_shader_draw_tex(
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
int32_t jonlib_android_begin_frame(uint64_t handle, uint8_t r, uint8_t g, uint8_t b, uint8_t a);
int32_t jonlib_android_submit_batch(
    uint64_t handle,
    const JonlibAndroidVertex2D *verts,
    size_t vert_count,
    const uint32_t *indices,
    size_t index_count,
    const JonlibAndroidDrawCmd *cmds,
    size_t cmd_count
);
int32_t jonlib_android_submit_batch_3d(
    uint64_t handle,
    const JonlibAndroidVertex3D *verts,
    size_t vert_count,
    const uint32_t *indices,
    size_t index_count,
    const JonlibAndroidDrawCmd *cmds,
    size_t cmd_count,
    const JonlibAndroidUniforms3D *uniforms
);
int32_t jonlib_android_shadow_begin(
    uint64_t handle,
    uint32_t map_size,
    const JonlibAndroidEnvShadowUniforms *env
);
int32_t jonlib_android_shadow_end(uint64_t handle);
void jonlib_android_shadow_clear(uint64_t handle);
void jonlib_android_set_env_3d(uint64_t handle, const JonlibAndroidEnvShadowUniforms *env);
void jonlib_android_set_material_maps(
    uint64_t handle,
    uint32_t normal_slot,
    uint32_t normal_gen,
    uint32_t mr_slot,
    uint32_t mr_gen,
    uint32_t em_slot,
    uint32_t em_gen
);
int32_t jonlib_android_draw_skybox_3d(
    uint64_t handle,
    const JonlibAndroidSkyboxUniforms *sky_u,
    const JonlibAndroidEnvShadowUniforms *env
);
int32_t jonlib_android_submit_batch_3d_inst(
    uint64_t handle,
    const JonlibAndroidVertex3D *verts,
    size_t vert_count,
    const uint32_t *indices,
    size_t index_count,
    const JonlibAndroidDrawCmd *cmds,
    size_t cmd_count,
    const JonlibAndroidInstance3D *instances,
    size_t instance_count,
    const JonlibAndroidUniforms3D *uniforms
);
int32_t jonlib_android_end_frame(uint64_t handle);

uint64_t jonlib_android_audio_create(uint32_t sample_rate, int32_t headless_null);
void jonlib_android_audio_destroy(uint64_t handle);
uint32_t jonlib_android_audio_push(uint64_t handle, const float *pcm, size_t sample_count);
uint32_t jonlib_android_audio_pull_test(uint64_t handle, float *out_pcm, size_t sample_count);
uint32_t jonlib_android_audio_queued_frames(uint64_t handle);
int32_t jonlib_android_audio_is_live(uint64_t handle);
int32_t jonlib_android_has_wayland(void);
int32_t jonlib_android_has_x11(void);
int32_t jonlib_android_has_vulkan(void);
int32_t jonlib_android_has_pulse(void);
int32_t jonlib_android_has_alsa(void);
uint32_t jonlib_android_window_backend(uint64_t handle);
uint32_t jonlib_android_vulkan_devices(uint64_t handle);

#if defined(__ANDROID__)
struct ANativeWindow;
struct AInputEvent;
int32_t jonlib_android_bind_window(uint64_t handle, struct ANativeWindow *nw);
int32_t jonlib_android_handle_input_event(uint64_t handle, const struct AInputEvent *ev);
#endif

#ifdef __cplusplus
}
#endif

#endif // JONLIB_ANDROID_H

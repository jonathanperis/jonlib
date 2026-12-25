#ifndef JONLIB_LINUX_H
#define JONLIB_LINUX_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct JonlibLinuxVertex2D {
    float px;
    float py;
    float u;
    float v;
    uint32_t rgba;
} JonlibLinuxVertex2D;

_Static_assert(sizeof(JonlibLinuxVertex2D) == 20, "JonlibLinuxVertex2D must be 20 bytes");

typedef struct JonlibLinuxVertex3D {
    float px;
    float py;
    float pz;
    float nx;
    float ny;
    float nz;
    float u;
    float v;
    uint32_t rgba;
} JonlibLinuxVertex3D;

_Static_assert(sizeof(JonlibLinuxVertex3D) == 36, "JonlibLinuxVertex3D must be 36 bytes");

typedef struct JonlibLinuxDrawCmd {
    uint32_t first_index;
    uint32_t index_count;
    uint32_t tex_slot;
    uint32_t tex_gen;
} JonlibLinuxDrawCmd;

_Static_assert(sizeof(JonlibLinuxDrawCmd) == 16, "JonlibLinuxDrawCmd must be 16 bytes");

typedef struct JonlibLinuxUniforms3D {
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
} JonlibLinuxUniforms3D;

_Static_assert(sizeof(JonlibLinuxUniforms3D) == 400, "JonlibLinuxUniforms3D must be 400 bytes");

typedef struct JonlibLinuxEnvShadowUniforms {
    float light_vp[16];
    float shadow_params[4];
    float sky_zenith[4];
    float sky_horizon[4];
    float sky_ground[4];
    float sun_dir_ibl[4];
} JonlibLinuxEnvShadowUniforms;

_Static_assert(sizeof(JonlibLinuxEnvShadowUniforms) == 144, "JonlibLinuxEnvShadowUniforms must be 144 bytes");

typedef struct JonlibLinuxSkyboxUniforms {
    float inv_vp[16];
    float cam_pos[4];
} JonlibLinuxSkyboxUniforms;

_Static_assert(sizeof(JonlibLinuxSkyboxUniforms) == 80, "JonlibLinuxSkyboxUniforms must be 80 bytes");

typedef struct JonlibLinuxInstance3D {
    float model[16];
    float tint[4];
} JonlibLinuxInstance3D;

_Static_assert(sizeof(JonlibLinuxInstance3D) == 80, "JonlibLinuxInstance3D must be 80 bytes");

typedef struct JonlibLinuxEvent {
    uint32_t kind;
    uint32_t code;
    float a;
    float b;
} JonlibLinuxEvent;

_Static_assert(sizeof(JonlibLinuxEvent) == 16, "JonlibLinuxEvent must be 16 bytes");

uint64_t jonlib_linux_offscreen_create(uint32_t w, uint32_t h);
uint64_t jonlib_linux_window_create(const char *title, uint32_t w, uint32_t h);
void jonlib_linux_window_destroy(uint64_t handle);
uint32_t jonlib_linux_width(uint64_t handle);
uint32_t jonlib_linux_height(uint64_t handle);
uint64_t jonlib_linux_now_ns(void);
typedef struct JonlibLinuxGamepad {
    uint32_t connected;
    uint8_t buttons[16];
    float axes[6];
    uint8_t name[64];
} JonlibLinuxGamepad;

_Static_assert(sizeof(JonlibLinuxGamepad) == 108, "JonlibLinuxGamepad must be 108 bytes");

uint32_t jonlib_linux_poll_events(uint64_t handle, JonlibLinuxEvent *out_events, size_t cap);
uint32_t jonlib_linux_poll_gamepads(uint64_t handle, JonlibLinuxGamepad *out_pads, size_t cap);
int32_t jonlib_linux_vk_is_active(uint64_t handle);
uint64_t jonlib_linux_tex_create(uint64_t handle, uint32_t w, uint32_t h, const uint8_t *rgba, size_t len);
int32_t jonlib_linux_tex_update(uint64_t handle, uint32_t slot, uint32_t gen, const uint8_t *rgba, size_t len);
int32_t jonlib_linux_tex_update_rec(uint64_t handle, uint32_t slot, uint32_t gen, uint32_t x, uint32_t y, uint32_t w, uint32_t h, const uint8_t *rgba, size_t len);
void jonlib_linux_tex_set_filter(uint64_t handle, uint32_t slot, uint32_t gen, uint32_t filter);
void jonlib_linux_tex_set_wrap(uint64_t handle, uint32_t slot, uint32_t gen, uint32_t wrap);
int32_t jonlib_linux_tex_gen_mipmaps(uint64_t handle, uint32_t slot, uint32_t gen);
int32_t jonlib_linux_tex_destroy(uint64_t handle, uint32_t slot, uint32_t gen);
int32_t jonlib_linux_tex_valid(uint64_t handle, uint32_t slot, uint32_t gen);
uint64_t jonlib_linux_rt_create(uint64_t handle, uint32_t w, uint32_t h);
uint64_t jonlib_linux_rt_create_msaa(uint64_t handle, uint32_t w, uint32_t h, uint32_t samples);
uint64_t jonlib_linux_rt_tex_packed(uint64_t handle, uint32_t rt_slot, uint32_t rt_gen);
int32_t jonlib_linux_rt_destroy(uint64_t handle, uint32_t rt_slot, uint32_t rt_gen);
int32_t jonlib_linux_rt_valid(uint64_t handle, uint32_t rt_slot, uint32_t rt_gen);
int32_t jonlib_linux_rt_begin(uint64_t handle, uint32_t rt_slot, uint32_t rt_gen);
int32_t jonlib_linux_rt_end(uint64_t handle);
void jonlib_linux_rt_pop_discard(uint64_t handle);
void jonlib_linux_set_blend_mode(uint64_t handle, uint32_t mode);
void jonlib_linux_set_scissor(uint64_t handle, int32_t enabled, int32_t x, int32_t y, int32_t w, int32_t h);
int32_t jonlib_linux_clear_active(uint64_t handle, uint8_t r, uint8_t g, uint8_t b, uint8_t a);
int32_t jonlib_linux_offscreen_readback(uint64_t handle, uint8_t *out_rgba, size_t out_len);
int32_t jonlib_linux_has_swapchain(uint64_t handle);
uint64_t jonlib_linux_shader_create(uint64_t handle, const uint8_t *glsl_src, size_t glsl_len);
int32_t jonlib_linux_shader_destroy(uint64_t handle, uint32_t slot, uint32_t gen);
int32_t jonlib_linux_shader_draw(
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
int32_t jonlib_linux_shader_draw_tex(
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
int32_t jonlib_linux_begin_frame(uint64_t handle, uint8_t r, uint8_t g, uint8_t b, uint8_t a);
int32_t jonlib_linux_submit_batch(
    uint64_t handle,
    const JonlibLinuxVertex2D *verts,
    size_t vert_count,
    const uint32_t *indices,
    size_t index_count,
    const JonlibLinuxDrawCmd *cmds,
    size_t cmd_count
);
int32_t jonlib_linux_submit_batch_3d(
    uint64_t handle,
    const JonlibLinuxVertex3D *verts,
    size_t vert_count,
    const uint32_t *indices,
    size_t index_count,
    const JonlibLinuxDrawCmd *cmds,
    size_t cmd_count,
    const JonlibLinuxUniforms3D *uniforms
);
int32_t jonlib_linux_shadow_begin(
    uint64_t handle,
    uint32_t map_size,
    const JonlibLinuxEnvShadowUniforms *env
);
int32_t jonlib_linux_shadow_end(uint64_t handle);
void jonlib_linux_shadow_clear(uint64_t handle);
void jonlib_linux_set_env_3d(uint64_t handle, const JonlibLinuxEnvShadowUniforms *env);
void jonlib_linux_set_material_maps(
    uint64_t handle,
    uint32_t normal_slot,
    uint32_t normal_gen,
    uint32_t mr_slot,
    uint32_t mr_gen,
    uint32_t em_slot,
    uint32_t em_gen
);
int32_t jonlib_linux_draw_skybox_3d(
    uint64_t handle,
    const JonlibLinuxSkyboxUniforms *sky_u,
    const JonlibLinuxEnvShadowUniforms *env
);
int32_t jonlib_linux_submit_batch_3d_inst(
    uint64_t handle,
    const JonlibLinuxVertex3D *verts,
    size_t vert_count,
    const uint32_t *indices,
    size_t index_count,
    const JonlibLinuxDrawCmd *cmds,
    size_t cmd_count,
    const JonlibLinuxInstance3D *instances,
    size_t instance_count,
    const JonlibLinuxUniforms3D *uniforms
);
int32_t jonlib_linux_end_frame(uint64_t handle);

uint64_t jonlib_linux_audio_create(uint32_t sample_rate, int32_t headless_null);
void jonlib_linux_audio_destroy(uint64_t handle);
uint32_t jonlib_linux_audio_push(uint64_t handle, const float *pcm, size_t sample_count);
uint32_t jonlib_linux_audio_pull_test(uint64_t handle, float *out_pcm, size_t sample_count);
uint32_t jonlib_linux_audio_queued_frames(uint64_t handle);
int32_t jonlib_linux_audio_is_live(uint64_t handle);
int32_t jonlib_linux_has_wayland(void);
int32_t jonlib_linux_has_x11(void);
int32_t jonlib_linux_has_vulkan(void);
int32_t jonlib_linux_has_pulse(void);
int32_t jonlib_linux_has_alsa(void);
uint32_t jonlib_linux_window_backend(uint64_t handle);
uint32_t jonlib_linux_vulkan_devices(uint64_t handle);

#ifdef __cplusplus
}
#endif

#endif // JONLIB_LINUX_H

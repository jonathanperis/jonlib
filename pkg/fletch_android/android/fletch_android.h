#ifndef FLETCH_ANDROID_H
#define FLETCH_ANDROID_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct FletchAndroidVertex2D {
    float px;
    float py;
    float u;
    float v;
    uint32_t rgba;
} FletchAndroidVertex2D;

_Static_assert(sizeof(FletchAndroidVertex2D) == 20, "FletchAndroidVertex2D must be 20 bytes");

typedef struct FletchAndroidVertex3D {
    float px;
    float py;
    float pz;
    float nx;
    float ny;
    float nz;
    float u;
    float v;
    uint32_t rgba;
} FletchAndroidVertex3D;

_Static_assert(sizeof(FletchAndroidVertex3D) == 36, "FletchAndroidVertex3D must be 36 bytes");

typedef struct FletchAndroidDrawCmd {
    uint32_t first_index;
    uint32_t index_count;
    uint32_t tex_slot;
    uint32_t tex_gen;
} FletchAndroidDrawCmd;

_Static_assert(sizeof(FletchAndroidDrawCmd) == 16, "FletchAndroidDrawCmd must be 16 bytes");

typedef struct FletchAndroidUniforms3D {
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
} FletchAndroidUniforms3D;

_Static_assert(sizeof(FletchAndroidUniforms3D) == 400, "FletchAndroidUniforms3D must be 400 bytes");

typedef struct FletchAndroidEnvShadowUniforms {
    float light_vp[16];
    float shadow_params[4];
    float sky_zenith[4];
    float sky_horizon[4];
    float sky_ground[4];
    float sun_dir_ibl[4];
} FletchAndroidEnvShadowUniforms;

_Static_assert(sizeof(FletchAndroidEnvShadowUniforms) == 144, "FletchAndroidEnvShadowUniforms must be 144 bytes");

typedef struct FletchAndroidExt3DUniforms {
    float pbr_ext[4];
    float sss_color_wrap[4];
    float fog_color_mode[4];
    float fog_params[4];
    float fog_height[4];
    float light_vp1[16];
    float csm_params[4];
    float extra_meta[4];
    float extra_lights[48][4];
} FletchAndroidExt3DUniforms;

_Static_assert(sizeof(FletchAndroidExt3DUniforms) == 944, "FletchAndroidExt3DUniforms must be 944 bytes");

typedef struct FletchAndroidShader3DScene {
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
} FletchAndroidShader3DScene;

_Static_assert(sizeof(FletchAndroidShader3DScene) == 480, "FletchAndroidShader3DScene must be 480 bytes");

typedef struct FletchAndroidSkyboxUniforms {
    float inv_vp[16];
    float cam_pos[4];
} FletchAndroidSkyboxUniforms;

_Static_assert(sizeof(FletchAndroidSkyboxUniforms) == 80, "FletchAndroidSkyboxUniforms must be 80 bytes");

typedef struct FletchAndroidInstance3D {
    float model[16];
    float tint[4];
} FletchAndroidInstance3D;

_Static_assert(sizeof(FletchAndroidInstance3D) == 80, "FletchAndroidInstance3D must be 80 bytes");

typedef struct FletchAndroidEvent {
    uint32_t kind;
    uint32_t code;
    float a;
    float b;
} FletchAndroidEvent;

_Static_assert(sizeof(FletchAndroidEvent) == 16, "FletchAndroidEvent must be 16 bytes");

uint64_t fletch_android_offscreen_create(uint32_t w, uint32_t h);
uint64_t fletch_android_app_create(uint32_t w, uint32_t h);
void fletch_android_app_destroy(uint64_t handle);
uint64_t fletch_android_window_create(const char *title, uint32_t w, uint32_t h);
void fletch_android_window_destroy(uint64_t handle);
uint32_t fletch_android_width(uint64_t handle);
uint32_t fletch_android_height(uint64_t handle);
uint64_t fletch_android_now_ns(void);
typedef struct FletchAndroidGamepad {
    uint32_t connected;
    uint8_t buttons[16];
    float axes[6];
    uint8_t name[64];
} FletchAndroidGamepad;

_Static_assert(sizeof(FletchAndroidGamepad) == 108, "FletchAndroidGamepad must be 108 bytes");

uint32_t fletch_android_poll_events(uint64_t handle, FletchAndroidEvent *out_events, size_t cap);
uint32_t fletch_android_poll_gamepads(uint64_t handle, FletchAndroidGamepad *out_pads, size_t cap);
int32_t fletch_android_set_gamepad_vibration(uint64_t handle, uint32_t pad, float left_motor, float right_motor, float duration_sec);
int32_t fletch_android_vk_is_active(uint64_t handle);
uint64_t fletch_android_tex_create(uint64_t handle, uint32_t w, uint32_t h, const uint8_t *rgba, size_t len);
uint64_t fletch_android_tex_create_srgb(uint64_t handle, uint32_t w, uint32_t h, const uint8_t *rgba, size_t len);
int32_t fletch_android_supports_compressed_texture(uint64_t handle, uint32_t fmt);
uint64_t fletch_android_tex_create_compressed(uint64_t handle, uint32_t w, uint32_t h, uint32_t fmt, uint32_t mip_count, const uint8_t *mip_bytes, size_t total_len, const uint64_t *mip_offsets, size_t offsets_len, const uint64_t *mip_sizes, size_t sizes_len);
int32_t fletch_android_tex_update(uint64_t handle, uint32_t slot, uint32_t gen, const uint8_t *rgba, size_t len);
int32_t fletch_android_tex_update_rec(uint64_t handle, uint32_t slot, uint32_t gen, uint32_t x, uint32_t y, uint32_t w, uint32_t h, const uint8_t *rgba, size_t len);
void fletch_android_tex_set_filter(uint64_t handle, uint32_t slot, uint32_t gen, uint32_t filter);
void fletch_android_tex_set_wrap(uint64_t handle, uint32_t slot, uint32_t gen, uint32_t wrap);
void fletch_android_tex_set_anisotropy(uint64_t handle, uint32_t slot, uint32_t gen, uint32_t aniso);
int32_t fletch_android_tex_gen_mipmaps(uint64_t handle, uint32_t slot, uint32_t gen);
int32_t fletch_android_tex_destroy(uint64_t handle, uint32_t slot, uint32_t gen);
int32_t fletch_android_tex_valid(uint64_t handle, uint32_t slot, uint32_t gen);
uint64_t fletch_android_rt_create(uint64_t handle, uint32_t w, uint32_t h);
uint64_t fletch_android_rt_create_msaa(uint64_t handle, uint32_t w, uint32_t h, uint32_t samples);
uint64_t fletch_android_rt_create_ex(uint64_t handle, uint32_t w, uint32_t h, uint32_t samples, int32_t hdr);
uint64_t fletch_android_rt_tex_packed(uint64_t handle, uint32_t rt_slot, uint32_t rt_gen);
uint64_t fletch_android_rt_depth_tex_packed(uint64_t handle, uint32_t rt_slot, uint32_t rt_gen);
int32_t fletch_android_rt_copy_depth(uint64_t handle, uint32_t src_slot, uint32_t src_gen, uint32_t dst_slot, uint32_t dst_gen);
int32_t fletch_android_rt_destroy(uint64_t handle, uint32_t rt_slot, uint32_t rt_gen);
int32_t fletch_android_rt_valid(uint64_t handle, uint32_t rt_slot, uint32_t rt_gen);
int32_t fletch_android_rt_begin(uint64_t handle, uint32_t rt_slot, uint32_t rt_gen);
int32_t fletch_android_rt_end(uint64_t handle);
void fletch_android_rt_pop_discard(uint64_t handle);
void fletch_android_set_blend_mode(uint64_t handle, uint32_t mode);
void fletch_android_set_render_state_3d(uint64_t handle, uint32_t depth_test, uint32_t depth_write, uint32_t cull_mode);
void fletch_android_set_scissor(uint64_t handle, int32_t enabled, int32_t x, int32_t y, int32_t w, int32_t h);
int32_t fletch_android_clear_active(uint64_t handle, uint8_t r, uint8_t g, uint8_t b, uint8_t a);
int32_t fletch_android_offscreen_readback(uint64_t handle, uint8_t *out_rgba, size_t out_len);
int32_t fletch_android_has_swapchain(uint64_t handle);
uint64_t fletch_android_shader_create(uint64_t handle, const uint8_t *glsl_src, size_t glsl_len);
int32_t fletch_android_shader_destroy(uint64_t handle, uint32_t slot, uint32_t gen);
int32_t fletch_android_shader_draw(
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
int32_t fletch_android_shader_draw_tex(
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
int32_t fletch_android_shader_draw_tex_depth(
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
int32_t fletch_android_begin_frame(uint64_t handle, uint8_t r, uint8_t g, uint8_t b, uint8_t a);
int32_t fletch_android_submit_batch(
    uint64_t handle,
    const FletchAndroidVertex2D *verts,
    size_t vert_count,
    const uint32_t *indices,
    size_t index_count,
    const FletchAndroidDrawCmd *cmds,
    size_t cmd_count
);
int32_t fletch_android_submit_batch_3d(
    uint64_t handle,
    const FletchAndroidVertex3D *verts,
    size_t vert_count,
    const uint32_t *indices,
    size_t index_count,
    const FletchAndroidDrawCmd *cmds,
    size_t cmd_count,
    const FletchAndroidUniforms3D *uniforms
);
int32_t fletch_android_shadow_begin(
    uint64_t handle,
    uint32_t map_size,
    const FletchAndroidEnvShadowUniforms *env
);
int32_t fletch_android_shadow_end(uint64_t handle);
void fletch_android_shadow_clear(uint64_t handle);
void fletch_android_set_env_3d(uint64_t handle, const FletchAndroidEnvShadowUniforms *env);
void fletch_android_set_ext_3d(uint64_t handle, const FletchAndroidExt3DUniforms *ext);
int32_t fletch_android_begin_shadow_cascade_3d(
    uint64_t handle,
    uint32_t cascade,
    uint32_t map_size,
    const FletchAndroidEnvShadowUniforms *env
);
uint64_t fletch_android_shader3d_create(
    uint64_t handle,
    const uint8_t *vs_src,
    size_t vs_len,
    const uint8_t *vsi_src,
    size_t vsi_len,
    const uint8_t *fs_src,
    size_t fs_len
);
int32_t fletch_android_shader3d_destroy(uint64_t handle, uint32_t slot, uint32_t gen);
int32_t fletch_android_set_custom_shader_3d(
    uint64_t handle,
    uint32_t slot,
    uint32_t gen,
    uint32_t aux_tex_slot,
    uint32_t aux_tex_gen,
    const FletchAndroidShader3DScene *scene,
    const uint8_t *params_ptr,
    size_t params_len
);
void fletch_android_set_custom_shader_3d_slot(
    uint64_t handle,
    uint32_t slot_idx,
    uint32_t tex_slot,
    uint32_t tex_gen
);
void fletch_android_clear_custom_shader_3d(uint64_t handle);
void fletch_android_set_material_maps(
    uint64_t handle,
    uint32_t normal_slot,
    uint32_t normal_gen,
    uint32_t mr_slot,
    uint32_t mr_gen,
    uint32_t em_slot,
    uint32_t em_gen
);
int32_t fletch_android_draw_skybox_3d(
    uint64_t handle,
    const FletchAndroidSkyboxUniforms *sky_u,
    const FletchAndroidEnvShadowUniforms *env
);
int32_t fletch_android_submit_batch_3d_inst(
    uint64_t handle,
    const FletchAndroidVertex3D *verts,
    size_t vert_count,
    const uint32_t *indices,
    size_t index_count,
    const FletchAndroidDrawCmd *cmds,
    size_t cmd_count,
    const FletchAndroidInstance3D *instances,
    size_t instance_count,
    const FletchAndroidUniforms3D *uniforms
);
uint64_t fletch_android_mesh_create(
    uint64_t handle,
    const FletchAndroidVertex3D *verts,
    size_t vert_count,
    const uint32_t *indices,
    size_t index_count
);
int32_t fletch_android_mesh_update(
    uint64_t handle,
    uint32_t slot,
    uint32_t gen,
    const FletchAndroidVertex3D *verts,
    size_t vert_count,
    const uint32_t *indices,
    size_t index_count
);
int32_t fletch_android_mesh_destroy(uint64_t handle, uint32_t slot, uint32_t gen);
int32_t fletch_android_mesh_valid(uint64_t handle, uint32_t slot, uint32_t gen);
int32_t fletch_android_submit_mesh_3d(
    uint64_t handle,
    uint32_t mesh_slot,
    uint32_t mesh_gen,
    uint32_t tex_slot,
    uint32_t tex_gen,
    const FletchAndroidInstance3D *instances,
    size_t instance_count,
    const FletchAndroidUniforms3D *uniforms
);
int32_t fletch_android_end_frame(uint64_t handle);

uint64_t fletch_android_audio_create(uint32_t sample_rate, int32_t headless_null);
void fletch_android_audio_destroy(uint64_t handle);
uint32_t fletch_android_audio_push(uint64_t handle, const float *pcm, size_t sample_count);
uint32_t fletch_android_audio_pull_test(uint64_t handle, float *out_pcm, size_t sample_count);
uint32_t fletch_android_audio_queued_frames(uint64_t handle);
int32_t fletch_android_audio_is_live(uint64_t handle);
int32_t fletch_android_has_wayland(void);
int32_t fletch_android_has_x11(void);
int32_t fletch_android_has_vulkan(void);
int32_t fletch_android_has_pulse(void);
int32_t fletch_android_has_alsa(void);
uint32_t fletch_android_window_backend(uint64_t handle);
uint32_t fletch_android_vulkan_devices(uint64_t handle);

#if defined(__ANDROID__)
struct ANativeWindow;
struct AInputEvent;
int32_t fletch_android_bind_window(uint64_t handle, struct ANativeWindow *nw);
int32_t fletch_android_handle_input_event(uint64_t handle, const struct AInputEvent *ev);
#endif

#ifdef __cplusplus
}
#endif

#endif // FLETCH_ANDROID_H

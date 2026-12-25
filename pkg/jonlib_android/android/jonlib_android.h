#ifndef JONLIB_ANDROID_H
#define JONLIB_ANDROID_H

#include <stddef.h>
#include <stdint.h>

#define JONLIB_ANDROID_SA(cond, name) typedef char jonlib_android_sa_##name[(cond) ? 1 : -1]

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

JONLIB_ANDROID_SA(sizeof(JonlibAndroidVertex2D) == 20, vertex2d_20);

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

JONLIB_ANDROID_SA(sizeof(JonlibAndroidVertex3D) == 36, vertex3d_36);

typedef struct JonlibAndroidDrawCmd {
    uint32_t first_index;
    uint32_t index_count;
    uint32_t tex_slot;
    uint32_t tex_gen;
} JonlibAndroidDrawCmd;

JONLIB_ANDROID_SA(sizeof(JonlibAndroidDrawCmd) == 16, drawcmd_16);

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

JONLIB_ANDROID_SA(sizeof(JonlibAndroidUniforms3D) == 400, uniforms3d_400);

typedef struct JonlibAndroidEvent {
    uint32_t kind;
    uint32_t code;
    float a;
    float b;
} JonlibAndroidEvent;

JONLIB_ANDROID_SA(sizeof(JonlibAndroidEvent) == 16, event_16);

typedef struct JonlibAndroidGamepad {
    uint32_t connected;
    uint8_t buttons[16];
    float axes[6];
    uint8_t name[64];
} JonlibAndroidGamepad;

JONLIB_ANDROID_SA(sizeof(JonlibAndroidGamepad) == 108, gamepad_108);

uint64_t jonlib_android_app_create(uint32_t w, uint32_t h);
void jonlib_android_app_destroy(uint64_t handle);
uint32_t jonlib_android_width(uint64_t handle);
uint32_t jonlib_android_height(uint64_t handle);
float jonlib_android_scale(uint64_t handle);
uint64_t jonlib_android_now_ns(void);
uint32_t jonlib_android_poll_events(uint64_t handle, JonlibAndroidEvent *out_events, size_t cap);
uint32_t jonlib_android_poll_gamepads(JonlibAndroidGamepad *out_pads, size_t cap);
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
int32_t jonlib_android_end_frame(uint64_t handle);
uint64_t jonlib_android_audio_create(uint32_t sample_rate);
void jonlib_android_audio_destroy(uint64_t handle);
uint32_t jonlib_android_audio_push(uint64_t handle, const float *pcm, size_t sample_count);

#ifdef __cplusplus
}
#endif

#endif // JONLIB_ANDROID_H

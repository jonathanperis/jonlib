#ifndef JONLIB_IOS_H
#define JONLIB_IOS_H

#include <stddef.h>
#include <stdint.h>

#define JONLIB_IOS_SA(cond, name) typedef char jonlib_ios_sa_##name[(cond) ? 1 : -1]

#ifdef __cplusplus
extern "C" {
#endif

typedef struct JonlibIosVertex2D {
    float px;
    float py;
    float u;
    float v;
    uint32_t rgba;
} JonlibIosVertex2D;

JONLIB_IOS_SA(sizeof(JonlibIosVertex2D) == 20, vertex2d_20);

typedef struct JonlibIosVertex3D {
    float px;
    float py;
    float pz;
    float nx;
    float ny;
    float nz;
    float u;
    float v;
    uint32_t rgba;
} JonlibIosVertex3D;

JONLIB_IOS_SA(sizeof(JonlibIosVertex3D) == 36, vertex3d_36);

typedef struct JonlibIosDrawCmd {
    uint32_t first_index;
    uint32_t index_count;
    uint32_t tex_slot;
    uint32_t tex_gen;
} JonlibIosDrawCmd;

JONLIB_IOS_SA(sizeof(JonlibIosDrawCmd) == 16, drawcmd_16);

typedef struct JonlibIosUniforms3D {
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
} JonlibIosUniforms3D;

JONLIB_IOS_SA(sizeof(JonlibIosUniforms3D) == 400, uniforms3d_400);

typedef struct JonlibIosEvent {
    uint32_t kind;
    uint32_t code;
    float a;
    float b;
} JonlibIosEvent;

JONLIB_IOS_SA(sizeof(JonlibIosEvent) == 16, event_16);

typedef struct JonlibIosGamepad {
    uint32_t connected;
    uint8_t buttons[16];
    float axes[6];
    uint8_t name[64];
} JonlibIosGamepad;

JONLIB_IOS_SA(sizeof(JonlibIosGamepad) == 108, gamepad_108);

uint64_t jonlib_ios_app_create(uint32_t w, uint32_t h);
void jonlib_ios_app_destroy(uint64_t handle);
uint32_t jonlib_ios_width(uint64_t handle);
uint32_t jonlib_ios_height(uint64_t handle);
float jonlib_ios_scale(uint64_t handle);
uint64_t jonlib_ios_now_ns(void);
uint32_t jonlib_ios_poll_events(uint64_t handle, JonlibIosEvent *out_events, size_t cap);
uint32_t jonlib_ios_poll_gamepads(JonlibIosGamepad *out_pads, size_t cap);
int32_t jonlib_ios_begin_frame(uint64_t handle, uint8_t r, uint8_t g, uint8_t b, uint8_t a);
int32_t jonlib_ios_submit_batch(
    uint64_t handle,
    const JonlibIosVertex2D *verts,
    size_t vert_count,
    const uint32_t *indices,
    size_t index_count,
    const JonlibIosDrawCmd *cmds,
    size_t cmd_count
);
int32_t jonlib_ios_submit_batch_3d(
    uint64_t handle,
    const JonlibIosVertex3D *verts,
    size_t vert_count,
    const uint32_t *indices,
    size_t index_count,
    const JonlibIosDrawCmd *cmds,
    size_t cmd_count,
    const JonlibIosUniforms3D *uniforms
);
int32_t jonlib_ios_end_frame(uint64_t handle);
uint64_t jonlib_ios_audio_create(uint32_t sample_rate);
void jonlib_ios_audio_destroy(uint64_t handle);
uint32_t jonlib_ios_audio_push(uint64_t handle, const float *pcm, size_t sample_count);

#ifdef __cplusplus
}
#endif

#endif // JONLIB_IOS_H

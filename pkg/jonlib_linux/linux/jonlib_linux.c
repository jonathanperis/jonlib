// Linux backend shim (Wayland/X11 + Vulkan/wgpu + PulseAudio/ALSA).
// Optional desktop headers are probed via `__has_include` so headless CI builds stay clean.
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#if defined(__has_include)
#if __has_include(<wayland-client.h>)
#define JONLIB_HAVE_WAYLAND 1
#endif
#if __has_include(<vulkan/vulkan.h>)
#define JONLIB_HAVE_VULKAN 1
#endif
#if __has_include(<pulse/simple.h>)
#define JONLIB_HAVE_PULSE 1
#endif
#if __has_include(<alsa/asoundlib.h>)
#define JONLIB_HAVE_ALSA 1
#endif
#endif

#ifndef JONLIB_HAVE_WAYLAND
#define JONLIB_HAVE_WAYLAND 0
#endif
#ifndef JONLIB_HAVE_VULKAN
#define JONLIB_HAVE_VULKAN 0
#endif
#ifndef JONLIB_HAVE_PULSE
#define JONLIB_HAVE_PULSE 0
#endif
#ifndef JONLIB_HAVE_ALSA
#define JONLIB_HAVE_ALSA 0
#endif

#include "jonlib_linux.h"

typedef struct JonlibLinuxWindow {
    uint32_t width;
    uint32_t height;
    int32_t frame_open;
    uint8_t clear_rgba[4];
} JonlibLinuxWindow;

typedef struct JonlibLinuxAudio {
    float *ring;
    uint32_t cap_frames;
    uint32_t read_pos;
    uint32_t write_pos;
    uint32_t count_frames;
    uint32_t sample_rate;
    int32_t headless;
} JonlibLinuxAudio;

uint64_t jonlib_linux_window_create(const char *title, uint32_t w, uint32_t h) {
    (void)title;
    if (w == 0u || h == 0u) {
        return 0u;
    }
    JonlibLinuxWindow *win = calloc(1u, sizeof(JonlibLinuxWindow));
    if (win == NULL) {
        return 0u;
    }
    win->width = w;
    win->height = h;
    return (uint64_t)(uintptr_t)win;
}

void jonlib_linux_window_destroy(uint64_t handle) {
    if (handle == 0u) {
        return;
    }
    JonlibLinuxWindow *win = (JonlibLinuxWindow *)(uintptr_t)handle;
    free(win);
}

uint32_t jonlib_linux_width(uint64_t handle) {
    if (handle == 0u) return 0u;
    return ((JonlibLinuxWindow *)(uintptr_t)handle)->width;
}

uint32_t jonlib_linux_height(uint64_t handle) {
    if (handle == 0u) return 0u;
    return ((JonlibLinuxWindow *)(uintptr_t)handle)->height;
}

uint64_t jonlib_linux_now_ns(void) {
    struct timespec ts;
    if (clock_gettime(CLOCK_MONOTONIC, &ts) != 0) {
        return 0u;
    }
    return (uint64_t)ts.tv_sec * 1000000000ull + (uint64_t)ts.tv_nsec;
}

uint32_t jonlib_linux_poll_events(uint64_t handle, JonlibLinuxEvent *out_events, size_t cap) {
    (void)handle;
    (void)out_events;
    (void)cap;
    return 0u;
}

int32_t jonlib_linux_begin_frame(uint64_t handle, uint8_t r, uint8_t g, uint8_t b, uint8_t a) {
    if (handle == 0u) return 0;
    JonlibLinuxWindow *win = (JonlibLinuxWindow *)(uintptr_t)handle;
    win->clear_rgba[0] = r;
    win->clear_rgba[1] = g;
    win->clear_rgba[2] = b;
    win->clear_rgba[3] = a;
    win->frame_open = 1;
    return 1;
}

int32_t jonlib_linux_submit_batch(
    uint64_t handle,
    const JonlibLinuxVertex2D *verts,
    size_t vert_count,
    const uint32_t *indices,
    size_t index_count,
    const JonlibLinuxDrawCmd *cmds,
    size_t cmd_count
) {
    (void)verts;
    (void)vert_count;
    (void)indices;
    (void)index_count;
    (void)cmds;
    (void)cmd_count;
    return handle != 0u ? 1 : 0;
}

int32_t jonlib_linux_submit_batch_3d(
    uint64_t handle,
    const JonlibLinuxVertex3D *verts,
    size_t vert_count,
    const uint32_t *indices,
    size_t index_count,
    const JonlibLinuxDrawCmd *cmds,
    size_t cmd_count,
    const JonlibLinuxUniforms3D *uniforms
) {
    (void)verts;
    (void)vert_count;
    (void)indices;
    (void)index_count;
    (void)cmds;
    (void)cmd_count;
    (void)uniforms;
    return handle != 0u ? 1 : 0;
}

int32_t jonlib_linux_end_frame(uint64_t handle) {
    if (handle == 0u) return 0;
    JonlibLinuxWindow *win = (JonlibLinuxWindow *)(uintptr_t)handle;
    win->frame_open = 0;
    return 1;
}

uint64_t jonlib_linux_audio_create(uint32_t sample_rate, int32_t headless_null) {
    uint32_t sr = (sample_rate == 0u) ? 48000u : sample_rate;
    JonlibLinuxAudio *ac = calloc(1u, sizeof(JonlibLinuxAudio));
    if (ac == NULL) {
        return 0u;
    }
    ac->sample_rate = sr;
    ac->headless = headless_null;
    ac->cap_frames = sr;
    ac->ring = calloc((size_t)ac->cap_frames * 2u, sizeof(float));
    if (ac->ring == NULL) {
        free(ac);
        return 0u;
    }
    return (uint64_t)(uintptr_t)ac;
}

void jonlib_linux_audio_destroy(uint64_t handle) {
    if (handle == 0u) {
        return;
    }
    JonlibLinuxAudio *ac = (JonlibLinuxAudio *)(uintptr_t)handle;
    free(ac->ring);
    ac->ring = NULL;
    free(ac);
}

uint32_t jonlib_linux_audio_push(uint64_t handle, const float *pcm, size_t sample_count) {
    if (handle == 0u || pcm == NULL || sample_count < 2u) {
        return 0u;
    }
    JonlibLinuxAudio *ac = (JonlibLinuxAudio *)(uintptr_t)handle;
    uint32_t req = (uint32_t)(sample_count / 2u);
    uint32_t space = ac->cap_frames - ac->count_frames;
    uint32_t take = (req < space) ? req : space;
    for (uint32_t i = 0u; i < take; i++) {
        uint32_t dst = ac->write_pos * 2u;
        ac->ring[dst] = pcm[i * 2u];
        ac->ring[dst + 1u] = pcm[i * 2u + 1u];
        ac->write_pos = (ac->write_pos + 1u) % ac->cap_frames;
    }
    ac->count_frames += take;
    return take;
}

uint32_t jonlib_linux_audio_queued_frames(uint64_t handle) {
    if (handle == 0u) return 0u;
    return ((JonlibLinuxAudio *)(uintptr_t)handle)->count_frames;
}

int32_t jonlib_linux_has_wayland(void) { return JONLIB_HAVE_WAYLAND; }
int32_t jonlib_linux_has_vulkan(void) { return JONLIB_HAVE_VULKAN; }
int32_t jonlib_linux_has_pulse(void) { return JONLIB_HAVE_PULSE; }
int32_t jonlib_linux_has_alsa(void) { return JONLIB_HAVE_ALSA; }

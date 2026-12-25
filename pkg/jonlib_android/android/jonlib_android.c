// Android native backend shim foundation: ANativeActivity + VK_KHR_android_surface + AAudio + AMotionEvent/AKeyEvent.
#include "jonlib_android.h"

#if defined(__ANDROID__) && __has_include(<android/native_activity.h>) && __has_include(<aaudio/AAudio.h>) && __has_include(<vulkan/vulkan.h>)

#define VK_USE_PLATFORM_ANDROID_KHR 1
#include <aaudio/AAudio.h>
#include <android/input.h>
#include <android/native_activity.h>
#include <android/native_window.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <vulkan/vulkan.h>

#define JONLIB_ANDROID_EV_CAP 512u
#define JONLIB_ANDROID_EV_KEY_DOWN 1u
#define JONLIB_ANDROID_EV_KEY_UP 2u
#define JONLIB_ANDROID_EV_RESIZE 7u
#define JONLIB_ANDROID_EV_CLOSE 8u
#define JONLIB_ANDROID_EV_TOUCH_DOWN 10u
#define JONLIB_ANDROID_EV_TOUCH_UP 11u
#define JONLIB_ANDROID_EV_TOUCH_MOVE 12u
#define JONLIB_ANDROID_EV_TOUCH_CANCEL 13u

typedef struct JonlibAndroidCtx {
    uint32_t width;
    uint32_t height;
    float scale;
    uint8_t clear_rgba[4];
    JonlibAndroidEvent events[JONLIB_ANDROID_EV_CAP];
    uint32_t ev_head;
    uint32_t ev_tail;
    uint32_t ev_count;
    ANativeWindow *native_window;
    VkInstance vk_instance;
    VkSurfaceKHR vk_surface;
} JonlibAndroidCtx;

typedef struct JonlibAndroidAudio {
    AAudioStream *stream;
    float *ring;
    uint32_t cap_frames;
    uint32_t read_pos;
    uint32_t write_pos;
    uint32_t count_frames;
    uint32_t sample_rate;
} JonlibAndroidAudio;

static void android_push_event(JonlibAndroidCtx *c, uint32_t kind, uint32_t code, float a, float b) {
    if (c == NULL || c->ev_count >= JONLIB_ANDROID_EV_CAP) return;
    JonlibAndroidEvent ev = { kind, code, a, b };
    c->events[c->ev_tail] = ev;
    c->ev_tail = (c->ev_tail + 1u) % JONLIB_ANDROID_EV_CAP;
    c->ev_count += 1u;
}

static aaudio_data_callback_result_t android_aaudio_cb(
    AAudioStream *stream,
    void *user_data,
    void *audio_data,
    int32_t num_frames
) {
    (void)stream;
    JonlibAndroidAudio *a = (JonlibAndroidAudio *)user_data;
    if (a == NULL || audio_data == NULL || num_frames <= 0) return AAUDIO_CALLBACK_RESULT_CONTINUE;
    float *dst = (float *)audio_data;
    uint32_t req = (uint32_t)num_frames;
    uint32_t take = req < a->count_frames ? req : a->count_frames;
    for (uint32_t i = 0u; i < take; i++) {
        uint32_t si = a->read_pos * 2u;
        dst[i * 2u] = a->ring[si];
        dst[i * 2u + 1u] = a->ring[si + 1u];
        a->read_pos = (a->read_pos + 1u) % a->cap_frames;
    }
    a->count_frames -= take;
    for (uint32_t i = take; i < req; i++) {
        dst[i * 2u] = 0.0f;
        dst[i * 2u + 1u] = 0.0f;
    }
    return AAUDIO_CALLBACK_RESULT_CONTINUE;
}

// Host ANativeActivity callbacks can forward input events through this helper.
int32_t jonlib_android_handle_input_event(uint64_t handle, const AInputEvent *ev) {
    if (handle == 0u || ev == NULL) return 0;
    JonlibAndroidCtx *c = (JonlibAndroidCtx *)(uintptr_t)handle;
    int32_t type = AInputEvent_getType(ev);
    if (type == AINPUT_EVENT_TYPE_KEY) {
        int32_t action = AKeyEvent_getAction(ev);
        int32_t code = AKeyEvent_getKeyCode(ev);
        if (action == AKEY_EVENT_ACTION_DOWN) {
            android_push_event(c, JONLIB_ANDROID_EV_KEY_DOWN, (uint32_t)code, 0.0f, 0.0f);
            return 1;
        }
        if (action == AKEY_EVENT_ACTION_UP) {
            android_push_event(c, JONLIB_ANDROID_EV_KEY_UP, (uint32_t)code, 0.0f, 0.0f);
            return 1;
        }
        return 0;
    }
    if (type == AINPUT_EVENT_TYPE_MOTION) {
        int32_t action = AMotionEvent_getAction(ev);
        int32_t masked = action & AMOTION_EVENT_ACTION_MASK;
        size_t ptr_idx = (size_t)((action & AMOTION_EVENT_ACTION_POINTER_INDEX_MASK) >> AMOTION_EVENT_ACTION_POINTER_INDEX_SHIFT);
        size_t count = AMotionEvent_getPointerCount(ev);
        if (masked == AMOTION_EVENT_ACTION_CANCEL) {
            android_push_event(c, JONLIB_ANDROID_EV_TOUCH_CANCEL, 0u, 0.0f, 0.0f);
            return 1;
        }
        if (masked == AMOTION_EVENT_ACTION_MOVE) {
            for (size_t i = 0u; i < count; i++) {
                int32_t pid = AMotionEvent_getPointerId(ev, i);
                android_push_event(
                    c,
                    JONLIB_ANDROID_EV_TOUCH_MOVE,
                    (uint32_t)(pid + 1),
                    AMotionEvent_getX(ev, i),
                    AMotionEvent_getY(ev, i)
                );
            }
            return 1;
        }
        if (ptr_idx < count) {
            int32_t pid = AMotionEvent_getPointerId(ev, ptr_idx);
            float x = AMotionEvent_getX(ev, ptr_idx);
            float y = AMotionEvent_getY(ev, ptr_idx);
            if (masked == AMOTION_EVENT_ACTION_DOWN || masked == AMOTION_EVENT_ACTION_POINTER_DOWN) {
                android_push_event(c, JONLIB_ANDROID_EV_TOUCH_DOWN, (uint32_t)(pid + 1), x, y);
                return 1;
            }
            if (masked == AMOTION_EVENT_ACTION_UP || masked == AMOTION_EVENT_ACTION_POINTER_UP) {
                android_push_event(c, JONLIB_ANDROID_EV_TOUCH_UP, (uint32_t)(pid + 1), x, y);
                return 1;
            }
        }
    }
    return 0;
}

int32_t jonlib_android_bind_window(uint64_t handle, ANativeWindow *win) {
    if (handle == 0u || win == NULL) return 0;
    JonlibAndroidCtx *c = (JonlibAndroidCtx *)(uintptr_t)handle;
    c->native_window = win;
    int32_t nw = ANativeWindow_getWidth(win);
    int32_t nh = ANativeWindow_getHeight(win);
    if (nw > 0 && nh > 0) {
        c->width = (uint32_t)nw;
        c->height = (uint32_t)nh;
        android_push_event(c, JONLIB_ANDROID_EV_RESIZE, 0u, (float)nw, (float)nh);
    }
    if (c->vk_instance == VK_NULL_HANDLE) {
        const char *exts[2] = { VK_KHR_SURFACE_EXTENSION_NAME, VK_KHR_ANDROID_SURFACE_EXTENSION_NAME };
        VkApplicationInfo app_info;
        memset(&app_info, 0, sizeof(app_info));
        app_info.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO;
        app_info.pApplicationName = "jonlib_android";
        app_info.apiVersion = VK_API_VERSION_1_1;
        VkInstanceCreateInfo ci;
        memset(&ci, 0, sizeof(ci));
        ci.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO;
        ci.pApplicationInfo = &app_info;
        ci.enabledExtensionCount = 2u;
        ci.ppEnabledExtensionNames = exts;
        (void)vkCreateInstance(&ci, NULL, &c->vk_instance);
    }
    if (c->vk_instance != VK_NULL_HANDLE && c->vk_surface == VK_NULL_HANDLE) {
        VkAndroidSurfaceCreateInfoKHR sci;
        memset(&sci, 0, sizeof(sci));
        sci.sType = VK_STRUCTURE_TYPE_ANDROID_SURFACE_CREATE_INFO_KHR;
        sci.window = win;
        (void)vkCreateAndroidSurfaceKHR(c->vk_instance, &sci, NULL, &c->vk_surface);
    }
    return c->vk_surface != VK_NULL_HANDLE ? 1 : 0;
}

uint64_t jonlib_android_app_create(uint32_t w, uint32_t h) {
    JonlibAndroidCtx *c = (JonlibAndroidCtx *)calloc(1u, sizeof(JonlibAndroidCtx));
    if (c == NULL) return 0u;
    c->width = w == 0u ? 1u : w;
    c->height = h == 0u ? 1u : h;
    c->scale = 1.0f;
    c->clear_rgba[3] = 255u;
    return (uint64_t)(uintptr_t)c;
}

void jonlib_android_app_destroy(uint64_t handle) {
    if (handle == 0u) return;
    JonlibAndroidCtx *c = (JonlibAndroidCtx *)(uintptr_t)handle;
    if (c->vk_surface != VK_NULL_HANDLE && c->vk_instance != VK_NULL_HANDLE) {
        vkDestroySurfaceKHR(c->vk_instance, c->vk_surface, NULL);
        c->vk_surface = VK_NULL_HANDLE;
    }
    if (c->vk_instance != VK_NULL_HANDLE) {
        vkDestroyInstance(c->vk_instance, NULL);
        c->vk_instance = VK_NULL_HANDLE;
    }
    free(c);
}

uint32_t jonlib_android_width(uint64_t handle) { return handle ? ((JonlibAndroidCtx *)(uintptr_t)handle)->width : 0u; }
uint32_t jonlib_android_height(uint64_t handle) { return handle ? ((JonlibAndroidCtx *)(uintptr_t)handle)->height : 0u; }
float jonlib_android_scale(uint64_t handle) { return handle ? ((JonlibAndroidCtx *)(uintptr_t)handle)->scale : 1.0f; }

uint64_t jonlib_android_now_ns(void) {
    struct timespec ts;
    if (clock_gettime(CLOCK_MONOTONIC, &ts) != 0) return 0u;
    return (uint64_t)ts.tv_sec * 1000000000ull + (uint64_t)ts.tv_nsec;
}

uint32_t jonlib_android_poll_events(uint64_t handle, JonlibAndroidEvent *out_events, size_t cap) {
    if (handle == 0u || out_events == NULL || cap == 0u) return 0u;
    JonlibAndroidCtx *c = (JonlibAndroidCtx *)(uintptr_t)handle;
    uint32_t n = 0u;
    while (c->ev_count > 0u && (size_t)n < cap) {
        out_events[n++] = c->events[c->ev_head];
        c->ev_head = (c->ev_head + 1u) % JONLIB_ANDROID_EV_CAP;
        c->ev_count -= 1u;
    }
    return n;
}

uint32_t jonlib_android_poll_gamepads(JonlibAndroidGamepad *out_pads, size_t cap) {
    if (out_pads == NULL || cap == 0u) return 0u;
    size_t max_p = cap < 4u ? cap : 4u;
    memset(out_pads, 0, max_p * sizeof(JonlibAndroidGamepad));
    return 0u;
}

int32_t jonlib_android_begin_frame(uint64_t handle, uint8_t r, uint8_t g, uint8_t b, uint8_t a) {
    if (handle == 0u) return 0;
    JonlibAndroidCtx *c = (JonlibAndroidCtx *)(uintptr_t)handle;
    c->clear_rgba[0] = r; c->clear_rgba[1] = g; c->clear_rgba[2] = b; c->clear_rgba[3] = a;
    return c->vk_surface != VK_NULL_HANDLE ? 1 : 0;
}

int32_t jonlib_android_submit_batch(
    uint64_t handle,
    const JonlibAndroidVertex2D *verts,
    size_t vert_count,
    const uint32_t *indices,
    size_t index_count,
    const JonlibAndroidDrawCmd *cmds,
    size_t cmd_count
) {
    (void)verts; (void)vert_count; (void)indices; (void)index_count; (void)cmds; (void)cmd_count;
    return handle != 0u ? 1 : 0;
}

int32_t jonlib_android_submit_batch_3d(
    uint64_t handle,
    const JonlibAndroidVertex3D *verts,
    size_t vert_count,
    const uint32_t *indices,
    size_t index_count,
    const JonlibAndroidDrawCmd *cmds,
    size_t cmd_count,
    const JonlibAndroidUniforms3D *uniforms
) {
    (void)verts; (void)vert_count; (void)indices; (void)index_count; (void)cmds; (void)cmd_count; (void)uniforms;
    return handle != 0u ? 1 : 0;
}

int32_t jonlib_android_end_frame(uint64_t handle) {
    return handle != 0u ? 1 : 0;
}

uint64_t jonlib_android_audio_create(uint32_t sample_rate) {
    uint32_t sr = sample_rate == 0u ? 48000u : sample_rate;
    JonlibAndroidAudio *a = (JonlibAndroidAudio *)calloc(1u, sizeof(JonlibAndroidAudio));
    if (a == NULL) return 0u;
    a->sample_rate = sr;
    a->cap_frames = sr;
    a->ring = (float *)calloc((size_t)a->cap_frames * 2u, sizeof(float));
    if (a->ring == NULL) { free(a); return 0u; }
    AAudioStreamBuilder *builder = NULL;
    if (AAudio_createStreamBuilder(&builder) == AAUDIO_OK && builder != NULL) {
        AAudioStreamBuilder_setDirection(builder, AAUDIO_DIRECTION_OUTPUT);
        AAudioStreamBuilder_setFormat(builder, AAUDIO_FORMAT_PCM_FLOAT);
        AAudioStreamBuilder_setChannelCount(builder, 2);
        AAudioStreamBuilder_setSampleRate(builder, (int32_t)sr);
        AAudioStreamBuilder_setPerformanceMode(builder, AAUDIO_PERFORMANCE_MODE_LOW_LATENCY);
        AAudioStreamBuilder_setDataCallback(builder, android_aaudio_cb, a);
        if (AAudioStreamBuilder_openStream(builder, &a->stream) == AAUDIO_OK && a->stream != NULL) {
            (void)AAudioStream_requestStart(a->stream);
        }
        AAudioStreamBuilder_delete(builder);
    }
    return (uint64_t)(uintptr_t)a;
}

void jonlib_android_audio_destroy(uint64_t handle) {
    if (handle == 0u) return;
    JonlibAndroidAudio *a = (JonlibAndroidAudio *)(uintptr_t)handle;
    if (a->stream != NULL) {
        (void)AAudioStream_requestStop(a->stream);
        (void)AAudioStream_close(a->stream);
        a->stream = NULL;
    }
    free(a->ring);
    free(a);
}

uint32_t jonlib_android_audio_push(uint64_t handle, const float *pcm, size_t sample_count) {
    if (handle == 0u || pcm == NULL || sample_count < 2u) return 0u;
    JonlibAndroidAudio *a = (JonlibAndroidAudio *)(uintptr_t)handle;
    uint32_t req = (uint32_t)(sample_count / 2u);
    uint32_t space = a->cap_frames - a->count_frames;
    uint32_t take = req < space ? req : space;
    for (uint32_t i = 0u; i < take; i++) {
        uint32_t di = a->write_pos * 2u;
        a->ring[di] = pcm[i * 2u];
        a->ring[di + 1u] = pcm[i * 2u + 1u];
        a->write_pos = (a->write_pos + 1u) % a->cap_frames;
    }
    a->count_frames += take;
    return take;
}

#else

uint64_t jonlib_android_app_create(uint32_t w, uint32_t h) { (void)w; (void)h; return 0u; }
void jonlib_android_app_destroy(uint64_t h) { (void)h; }
uint32_t jonlib_android_width(uint64_t h) { (void)h; return 0u; }
uint32_t jonlib_android_height(uint64_t h) { (void)h; return 0u; }
float jonlib_android_scale(uint64_t h) { (void)h; return 1.0f; }
uint64_t jonlib_android_now_ns(void) { return 0u; }
uint32_t jonlib_android_poll_events(uint64_t h, JonlibAndroidEvent *e, size_t c) { (void)h; (void)e; (void)c; return 0u; }
uint32_t jonlib_android_poll_gamepads(JonlibAndroidGamepad *p, size_t c) { (void)p; (void)c; return 0u; }
int32_t jonlib_android_begin_frame(uint64_t h, uint8_t r, uint8_t g, uint8_t b, uint8_t a) { (void)h; (void)r; (void)g; (void)b; (void)a; return 0; }
int32_t jonlib_android_submit_batch(uint64_t h, const JonlibAndroidVertex2D *v, size_t vc, const uint32_t *i, size_t ic, const JonlibAndroidDrawCmd *c, size_t cc) { (void)h; (void)v; (void)vc; (void)i; (void)ic; (void)c; (void)cc; return 0; }
int32_t jonlib_android_submit_batch_3d(uint64_t h, const JonlibAndroidVertex3D *v, size_t vc, const uint32_t *i, size_t ic, const JonlibAndroidDrawCmd *c, size_t cc, const JonlibAndroidUniforms3D *u) { (void)h; (void)v; (void)vc; (void)i; (void)ic; (void)c; (void)cc; (void)u; return 0; }
int32_t jonlib_android_end_frame(uint64_t h) { (void)h; return 0; }
uint64_t jonlib_android_audio_create(uint32_t sr) { (void)sr; return 0u; }
void jonlib_android_audio_destroy(uint64_t h) { (void)h; }
uint32_t jonlib_android_audio_push(uint64_t h, const float *p, size_t s) { (void)h; (void)p; (void)s; return 0u; }

#endif

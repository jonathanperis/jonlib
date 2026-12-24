#define _POSIX_C_SOURCE 200809L
// Linux backend shim (Wayland/X11 + Vulkan probe + PulseAudio/ALSA).
// Optional desktop headers are probed via `__has_include` and emitted through ELF `.deplibs`
// so headless CI builds stay clean while full desktop environments get live backends.
#include <errno.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#if defined(__ELF__) && (defined(__clang__) || defined(__GNUC__))
#define JONLIB_LINUX_DEP_LIB(lib) \
    __asm__(".section .deplibs,\"MS\",%0x6fff4c04,1\n.asciz \"" lib "\"\n.previous")
#else
#define JONLIB_LINUX_DEP_LIB(lib) extern int jonlib_linux_deplib_unused(void)
#endif

#if defined(__has_include)
#if __has_include(<wayland-client.h>)
#define JONLIB_HAVE_WAYLAND 1
#include <unistd.h>
#include <wayland-client.h>
JONLIB_LINUX_DEP_LIB("wayland-client");
#endif
#if __has_include(<X11/Xlib.h>) && __has_include(<X11/keysym.h>)
#define JONLIB_HAVE_X11 1
#include <X11/Xlib.h>
#include <X11/keysym.h>
JONLIB_LINUX_DEP_LIB("X11");
#endif
#if __has_include(<vulkan/vulkan.h>)
#define JONLIB_HAVE_VULKAN 1
#include <vulkan/vulkan.h>
JONLIB_LINUX_DEP_LIB("vulkan");
#endif
#if __has_include(<pulse/simple.h>) && __has_include(<pulse/error.h>)
#define JONLIB_HAVE_PULSE 1
#include <pulse/simple.h>
#include <pulse/error.h>
JONLIB_LINUX_DEP_LIB("pulse-simple");
JONLIB_LINUX_DEP_LIB("pulse");
#endif
#if __has_include(<alsa/asoundlib.h>)
#define JONLIB_HAVE_ALSA 1
#include <alsa/asoundlib.h>
JONLIB_LINUX_DEP_LIB("asound");
#endif
#if __has_include(<linux/joystick.h>) && __has_include(<sys/ioctl.h>) && __has_include(<fcntl.h>) && __has_include(<unistd.h>)
#define JONLIB_HAVE_JOYSTICK 1
#include <fcntl.h>
#include <linux/joystick.h>
#include <stdio.h>
#include <sys/ioctl.h>
#include <unistd.h>
#endif
#endif

#ifndef JONLIB_HAVE_JOYSTICK
#define JONLIB_HAVE_JOYSTICK 0
#endif

#ifndef JONLIB_HAVE_WAYLAND
#define JONLIB_HAVE_WAYLAND 0
#endif
#ifndef JONLIB_HAVE_X11
#define JONLIB_HAVE_X11 0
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

#define JONLIB_LINUX_EV_CAP 512u
#define JONLIB_EV_KEY_DOWN 1u
#define JONLIB_EV_KEY_UP 2u
#define JONLIB_EV_MOUSE_DOWN 3u
#define JONLIB_EV_MOUSE_UP 4u
#define JONLIB_EV_MOUSE_MOVE 5u
#define JONLIB_EV_MOUSE_WHEEL 6u
#define JONLIB_EV_RESIZE 7u
#define JONLIB_EV_CLOSE 8u

#define JONLIB_BACKEND_HEADLESS 0u
#define JONLIB_BACKEND_WAYLAND 1u
#define JONLIB_BACKEND_X11 2u

typedef struct JonlibLinuxWindow {
    uint32_t width;
    uint32_t height;
    int32_t frame_open;
    uint8_t clear_rgba[4];
    uint32_t backend; // 0=headless, 1=wayland, 2=x11
    uint32_t vk_device_count;

    JonlibLinuxEvent events[JONLIB_LINUX_EV_CAP];
    uint32_t ev_head;
    uint32_t ev_tail;
    uint32_t ev_count;

#if JONLIB_HAVE_WAYLAND
    struct wl_display *wl_display;
    struct wl_registry *wl_registry;
    struct wl_compositor *wl_compositor;
    struct wl_surface *wl_surface;
    struct wl_seat *wl_seat;
    struct wl_keyboard *wl_keyboard;
    struct wl_pointer *wl_pointer;
#endif

#if JONLIB_HAVE_X11
    Display *x11_display;
    Window x11_window;
    Atom x11_wm_delete;
#endif

#if JONLIB_HAVE_VULKAN
    VkInstance vk_instance;
#endif
#if JONLIB_HAVE_JOYSTICK
    int js_fds[4];
    JonlibLinuxGamepad js_state[4];
#endif
} JonlibLinuxWindow;

typedef struct JonlibLinuxAudio {
    float *ring;
    uint32_t cap_frames;
    uint32_t read_pos;
    uint32_t write_pos;
    uint32_t count_frames;
    uint32_t sample_rate;
    int32_t headless;
    int32_t audio_live;
#if JONLIB_HAVE_PULSE
    pa_simple *pa;
#endif
#if JONLIB_HAVE_ALSA
    snd_pcm_t *alsa;
#endif
} JonlibLinuxAudio;

#if JONLIB_HAVE_WAYLAND || JONLIB_HAVE_X11
static void linux_push_event(
    JonlibLinuxWindow *win,
    uint32_t kind,
    uint32_t code,
    float a,
    float b
) {
    if (win == NULL || win->ev_count >= JONLIB_LINUX_EV_CAP) {
        return;
    }
    JonlibLinuxEvent ev = { .kind = kind, .code = code, .a = a, .b = b };
    win->events[win->ev_tail] = ev;
    win->ev_tail = (win->ev_tail + 1u) % JONLIB_LINUX_EV_CAP;
    win->ev_count += 1u;
}

static uint32_t linux_non_empty_env(const char *name) {
    const char *v = getenv(name);
    return (v != NULL && v[0] != '\0') ? 1u : 0u;
}
#endif

#if JONLIB_HAVE_WAYLAND
static void wl_kb_keymap(
    void *data,
    struct wl_keyboard *kb,
    uint32_t format,
    int32_t fd,
    uint32_t size
) {
    (void)data; (void)kb; (void)format; (void)size;
    if (fd >= 0) {
        (void)close(fd);
    }
}

static void wl_kb_enter(
    void *data,
    struct wl_keyboard *kb,
    uint32_t serial,
    struct wl_surface *surface,
    struct wl_array *keys
) {
    (void)data; (void)kb; (void)serial; (void)surface; (void)keys;
}

static void wl_kb_leave(
    void *data,
    struct wl_keyboard *kb,
    uint32_t serial,
    struct wl_surface *surface
) {
    (void)data; (void)kb; (void)serial; (void)surface;
}

static void wl_kb_key(
    void *data,
    struct wl_keyboard *kb,
    uint32_t serial,
    uint32_t time_ms,
    uint32_t key,
    uint32_t state
) {
    (void)kb; (void)serial; (void)time_ms;
    JonlibLinuxWindow *win = (JonlibLinuxWindow *)data;
    linux_push_event(win, state != 0u ? JONLIB_EV_KEY_DOWN : JONLIB_EV_KEY_UP, key, 0.0f, 0.0f);
}

static void wl_kb_modifiers(
    void *data,
    struct wl_keyboard *kb,
    uint32_t serial,
    uint32_t depressed,
    uint32_t latched,
    uint32_t locked,
    uint32_t group
) {
    (void)data; (void)kb; (void)serial;
    (void)depressed; (void)latched; (void)locked; (void)group;
}

static const struct wl_keyboard_listener k_wl_kb_listener = {
    .keymap = wl_kb_keymap,
    .enter = wl_kb_enter,
    .leave = wl_kb_leave,
    .key = wl_kb_key,
    .modifiers = wl_kb_modifiers,
};

static void wl_ptr_enter(
    void *data,
    struct wl_pointer *ptr,
    uint32_t serial,
    struct wl_surface *surface,
    wl_fixed_t sx,
    wl_fixed_t sy
) {
    (void)ptr; (void)serial; (void)surface;
    JonlibLinuxWindow *win = (JonlibLinuxWindow *)data;
    linux_push_event(
        win,
        JONLIB_EV_MOUSE_MOVE,
        0u,
        (float)wl_fixed_to_double(sx),
        (float)wl_fixed_to_double(sy)
    );
}

static void wl_ptr_leave(
    void *data,
    struct wl_pointer *ptr,
    uint32_t serial,
    struct wl_surface *surface
) {
    (void)data; (void)ptr; (void)serial; (void)surface;
}

static void wl_ptr_motion(
    void *data,
    struct wl_pointer *ptr,
    uint32_t time_ms,
    wl_fixed_t sx,
    wl_fixed_t sy
) {
    (void)ptr; (void)time_ms;
    JonlibLinuxWindow *win = (JonlibLinuxWindow *)data;
    linux_push_event(
        win,
        JONLIB_EV_MOUSE_MOVE,
        0u,
        (float)wl_fixed_to_double(sx),
        (float)wl_fixed_to_double(sy)
    );
}

static void wl_ptr_button(
    void *data,
    struct wl_pointer *ptr,
    uint32_t serial,
    uint32_t time_ms,
    uint32_t button,
    uint32_t state
) {
    (void)ptr; (void)serial; (void)time_ms;
    JonlibLinuxWindow *win = (JonlibLinuxWindow *)data;
    uint32_t code = button;
    if (button == 0x110u) code = 0u;
    else if (button == 0x111u) code = 1u;
    else if (button == 0x112u) code = 2u;
    linux_push_event(
        win,
        state != 0u ? JONLIB_EV_MOUSE_DOWN : JONLIB_EV_MOUSE_UP,
        code,
        0.0f,
        0.0f
    );
}

static void wl_ptr_axis(
    void *data,
    struct wl_pointer *ptr,
    uint32_t time_ms,
    uint32_t axis,
    wl_fixed_t value
) {
    (void)ptr; (void)time_ms;
    JonlibLinuxWindow *win = (JonlibLinuxWindow *)data;
    float v = (float)wl_fixed_to_double(value);
    if (axis == WL_POINTER_AXIS_VERTICAL_SCROLL) {
        linux_push_event(win, JONLIB_EV_MOUSE_WHEEL, 0u, 0.0f, -v);
    } else {
        linux_push_event(win, JONLIB_EV_MOUSE_WHEEL, 0u, v, 0.0f);
    }
}

static const struct wl_pointer_listener k_wl_ptr_listener = {
    .enter = wl_ptr_enter,
    .leave = wl_ptr_leave,
    .motion = wl_ptr_motion,
    .button = wl_ptr_button,
    .axis = wl_ptr_axis,
};

static void wl_seat_caps(void *data, struct wl_seat *seat, uint32_t caps) {
    JonlibLinuxWindow *win = (JonlibLinuxWindow *)data;
    if ((caps & WL_SEAT_CAPABILITY_KEYBOARD) != 0u && win->wl_keyboard == NULL) {
        win->wl_keyboard = wl_seat_get_keyboard(seat);
        if (win->wl_keyboard != NULL) {
            wl_keyboard_add_listener(win->wl_keyboard, &k_wl_kb_listener, win);
        }
    } else if ((caps & WL_SEAT_CAPABILITY_KEYBOARD) == 0u && win->wl_keyboard != NULL) {
        wl_keyboard_destroy(win->wl_keyboard);
        win->wl_keyboard = NULL;
    }
    if ((caps & WL_SEAT_CAPABILITY_POINTER) != 0u && win->wl_pointer == NULL) {
        win->wl_pointer = wl_seat_get_pointer(seat);
        if (win->wl_pointer != NULL) {
            wl_pointer_add_listener(win->wl_pointer, &k_wl_ptr_listener, win);
        }
    } else if ((caps & WL_SEAT_CAPABILITY_POINTER) == 0u && win->wl_pointer != NULL) {
        wl_pointer_destroy(win->wl_pointer);
        win->wl_pointer = NULL;
    }
}

static const struct wl_seat_listener k_wl_seat_listener = {
    .capabilities = wl_seat_caps,
};

static void wl_reg_global(
    void *data,
    struct wl_registry *reg,
    uint32_t id,
    const char *interface,
    uint32_t version
) {
    (void)version;
    JonlibLinuxWindow *win = (JonlibLinuxWindow *)data;
    if (strcmp(interface, wl_compositor_interface.name) == 0 && win->wl_compositor == NULL) {
        win->wl_compositor = wl_registry_bind(reg, id, &wl_compositor_interface, 1u);
    } else if (strcmp(interface, wl_seat_interface.name) == 0 && win->wl_seat == NULL) {
        win->wl_seat = wl_registry_bind(reg, id, &wl_seat_interface, 1u);
        if (win->wl_seat != NULL) {
            wl_seat_add_listener(win->wl_seat, &k_wl_seat_listener, win);
        }
    }
}

static void wl_reg_global_remove(void *data, struct wl_registry *reg, uint32_t id) {
    (void)data; (void)reg; (void)id;
}

static const struct wl_registry_listener k_wl_reg_listener = {
    .global = wl_reg_global,
    .global_remove = wl_reg_global_remove,
};

static void wl_cleanup(JonlibLinuxWindow *win) {
    if (win->wl_keyboard != NULL) { wl_keyboard_destroy(win->wl_keyboard); win->wl_keyboard = NULL; }
    if (win->wl_pointer != NULL) { wl_pointer_destroy(win->wl_pointer); win->wl_pointer = NULL; }
    if (win->wl_seat != NULL) { wl_seat_destroy(win->wl_seat); win->wl_seat = NULL; }
    if (win->wl_surface != NULL) { wl_surface_destroy(win->wl_surface); win->wl_surface = NULL; }
    if (win->wl_compositor != NULL) { wl_compositor_destroy(win->wl_compositor); win->wl_compositor = NULL; }
    if (win->wl_registry != NULL) { wl_registry_destroy(win->wl_registry); win->wl_registry = NULL; }
    if (win->wl_display != NULL) { wl_display_disconnect(win->wl_display); win->wl_display = NULL; }
}

static int try_init_wayland(JonlibLinuxWindow *win) {
    if (!linux_non_empty_env("WAYLAND_DISPLAY")) {
        return 0;
    }
    win->wl_display = wl_display_connect(NULL);
    if (win->wl_display == NULL) {
        return 0;
    }
    win->wl_registry = wl_display_get_registry(win->wl_display);
    if (win->wl_registry == NULL) {
        wl_cleanup(win);
        return 0;
    }
    wl_registry_add_listener(win->wl_registry, &k_wl_reg_listener, win);
    if (wl_display_roundtrip(win->wl_display) < 0 || win->wl_compositor == NULL) {
        wl_cleanup(win);
        return 0;
    }
    win->wl_surface = wl_compositor_create_surface(win->wl_compositor);
    if (win->wl_surface == NULL) {
        wl_cleanup(win);
        return 0;
    }
    win->backend = JONLIB_BACKEND_WAYLAND;
    return 1;
}
#endif

#if JONLIB_HAVE_X11
static int try_init_x11(JonlibLinuxWindow *win, const char *title, uint32_t w, uint32_t h) {
    if (!linux_non_empty_env("DISPLAY")) {
        return 0;
    }
    Display *dpy = XOpenDisplay(NULL);
    if (dpy == NULL) {
        return 0;
    }
    int screen = DefaultScreen(dpy);
    Window root = RootWindow(dpy, screen);
    Window xwin = XCreateSimpleWindow(
        dpy,
        root,
        0,
        0,
        w,
        h,
        0u,
        BlackPixel(dpy, screen),
        BlackPixel(dpy, screen)
    );
    if (title != NULL) {
        XStoreName(dpy, xwin, title);
    }
    Atom wm_delete = XInternAtom(dpy, "WM_DELETE_WINDOW", False);
    XSetWMProtocols(dpy, xwin, &wm_delete, 1);
    XSelectInput(
        dpy,
        xwin,
        KeyPressMask | KeyReleaseMask | ButtonPressMask | ButtonReleaseMask |
            PointerMotionMask | StructureNotifyMask
    );
    XMapWindow(dpy, xwin);
    XFlush(dpy);
    win->x11_display = dpy;
    win->x11_window = xwin;
    win->x11_wm_delete = wm_delete;
    win->backend = JONLIB_BACKEND_X11;
    return 1;
}
#endif

#if JONLIB_HAVE_VULKAN
static void try_init_vulkan(JonlibLinuxWindow *win) {
    VkApplicationInfo app = {
        .sType = VK_STRUCTURE_TYPE_APPLICATION_INFO,
        .pApplicationName = "jonlib",
        .applicationVersion = VK_MAKE_VERSION(0, 1, 0),
        .pEngineName = "jonlib",
        .engineVersion = VK_MAKE_VERSION(0, 1, 0),
        .apiVersion = VK_API_VERSION_1_0,
    };
    VkInstanceCreateInfo ci = {
        .sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO,
        .pApplicationInfo = &app,
    };
    VkInstance inst = VK_NULL_HANDLE;
    if (vkCreateInstance(&ci, NULL, &inst) != VK_SUCCESS || inst == VK_NULL_HANDLE) {
        return;
    }
    uint32_t dev_count = 0u;
    if (vkEnumeratePhysicalDevices(inst, &dev_count, NULL) == VK_SUCCESS && dev_count > 0u) {
        VkPhysicalDevice *devs = calloc(dev_count, sizeof(VkPhysicalDevice));
        if (devs != NULL) {
            uint32_t cap = dev_count;
            uint32_t gfx = 0u;
            if (vkEnumeratePhysicalDevices(inst, &cap, devs) == VK_SUCCESS) {
                for (uint32_t i = 0u; i < cap; i++) {
                    uint32_t qcount = 0u;
                    vkGetPhysicalDeviceQueueFamilyProperties(devs[i], &qcount, NULL);
                    if (qcount == 0u) continue;
                    VkQueueFamilyProperties *qprops = calloc(qcount, sizeof(VkQueueFamilyProperties));
                    if (qprops != NULL) {
                        uint32_t qcap = qcount;
                        vkGetPhysicalDeviceQueueFamilyProperties(devs[i], &qcap, qprops);
                        for (uint32_t q = 0u; q < qcap; q++) {
                            if ((qprops[q].queueFlags & VK_QUEUE_GRAPHICS_BIT) != 0u) {
                                gfx += 1u;
                                break;
                            }
                        }
                        free(qprops);
                    }
                }
            }
            win->vk_device_count = gfx;
            free(devs);
        }
    }
    win->vk_instance = inst;
}
#endif

static int32_t validate_draw_cmds(
    size_t index_count,
    const JonlibLinuxDrawCmd *cmds,
    size_t cmd_count
) {
    for (size_t i = 0u; i < cmd_count; i++) {
        size_t first = (size_t)cmds[i].first_index;
        size_t count = (size_t)cmds[i].index_count;
        if (first > index_count || count > index_count - first) {
            return 0;
        }
    }
    return 1;
}

uint64_t jonlib_linux_window_create(const char *title, uint32_t w, uint32_t h) {
    if (w == 0u || h == 0u) {
        return 0u;
    }
    JonlibLinuxWindow *win = calloc(1u, sizeof(JonlibLinuxWindow));
    if (win == NULL) {
        return 0u;
    }
    win->width = w;
    win->height = h;
    win->backend = JONLIB_BACKEND_HEADLESS;
#if JONLIB_HAVE_JOYSTICK
    for (int i = 0; i < 4; i++) {
        win->js_fds[i] = -1;
    }
#endif

#if JONLIB_HAVE_WAYLAND
    (void)try_init_wayland(win);
#endif
#if JONLIB_HAVE_X11
    if (win->backend == JONLIB_BACKEND_HEADLESS) {
        (void)try_init_x11(win, title, w, h);
    }
#else
    (void)title;
#endif
#if JONLIB_HAVE_VULKAN
    try_init_vulkan(win);
#endif
    return (uint64_t)(uintptr_t)win;
}

void jonlib_linux_window_destroy(uint64_t handle) {
    if (handle == 0u) {
        return;
    }
    JonlibLinuxWindow *win = (JonlibLinuxWindow *)(uintptr_t)handle;
#if JONLIB_HAVE_VULKAN
    if (win->vk_instance != VK_NULL_HANDLE) {
        vkDestroyInstance(win->vk_instance, NULL);
        win->vk_instance = VK_NULL_HANDLE;
    }
#endif
#if JONLIB_HAVE_WAYLAND
    wl_cleanup(win);
#endif
#if JONLIB_HAVE_X11
    if (win->x11_display != NULL) {
        XDestroyWindow(win->x11_display, win->x11_window);
        XCloseDisplay(win->x11_display);
        win->x11_display = NULL;
    }
#endif
#if JONLIB_HAVE_JOYSTICK
    for (int i = 0; i < 4; i++) {
        if (win->js_fds[i] >= 0) {
            (void)close(win->js_fds[i]);
            win->js_fds[i] = -1;
        }
    }
#endif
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
    if (handle == 0u) {
        return 0u;
    }
    JonlibLinuxWindow *win = (JonlibLinuxWindow *)(uintptr_t)handle;

#if JONLIB_HAVE_WAYLAND
    if (win->backend == JONLIB_BACKEND_WAYLAND && win->wl_display != NULL) {
        (void)wl_display_dispatch_pending(win->wl_display);
        (void)wl_display_flush(win->wl_display);
    }
#endif

#if JONLIB_HAVE_X11
    if (win->backend == JONLIB_BACKEND_X11 && win->x11_display != NULL) {
        while (XPending(win->x11_display) > 0) {
            XEvent xev;
            XNextEvent(win->x11_display, &xev);
            switch (xev.type) {
                case KeyPress: {
                    uint32_t kc = xev.xkey.keycode;
                    linux_push_event(win, JONLIB_EV_KEY_DOWN, kc >= 8u ? kc - 8u : kc, 0.0f, 0.0f);
                    break;
                }
                case KeyRelease: {
                    uint32_t kc = xev.xkey.keycode;
                    linux_push_event(win, JONLIB_EV_KEY_UP, kc >= 8u ? kc - 8u : kc, 0.0f, 0.0f);
                    break;
                }
                case ButtonPress: {
                    unsigned int b = xev.xbutton.button;
                    if (b == 4u) {
                        linux_push_event(win, JONLIB_EV_MOUSE_WHEEL, 0u, 0.0f, 1.0f);
                    } else if (b == 5u) {
                        linux_push_event(win, JONLIB_EV_MOUSE_WHEEL, 0u, 0.0f, -1.0f);
                    } else {
                        uint32_t code = (b == 1u) ? 0u : (b == 3u) ? 1u : (b == 2u) ? 2u : (uint32_t)b;
                        linux_push_event(win, JONLIB_EV_MOUSE_DOWN, code, (float)xev.xbutton.x, (float)xev.xbutton.y);
                    }
                    break;
                }
                case ButtonRelease: {
                    unsigned int b = xev.xbutton.button;
                    if (b != 4u && b != 5u) {
                        uint32_t code = (b == 1u) ? 0u : (b == 3u) ? 1u : (b == 2u) ? 2u : (uint32_t)b;
                        linux_push_event(win, JONLIB_EV_MOUSE_UP, code, (float)xev.xbutton.x, (float)xev.xbutton.y);
                    }
                    break;
                }
                case MotionNotify:
                    linux_push_event(win, JONLIB_EV_MOUSE_MOVE, 0u, (float)xev.xmotion.x, (float)xev.xmotion.y);
                    break;
                case ConfigureNotify:
                    if (xev.xconfigure.width > 0 && xev.xconfigure.height > 0) {
                        uint32_t nw = (uint32_t)xev.xconfigure.width;
                        uint32_t nh = (uint32_t)xev.xconfigure.height;
                        if (nw != win->width || nh != win->height) {
                            win->width = nw;
                            win->height = nh;
                            linux_push_event(win, JONLIB_EV_RESIZE, 0u, (float)nw, (float)nh);
                        }
                    }
                    break;
                case ClientMessage:
                    if ((Atom)xev.xclient.data.l[0] == win->x11_wm_delete) {
                        linux_push_event(win, JONLIB_EV_CLOSE, 0u, 0.0f, 0.0f);
                    }
                    break;
                default:
                    break;
            }
        }
    }
#endif

    if (out_events == NULL || cap == 0u) {
        return 0u;
    }
    uint32_t n = 0u;
    while (win->ev_count > 0u && (size_t)n < cap) {
        out_events[n] = win->events[win->ev_head];
        win->ev_head = (win->ev_head + 1u) % JONLIB_LINUX_EV_CAP;
        win->ev_count -= 1u;
        n += 1u;
    }
    return n;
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
    if (handle == 0u) return 0;
    if (vert_count == 0u || index_count == 0u || cmd_count == 0u) return 1;
    if (verts == NULL || indices == NULL || cmds == NULL) return 0;
    return validate_draw_cmds(index_count, cmds, cmd_count);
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
    if (handle == 0u) return 0;
    if (vert_count == 0u || index_count == 0u || cmd_count == 0u) return 1;
    if (verts == NULL || indices == NULL || cmds == NULL || uniforms == NULL) return 0;
    return validate_draw_cmds(index_count, cmds, cmd_count);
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

    if (!headless_null) {
#if JONLIB_HAVE_PULSE
        pa_sample_spec spec = {
            .format = PA_SAMPLE_FLOAT32LE,
            .rate = sr,
            .channels = 2,
        };
        int pa_err = 0;
        ac->pa = pa_simple_new(NULL, "jonlib", PA_STREAM_PLAYBACK, NULL, "audio", &spec, NULL, NULL, &pa_err);
        if (ac->pa != NULL) {
            ac->audio_live = 1;
        }
#endif
#if JONLIB_HAVE_ALSA
        if (!ac->audio_live) {
            snd_pcm_t *pcm = NULL;
            if (snd_pcm_open(&pcm, "default", SND_PCM_STREAM_PLAYBACK, SND_PCM_NONBLOCK) == 0 && pcm != NULL) {
                if (snd_pcm_set_params(
                        pcm,
                        SND_PCM_FORMAT_FLOAT_LE,
                        SND_PCM_ACCESS_RW_INTERLEAVED,
                        2u,
                        sr,
                        1,
                        50000u
                    ) == 0) {
                    ac->alsa = pcm;
                    ac->audio_live = 1;
                } else {
                    snd_pcm_close(pcm);
                }
            }
        }
#endif
    }
    return (uint64_t)(uintptr_t)ac;
}

void jonlib_linux_audio_destroy(uint64_t handle) {
    if (handle == 0u) {
        return;
    }
    JonlibLinuxAudio *ac = (JonlibLinuxAudio *)(uintptr_t)handle;
#if JONLIB_HAVE_PULSE
    if (ac->pa != NULL) {
        pa_simple_free(ac->pa);
        ac->pa = NULL;
    }
#endif
#if JONLIB_HAVE_ALSA
    if (ac->alsa != NULL) {
        snd_pcm_close(ac->alsa);
        ac->alsa = NULL;
    }
#endif
    ac->audio_live = 0;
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

#if JONLIB_HAVE_PULSE
    if (ac->audio_live && ac->pa != NULL) {
        int pa_err = 0;
        size_t bytes = (size_t)req * 2u * sizeof(float);
        if (pa_simple_write(ac->pa, pcm, bytes, &pa_err) >= 0) {
            return req;
        }
        return 0u;
    }
#endif
#if JONLIB_HAVE_ALSA
    if (ac->audio_live && ac->alsa != NULL) {
        snd_pcm_sframes_t written = snd_pcm_writei(ac->alsa, pcm, (snd_pcm_uframes_t)req);
        if (written == -EPIPE) {
            (void)snd_pcm_prepare(ac->alsa);
            written = snd_pcm_writei(ac->alsa, pcm, (snd_pcm_uframes_t)req);
        }
        if (written == -EAGAIN) {
            return 0u;
        }
        return written > 0 ? (uint32_t)written : 0u;
    }
#endif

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

int32_t jonlib_linux_audio_is_live(uint64_t handle) {
    if (handle == 0u) return 0;
    return ((JonlibLinuxAudio *)(uintptr_t)handle)->audio_live;
}

int32_t jonlib_linux_has_wayland(void) { return JONLIB_HAVE_WAYLAND; }
int32_t jonlib_linux_has_x11(void) { return JONLIB_HAVE_X11; }
int32_t jonlib_linux_has_vulkan(void) { return JONLIB_HAVE_VULKAN; }
int32_t jonlib_linux_has_pulse(void) { return JONLIB_HAVE_PULSE; }
int32_t jonlib_linux_has_alsa(void) { return JONLIB_HAVE_ALSA; }

uint32_t jonlib_linux_window_backend(uint64_t handle) {
    if (handle == 0u) return JONLIB_BACKEND_HEADLESS;
    return ((JonlibLinuxWindow *)(uintptr_t)handle)->backend;
}

uint32_t jonlib_linux_vulkan_devices(uint64_t handle) {
    if (handle == 0u) return 0u;
    return ((JonlibLinuxWindow *)(uintptr_t)handle)->vk_device_count;
}

uint32_t jonlib_linux_poll_gamepads(uint64_t handle, JonlibLinuxGamepad *out_pads, size_t cap) {
    if (handle == 0u || out_pads == NULL || cap == 0u) {
        return 0u;
    }
    size_t max_pads = cap < 4u ? cap : 4u;
    memset(out_pads, 0, max_pads * sizeof(JonlibLinuxGamepad));
#if JONLIB_HAVE_JOYSTICK
    JonlibLinuxWindow *win = (JonlibLinuxWindow *)(uintptr_t)handle;
    uint32_t count = 0u;
    for (size_t i = 0u; i < max_pads; i++) {
        if (win->js_fds[i] < 0) {
            char path[32];
            (void)snprintf(path, sizeof(path), "/dev/input/js%zu", i);
            int fd = open(path, O_RDONLY | O_NONBLOCK);
            if (fd >= 0) {
                win->js_fds[i] = fd;
                memset(&win->js_state[i], 0, sizeof(JonlibLinuxGamepad));
                win->js_state[i].connected = 1u;
                char namebuf[64];
                memset(namebuf, 0, sizeof(namebuf));
                if (ioctl(fd, JSIOCGNAME(63), namebuf) >= 0) {
                    memcpy(win->js_state[i].name, namebuf, 63u);
                }
            }
        }
        if (win->js_fds[i] >= 0) {
            struct js_event ev;
            errno = 0;
            ssize_t n = 0;
            while ((n = read(win->js_fds[i], &ev, sizeof(ev))) == (ssize_t)sizeof(ev)) {
                uint8_t t = ev.type & (uint8_t)~JS_EVENT_INIT;
                if (t == JS_EVENT_BUTTON && ev.number < 16u) {
                    win->js_state[i].buttons[ev.number] = ev.value != 0 ? 1u : 0u;
                } else if (t == JS_EVENT_AXIS && ev.number < 6u) {
                    float v = (float)ev.value / 32767.0f;
                    if (v < -1.0f) v = -1.0f;
                    if (v > 1.0f) v = 1.0f;
                    win->js_state[i].axes[ev.number] = v;
                }
                errno = 0;
            }
            if (n < 0 && errno != EAGAIN && errno != EWOULDBLOCK) {
                (void)close(win->js_fds[i]);
                win->js_fds[i] = -1;
                win->js_state[i].connected = 0u;
            }
            if (win->js_state[i].connected) {
                out_pads[i] = win->js_state[i];
                count += 1u;
            }
        }
    }
    return count;
#else
    (void)handle;
    return 0u;
#endif
}

#ifndef FLETCH_XDG_SHELL_H
#define FLETCH_XDG_SHELL_H

#if defined(FLETCH_HAVE_WAYLAND) && FLETCH_HAVE_WAYLAND

#include <wayland-client.h>

// Minimal stable xdg-shell v1 client protocol definitions (matches xdg-shell.xml)
// so fletch_linux compiles without requiring build-time wayland-scanner.

struct xdg_wm_base;
struct xdg_positioner;
struct xdg_surface;
struct xdg_toplevel;
struct xdg_popup;

struct xdg_wm_base_listener {
    void (*ping)(void *data, struct xdg_wm_base *wm_base, uint32_t serial);
};

struct xdg_surface_listener {
    void (*configure)(void *data, struct xdg_surface *surface, uint32_t serial);
};

struct xdg_toplevel_listener {
    void (*configure)(
        void *data,
        struct xdg_toplevel *toplevel,
        int32_t width,
        int32_t height,
        struct wl_array *states
    );
    void (*close)(void *data, struct xdg_toplevel *toplevel);
};

static const struct wl_interface fletch_xdg_wm_base_interface;
static const struct wl_interface fletch_xdg_surface_interface;
static const struct wl_interface fletch_xdg_toplevel_interface;
static const struct wl_interface fletch_wp_cursor_shape_manager_v1_interface;
static const struct wl_interface fletch_wp_cursor_shape_device_v1_interface;
static const struct wl_interface fletch_zwp_text_input_manager_v3_interface;
static const struct wl_interface fletch_zwp_text_input_v3_interface;

static const struct wl_interface *fletch_xdg_types[24] = {
    NULL,
    NULL,
    NULL,
    NULL,
    NULL,
    &fletch_xdg_surface_interface,
    &wl_surface_interface,
    &fletch_xdg_toplevel_interface,
    NULL,
    &fletch_xdg_surface_interface,
    NULL,
    &fletch_xdg_toplevel_interface,
    &wl_seat_interface,
    NULL,
    NULL,
    &wl_output_interface,
    &fletch_wp_cursor_shape_device_v1_interface,
    &wl_pointer_interface,
    &fletch_zwp_text_input_v3_interface,
    &wl_seat_interface,
    &wl_surface_interface,
    NULL,
    NULL,
    NULL,
};

static const struct wl_message fletch_xdg_wm_base_requests[] = {
    { "destroy", "", fletch_xdg_types + 0 },
    { "create_positioner", "n", fletch_xdg_types + 4 },
    { "get_xdg_surface", "no", fletch_xdg_types + 5 },
    { "pong", "u", fletch_xdg_types + 0 },
};

static const struct wl_message fletch_xdg_wm_base_events[] = {
    { "ping", "u", fletch_xdg_types + 0 },
};

static const struct wl_interface fletch_xdg_wm_base_interface = {
    "xdg_wm_base", 1,
    4, fletch_xdg_wm_base_requests,
    1, fletch_xdg_wm_base_events,
};

static const struct wl_message fletch_xdg_surface_requests[] = {
    { "destroy", "", fletch_xdg_types + 0 },
    { "get_toplevel", "n", fletch_xdg_types + 7 },
    { "get_popup", "n?oo", fletch_xdg_types + 8 },
    { "set_window_geometry", "iiii", fletch_xdg_types + 0 },
    { "ack_configure", "u", fletch_xdg_types + 0 },
};

static const struct wl_message fletch_xdg_surface_events[] = {
    { "configure", "u", fletch_xdg_types + 0 },
};

static const struct wl_interface fletch_xdg_surface_interface = {
    "xdg_surface", 1,
    5, fletch_xdg_surface_requests,
    1, fletch_xdg_surface_events,
};

static const struct wl_message fletch_xdg_toplevel_requests[] = {
    { "destroy", "", fletch_xdg_types + 0 },
    { "set_parent", "?o", fletch_xdg_types + 11 },
    { "set_title", "s", fletch_xdg_types + 0 },
    { "set_app_id", "s", fletch_xdg_types + 0 },
    { "show_window_menu", "ouii", fletch_xdg_types + 12 },
    { "move", "ou", fletch_xdg_types + 12 },
    { "resize", "ouu", fletch_xdg_types + 12 },
    { "set_max_size", "ii", fletch_xdg_types + 0 },
    { "set_min_size", "ii", fletch_xdg_types + 0 },
    { "set_maximized", "", fletch_xdg_types + 0 },
    { "unset_maximized", "", fletch_xdg_types + 0 },
    { "set_fullscreen", "?o", fletch_xdg_types + 15 },
    { "unset_fullscreen", "", fletch_xdg_types + 0 },
    { "set_minimized", "", fletch_xdg_types + 0 },
};

static const struct wl_message fletch_xdg_toplevel_events[] = {
    { "configure", "iia", fletch_xdg_types + 0 },
    { "close", "", fletch_xdg_types + 0 },
};

static const struct wl_interface fletch_xdg_toplevel_interface = {
    "xdg_toplevel", 1,
    14, fletch_xdg_toplevel_requests,
    2, fletch_xdg_toplevel_events,
};

static inline void fletch_xdg_init_types(void) {
    (void)fletch_xdg_types;
}

static inline int fletch_xdg_wm_base_add_listener(
    struct xdg_wm_base *wm,
    const struct xdg_wm_base_listener *listener,
    void *data
) {
    return wl_proxy_add_listener((struct wl_proxy *)wm, (void (**)(void))listener, data);
}

static inline void fletch_xdg_wm_base_pong(struct xdg_wm_base *wm, uint32_t serial) {
    wl_proxy_marshal((struct wl_proxy *)wm, 3u, serial);
}

static inline struct xdg_surface *fletch_xdg_wm_base_get_xdg_surface(
    struct xdg_wm_base *wm,
    struct wl_surface *surface
) {
    struct wl_proxy *id = wl_proxy_marshal_constructor(
        (struct wl_proxy *)wm,
        2u,
        &fletch_xdg_surface_interface,
        NULL,
        surface
    );
    return (struct xdg_surface *)id;
}

static inline void fletch_xdg_wm_base_destroy(struct xdg_wm_base *wm) {
    wl_proxy_marshal((struct wl_proxy *)wm, 0u);
    wl_proxy_destroy((struct wl_proxy *)wm);
}

static inline int fletch_xdg_surface_add_listener(
    struct xdg_surface *surf,
    const struct xdg_surface_listener *listener,
    void *data
) {
    return wl_proxy_add_listener((struct wl_proxy *)surf, (void (**)(void))listener, data);
}

static inline struct xdg_toplevel *fletch_xdg_surface_get_toplevel(struct xdg_surface *surf) {
    struct wl_proxy *id = wl_proxy_marshal_constructor(
        (struct wl_proxy *)surf,
        1u,
        &fletch_xdg_toplevel_interface,
        NULL
    );
    return (struct xdg_toplevel *)id;
}

static inline void fletch_xdg_surface_ack_configure(struct xdg_surface *surf, uint32_t serial) {
    wl_proxy_marshal((struct wl_proxy *)surf, 4u, serial);
}

static inline void fletch_xdg_surface_destroy(struct xdg_surface *surf) {
    wl_proxy_marshal((struct wl_proxy *)surf, 0u);
    wl_proxy_destroy((struct wl_proxy *)surf);
}

static inline int fletch_xdg_toplevel_add_listener(
    struct xdg_toplevel *tl,
    const struct xdg_toplevel_listener *listener,
    void *data
) {
    return wl_proxy_add_listener((struct wl_proxy *)tl, (void (**)(void))listener, data);
}

static inline void fletch_xdg_toplevel_set_title(struct xdg_toplevel *tl, const char *title) {
    wl_proxy_marshal((struct wl_proxy *)tl, 2u, title);
}

static inline void fletch_xdg_toplevel_set_app_id(struct xdg_toplevel *tl, const char *app_id) {
    wl_proxy_marshal((struct wl_proxy *)tl, 3u, app_id);
}

static inline void fletch_xdg_toplevel_set_fullscreen(struct xdg_toplevel *tl, struct wl_output *out) {
    wl_proxy_marshal((struct wl_proxy *)tl, 11u, out);
}

static inline void fletch_xdg_toplevel_unset_fullscreen(struct xdg_toplevel *tl) {
    wl_proxy_marshal((struct wl_proxy *)tl, 12u);
}

static inline void fletch_xdg_toplevel_destroy(struct xdg_toplevel *tl) {
    wl_proxy_marshal((struct wl_proxy *)tl, 0u);
    wl_proxy_destroy((struct wl_proxy *)tl);
}

// --- cursor-shape-v1 (wp_cursor_shape_manager_v1 / wp_cursor_shape_device_v1) ---

struct wp_cursor_shape_manager_v1;
struct wp_cursor_shape_device_v1;

static const struct wl_message fletch_wp_cursor_shape_mgr_requests[] = {
    { "destroy", "", fletch_xdg_types + 0 },
    { "get_pointer", "no", fletch_xdg_types + 16 },
    { "get_tablet_tool_v2", "no", fletch_xdg_types + 0 },
};

static const struct wl_interface fletch_wp_cursor_shape_manager_v1_interface = {
    "wp_cursor_shape_manager_v1", 1,
    3, fletch_wp_cursor_shape_mgr_requests,
    0, NULL,
};

static const struct wl_message fletch_wp_cursor_shape_dev_requests[] = {
    { "destroy", "", fletch_xdg_types + 0 },
    { "set_shape", "uu", fletch_xdg_types + 0 },
};

static const struct wl_interface fletch_wp_cursor_shape_device_v1_interface = {
    "wp_cursor_shape_device_v1", 1,
    2, fletch_wp_cursor_shape_dev_requests,
    0, NULL,
};

static inline struct wp_cursor_shape_device_v1 *fletch_wp_cursor_shape_mgr_get_pointer(
    struct wp_cursor_shape_manager_v1 *mgr,
    struct wl_pointer *ptr
) {
    struct wl_proxy *id = wl_proxy_marshal_constructor(
        (struct wl_proxy *)mgr,
        1u,
        &fletch_wp_cursor_shape_device_v1_interface,
        NULL,
        ptr
    );
    return (struct wp_cursor_shape_device_v1 *)id;
}

static inline void fletch_wp_cursor_shape_mgr_destroy(struct wp_cursor_shape_manager_v1 *mgr) {
    wl_proxy_marshal((struct wl_proxy *)mgr, 0u);
    wl_proxy_destroy((struct wl_proxy *)mgr);
}

static inline void fletch_wp_cursor_shape_dev_set_shape(
    struct wp_cursor_shape_device_v1 *dev,
    uint32_t serial,
    uint32_t shape
) {
    wl_proxy_marshal((struct wl_proxy *)dev, 1u, serial, shape);
}

static inline void fletch_wp_cursor_shape_dev_destroy(struct wp_cursor_shape_device_v1 *dev) {
    wl_proxy_marshal((struct wl_proxy *)dev, 0u);
    wl_proxy_destroy((struct wl_proxy *)dev);
}

// --- text-input-unstable-v3 (zwp_text_input_manager_v3 / zwp_text_input_v3) ---

struct zwp_text_input_manager_v3;
struct zwp_text_input_v3;

struct zwp_text_input_v3_listener {
    void (*enter)(void *data, struct zwp_text_input_v3 *ti, struct wl_surface *surface);
    void (*leave)(void *data, struct zwp_text_input_v3 *ti, struct wl_surface *surface);
    void (*preedit_string)(void *data, struct zwp_text_input_v3 *ti, const char *text, int32_t cursor_begin, int32_t cursor_end);
    void (*commit_string)(void *data, struct zwp_text_input_v3 *ti, const char *text);
    void (*delete_surrounding_text)(void *data, struct zwp_text_input_v3 *ti, uint32_t before_length, uint32_t after_length);
    void (*done)(void *data, struct zwp_text_input_v3 *ti, uint32_t serial);
};

static const struct wl_message fletch_zwp_ti_mgr_requests[] = {
    { "destroy", "", fletch_xdg_types + 0 },
    { "get_text_input", "no", fletch_xdg_types + 18 },
};

static const struct wl_interface fletch_zwp_text_input_manager_v3_interface = {
    "zwp_text_input_manager_v3", 1,
    2, fletch_zwp_ti_mgr_requests,
    0, NULL,
};

static const struct wl_message fletch_zwp_ti_requests[] = {
    { "destroy", "", fletch_xdg_types + 0 },
    { "enable", "", fletch_xdg_types + 0 },
    { "disable", "", fletch_xdg_types + 0 },
    { "set_surrounding_text", "sii", fletch_xdg_types + 0 },
    { "set_text_change_cause", "u", fletch_xdg_types + 0 },
    { "set_content_type", "uu", fletch_xdg_types + 0 },
    { "set_cursor_rectangle", "iiii", fletch_xdg_types + 0 },
    { "commit", "", fletch_xdg_types + 0 },
};

static const struct wl_message fletch_zwp_ti_events[] = {
    { "enter", "o", fletch_xdg_types + 20 },
    { "leave", "o", fletch_xdg_types + 20 },
    { "preedit_string", "?sii", fletch_xdg_types + 0 },
    { "commit_string", "?s", fletch_xdg_types + 0 },
    { "delete_surrounding_text", "uu", fletch_xdg_types + 0 },
    { "done", "u", fletch_xdg_types + 0 },
};

static const struct wl_interface fletch_zwp_text_input_v3_interface = {
    "zwp_text_input_v3", 1,
    8, fletch_zwp_ti_requests,
    6, fletch_zwp_ti_events,
};

static inline struct zwp_text_input_v3 *fletch_zwp_ti_mgr_get_text_input(
    struct zwp_text_input_manager_v3 *mgr,
    struct wl_seat *seat
) {
    struct wl_proxy *id = wl_proxy_marshal_constructor(
        (struct wl_proxy *)mgr,
        1u,
        &fletch_zwp_text_input_v3_interface,
        NULL,
        seat
    );
    return (struct zwp_text_input_v3 *)id;
}

static inline void fletch_zwp_ti_mgr_destroy(struct zwp_text_input_manager_v3 *mgr) {
    wl_proxy_marshal((struct wl_proxy *)mgr, 0u);
    wl_proxy_destroy((struct wl_proxy *)mgr);
}

static inline int fletch_zwp_ti_add_listener(
    struct zwp_text_input_v3 *ti,
    const struct zwp_text_input_v3_listener *listener,
    void *data
) {
    return wl_proxy_add_listener((struct wl_proxy *)ti, (void (**)(void))listener, data);
}

static inline void fletch_zwp_ti_enable(struct zwp_text_input_v3 *ti) {
    wl_proxy_marshal((struct wl_proxy *)ti, 1u);
}

static inline void fletch_zwp_ti_disable(struct zwp_text_input_v3 *ti) {
    wl_proxy_marshal((struct wl_proxy *)ti, 2u);
}

static inline void fletch_zwp_ti_commit(struct zwp_text_input_v3 *ti) {
    wl_proxy_marshal((struct wl_proxy *)ti, 7u);
}

static inline void fletch_zwp_ti_destroy(struct zwp_text_input_v3 *ti) {
    wl_proxy_marshal((struct wl_proxy *)ti, 0u);
    wl_proxy_destroy((struct wl_proxy *)ti);
}

#endif // FLETCH_HAVE_WAYLAND

#endif // FLETCH_XDG_SHELL_H

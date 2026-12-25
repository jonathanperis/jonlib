#ifndef JONLIB_XDG_SHELL_H
#define JONLIB_XDG_SHELL_H

#if defined(JONLIB_HAVE_WAYLAND) && JONLIB_HAVE_WAYLAND

#include <wayland-client.h>

// Minimal stable xdg-shell v1 client protocol definitions (matches xdg-shell.xml)
// so jonlib_linux compiles without requiring build-time wayland-scanner.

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

static const struct wl_interface *jonlib_xdg_types[14];

static const struct wl_message jonlib_xdg_wm_base_requests[] = {
    { "destroy", "", jonlib_xdg_types + 0 },
    { "create_positioner", "n", jonlib_xdg_types + 4 },
    { "get_xdg_surface", "no", jonlib_xdg_types + 5 },
    { "pong", "u", jonlib_xdg_types + 0 },
};

static const struct wl_message jonlib_xdg_wm_base_events[] = {
    { "ping", "u", jonlib_xdg_types + 0 },
};

static const struct wl_interface jonlib_xdg_wm_base_interface = {
    "xdg_wm_base", 1,
    4, jonlib_xdg_wm_base_requests,
    1, jonlib_xdg_wm_base_events,
};

static const struct wl_message jonlib_xdg_surface_requests[] = {
    { "destroy", "", jonlib_xdg_types + 0 },
    { "get_toplevel", "n", jonlib_xdg_types + 7 },
    { "get_popup", "n?oo", jonlib_xdg_types + 8 },
    { "set_window_geometry", "iiii", jonlib_xdg_types + 0 },
    { "ack_configure", "u", jonlib_xdg_types + 0 },
};

static const struct wl_message jonlib_xdg_surface_events[] = {
    { "configure", "u", jonlib_xdg_types + 0 },
};

static const struct wl_interface jonlib_xdg_surface_interface = {
    "xdg_surface", 1,
    5, jonlib_xdg_surface_requests,
    1, jonlib_xdg_surface_events,
};

static const struct wl_message jonlib_xdg_toplevel_requests[] = {
    { "destroy", "", jonlib_xdg_types + 0 },
    { "set_parent", "?o", jonlib_xdg_types + 11 },
    { "set_title", "s", jonlib_xdg_types + 0 },
    { "set_app_id", "s", jonlib_xdg_types + 0 },
    { "show_window_menu", "ouii", jonlib_xdg_types + 12 },
    { "move", "ou", jonlib_xdg_types + 12 },
    { "resize", "ouu", jonlib_xdg_types + 12 },
    { "set_max_size", "ii", jonlib_xdg_types + 0 },
    { "set_min_size", "ii", jonlib_xdg_types + 0 },
    { "set_maximized", "", jonlib_xdg_types + 0 },
    { "unset_maximized", "", jonlib_xdg_types + 0 },
    { "set_fullscreen", "?o", jonlib_xdg_types + 0 },
    { "unset_fullscreen", "", jonlib_xdg_types + 0 },
    { "set_minimized", "", jonlib_xdg_types + 0 },
};

static const struct wl_message jonlib_xdg_toplevel_events[] = {
    { "configure", "iia", jonlib_xdg_types + 0 },
    { "close", "", jonlib_xdg_types + 0 },
};

static const struct wl_interface jonlib_xdg_toplevel_interface = {
    "xdg_toplevel", 1,
    14, jonlib_xdg_toplevel_requests,
    2, jonlib_xdg_toplevel_events,
};

static inline void jonlib_xdg_init_types(void) {
    jonlib_xdg_types[0] = NULL;
    jonlib_xdg_types[1] = NULL;
    jonlib_xdg_types[2] = NULL;
    jonlib_xdg_types[3] = NULL;
    jonlib_xdg_types[4] = NULL;
    jonlib_xdg_types[5] = &jonlib_xdg_surface_interface;
    jonlib_xdg_types[6] = &wl_surface_interface;
    jonlib_xdg_types[7] = &jonlib_xdg_toplevel_interface;
    jonlib_xdg_types[8] = NULL;
    jonlib_xdg_types[9] = &jonlib_xdg_surface_interface;
    jonlib_xdg_types[10] = NULL;
    jonlib_xdg_types[11] = &jonlib_xdg_toplevel_interface;
    jonlib_xdg_types[12] = &wl_seat_interface;
    jonlib_xdg_types[13] = NULL;
}

static inline int jonlib_xdg_wm_base_add_listener(
    struct xdg_wm_base *wm,
    const struct xdg_wm_base_listener *listener,
    void *data
) {
    return wl_proxy_add_listener((struct wl_proxy *)wm, (void (**)(void))listener, data);
}

static inline void jonlib_xdg_wm_base_pong(struct xdg_wm_base *wm, uint32_t serial) {
    wl_proxy_marshal((struct wl_proxy *)wm, 3u, serial);
}

static inline struct xdg_surface *jonlib_xdg_wm_base_get_xdg_surface(
    struct xdg_wm_base *wm,
    struct wl_surface *surface
) {
    struct wl_proxy *id = wl_proxy_marshal_constructor(
        (struct wl_proxy *)wm,
        2u,
        &jonlib_xdg_surface_interface,
        NULL,
        surface
    );
    return (struct xdg_surface *)id;
}

static inline void jonlib_xdg_wm_base_destroy(struct xdg_wm_base *wm) {
    wl_proxy_marshal((struct wl_proxy *)wm, 0u);
    wl_proxy_destroy((struct wl_proxy *)wm);
}

static inline int jonlib_xdg_surface_add_listener(
    struct xdg_surface *surf,
    const struct xdg_surface_listener *listener,
    void *data
) {
    return wl_proxy_add_listener((struct wl_proxy *)surf, (void (**)(void))listener, data);
}

static inline struct xdg_toplevel *jonlib_xdg_surface_get_toplevel(struct xdg_surface *surf) {
    struct wl_proxy *id = wl_proxy_marshal_constructor(
        (struct wl_proxy *)surf,
        1u,
        &jonlib_xdg_toplevel_interface,
        NULL
    );
    return (struct xdg_toplevel *)id;
}

static inline void jonlib_xdg_surface_ack_configure(struct xdg_surface *surf, uint32_t serial) {
    wl_proxy_marshal((struct wl_proxy *)surf, 4u, serial);
}

static inline void jonlib_xdg_surface_destroy(struct xdg_surface *surf) {
    wl_proxy_marshal((struct wl_proxy *)surf, 0u);
    wl_proxy_destroy((struct wl_proxy *)surf);
}

static inline int jonlib_xdg_toplevel_add_listener(
    struct xdg_toplevel *tl,
    const struct xdg_toplevel_listener *listener,
    void *data
) {
    return wl_proxy_add_listener((struct wl_proxy *)tl, (void (**)(void))listener, data);
}

static inline void jonlib_xdg_toplevel_set_title(struct xdg_toplevel *tl, const char *title) {
    wl_proxy_marshal((struct wl_proxy *)tl, 2u, title);
}

static inline void jonlib_xdg_toplevel_set_app_id(struct xdg_toplevel *tl, const char *app_id) {
    wl_proxy_marshal((struct wl_proxy *)tl, 3u, app_id);
}

static inline void jonlib_xdg_toplevel_destroy(struct xdg_toplevel *tl) {
    wl_proxy_marshal((struct wl_proxy *)tl, 0u);
    wl_proxy_destroy((struct wl_proxy *)tl);
}

#endif // JONLIB_HAVE_WAYLAND

#endif // JONLIB_XDG_SHELL_H

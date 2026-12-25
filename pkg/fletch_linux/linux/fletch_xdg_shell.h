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

static const struct wl_interface *fletch_xdg_types[16] = {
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
    { "set_fullscreen", "?o", fletch_xdg_types + 0 },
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

static inline void fletch_xdg_toplevel_destroy(struct xdg_toplevel *tl) {
    wl_proxy_marshal((struct wl_proxy *)tl, 0u);
    wl_proxy_destroy((struct wl_proxy *)tl);
}

#endif // FLETCH_HAVE_WAYLAND

#endif // FLETCH_XDG_SHELL_H

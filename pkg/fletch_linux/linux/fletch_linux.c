#define _POSIX_C_SOURCE 200809L
// Linux backend shim (Wayland/X11 + Vulkan probe + PulseAudio/ALSA).
// Optional desktop headers are probed via `__has_include` and emitted through ELF `.deplibs`
// so headless CI builds stay clean while full desktop environments get live backends.
#include <dlfcn.h>
#include <errno.h>
#include <fcntl.h>
#include <locale.h>
#include <math.h>
#include <poll.h>
#include <pthread.h>
#include <signal.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#if defined(__ELF__) && (defined(__clang__) || defined(__GNUC__))
#define FLETCH_LINUX_DEP_LIB(lib) \
    __asm__(".section .deplibs,\"MS\",%0x6fff4c04,1\n.asciz \"" lib "\"\n.previous")
#else
#define FLETCH_LINUX_DEP_LIB(lib) extern int fletch_linux_deplib_unused(void)
#endif

#if defined(__has_include)
#if __has_include(<wayland-client.h>)
#define FLETCH_HAVE_WAYLAND 1
#include <unistd.h>
#include <wayland-client.h>
FLETCH_LINUX_DEP_LIB("wayland-client");
#endif
#if __has_include(<xkbcommon/xkbcommon.h>) && __has_include(<sys/mman.h>)
#define FLETCH_HAVE_XKB 1
#include <sys/mman.h>
#include <xkbcommon/xkbcommon.h>
FLETCH_LINUX_DEP_LIB("xkbcommon");
#endif
#if __has_include(<X11/Xlib.h>) && __has_include(<X11/keysym.h>)
#define FLETCH_HAVE_X11 1
#include <X11/Xlib.h>
#include <X11/keysym.h>
#if __has_include(<X11/cursorfont.h>)
#include <X11/cursorfont.h>
#define FLETCH_HAVE_X11_CURSORFONT 1
#endif
#if __has_include(<X11/Xatom.h>)
#include <X11/Xatom.h>
#define FLETCH_HAVE_X11_XATOM 1
#endif
#if __has_include(<X11/Xutil.h>)
#include <X11/Xutil.h>
#define FLETCH_HAVE_X11_XUTIL 1
#endif
#if __has_include(<X11/XKBlib.h>)
#include <X11/XKBlib.h>
#define FLETCH_HAVE_X11_XKB 1
#endif
FLETCH_LINUX_DEP_LIB("X11");
#endif
#if __has_include(<vulkan/vulkan.h>)
#define FLETCH_HAVE_VULKAN 1
#if FLETCH_HAVE_WAYLAND
#define VK_USE_PLATFORM_WAYLAND_KHR 1
#endif
#if FLETCH_HAVE_X11
#define VK_USE_PLATFORM_XLIB_KHR 1
#endif
#include <vulkan/vulkan.h>
FLETCH_LINUX_DEP_LIB("vulkan");
#endif
#if __has_include(<shaderc/shaderc.h>)
#define FLETCH_HAVE_SHADERC 1
#include <shaderc/shaderc.h>
FLETCH_LINUX_DEP_LIB("shaderc");
#endif
#if __has_include(<pulse/simple.h>) && __has_include(<pulse/error.h>)
#define FLETCH_HAVE_PULSE 1
#include <pulse/simple.h>
#include <pulse/error.h>
FLETCH_LINUX_DEP_LIB("pulse-simple");
FLETCH_LINUX_DEP_LIB("pulse");
#endif
#if __has_include(<alsa/asoundlib.h>)
#define FLETCH_HAVE_ALSA 1
#include <alsa/asoundlib.h>
FLETCH_LINUX_DEP_LIB("asound");
#endif
#if __has_include(<linux/joystick.h>) && __has_include(<sys/ioctl.h>) && __has_include(<fcntl.h>) && __has_include(<unistd.h>)
#define FLETCH_HAVE_JOYSTICK 1
#include <fcntl.h>
#include <linux/joystick.h>
#if __has_include(<linux/input-event-codes.h>)
#include <linux/input-event-codes.h>
#define FLETCH_HAVE_INPUT_CODES 1
#endif
#if __has_include(<linux/input.h>) && __has_include(<dirent.h>)
#include <dirent.h>
#include <linux/input.h>
#define FLETCH_HAVE_FF_RUMBLE 1
#endif
#include <stdio.h>
#include <sys/ioctl.h>
#include <unistd.h>
#endif
#endif

#ifndef FLETCH_HAVE_JOYSTICK
#define FLETCH_HAVE_JOYSTICK 0
#endif

#ifndef FLETCH_HAVE_FF_RUMBLE
#define FLETCH_HAVE_FF_RUMBLE 0
#endif

#ifndef FLETCH_HAVE_WAYLAND
#define FLETCH_HAVE_WAYLAND 0
#endif
#ifndef FLETCH_HAVE_XKB
#define FLETCH_HAVE_XKB 0
#endif
#ifndef FLETCH_HAVE_X11
#define FLETCH_HAVE_X11 0
#endif
#ifndef FLETCH_HAVE_VULKAN
#define FLETCH_HAVE_VULKAN 0
#endif
#ifndef FLETCH_HAVE_SHADERC
#define FLETCH_HAVE_SHADERC 0
#endif
#define FLETCH_HAVE_VK_RENDER (FLETCH_HAVE_VULKAN && FLETCH_HAVE_SHADERC)
#ifndef FLETCH_HAVE_PULSE
#define FLETCH_HAVE_PULSE 0
#endif
#ifndef FLETCH_HAVE_ALSA
#define FLETCH_HAVE_ALSA 0
#endif

#include "fletch_linux.h"
#if FLETCH_HAVE_WAYLAND
#include "fletch_xdg_shell.h"
#endif

#define FLETCH_LINUX_EV_CAP 512u
#define FLETCH_EV_KEY_DOWN 1u
#define FLETCH_EV_KEY_UP 2u
#define FLETCH_EV_MOUSE_DOWN 3u
#define FLETCH_EV_MOUSE_UP 4u
#define FLETCH_EV_MOUSE_MOVE 5u
#define FLETCH_EV_MOUSE_WHEEL 6u
#define FLETCH_EV_RESIZE 7u
#define FLETCH_EV_CLOSE 8u
#define FLETCH_EV_CHAR 9u
#define FLETCH_EV_TOUCH_DOWN 10u
#define FLETCH_EV_TOUCH_UP 11u
#define FLETCH_EV_TOUCH_MOVE 12u
#define FLETCH_EV_TOUCH_CANCEL 13u
#define FLETCH_EV_KEY_REPEAT 14u

#define FLETCH_BACKEND_HEADLESS 0u
#define FLETCH_BACKEND_WAYLAND 1u
#define FLETCH_BACKEND_X11 2u

#if FLETCH_HAVE_VK_RENDER
typedef struct FletchVkTexSlot {
    VkImage image;
    VkDeviceMemory memory;
    VkImageView view;
    VkDescriptorSet desc;
    VkImageLayout layout;
    uint32_t width;
    uint32_t height;
    uint32_t mip_levels;
    uint32_t gen;
    uint32_t alive;
    uint8_t filter; // 0=Point, 1=Bilinear, 2=Trilinear
    uint8_t wrap;   // 0=Clamp, 1=Repeat
    uint8_t rt_owned;
    uint8_t is_depth;
    uint8_t is_compressed;
    uint8_t aniso;
    uint8_t is_srgb;
} FletchVkTexSlot;

typedef struct FletchVkMeshSlot {
    VkBuffer vbuf;
    VkDeviceMemory vmem;
    VkBuffer ibuf;
    VkDeviceMemory imem;
    size_t vbuf_cap;
    size_t ibuf_cap;
    uint32_t vert_count;
    uint32_t index_count;
    uint32_t gen;
    uint32_t alive;
} FletchVkMeshSlot;

typedef struct FletchVkRtSlot {
    VkImage depth_img;
    VkDeviceMemory depth_mem;
    VkImageView depth_view;
    VkImageLayout depth_layout;
    VkImage msaa_color_img;
    VkDeviceMemory msaa_color_mem;
    VkImageView msaa_color_view;
    VkImageLayout msaa_color_layout;
    VkImage msaa_depth_img;
    VkDeviceMemory msaa_depth_mem;
    VkImageView msaa_depth_view;
    VkImageLayout msaa_depth_layout;
    VkFramebuffer depth_res_fb;
    VkDescriptorSet depth_res_desc;
    uint32_t msaa_samples;
    VkFramebuffer fb;
    uint32_t tex_slot;
    uint32_t tex_gen;
    uint32_t depth_tex_slot;
    uint32_t depth_tex_gen;
    uint8_t hdr;
    uint8_t pad_rt[3];
    uint32_t width;
    uint32_t height;
    uint32_t gen;
    uint32_t alive;
    int32_t pending_clear;
    uint8_t clear_rgba[4];
} FletchVkRtSlot;

typedef struct FletchVkShaderSlot {
    VkPipeline pipes[4];
    VkPipeline pipes_msaa[4];
    VkPipeline pipes_hdr[4];
    VkPipeline pipes_msaa_hdr[4];
    uint32_t gen;
    uint32_t alive;
} FletchVkShaderSlot;

typedef struct FletchVkShader3DSlot {
    VkPipeline pipes[4];
    VkPipeline pipes_inst[4];
    VkPipeline pipes_msaa[4];
    VkPipeline pipes_inst_msaa[4];
    VkPipeline pipes_hdr[4];
    VkPipeline pipes_inst_hdr[4];
    VkPipeline pipes_msaa_hdr[4];
    VkPipeline pipes_inst_msaa_hdr[4];
    VkPipeline pipe_shadow;
    VkPipeline pipe_shadow_inst;
    VkShaderModule vs_mod;
    VkShaderModule vsi_mod;
    VkShaderModule fs_mod;
    uint32_t gen;
    uint32_t alive;
} FletchVkShader3DSlot;

typedef struct FletchVkDynPipeKey {
    uint32_t sh_slot;
    uint32_t sh_gen; // 0 = standard 3D pipeline
    uint8_t blend_mode;
    uint8_t has_inst;
    uint8_t is_hdr;
    uint8_t is_msaa;
    uint8_t depth_test;     // 0=Less, 1=LessEqual, 2=Always
    uint8_t depth_no_write; // 0=write, 1=no write
    uint8_t cull_mode;      // 0=None, 1=Back, 2=Front
    uint8_t pad;
} FletchVkDynPipeKey;

typedef struct FletchVkDynPipe {
    FletchVkDynPipeKey key;
    VkPipeline pipe;
} FletchVkDynPipe;
#endif

typedef struct FletchLinuxWindow {
    uint32_t width;
    uint32_t height;
    int32_t frame_open;
    int32_t pending_clear;
    uint8_t clear_rgba[4];
    uint32_t backend; // 0=headless, 1=wayland, 2=x11
    uint32_t vk_device_count;
    uint32_t blend_mode;
    uint32_t rs3d_depth_test;
    uint32_t rs3d_depth_no_write;
    uint32_t rs3d_cull_mode;
    int32_t scissor_enabled;
    int32_t scissor_x;
    int32_t scissor_y;
    int32_t scissor_w;
    int32_t scissor_h;

    FletchLinuxEvent events[FLETCH_LINUX_EV_CAP];
    uint32_t ev_head;
    uint32_t ev_tail;
    uint32_t ev_count;
    char drop_paths[32][1024];
    uint32_t drop_head;
    uint32_t drop_tail;
    uint32_t drop_count;
    char ime_preedit[512];
    uint32_t ime_cursor;
    float backing_scale;
    uint32_t cursor_id;
    int32_t cursor_hidden;
    int32_t cursor_locked;
    int32_t is_fullscreen;

#if FLETCH_HAVE_WAYLAND
    struct wl_display *wl_display;
    struct wl_registry *wl_registry;
    struct wl_compositor *wl_compositor;
    uint32_t wl_compositor_ver;
    struct wl_shm *wl_shm;
    struct wl_surface *wl_surface;
    struct xdg_wm_base *xdg_wm_base;
    struct xdg_surface *xdg_surface;
    struct xdg_toplevel *xdg_toplevel;
    int32_t xdg_configured;
    struct wl_seat *wl_seat;
    struct wl_keyboard *wl_keyboard;
    struct wl_pointer *wl_pointer;
    struct wl_touch *wl_touch;
    struct wp_cursor_shape_manager_v1 *wl_cursor_shape_mgr;
    struct wp_cursor_shape_device_v1 *wl_cursor_shape_dev;
    void *wl_cursor_lib;
    void *wl_cursor_theme;
    struct wl_surface *wl_cursor_surf;
    uint32_t wl_ptr_enter_serial;
    int32_t wl_ptr_entered;
    int32_t wl_repeat_rate;
    int32_t wl_repeat_delay_ms;
    int32_t wl_rep_active;
    uint32_t wl_rep_key;
    uint32_t wl_rep_cp;
    uint64_t wl_rep_next_ns;
    struct {
        uint32_t id;
        struct wl_output *obj;
        int32_t scale;
        uint8_t entered;
    } wl_outputs[16];
    struct wl_data_device_manager *wl_dnd_mgr;
    struct wl_data_device *wl_dnd_dev;
    struct wl_data_offer *wl_dnd_offer;
    int32_t wl_dnd_has_uri;
    struct FletchWlOfferState *wl_offers;
    struct zwp_text_input_manager_v3 *wl_ti_mgr;
    struct zwp_text_input_v3 *wl_ti;
    char wl_ti_preedit_pend[512];
    uint32_t wl_ti_cursor_pend;
    char wl_ti_commit_pend[512];
    int32_t wl_ti_preedit_dirty;
    int32_t wl_ti_commit_dirty;
#if FLETCH_HAVE_XKB
    struct xkb_context *xkb_ctx;
    struct xkb_keymap *xkb_keymap;
    struct xkb_state *xkb_state;
#endif
#endif

#if FLETCH_HAVE_X11
    Display *x11_display;
    Window x11_window;
    Atom x11_wm_delete;
    Atom x11_xdnd_aware;
    Atom x11_xdnd_enter;
    Atom x11_xdnd_position;
    Atom x11_xdnd_status;
    Atom x11_xdnd_drop;
    Atom x11_xdnd_finished;
    Atom x11_xdnd_leave;
    Atom x11_xdnd_type_list;
    Atom x11_xdnd_selection;
    Atom x11_xdnd_action_copy;
    Atom x11_uri_list;
    Atom x11_prop_target;
    Atom x11_net_wm_name;
    Atom x11_utf8_string;
    Atom x11_net_wm_state;
    Atom x11_net_wm_state_fullscreen;
    Window x11_xdnd_source;
    int32_t x11_xdnd_accept;
    int32_t x11_xkb_detectable;
    uint8_t x11_key_down[256];
    XIM x11_xim;
    XIC x11_xic;
    Cursor x11_blank_cursor;
    Cursor x11_cursors[11];
    uint8_t x11_cursors_loaded[11];
#endif

#if FLETCH_HAVE_VULKAN
    VkInstance vk_instance;
    VkSurfaceKHR vk_surface;
#endif
#if FLETCH_HAVE_VK_RENDER
    int32_t vk_ready;
    int32_t vk_lost;
    VkPhysicalDevice vk_phys;
    VkDevice vk_dev;
    VkQueue vk_queue;
    uint32_t vk_qfam;
    VkFormat vk_depth_fmt;
    VkCommandPool vk_cmd_pool;
    VkDescriptorPool vk_desc_pool;
    VkDescriptorSetLayout vk_dsl;
    VkPipelineLayout vk_pipe_layout;
    VkDescriptorSetLayout vk_sh_dsl;
    VkPipelineLayout vk_sh_layout;
    VkShaderModule vk_sh_vs;
    VkDescriptorSet vk_sh_desc;
    VkBuffer vk_sh_frame_ubo;
    VkDeviceMemory vk_sh_frame_mem;
    void *vk_sh_frame_ptr;
    VkBuffer vk_sh_params_ubo;
    VkDeviceMemory vk_sh_params_mem;
    void *vk_sh_params_ptr;
    FletchVkShaderSlot *vk_shaders;
    size_t vk_sh_len;
    size_t vk_sh_cap;
    uint32_t *vk_sh_free;
    size_t vk_sh_free_len;
    size_t vk_sh_free_cap;
    FletchVkShader3DSlot *vk_shaders_3d;
    size_t vk_sh3d_len;
    size_t vk_sh3d_cap;
    uint32_t *vk_sh3d_free;
    size_t vk_sh3d_free_len;
    size_t vk_sh3d_free_cap;
    int32_t vk_c3d_active;
    uint32_t vk_c3d_slot;
    uint32_t vk_c3d_gen;
    uint32_t vk_c3d_aux_slot[8];
    uint32_t vk_c3d_aux_gen[8];
    uint32_t vk_c3d_depth_slot;
    uint32_t vk_c3d_depth_gen;
    FletchLinuxShader3DScene vk_c3d_scene;
    uint8_t vk_c3d_params[1024];
    VkSwapchainKHR vk_swapchain;
    VkFormat vk_sc_fmt;
    VkExtent2D vk_sc_extent;
    VkImage *vk_sc_images;
    uint32_t vk_sc_count;
    VkSemaphore vk_sem_acq;
    VkSemaphore vk_sem_done;
    int32_t vk_sc_dirty;
    VkRenderPass vk_rp_clear;
    VkRenderPass vk_rp_load;
    VkRenderPass vk_rp_msaa_clear;
    VkRenderPass vk_rp_msaa_load;
    VkRenderPass vk_rp_hdr_clear;
    VkRenderPass vk_rp_hdr_load;
    VkRenderPass vk_rp_hdr_msaa_clear;
    VkRenderPass vk_rp_hdr_msaa_load;
    VkRenderPass vk_rp_shadow_clear;
    VkRenderPass vk_rp_shadow_load;
    VkDescriptorSetLayout vk_depth_res_dsl;
    VkPipelineLayout vk_depth_res_layout;
    VkPipeline vk_depth_res_pipe;
    int32_t vk_hdr_ok;
    int32_t vk_bc_ok;
    int32_t vk_astc_ok;
    int32_t vk_aniso_ok;
    float vk_max_aniso;
    int32_t vk_depth_sampled_ok;
    VkSampleCountFlagBits vk_msaa_max;
    VkDescriptorSetLayout vk_env_dsl;
    VkDescriptorSet vk_env_desc;
    VkPipelineLayout vk_pipe_layout_3d;
    VkShaderModule vk_vs3;
    VkShaderModule vk_vs3i;
    VkShaderModule vk_fs3;
    FletchVkDynPipe *vk_dyn_pipes;
    size_t vk_dyn_pipes_len;
    size_t vk_dyn_pipes_cap;
    VkPipeline vk_pipe2d[4];
    VkPipeline vk_pipe3d[4];
    VkPipeline vk_pipe3d_inst[4];
    VkPipeline vk_pipe_sky;
    VkPipeline vk_pipe2d_msaa[4];
    VkPipeline vk_pipe3d_msaa[4];
    VkPipeline vk_pipe3d_inst_msaa[4];
    VkPipeline vk_pipe_sky_msaa;
    VkPipeline vk_pipe2d_hdr[4];
    VkPipeline vk_pipe3d_hdr[4];
    VkPipeline vk_pipe3d_inst_hdr[4];
    VkPipeline vk_pipe_sky_hdr;
    VkPipeline vk_pipe2d_msaa_hdr[4];
    VkPipeline vk_pipe3d_msaa_hdr[4];
    VkPipeline vk_pipe3d_inst_msaa_hdr[4];
    VkPipeline vk_pipe_sky_msaa_hdr;
    VkPipeline vk_pipe_shadow;
    VkPipeline vk_pipe_shadow_inst;
    VkSampler vk_samplers[30];
    VkSampler vk_shadow_sampler;
    VkBuffer vk_ubo3d;
    VkDeviceMemory vk_ubo3d_mem;
    void *vk_ubo3d_ptr;
    VkBuffer vk_env_ubo;
    VkDeviceMemory vk_env_mem;
    void *vk_env_ptr;
    VkBuffer vk_ext3d_ubo;
    VkDeviceMemory vk_ext3d_mem;
    void *vk_ext3d_ptr;
    FletchLinuxExt3DUniforms vk_ext3d;
    FletchLinuxEnvShadowUniforms vk_shadow_vp1;
    uint32_t vk_shadow_w;
    uint32_t vk_shadow_h;
    int32_t vk_shadow_csm;
    uint32_t vk_shadow_cascade;
    VkBuffer vk_sky_ubo;
    VkDeviceMemory vk_sky_mem;
    void *vk_sky_ptr;
    VkBuffer vk_dummy_inst_buf;
    VkDeviceMemory vk_dummy_inst_mem;
    VkBuffer vk_dyn_vb;
    VkDeviceMemory vk_dyn_vb_mem;
    void *vk_dyn_vb_ptr;
    VkDeviceSize vk_dyn_vb_cap;
    VkBuffer vk_dyn_ib;
    VkDeviceMemory vk_dyn_ib_mem;
    void *vk_dyn_ib_ptr;
    VkDeviceSize vk_dyn_ib_cap;
    VkBuffer vk_dyn_inst_buf;
    VkDeviceMemory vk_dyn_inst_mem;
    void *vk_dyn_inst_ptr;
    VkDeviceSize vk_dyn_inst_cap;
    VkBuffer vk_stg_buf;
    VkDeviceMemory vk_stg_mem;
    void *vk_stg_ptr;
    VkDeviceSize vk_stg_cap;
    VkCommandBuffer vk_once_cb;
    VkFence vk_once_fence;
    VkBuffer bound_inst_buf;
    VkDeviceSize bound_inst_size;
    VkImage vk_dummy_shadow_img;
    VkDeviceMemory vk_dummy_shadow_mem;
    VkImageView vk_dummy_shadow_view;
    VkImage vk_shadow_img;
    VkDeviceMemory vk_shadow_mem;
    VkImageView vk_shadow_view;
    VkImageLayout vk_shadow_layout;
    VkFramebuffer vk_shadow_fb;
    uint32_t vk_shadow_size;
    int32_t vk_shadow_active;
    int32_t vk_shadow_pending_clear;
    FletchLinuxEnvShadowUniforms vk_env3d;
    uint32_t pbr_normal_slot;
    uint32_t pbr_normal_gen;
    uint32_t pbr_mr_slot;
    uint32_t pbr_mr_gen;
    uint32_t pbr_em_slot;
    uint32_t pbr_em_gen;
#if FLETCH_HAVE_VK_RENDER
    VkImageView bound_pbr_normal_view;
    VkImageView bound_pbr_mr_view;
    VkImageView bound_pbr_em_view;
    VkSampler bound_pbr_normal_samp;
    VkSampler bound_pbr_mr_samp;
    VkSampler bound_pbr_em_samp;
    VkImageView bound_c3d_aux_view[5];
    VkSampler bound_c3d_aux_samp[5];
    VkImageView bound_c3d_sdepth_view;
    VkImageView bound_sh_view;
    VkSampler bound_sh_samp;
    VkImageView bound_sh_depth_view;
#endif
    VkImage vk_color_img;
    VkDeviceMemory vk_color_mem;
    VkImageView vk_color_view;
    VkImageLayout vk_color_layout;
    uint32_t vk_color_w;
    uint32_t vk_color_h;
    VkImage vk_depth_img;
    VkDeviceMemory vk_depth_mem;
    VkImageView vk_depth_view;
    VkFramebuffer vk_fb;
    FletchVkTexSlot vk_white;
    FletchVkTexSlot *vk_tex;
    size_t vk_tex_len;
    size_t vk_tex_cap;
    uint32_t *vk_tex_free;
    size_t vk_tex_free_len;
    size_t vk_tex_free_cap;
    FletchVkMeshSlot *vk_meshes;
    size_t vk_mesh_len;
    size_t vk_mesh_cap;
    uint32_t *vk_mesh_free;
    size_t vk_mesh_free_len;
    size_t vk_mesh_free_cap;
    FletchVkRtSlot *vk_rt;
    size_t vk_rt_len;
    size_t vk_rt_cap;
    uint32_t *vk_rt_free;
    size_t vk_rt_free_len;
    size_t vk_rt_free_cap;
    int32_t vk_rt_stack[4];
    int32_t vk_rt_depth;
    shaderc_compiler_t vk_shaderc;
#endif
#if FLETCH_HAVE_JOYSTICK
    int js_fds[4];
    int js_ev_fds[4];
    int js_ff_id[4];
    uint8_t js_ff_active[4];
    uint64_t js_ff_end_ns[4];
    FletchLinuxGamepad js_state[4];
    uint8_t js_axes_count[4];
    uint8_t js_axmap[4][64];
    uint8_t js_btn_count[4];
    uint16_t js_btnmap[4][128];
#endif
} FletchLinuxWindow;

typedef struct FletchLinuxAudio {
    pthread_mutex_t mu;
    pthread_t worker;
    int worker_started;
    int stop_req;
    float *ring;
    uint32_t cap_frames;
    uint32_t read_pos;
    uint32_t write_pos;
    uint32_t count_frames;
    uint32_t pa_latency_frames;
    uint32_t sample_rate;
    int32_t headless;
    int32_t audio_live;
    int32_t had_live;
#if FLETCH_HAVE_PULSE
    pa_simple *pa;
#endif
#if FLETCH_HAVE_ALSA
    snd_pcm_t *alsa;
#endif
} FletchLinuxAudio;

#if FLETCH_HAVE_WAYLAND || FLETCH_HAVE_X11
static void linux_push_event(
    FletchLinuxWindow *win,
    uint32_t kind,
    uint32_t code,
    float a,
    float b
) {
    if (win == NULL || win->ev_count >= FLETCH_LINUX_EV_CAP) {
        return;
    }
    FletchLinuxEvent ev = { .kind = kind, .code = code, .a = a, .b = b };
    win->events[win->ev_tail] = ev;
    win->ev_tail = (win->ev_tail + 1u) % FLETCH_LINUX_EV_CAP;
    win->ev_count += 1u;
}

static uint32_t linux_non_empty_env(const char *name) {
    const char *v = getenv(name);
    return (v != NULL && v[0] != '\0') ? 1u : 0u;
}
#endif

#if FLETCH_HAVE_VK_RENDER
static uint32_t wl_scale_int(const FletchLinuxWindow *win) {
    if (win != NULL && win->backend == FLETCH_BACKEND_WAYLAND && win->backing_scale >= 1.5f) {
        uint32_t s = (uint32_t)(win->backing_scale + 0.5f);
        if (s > 4u) s = 4u;
        return s > 0u ? s : 1u;
    }
    return 1u;
}
#endif

static size_t linux_utf8_trunc_len(const char *s, size_t total_len, size_t max_bytes) {
    size_t n = total_len < max_bytes ? total_len : max_bytes;
    if (n < total_len && n > 0u) {
        size_t back = n;
        while (back > 0u && (((uint8_t)s[back]) & 0xC0u) == 0x80u) {
            back -= 1u;
        }
        if (back < n) {
            uint8_t lead = (uint8_t)s[back];
            size_t need = 1u;
            if ((lead & 0xE0u) == 0xC0u) need = 2u;
            else if ((lead & 0xF0u) == 0xE0u) need = 3u;
            else if ((lead & 0xF8u) == 0xF0u) need = 4u;
            if (back + need > n) {
                n = back;
            }
        }
    }
    return n;
}

static uint32_t linux_utf8_snap_cursor(const char *s, size_t len, size_t cur) {
    size_t c = cur < len ? cur : len;
    while (c > 0u && c < len && (((uint8_t)s[c]) & 0xC0u) == 0x80u) {
        c -= 1u;
    }
    return (uint32_t)c;
}

#if FLETCH_HAVE_WAYLAND || FLETCH_HAVE_X11
static uint32_t linux_decode_utf8_one(const uint8_t *s, size_t n, size_t *pos) {
    if (*pos >= n) return 0u;
    uint8_t b0 = s[*pos];
    if (b0 < 0x80u) { *pos += 1u; return (uint32_t)b0; }
    if ((b0 & 0xE0u) == 0xC0u && *pos + 1u < n) {
        uint8_t b1 = s[*pos + 1u];
        if ((b1 & 0xC0u) == 0x80u) {
            *pos += 2u;
            uint32_t cp = ((uint32_t)(b0 & 0x1Fu) << 6) | (uint32_t)(b1 & 0x3Fu);
            return cp >= 0x80u ? cp : 0u;
        }
    } else if ((b0 & 0xF0u) == 0xE0u && *pos + 2u < n) {
        uint8_t b1 = s[*pos + 1u], b2 = s[*pos + 2u];
        if ((b1 & 0xC0u) == 0x80u && (b2 & 0xC0u) == 0x80u) {
            *pos += 3u;
            uint32_t cp = ((uint32_t)(b0 & 0x0Fu) << 12) | ((uint32_t)(b1 & 0x3Fu) << 6) | (uint32_t)(b2 & 0x3Fu);
            return (cp >= 0x800u && (cp < 0xD800u || cp > 0xDFFFu)) ? cp : 0u;
        }
    } else if ((b0 & 0xF8u) == 0xF0u && *pos + 3u < n) {
        uint8_t b1 = s[*pos + 1u], b2 = s[*pos + 2u], b3 = s[*pos + 3u];
        if ((b1 & 0xC0u) == 0x80u && (b2 & 0xC0u) == 0x80u && (b3 & 0xC0u) == 0x80u) {
            *pos += 4u;
            uint32_t cp = ((uint32_t)(b0 & 0x07u) << 18) | ((uint32_t)(b1 & 0x3Fu) << 12) |
                          ((uint32_t)(b2 & 0x3Fu) << 6) | (uint32_t)(b3 & 0x3Fu);
            return (cp >= 0x10000u && cp <= 0x10FFFFu) ? cp : 0u;
        }
    }
    *pos += 1u;
    return 0u;
}

#if FLETCH_HAVE_X11
static size_t linux_utf8_byte_to_char(const char *s, size_t byte_len, size_t byte_off) {
    size_t lim = byte_off < byte_len ? byte_off : byte_len;
    size_t chars = 0u;
    size_t i = 0u;
    while (i < lim) {
        if ((((uint8_t)s[i]) & 0xC0u) != 0x80u) chars += 1u;
        i += 1u;
    }
    return chars;
}

static size_t linux_utf8_char_to_byte(const char *s, size_t byte_len, size_t char_idx) {
    size_t chars = 0u;
    size_t i = 0u;
    while (i < byte_len) {
        if ((((uint8_t)s[i]) & 0xC0u) != 0x80u) {
            if (chars == char_idx) return i;
            chars += 1u;
        }
        i += 1u;
    }
    return byte_len;
}
#endif

static void linux_push_utf8_chars(FletchLinuxWindow *win, const char *utf8, size_t len) {
    size_t pos = 0u;
    while (pos < len) {
        uint32_t cp = linux_decode_utf8_one((const uint8_t *)utf8, len, &pos);
        if (cp >= 32u && cp != 0x7Fu) {
            linux_push_event(win, FLETCH_EV_CHAR, cp, 0.0f, 0.0f);
        }
    }
}

static void linux_queue_uri_list_drops(FletchLinuxWindow *win, const uint8_t *raw, size_t raw_len) {
    uint8_t decoded[8192];
    int32_t dlen = fletch_linux_decode_uri_list(raw, raw_len, decoded, sizeof(decoded) - 1u);
    if (dlen <= 0) return;
    decoded[dlen] = '\0';
    char *line = (char *)decoded;
    while (*line != '\0' && win->drop_count < 32u) {
        char *nl = strchr(line, '\n');
        if (nl != NULL) *nl = '\0';
        size_t ll = strnlen(line, 1023u);
        if (ll > 0u) {
            memcpy(win->drop_paths[win->drop_tail], line, ll);
            win->drop_paths[win->drop_tail][ll] = '\0';
            win->drop_tail = (win->drop_tail + 1u) % 32u;
            win->drop_count += 1u;
        }
        if (nl == NULL) break;
        line = nl + 1;
    }
}
#endif

#if FLETCH_HAVE_WAYLAND
struct fletch_wl_cursor_image {
    uint32_t width;
    uint32_t height;
    uint32_t hotspot_x;
    uint32_t hotspot_y;
    uint32_t delay;
};
struct fletch_wl_cursor {
    unsigned int image_count;
    struct fletch_wl_cursor_image **images;
    char *name;
};
typedef void *(*fletch_wl_cursor_theme_load_fn)(const char *name, int size, struct wl_shm *shm);
typedef void (*fletch_wl_cursor_theme_destroy_fn)(void *theme);
typedef struct fletch_wl_cursor *(*fletch_wl_cursor_theme_get_fn)(void *theme, const char *name);
typedef struct wl_buffer *(*fletch_wl_cursor_img_buf_fn)(struct fletch_wl_cursor_image *image);

static uint32_t wl_cursor_shape_from_id(uint32_t cid) {
    switch (cid) {
        case 1u: return 4u;   /* pointer */
        case 2u: return 9u;   /* text */
        case 3u: return 8u;   /* crosshair */
        case 4u: return 26u;  /* ew_resize */
        case 5u: return 27u;  /* ns_resize */
        case 6u: return 28u;  /* nesw_resize */
        case 7u: return 29u;  /* nwse_resize */
        case 8u: return 16u;  /* grab */
        case 9u: return 17u;  /* grabbing */
        case 10u: return 15u; /* not_allowed */
        default: return 1u;   /* default */
    }
}

static const char *wl_cursor_name_from_id(uint32_t cid) {
    switch (cid) {
        case 1u: return "pointer";
        case 2u: return "text";
        case 3u: return "crosshair";
        case 4u: return "ew-resize";
        case 5u: return "ns-resize";
        case 6u: return "nesw-resize";
        case 7u: return "nwse-resize";
        case 8u: return "grab";
        case 9u: return "grabbing";
        case 10u: return "not-allowed";
        default: return "left_ptr";
    }
}

static void wl_apply_cursor(FletchLinuxWindow *win) {
    if (win == NULL || win->wl_pointer == NULL || !win->wl_ptr_entered) return;
    if (win->cursor_hidden) {
        wl_pointer_set_cursor(win->wl_pointer, win->wl_ptr_enter_serial, NULL, 0, 0);
        return;
    }
    if (win->wl_cursor_shape_dev != NULL) {
        fletch_wp_cursor_shape_dev_set_shape(
            win->wl_cursor_shape_dev,
            win->wl_ptr_enter_serial,
            wl_cursor_shape_from_id(win->cursor_id)
        );
        return;
    }
    if (win->wl_shm == NULL || win->wl_compositor == NULL) return;
    if (win->wl_cursor_lib == NULL) {
        win->wl_cursor_lib = dlopen("libwayland-cursor.so.0", RTLD_LAZY | RTLD_LOCAL);
    }
    if (win->wl_cursor_lib == NULL) return;
    union { void *p; fletch_wl_cursor_theme_load_fn fn; } u_load;
    union { void *p; fletch_wl_cursor_theme_get_fn fn; } u_get;
    union { void *p; fletch_wl_cursor_img_buf_fn fn; } u_buf;
    u_load.p = dlsym(win->wl_cursor_lib, "wl_cursor_theme_load");
    u_get.p = dlsym(win->wl_cursor_lib, "wl_cursor_theme_get_cursor");
    u_buf.p = dlsym(win->wl_cursor_lib, "wl_cursor_image_get_buffer");
    if (u_load.fn == NULL || u_get.fn == NULL || u_buf.fn == NULL) return;
    int32_t sc = (int32_t)(win->backing_scale >= 1.0f ? win->backing_scale : 1.0f);
    if (sc < 1) sc = 1;
    int32_t c_sc = (win->wl_compositor_ver >= 3u && sc > 1) ? sc : 1;
    if (win->wl_cursor_theme == NULL) {
        win->wl_cursor_theme = u_load.fn(NULL, 24 * c_sc, win->wl_shm);
    }
    if (win->wl_cursor_surf == NULL) {
        win->wl_cursor_surf = wl_compositor_create_surface(win->wl_compositor);
    }
    if (win->wl_cursor_theme == NULL || win->wl_cursor_surf == NULL) return;
    struct fletch_wl_cursor *cur = u_get.fn(win->wl_cursor_theme, wl_cursor_name_from_id(win->cursor_id));
    if (cur == NULL) cur = u_get.fn(win->wl_cursor_theme, "left_ptr");
    if (cur == NULL || cur->image_count == 0u || cur->images == NULL || cur->images[0] == NULL) return;
    struct fletch_wl_cursor_image *img = cur->images[0];
    struct wl_buffer *buf = u_buf.fn(img);
    if (buf == NULL) return;
    if (win->wl_compositor_ver >= 3u) {
        wl_surface_set_buffer_scale(win->wl_cursor_surf, c_sc);
    }
    wl_surface_attach(win->wl_cursor_surf, buf, 0, 0);
    wl_surface_damage(win->wl_cursor_surf, 0, 0, (int32_t)img->width, (int32_t)img->height);
    wl_surface_commit(win->wl_cursor_surf);
    wl_pointer_set_cursor(win->wl_pointer, win->wl_ptr_enter_serial, win->wl_cursor_surf,
        (int32_t)(img->hotspot_x / (uint32_t)c_sc), (int32_t)(img->hotspot_y / (uint32_t)c_sc));
}

static void wl_kb_keymap(
    void *data,
    struct wl_keyboard *kb,
    uint32_t format,
    int32_t fd,
    uint32_t size
) {
    (void)kb;
    FletchLinuxWindow *win = (FletchLinuxWindow *)data;
#if FLETCH_HAVE_XKB
    if (format == WL_KEYBOARD_KEYMAP_FORMAT_XKB_V1 && fd >= 0 && size > 0u) {
        if (win->xkb_ctx == NULL) {
            win->xkb_ctx = xkb_context_new(XKB_CONTEXT_NO_FLAGS);
        }
        char *map = (char *)mmap(NULL, (size_t)size, PROT_READ, MAP_PRIVATE, fd, 0);
        if (map != MAP_FAILED) {
            if (win->xkb_ctx != NULL && map[(size_t)size - 1u] == '\0') {
                struct xkb_keymap *km = xkb_keymap_new_from_string(
                    win->xkb_ctx,
                    map,
                    XKB_KEYMAP_FORMAT_TEXT_V1,
                    XKB_KEYMAP_COMPILE_NO_FLAGS
                );
                if (km != NULL) {
                    if (win->xkb_state != NULL) xkb_state_unref(win->xkb_state);
                    if (win->xkb_keymap != NULL) xkb_keymap_unref(win->xkb_keymap);
                    win->xkb_keymap = km;
                    win->xkb_state = xkb_state_new(km);
                }
            }
            (void)munmap(map, (size_t)size);
        }
    }
#else
    (void)win; (void)format; (void)size;
#endif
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
    (void)kb; (void)serial; (void)surface;
    FletchLinuxWindow *win = (FletchLinuxWindow *)data;
    if (win != NULL) win->wl_rep_active = 0;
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
    FletchLinuxWindow *win = (FletchLinuxWindow *)data;
    linux_push_event(win, state != 0u ? FLETCH_EV_KEY_DOWN : FLETCH_EV_KEY_UP, key, 0.0f, 0.0f);
    if (state == 0u) {
        if (win->wl_rep_active && win->wl_rep_key == key) win->wl_rep_active = 0;
        return;
    }
    uint32_t out_cp = 0u;
#if FLETCH_HAVE_XKB
    int suppressed = 0;
    if (win->xkb_state != NULL) {
        if (xkb_state_mod_name_is_active(win->xkb_state, XKB_MOD_NAME_CTRL, XKB_STATE_MODS_EFFECTIVE) > 0 ||
            xkb_state_mod_name_is_active(win->xkb_state, XKB_MOD_NAME_LOGO, XKB_STATE_MODS_EFFECTIVE) > 0 ||
            xkb_state_mod_name_is_active(win->xkb_state, XKB_MOD_NAME_ALT, XKB_STATE_MODS_EFFECTIVE) > 0) {
            suppressed = 1;
        }
        uint32_t cp = xkb_state_key_get_utf32(win->xkb_state, key + 8u);
        if (!suppressed && cp >= 32u && cp != 0x7Fu) {
            out_cp = cp;
            linux_push_event(win, FLETCH_EV_CHAR, cp, 0.0f, 0.0f);
        }
    }
    int can_repeat = (win->xkb_keymap == NULL) || xkb_keymap_key_repeats(win->xkb_keymap, key + 8u);
#else
    int can_repeat = 1;
#endif
    int32_t rate = win->wl_repeat_rate > 0 ? win->wl_repeat_rate : (win->wl_repeat_rate == 0 ? 25 : 0);
    int32_t delay_ms = win->wl_repeat_delay_ms > 0 ? win->wl_repeat_delay_ms : 600;
    if (can_repeat && rate > 0) {
        win->wl_rep_active = 1;
        win->wl_rep_key = key;
        win->wl_rep_cp = out_cp;
        win->wl_rep_next_ns = fletch_linux_now_ns() + (uint64_t)delay_ms * 1000000ull;
    } else {
        win->wl_rep_active = 0;
    }
}

static void wl_kb_repeat_info(void *data, struct wl_keyboard *kb, int32_t rate, int32_t delay) {
    (void)kb;
    FletchLinuxWindow *win = (FletchLinuxWindow *)data;
    if (win == NULL) return;
    win->wl_repeat_rate = (rate == 0) ? -1 : rate;
    win->wl_repeat_delay_ms = delay > 0 ? delay : 600;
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
    (void)kb; (void)serial;
#if FLETCH_HAVE_XKB
    FletchLinuxWindow *win = (FletchLinuxWindow *)data;
    if (win->xkb_state != NULL) {
        (void)xkb_state_update_mask(win->xkb_state, depressed, latched, locked, 0u, 0u, group);
    }
#else
    (void)data; (void)depressed; (void)latched; (void)locked; (void)group;
#endif
}

static const struct wl_keyboard_listener k_wl_kb_listener = {
    .keymap = wl_kb_keymap,
    .enter = wl_kb_enter,
    .leave = wl_kb_leave,
    .key = wl_kb_key,
    .modifiers = wl_kb_modifiers,
    .repeat_info = wl_kb_repeat_info,
};

static void wl_ptr_enter(
    void *data,
    struct wl_pointer *ptr,
    uint32_t serial,
    struct wl_surface *surface,
    wl_fixed_t sx,
    wl_fixed_t sy
) {
    (void)ptr; (void)surface;
    FletchLinuxWindow *win = (FletchLinuxWindow *)data;
    win->wl_ptr_enter_serial = serial;
    win->wl_ptr_entered = 1;
    wl_apply_cursor(win);
    linux_push_event(
        win,
        FLETCH_EV_MOUSE_MOVE,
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
    (void)ptr; (void)serial; (void)surface;
    FletchLinuxWindow *win = (FletchLinuxWindow *)data;
    if (win != NULL) win->wl_ptr_entered = 0;
}

static void wl_ptr_motion(
    void *data,
    struct wl_pointer *ptr,
    uint32_t time_ms,
    wl_fixed_t sx,
    wl_fixed_t sy
) {
    (void)ptr; (void)time_ms;
    FletchLinuxWindow *win = (FletchLinuxWindow *)data;
    linux_push_event(
        win,
        FLETCH_EV_MOUSE_MOVE,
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
    FletchLinuxWindow *win = (FletchLinuxWindow *)data;
    uint32_t code = button;
    if (button == 0x110u) code = 0u;
    else if (button == 0x111u) code = 1u;
    else if (button == 0x112u) code = 2u;
    linux_push_event(
        win,
        state != 0u ? FLETCH_EV_MOUSE_DOWN : FLETCH_EV_MOUSE_UP,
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
    FletchLinuxWindow *win = (FletchLinuxWindow *)data;
    float v = (float)wl_fixed_to_double(value);
    if (axis == WL_POINTER_AXIS_VERTICAL_SCROLL) {
        linux_push_event(win, FLETCH_EV_MOUSE_WHEEL, 0u, 0.0f, -v);
    } else {
        linux_push_event(win, FLETCH_EV_MOUSE_WHEEL, 0u, v, 0.0f);
    }
}

static const struct wl_pointer_listener k_wl_ptr_listener = {
    .enter = wl_ptr_enter,
    .leave = wl_ptr_leave,
    .motion = wl_ptr_motion,
    .button = wl_ptr_button,
    .axis = wl_ptr_axis,
};

static void wl_touch_down(
    void *data,
    struct wl_touch *touch,
    uint32_t serial,
    uint32_t time_ms,
    struct wl_surface *surface,
    int32_t id,
    wl_fixed_t x,
    wl_fixed_t y
) {
    (void)touch; (void)serial; (void)time_ms; (void)surface;
    FletchLinuxWindow *win = (FletchLinuxWindow *)data;
    linux_push_event(win, FLETCH_EV_TOUCH_DOWN, (uint32_t)id, (float)wl_fixed_to_double(x), (float)wl_fixed_to_double(y));
}

static void wl_touch_up(
    void *data,
    struct wl_touch *touch,
    uint32_t serial,
    uint32_t time_ms,
    int32_t id
) {
    (void)touch; (void)serial; (void)time_ms;
    FletchLinuxWindow *win = (FletchLinuxWindow *)data;
    linux_push_event(win, FLETCH_EV_TOUCH_UP, (uint32_t)id, 0.0f, 0.0f);
}

static void wl_touch_motion(
    void *data,
    struct wl_touch *touch,
    uint32_t time_ms,
    int32_t id,
    wl_fixed_t x,
    wl_fixed_t y
) {
    (void)touch; (void)time_ms;
    FletchLinuxWindow *win = (FletchLinuxWindow *)data;
    linux_push_event(win, FLETCH_EV_TOUCH_MOVE, (uint32_t)id, (float)wl_fixed_to_double(x), (float)wl_fixed_to_double(y));
}

static void wl_touch_frame(void *data, struct wl_touch *touch) {
    (void)data; (void)touch;
}

static void wl_touch_cancel(void *data, struct wl_touch *touch) {
    (void)touch;
    FletchLinuxWindow *win = (FletchLinuxWindow *)data;
    linux_push_event(win, FLETCH_EV_TOUCH_CANCEL, 0u, 0.0f, 0.0f);
}

static const struct wl_touch_listener k_wl_touch_listener = {
    .down = wl_touch_down,
    .up = wl_touch_up,
    .motion = wl_touch_motion,
    .frame = wl_touch_frame,
    .cancel = wl_touch_cancel,
};

static void xdg_wm_base_ping_cb(void *data, struct xdg_wm_base *wm, uint32_t serial) {
    (void)data;
    fletch_xdg_wm_base_pong(wm, serial);
}

static const struct xdg_wm_base_listener k_xdg_wm_base_listener = {
    .ping = xdg_wm_base_ping_cb,
};

static void xdg_surface_configure_cb(void *data, struct xdg_surface *surf, uint32_t serial) {
    FletchLinuxWindow *win = (FletchLinuxWindow *)data;
    fletch_xdg_surface_ack_configure(surf, serial);
    win->xdg_configured = 1;
}

static const struct xdg_surface_listener k_xdg_surface_listener = {
    .configure = xdg_surface_configure_cb,
};

static void xdg_toplevel_configure_cb(
    void *data,
    struct xdg_toplevel *tl,
    int32_t width,
    int32_t height,
    struct wl_array *states
) {
    (void)tl;
    FletchLinuxWindow *win = (FletchLinuxWindow *)data;
    if (states != NULL) {
        int32_t fs = 0;
        uint32_t *st;
        wl_array_for_each(st, states) {
            if (*st == 2u) { fs = 1; break; }
        }
        win->is_fullscreen = fs;
    }
    if (width > 0 && height > 0 && ((uint32_t)width != win->width || (uint32_t)height != win->height)) {
        win->width = (uint32_t)width;
        win->height = (uint32_t)height;
#if FLETCH_HAVE_VK_RENDER
        win->vk_sc_dirty = 1;
#endif
        linux_push_event(win, FLETCH_EV_RESIZE, 0u, (float)width, (float)height);
    }
}

static void xdg_toplevel_close_cb(void *data, struct xdg_toplevel *tl) {
    (void)tl;
    FletchLinuxWindow *win = (FletchLinuxWindow *)data;
    linux_push_event(win, FLETCH_EV_CLOSE, 0u, 0.0f, 0.0f);
}

static const struct xdg_toplevel_listener k_xdg_toplevel_listener = {
    .configure = xdg_toplevel_configure_cb,
    .close = xdg_toplevel_close_cb,
};

static void wl_recompute_scale(FletchLinuxWindow *win) {
    if (win == NULL) return;
    int32_t max_s = 1;
    int any = 0;
    for (int i = 0; i < 16; i++) {
        if (win->wl_outputs[i].obj != NULL && win->wl_outputs[i].entered) {
            any = 1;
            if (win->wl_outputs[i].scale > max_s) max_s = win->wl_outputs[i].scale;
        }
    }
    if (!any) {
        for (int i = 0; i < 16; i++) {
            if (win->wl_outputs[i].obj != NULL && win->wl_outputs[i].scale > max_s) {
                max_s = win->wl_outputs[i].scale;
            }
        }
    }
    if (max_s < 1) max_s = 1;
    if (max_s > 4) max_s = 4;
    float new_sc = (float)max_s;
    int changed = (fabsf(new_sc - win->backing_scale) > 0.01f);
    win->backing_scale = new_sc;
    if (win->wl_surface != NULL && win->wl_compositor_ver >= 3u) {
        wl_surface_set_buffer_scale(win->wl_surface, max_s);
    }
    if (changed) {
#if FLETCH_HAVE_VK_RENDER
        win->vk_sc_dirty = 1;
#endif
        linux_push_event(win, FLETCH_EV_RESIZE, 0u, (float)win->width, (float)win->height);
    }
}

static void wl_surf_enter(void *data, struct wl_surface *surf, struct wl_output *out) {
    (void)surf;
    FletchLinuxWindow *win = (FletchLinuxWindow *)data;
    for (int i = 0; i < 16; i++) {
        if (win->wl_outputs[i].obj == out) {
            win->wl_outputs[i].entered = 1u;
            break;
        }
    }
    wl_recompute_scale(win);
}

static void wl_surf_leave(void *data, struct wl_surface *surf, struct wl_output *out) {
    (void)surf;
    FletchLinuxWindow *win = (FletchLinuxWindow *)data;
    for (int i = 0; i < 16; i++) {
        if (win->wl_outputs[i].obj == out) {
            win->wl_outputs[i].entered = 0u;
            break;
        }
    }
    wl_recompute_scale(win);
}

static const struct wl_surface_listener k_wl_surf_listener = {
    .enter = wl_surf_enter,
    .leave = wl_surf_leave,
};

typedef struct FletchWlOfferState {
    FletchLinuxWindow *win;
    struct wl_data_offer *offer;
    int32_t has_uri;
    struct FletchWlOfferState *next;
} FletchWlOfferState;

static FletchWlOfferState *wl_find_offer_state(FletchLinuxWindow *win, struct wl_data_offer *offer, FletchWlOfferState ***out_prev) {
    FletchWlOfferState **pp = &win->wl_offers;
    while (*pp != NULL) {
        if ((*pp)->offer == offer) {
            if (out_prev != NULL) *out_prev = pp;
            return *pp;
        }
        pp = &(*pp)->next;
    }
    if (out_prev != NULL) *out_prev = NULL;
    return NULL;
}

static void wl_destroy_tracked_offer(FletchLinuxWindow *win, struct wl_data_offer *offer) {
    if (win == NULL || offer == NULL) return;
    FletchWlOfferState **pp = NULL;
    FletchWlOfferState *st = wl_find_offer_state(win, offer, &pp);
    if (st != NULL && pp != NULL) {
        *pp = st->next;
        free(st);
    }
    wl_data_offer_destroy(offer);
}

static void wl_offer_offer(void *data, struct wl_data_offer *offer, const char *mime) {
    (void)offer;
    FletchWlOfferState *st = (FletchWlOfferState *)data;
    if (st != NULL && mime != NULL && strcmp(mime, "text/uri-list") == 0) {
        st->has_uri = 1;
    }
}
static void wl_offer_source_actions(void *d, struct wl_data_offer *o, uint32_t a) { (void)d; (void)o; (void)a; }
static void wl_offer_action(void *d, struct wl_data_offer *o, uint32_t a) { (void)d; (void)o; (void)a; }
static const struct wl_data_offer_listener k_wl_offer_listener = {
    .offer = wl_offer_offer,
    .source_actions = wl_offer_source_actions,
    .action = wl_offer_action,
};

static void wl_dnd_data_offer(void *data, struct wl_data_device *dev, struct wl_data_offer *offer) {
    (void)dev;
    FletchLinuxWindow *win = (FletchLinuxWindow *)data;
    if (win == NULL || offer == NULL) return;
    FletchWlOfferState *st = (FletchWlOfferState *)calloc(1u, sizeof(FletchWlOfferState));
    if (st == NULL) {
        wl_data_offer_destroy(offer);
        return;
    }
    st->win = win;
    st->offer = offer;
    st->has_uri = 0;
    st->next = win->wl_offers;
    win->wl_offers = st;
    wl_data_offer_add_listener(offer, &k_wl_offer_listener, st);
}
static void wl_dnd_enter(void *data, struct wl_data_device *dev, uint32_t serial, struct wl_surface *s, wl_fixed_t x, wl_fixed_t y, struct wl_data_offer *offer) {
    (void)dev; (void)s; (void)x; (void)y;
    FletchLinuxWindow *win = (FletchLinuxWindow *)data;
    if (win == NULL) return;
    if (win->wl_dnd_offer != NULL && win->wl_dnd_offer != offer) {
        wl_destroy_tracked_offer(win, win->wl_dnd_offer);
    }
    win->wl_dnd_offer = offer;
    FletchWlOfferState *st = (offer != NULL) ? wl_find_offer_state(win, offer, NULL) : NULL;
    win->wl_dnd_has_uri = (st != NULL) ? st->has_uri : 0;
    if (offer != NULL && win->wl_dnd_has_uri) {
        wl_data_offer_accept(offer, serial, "text/uri-list");
        if (wl_data_offer_get_version(offer) >= 3u) {
            wl_data_offer_set_actions(offer, WL_DATA_DEVICE_MANAGER_DND_ACTION_COPY, WL_DATA_DEVICE_MANAGER_DND_ACTION_COPY);
        }
    } else if (offer != NULL) {
        wl_data_offer_accept(offer, serial, NULL);
    }
}
static void wl_dnd_leave(void *data, struct wl_data_device *dev) {
    (void)dev;
    FletchLinuxWindow *win = (FletchLinuxWindow *)data;
    if (win->wl_dnd_offer != NULL) {
        wl_destroy_tracked_offer(win, win->wl_dnd_offer);
        win->wl_dnd_offer = NULL;
    }
    win->wl_dnd_has_uri = 0;
}
static void wl_dnd_motion(void *data, struct wl_data_device *dev, uint32_t t, wl_fixed_t x, wl_fixed_t y) {
    (void)data; (void)dev; (void)t; (void)x; (void)y;
}
static void wl_dnd_drop(void *data, struct wl_data_device *dev) {
    (void)dev;
    FletchLinuxWindow *win = (FletchLinuxWindow *)data;
    if (win->wl_dnd_offer != NULL && win->wl_dnd_has_uri) {
        int pfd[2];
        if (pipe(pfd) == 0) {
            wl_data_offer_receive(win->wl_dnd_offer, "text/uri-list", pfd[1]);
            (void)close(pfd[1]);
            (void)wl_display_flush(win->wl_display);
            uint8_t buf[8192];
            size_t total = 0u;
            struct pollfd pf = { .fd = pfd[0], .events = POLLIN, .revents = 0 };
            for (int iter = 0; iter < 20 && total < sizeof(buf) - 1u; iter++) {
                int pr = poll(&pf, 1, 25);
                if (pr <= 0) break;
                ssize_t r = read(pfd[0], buf + total, sizeof(buf) - 1u - total);
                if (r <= 0) break;
                total += (size_t)r;
            }
            (void)close(pfd[0]);
            if (total > 0u) linux_queue_uri_list_drops(win, buf, total);
        }
        if (wl_data_offer_get_version(win->wl_dnd_offer) >= 3u) {
            wl_data_offer_finish(win->wl_dnd_offer);
        }
    }
    if (win->wl_dnd_offer != NULL) {
        wl_destroy_tracked_offer(win, win->wl_dnd_offer);
        win->wl_dnd_offer = NULL;
    }
    win->wl_dnd_has_uri = 0;
}
static void wl_dnd_selection(void *data, struct wl_data_device *dev, struct wl_data_offer *offer) {
    (void)dev;
    FletchLinuxWindow *win = (FletchLinuxWindow *)data;
    if (win != NULL && offer != NULL && offer != win->wl_dnd_offer) {
        wl_destroy_tracked_offer(win, offer);
    }
}
static const struct wl_data_device_listener k_wl_dnd_listener = {
    .data_offer = wl_dnd_data_offer,
    .enter = wl_dnd_enter,
    .leave = wl_dnd_leave,
    .motion = wl_dnd_motion,
    .drop = wl_dnd_drop,
    .selection = wl_dnd_selection,
};

static void wl_ti_enter(void *data, struct zwp_text_input_v3 *ti, struct wl_surface *s) {
    (void)s;
    FletchLinuxWindow *win = (FletchLinuxWindow *)data;
    if (win != NULL && ti != NULL) { fletch_zwp_ti_enable(ti); fletch_zwp_ti_commit(ti); }
}
static void wl_ti_leave(void *data, struct zwp_text_input_v3 *ti, struct wl_surface *s) {
    (void)s;
    FletchLinuxWindow *win = (FletchLinuxWindow *)data;
    if (win != NULL) {
        win->ime_preedit[0] = '\0';
        win->ime_cursor = 0u;
        win->wl_ti_preedit_dirty = 0;
        win->wl_ti_commit_dirty = 0;
    }
    if (ti != NULL) { fletch_zwp_ti_disable(ti); fletch_zwp_ti_commit(ti); }
}
static void wl_ti_preedit(void *data, struct zwp_text_input_v3 *ti, const char *text, int32_t cb, int32_t ce) {
    (void)ti; (void)ce;
    FletchLinuxWindow *win = (FletchLinuxWindow *)data;
    if (win == NULL) return;
    if (text != NULL && text[0] != '\0') {
        size_t total = strlen(text);
        size_t n = linux_utf8_trunc_len(text, total, 511u);
        memcpy(win->wl_ti_preedit_pend, text, n);
        win->wl_ti_preedit_pend[n] = '\0';
        size_t raw_cur = cb >= 0 ? (size_t)cb : n;
        win->wl_ti_cursor_pend = linux_utf8_snap_cursor(win->wl_ti_preedit_pend, n, raw_cur);
    } else {
        win->wl_ti_preedit_pend[0] = '\0';
        win->wl_ti_cursor_pend = 0u;
    }
    win->wl_ti_preedit_dirty = 1;
}
static void wl_ti_commit_str(void *data, struct zwp_text_input_v3 *ti, const char *text) {
    (void)ti;
    FletchLinuxWindow *win = (FletchLinuxWindow *)data;
    if (win == NULL) return;
    if (text != NULL && text[0] != '\0') {
        size_t total = strlen(text);
        size_t n = linux_utf8_trunc_len(text, total, 511u);
        memcpy(win->wl_ti_commit_pend, text, n);
        win->wl_ti_commit_pend[n] = '\0';
    } else {
        win->wl_ti_commit_pend[0] = '\0';
    }
    win->wl_ti_commit_dirty = 1;
}
static void wl_ti_del_surr(void *d, struct zwp_text_input_v3 *t, uint32_t b, uint32_t a) { (void)d; (void)t; (void)b; (void)a; }
static void wl_ti_done(void *data, struct zwp_text_input_v3 *ti, uint32_t serial) {
    (void)ti; (void)serial;
    FletchLinuxWindow *win = (FletchLinuxWindow *)data;
    if (win == NULL) return;
    if (win->wl_ti_preedit_dirty) {
        memcpy(win->ime_preedit, win->wl_ti_preedit_pend, 512u);
        win->ime_cursor = win->wl_ti_cursor_pend;
        win->wl_ti_preedit_dirty = 0;
    } else {
        win->ime_preedit[0] = '\0';
        win->ime_cursor = 0u;
    }
    if (win->wl_ti_commit_dirty) {
        size_t cl = strnlen(win->wl_ti_commit_pend, 511u);
        if (cl > 0u) linux_push_utf8_chars(win, win->wl_ti_commit_pend, cl);
        win->wl_ti_commit_pend[0] = '\0';
        win->wl_ti_commit_dirty = 0;
    }
}
static const struct zwp_text_input_v3_listener k_wl_ti_listener = {
    .enter = wl_ti_enter,
    .leave = wl_ti_leave,
    .preedit_string = wl_ti_preedit,
    .commit_string = wl_ti_commit_str,
    .delete_surrounding_text = wl_ti_del_surr,
    .done = wl_ti_done,
};

static void wl_seat_caps(void *data, struct wl_seat *seat, uint32_t caps) {
    FletchLinuxWindow *win = (FletchLinuxWindow *)data;
    if ((caps & WL_SEAT_CAPABILITY_KEYBOARD) != 0u && win->wl_keyboard == NULL) {
        win->wl_keyboard = wl_seat_get_keyboard(seat);
        if (win->wl_keyboard != NULL) {
            wl_keyboard_add_listener(win->wl_keyboard, &k_wl_kb_listener, win);
        }
    } else if ((caps & WL_SEAT_CAPABILITY_KEYBOARD) == 0u && win->wl_keyboard != NULL) {
        win->wl_rep_active = 0;
        wl_keyboard_destroy(win->wl_keyboard);
        win->wl_keyboard = NULL;
    }
    if ((caps & WL_SEAT_CAPABILITY_POINTER) != 0u && win->wl_pointer == NULL) {
        win->wl_pointer = wl_seat_get_pointer(seat);
        if (win->wl_pointer != NULL) {
            wl_pointer_add_listener(win->wl_pointer, &k_wl_ptr_listener, win);
            if (win->wl_cursor_shape_mgr != NULL && win->wl_cursor_shape_dev == NULL) {
                win->wl_cursor_shape_dev = fletch_wp_cursor_shape_mgr_get_pointer(win->wl_cursor_shape_mgr, win->wl_pointer);
            }
        }
    } else if ((caps & WL_SEAT_CAPABILITY_POINTER) == 0u && win->wl_pointer != NULL) {
        if (win->wl_cursor_shape_dev != NULL) {
            fletch_wp_cursor_shape_dev_destroy(win->wl_cursor_shape_dev);
            win->wl_cursor_shape_dev = NULL;
        }
        win->wl_ptr_entered = 0;
        wl_pointer_destroy(win->wl_pointer);
        win->wl_pointer = NULL;
    }
    if ((caps & WL_SEAT_CAPABILITY_TOUCH) != 0u && win->wl_touch == NULL) {
        win->wl_touch = wl_seat_get_touch(seat);
        if (win->wl_touch != NULL) {
            wl_touch_add_listener(win->wl_touch, &k_wl_touch_listener, win);
        }
    } else if ((caps & WL_SEAT_CAPABILITY_TOUCH) == 0u && win->wl_touch != NULL) {
        wl_touch_destroy(win->wl_touch);
        win->wl_touch = NULL;
    }
}

static const struct wl_seat_listener k_wl_seat_listener = {
    .capabilities = wl_seat_caps,
};

static void wl_output_geom(void *d, struct wl_output *o, int32_t x, int32_t y, int32_t pw, int32_t ph, int32_t sp, const char *mk, const char *md, int32_t tr) {
    (void)d; (void)o; (void)x; (void)y; (void)pw; (void)ph; (void)sp; (void)mk; (void)md; (void)tr;
}
static void wl_output_mode(void *d, struct wl_output *o, uint32_t fl, int32_t w, int32_t h, int32_t ref) {
    (void)d; (void)o; (void)fl; (void)w; (void)h; (void)ref;
}
static void wl_output_done(void *data, struct wl_output *o) {
    (void)o;
    wl_recompute_scale((FletchLinuxWindow *)data);
}
static void wl_output_scale(void *data, struct wl_output *o, int32_t factor) {
    FletchLinuxWindow *win = (FletchLinuxWindow *)data;
    if (win == NULL || factor <= 0) return;
    if (factor > 4) factor = 4;
    for (int i = 0; i < 16; i++) {
        if (win->wl_outputs[i].obj == o) {
            win->wl_outputs[i].scale = factor;
            break;
        }
    }
    wl_recompute_scale(win);
}
static const struct wl_output_listener k_wl_output_listener = {
    .geometry = wl_output_geom,
    .mode = wl_output_mode,
    .done = wl_output_done,
    .scale = wl_output_scale,
};

static void wl_reg_global(
    void *data,
    struct wl_registry *reg,
    uint32_t id,
    const char *interface,
    uint32_t version
) {
    FletchLinuxWindow *win = (FletchLinuxWindow *)data;
    if (strcmp(interface, wl_compositor_interface.name) == 0 && win->wl_compositor == NULL) {
        uint32_t cver = version < 4u ? version : 4u;
        win->wl_compositor_ver = cver;
        win->wl_compositor = wl_registry_bind(reg, id, &wl_compositor_interface, cver);
    } else if (strcmp(interface, wl_shm_interface.name) == 0 && win->wl_shm == NULL) {
        win->wl_shm = wl_registry_bind(reg, id, &wl_shm_interface, 1u);
    } else if (strcmp(interface, fletch_xdg_wm_base_interface.name) == 0 && win->xdg_wm_base == NULL) {
        win->xdg_wm_base = wl_registry_bind(reg, id, &fletch_xdg_wm_base_interface, 1u);
        if (win->xdg_wm_base != NULL) {
            (void)fletch_xdg_wm_base_add_listener(win->xdg_wm_base, &k_xdg_wm_base_listener, win);
        }
    } else if (strcmp(interface, wl_seat_interface.name) == 0 && win->wl_seat == NULL) {
        uint32_t seat_ver = version < 5u ? version : 5u;
        win->wl_seat = wl_registry_bind(reg, id, &wl_seat_interface, seat_ver);
        if (win->wl_seat != NULL) {
            wl_seat_add_listener(win->wl_seat, &k_wl_seat_listener, win);
        }
    } else if (strcmp(interface, wl_output_interface.name) == 0 && version >= 2u) {
        for (int i = 0; i < 16; i++) {
            if (win->wl_outputs[i].obj == NULL) {
                uint32_t out_ver = version < 3u ? version : 3u;
                win->wl_outputs[i].id = id;
                win->wl_outputs[i].scale = 1;
                win->wl_outputs[i].entered = 0u;
                win->wl_outputs[i].obj = wl_registry_bind(reg, id, &wl_output_interface, out_ver);
                if (win->wl_outputs[i].obj != NULL) {
                    wl_output_add_listener(win->wl_outputs[i].obj, &k_wl_output_listener, win);
                }
                break;
            }
        }
    } else if (strcmp(interface, fletch_wp_cursor_shape_manager_v1_interface.name) == 0 && win->wl_cursor_shape_mgr == NULL) {
        win->wl_cursor_shape_mgr = wl_registry_bind(reg, id, &fletch_wp_cursor_shape_manager_v1_interface, 1u);
    } else if (strcmp(interface, wl_data_device_manager_interface.name) == 0 && win->wl_dnd_mgr == NULL) {
        uint32_t dver = version < 3u ? version : 3u;
        win->wl_dnd_mgr = wl_registry_bind(reg, id, &wl_data_device_manager_interface, dver);
    } else if (strcmp(interface, fletch_zwp_text_input_manager_v3_interface.name) == 0 && win->wl_ti_mgr == NULL) {
        win->wl_ti_mgr = wl_registry_bind(reg, id, &fletch_zwp_text_input_manager_v3_interface, 1u);
    }
}

static void wl_reg_global_remove(void *data, struct wl_registry *reg, uint32_t id) {
    (void)reg;
    FletchLinuxWindow *win = (FletchLinuxWindow *)data;
    if (win == NULL) return;
    for (int i = 0; i < 16; i++) {
        if (win->wl_outputs[i].obj != NULL && win->wl_outputs[i].id == id) {
            wl_output_destroy(win->wl_outputs[i].obj);
            win->wl_outputs[i].obj = NULL;
            win->wl_outputs[i].id = 0u;
            win->wl_outputs[i].entered = 0u;
            win->wl_outputs[i].scale = 1;
            wl_recompute_scale(win);
            break;
        }
    }
}

static const struct wl_registry_listener k_wl_reg_listener = {
    .global = wl_reg_global,
    .global_remove = wl_reg_global_remove,
};

static void wl_cleanup(FletchLinuxWindow *win) {
#if FLETCH_HAVE_XKB
    if (win->xkb_state != NULL) { xkb_state_unref(win->xkb_state); win->xkb_state = NULL; }
    if (win->xkb_keymap != NULL) { xkb_keymap_unref(win->xkb_keymap); win->xkb_keymap = NULL; }
    if (win->xkb_ctx != NULL) { xkb_context_unref(win->xkb_ctx); win->xkb_ctx = NULL; }
#endif
    if (win->wl_ti != NULL) { fletch_zwp_ti_destroy(win->wl_ti); win->wl_ti = NULL; }
    if (win->wl_ti_mgr != NULL) { fletch_zwp_ti_mgr_destroy(win->wl_ti_mgr); win->wl_ti_mgr = NULL; }
    if (win->wl_dnd_offer != NULL) { wl_destroy_tracked_offer(win, win->wl_dnd_offer); win->wl_dnd_offer = NULL; }
    while (win->wl_offers != NULL) {
        FletchWlOfferState *st = win->wl_offers;
        win->wl_offers = st->next;
        if (st->offer != NULL) wl_data_offer_destroy(st->offer);
        free(st);
    }
    if (win->wl_dnd_dev != NULL) { wl_data_device_destroy(win->wl_dnd_dev); win->wl_dnd_dev = NULL; }
    if (win->wl_dnd_mgr != NULL) { wl_data_device_manager_destroy(win->wl_dnd_mgr); win->wl_dnd_mgr = NULL; }
    if (win->wl_cursor_shape_dev != NULL) { fletch_wp_cursor_shape_dev_destroy(win->wl_cursor_shape_dev); win->wl_cursor_shape_dev = NULL; }
    if (win->wl_cursor_shape_mgr != NULL) { fletch_wp_cursor_shape_mgr_destroy(win->wl_cursor_shape_mgr); win->wl_cursor_shape_mgr = NULL; }
    if (win->wl_cursor_surf != NULL) { wl_surface_destroy(win->wl_cursor_surf); win->wl_cursor_surf = NULL; }
    if (win->wl_cursor_theme != NULL && win->wl_cursor_lib != NULL) {
        union { void *p; fletch_wl_cursor_theme_destroy_fn fn; } u_dest;
        u_dest.p = dlsym(win->wl_cursor_lib, "wl_cursor_theme_destroy");
        if (u_dest.fn != NULL) u_dest.fn(win->wl_cursor_theme);
        win->wl_cursor_theme = NULL;
    }
    if (win->wl_cursor_lib != NULL) { (void)dlclose(win->wl_cursor_lib); win->wl_cursor_lib = NULL; }
    if (win->xdg_toplevel != NULL) { fletch_xdg_toplevel_destroy(win->xdg_toplevel); win->xdg_toplevel = NULL; }
    if (win->xdg_surface != NULL) { fletch_xdg_surface_destroy(win->xdg_surface); win->xdg_surface = NULL; }
    if (win->xdg_wm_base != NULL) { fletch_xdg_wm_base_destroy(win->xdg_wm_base); win->xdg_wm_base = NULL; }
    if (win->wl_touch != NULL) { wl_touch_destroy(win->wl_touch); win->wl_touch = NULL; }
    if (win->wl_keyboard != NULL) { wl_keyboard_destroy(win->wl_keyboard); win->wl_keyboard = NULL; }
    if (win->wl_pointer != NULL) { wl_pointer_destroy(win->wl_pointer); win->wl_pointer = NULL; }
    for (int i = 0; i < 16; i++) {
        if (win->wl_outputs[i].obj != NULL) {
            wl_output_destroy(win->wl_outputs[i].obj);
            win->wl_outputs[i].obj = NULL;
        }
    }
    if (win->wl_seat != NULL) { wl_seat_destroy(win->wl_seat); win->wl_seat = NULL; }
    if (win->wl_shm != NULL) { wl_shm_destroy(win->wl_shm); win->wl_shm = NULL; }
    if (win->wl_surface != NULL) { wl_surface_destroy(win->wl_surface); win->wl_surface = NULL; }
    if (win->wl_compositor != NULL) { wl_compositor_destroy(win->wl_compositor); win->wl_compositor = NULL; }
    if (win->wl_registry != NULL) { wl_registry_destroy(win->wl_registry); win->wl_registry = NULL; }
    if (win->wl_display != NULL) { wl_display_disconnect(win->wl_display); win->wl_display = NULL; }
}

static int try_init_wayland(FletchLinuxWindow *win, const char *title) {
    if (!linux_non_empty_env("WAYLAND_DISPLAY")) {
        return 0;
    }
    fletch_xdg_init_types();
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
    if (win->wl_pointer != NULL && win->wl_cursor_shape_mgr != NULL && win->wl_cursor_shape_dev == NULL) {
        win->wl_cursor_shape_dev = fletch_wp_cursor_shape_mgr_get_pointer(win->wl_cursor_shape_mgr, win->wl_pointer);
    }
    if (win->wl_seat != NULL && win->wl_dnd_mgr != NULL) {
        win->wl_dnd_dev = wl_data_device_manager_get_data_device(win->wl_dnd_mgr, win->wl_seat);
        if (win->wl_dnd_dev != NULL) {
            wl_data_device_add_listener(win->wl_dnd_dev, &k_wl_dnd_listener, win);
        }
    }
    if (win->wl_seat != NULL && win->wl_ti_mgr != NULL) {
        win->wl_ti = fletch_zwp_ti_mgr_get_text_input(win->wl_ti_mgr, win->wl_seat);
        if (win->wl_ti != NULL) {
            (void)fletch_zwp_ti_add_listener(win->wl_ti, &k_wl_ti_listener, win);
        }
    }
    win->wl_surface = wl_compositor_create_surface(win->wl_compositor);
    if (win->wl_surface == NULL) {
        wl_cleanup(win);
        return 0;
    }
    wl_surface_add_listener(win->wl_surface, &k_wl_surf_listener, win);
    if (win->xdg_wm_base != NULL) {
        win->xdg_surface = fletch_xdg_wm_base_get_xdg_surface(win->xdg_wm_base, win->wl_surface);
        if (win->xdg_surface != NULL) {
            (void)fletch_xdg_surface_add_listener(win->xdg_surface, &k_xdg_surface_listener, win);
            win->xdg_toplevel = fletch_xdg_surface_get_toplevel(win->xdg_surface);
            if (win->xdg_toplevel != NULL) {
                (void)fletch_xdg_toplevel_add_listener(win->xdg_toplevel, &k_xdg_toplevel_listener, win);
                fletch_xdg_toplevel_set_title(win->xdg_toplevel, title != NULL ? title : "fletch");
                fletch_xdg_toplevel_set_app_id(win->xdg_toplevel, "fletch");
            }
            wl_surface_commit(win->wl_surface);
            (void)wl_display_roundtrip(win->wl_display);
        }
    }
    wl_recompute_scale(win);
    win->backend = FLETCH_BACKEND_WAYLAND;
    return 1;
}
#endif

#if FLETCH_HAVE_X11
static int x11_xim_preedit_start(XIC xic, XPointer client_data, XPointer call_data) {
    (void)xic; (void)client_data; (void)call_data;
    return -1;
}

static void x11_xim_preedit_done(XIM xim, XPointer client_data, XPointer call_data) {
    (void)xim; (void)call_data;
    FletchLinuxWindow *win = (FletchLinuxWindow *)client_data;
    if (win != NULL) {
        win->ime_preedit[0] = '\0';
        win->ime_cursor = 0u;
    }
}

static void x11_xim_preedit_draw(XIM xim, XPointer client_data, XPointer call_data) {
    (void)xim;
    FletchLinuxWindow *win = (FletchLinuxWindow *)client_data;
    XIMPreeditDrawCallbackStruct *pd = (XIMPreeditDrawCallbackStruct *)call_data;
    if (win == NULL || pd == NULL) return;
    size_t old_len = strnlen(win->ime_preedit, 511u);
    size_t old_chars = linux_utf8_byte_to_char(win->ime_preedit, old_len, old_len);
    size_t c0 = pd->chg_first < 0 ? 0u : (size_t)pd->chg_first;
    if (c0 > old_chars) c0 = old_chars;
    size_t clen = pd->chg_length < 0 ? 0u : (size_t)pd->chg_length;
    if (c0 + clen > old_chars) clen = old_chars - c0;
    size_t b0 = linux_utf8_char_to_byte(win->ime_preedit, old_len, c0);
    size_t b1 = linux_utf8_char_to_byte(win->ime_preedit, old_len, c0 + clen);

    if (pd->text != NULL &&
        ((!pd->text->encoding_is_wchar && pd->text->string.multi_byte == NULL) ||
         (pd->text->encoding_is_wchar && pd->text->string.wide_char == NULL))) {
        size_t caret_chars = pd->caret >= 0 ? (size_t)pd->caret : 0u;
        win->ime_cursor = (uint32_t)linux_utf8_char_to_byte(win->ime_preedit, old_len, caret_chars);
        return;
    }
    char ins[512];
    size_t ins_len = 0u;
    if (pd->text != NULL && pd->text->length > 0) {
        if (!pd->text->encoding_is_wchar && pd->text->string.multi_byte != NULL) {
            size_t total = strlen(pd->text->string.multi_byte);
            ins_len = linux_utf8_trunc_len(pd->text->string.multi_byte, total, 511u);
            if (ins_len > 0u) memcpy(ins, pd->text->string.multi_byte, ins_len);
        } else if (pd->text->encoding_is_wchar && pd->text->string.wide_char != NULL) {
            size_t wlen = (size_t)pd->text->length;
            for (size_t i = 0u; i < wlen && ins_len + 4u < sizeof(ins); i++) {
                uint32_t cp = (uint32_t)pd->text->string.wide_char[i];
                if (cp < 0x80u) { ins[ins_len++] = (char)cp; }
                else if (cp < 0x800u) { ins[ins_len++] = (char)(0xC0u | (cp >> 6)); ins[ins_len++] = (char)(0x80u | (cp & 0x3Fu)); }
                else if (cp < 0x10000u) { ins[ins_len++] = (char)(0xE0u | (cp >> 12)); ins[ins_len++] = (char)(0x80u | ((cp >> 6) & 0x3Fu)); ins[ins_len++] = (char)(0x80u | (cp & 0x3Fu)); }
                else if (cp <= 0x10FFFFu) { ins[ins_len++] = (char)(0xF0u | (cp >> 18)); ins[ins_len++] = (char)(0x80u | ((cp >> 12) & 0x3Fu)); ins[ins_len++] = (char)(0x80u | ((cp >> 6) & 0x3Fu)); ins[ins_len++] = (char)(0x80u | (cp & 0x3Fu)); }
            }
        }
    }
    ins[ins_len] = '\0';

    char out[512];
    size_t pos = 0u;
    size_t pre_cp = linux_utf8_trunc_len(win->ime_preedit, b0, 511u);
    if (pre_cp > 0u) { memcpy(out + pos, win->ime_preedit, pre_cp); pos += pre_cp; }
    if (pos < 511u && ins_len > 0u) {
        size_t ins_cp = linux_utf8_trunc_len(ins, ins_len, 511u - pos);
        if (ins_cp > 0u) { memcpy(out + pos, ins, ins_cp); pos += ins_cp; }
    }
    if (pos < 511u && b1 < old_len) {
        size_t suf_cp = linux_utf8_trunc_len(win->ime_preedit + b1, old_len - b1, 511u - pos);
        if (suf_cp > 0u) { memcpy(out + pos, win->ime_preedit + b1, suf_cp); pos += suf_cp; }
    }
    out[pos] = '\0';
    memcpy(win->ime_preedit, out, pos + 1u);
    size_t caret_chars = pd->caret >= 0 ? (size_t)pd->caret : 0u;
    win->ime_cursor = (uint32_t)linux_utf8_char_to_byte(win->ime_preedit, pos, caret_chars);
}

static void x11_xim_preedit_caret(XIM xim, XPointer client_data, XPointer call_data) {
    (void)xim;
    FletchLinuxWindow *win = (FletchLinuxWindow *)client_data;
    XIMPreeditCaretCallbackStruct *pc = (XIMPreeditCaretCallbackStruct *)call_data;
    if (win == NULL || pc == NULL) return;
    size_t n = strnlen(win->ime_preedit, 511u);
    size_t total_chars = linux_utf8_byte_to_char(win->ime_preedit, n, n);
    size_t cur_char = linux_utf8_byte_to_char(win->ime_preedit, n, win->ime_cursor < n ? (size_t)win->ime_cursor : n);
    switch (pc->direction) {
        case XIMAbsolutePosition:
            cur_char = pc->position >= 0 ? (size_t)pc->position : 0u;
            break;
        case XIMForwardChar:
        case XIMForwardWord:
            if (cur_char < total_chars) cur_char += 1u;
            break;
        case XIMBackwardChar:
        case XIMBackwardWord:
            if (cur_char > 0u) cur_char -= 1u;
            break;
        case XIMLineStart:
            cur_char = 0u;
            break;
        case XIMLineEnd:
            cur_char = total_chars;
            break;
        case XIMDontChange:
        default:
            break;
    }
    if (cur_char > total_chars) cur_char = total_chars;
    pc->position = (int)cur_char;
    win->ime_cursor = (uint32_t)linux_utf8_char_to_byte(win->ime_preedit, n, cur_char);
}

static int try_init_x11(FletchLinuxWindow *win, const char *title, uint32_t w, uint32_t h) {
    if (!linux_non_empty_env("DISPLAY")) {
        return 0;
    }
    (void)setlocale(LC_CTYPE, "");
    (void)XSetLocaleModifiers("");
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
    win->x11_net_wm_name = XInternAtom(dpy, "_NET_WM_NAME", False);
    win->x11_utf8_string = XInternAtom(dpy, "UTF8_STRING", False);
    win->x11_net_wm_state = XInternAtom(dpy, "_NET_WM_STATE", False);
    win->x11_net_wm_state_fullscreen = XInternAtom(dpy, "_NET_WM_STATE_FULLSCREEN", False);
    if (title != NULL) {
        XStoreName(dpy, xwin, title);
        XChangeProperty(dpy, xwin, win->x11_net_wm_name, win->x11_utf8_string, 8, PropModeReplace,
            (const unsigned char *)title, (int)strlen(title));
    }
    Atom wm_delete = XInternAtom(dpy, "WM_DELETE_WINDOW", False);
    XSetWMProtocols(dpy, xwin, &wm_delete, 1);
    win->x11_xdnd_aware = XInternAtom(dpy, "XdndAware", False);
    win->x11_xdnd_enter = XInternAtom(dpy, "XdndEnter", False);
    win->x11_xdnd_position = XInternAtom(dpy, "XdndPosition", False);
    win->x11_xdnd_status = XInternAtom(dpy, "XdndStatus", False);
    win->x11_xdnd_drop = XInternAtom(dpy, "XdndDrop", False);
    win->x11_xdnd_finished = XInternAtom(dpy, "XdndFinished", False);
    win->x11_xdnd_leave = XInternAtom(dpy, "XdndLeave", False);
    win->x11_xdnd_type_list = XInternAtom(dpy, "XdndTypeList", False);
    win->x11_xdnd_selection = XInternAtom(dpy, "XdndSelection", False);
    win->x11_xdnd_action_copy = XInternAtom(dpy, "XdndActionCopy", False);
    win->x11_uri_list = XInternAtom(dpy, "text/uri-list", False);
    win->x11_prop_target = XInternAtom(dpy, "FLETCH_XDND_DATA", False);
#if FLETCH_HAVE_X11_XATOM
    Atom xdnd_ver = 5u;
    XChangeProperty(dpy, xwin, win->x11_xdnd_aware, XA_ATOM, 32, PropModeReplace, (unsigned char *)&xdnd_ver, 1);
#endif
#if FLETCH_HAVE_X11_XKB
    Bool supported = False;
    (void)XkbSetDetectableAutoRepeat(dpy, True, &supported);
    win->x11_xkb_detectable = supported ? 1 : 0;
#endif
    XIM xim = XOpenIM(dpy, NULL, NULL, NULL);
    if (xim != NULL) {
        XIMStyles *styles = NULL;
        int has_cb = 0;
        XIMStyle cb_style = 0u;
        if (XGetIMValues(xim, XNQueryInputStyle, &styles, NULL) == NULL && styles != NULL) {
            for (unsigned short si = 0u; si < styles->count_styles; si++) {
                XIMStyle st = styles->supported_styles[si];
                if ((st & (XIMPreeditCallbacks | XIMStatusNothing)) ==
                    (XIMPreeditCallbacks | XIMStatusNothing)) {
                    cb_style = XIMPreeditCallbacks | XIMStatusNothing;
                    has_cb = 1;
                    break;
                }
                if (cb_style == 0u &&
                    (st & (XIMPreeditCallbacks | XIMStatusNone)) ==
                    (XIMPreeditCallbacks | XIMStatusNone)) {
                    cb_style = XIMPreeditCallbacks | XIMStatusNone;
                    has_cb = 1;
                }
            }
            XFree(styles);
        }
        XIC xic = NULL;
        if (has_cb) {
            XIMCallback cb_start = { (XPointer)win, (XIMProc)(void (*)(void))x11_xim_preedit_start };
            XIMCallback cb_done  = { (XPointer)win, x11_xim_preedit_done };
            XIMCallback cb_draw  = { (XPointer)win, x11_xim_preedit_draw };
            XIMCallback cb_caret = { (XPointer)win, x11_xim_preedit_caret };
            XVaNestedList pre_attr = XVaCreateNestedList(0,
                XNPreeditStartCallback, &cb_start,
                XNPreeditDoneCallback,  &cb_done,
                XNPreeditDrawCallback,  &cb_draw,
                XNPreeditCaretCallback, &cb_caret,
                NULL);
            if (pre_attr != NULL) {
                xic = XCreateIC(xim,
                    XNInputStyle, cb_style,
                    XNClientWindow, xwin,
                    XNFocusWindow, xwin,
                    XNPreeditAttributes, pre_attr,
                    NULL);
                XFree(pre_attr);
            }
        }
        if (xic == NULL) {
            xic = XCreateIC(xim,
                XNInputStyle, XIMPreeditNothing | XIMStatusNothing,
                XNClientWindow, xwin,
                XNFocusWindow, xwin,
                NULL);
        }
        win->x11_xim = xim;
        win->x11_xic = xic;
    }
    XSelectInput(
        dpy,
        xwin,
        KeyPressMask | KeyReleaseMask | ButtonPressMask | ButtonReleaseMask |
            PointerMotionMask | StructureNotifyMask | FocusChangeMask
    );
    XMapWindow(dpy, xwin);
    XFlush(dpy);
    win->x11_display = dpy;
    win->x11_window = xwin;
    win->x11_wm_delete = wm_delete;
    win->backend = FLETCH_BACKEND_X11;
    return 1;
}
#endif

#if FLETCH_HAVE_VULKAN
#if FLETCH_HAVE_VK_RENDER
static const char *const kFletchVkVs2D =
    "#version 450\n"
    "layout(location=0) in vec2 a_pos;\n"
    "layout(location=1) in vec2 a_uv;\n"
    "layout(location=2) in vec4 a_col;\n"
    "layout(push_constant) uniform PC { float vp_w; float vp_h; } pc;\n"
    "layout(location=0) out vec2 v_uv;\n"
    "layout(location=1) out vec4 v_col;\n"
    "void main() {\n"
    "    float nx = (a_pos.x / pc.vp_w) * 2.0 - 1.0;\n"
    "    float ny = (a_pos.y / pc.vp_h) * 2.0 - 1.0;\n"
    "    gl_Position = vec4(nx, ny, 0.0, 1.0);\n"
    "    v_uv = a_uv;\n"
    "    v_col = a_col;\n"
    "}\n";

static const char *const kFletchVkVs3D =
    "#version 450\n"
    "layout(location=0) in vec3 a_pos;\n"
    "layout(location=1) in vec3 a_nrm;\n"
    "layout(location=2) in vec2 a_uv;\n"
    "layout(location=3) in vec4 a_col;\n"
    "layout(set=0, binding=0, std140) uniform U3D {\n"
    "    vec4 mvp_x; vec4 mvp_y; vec4 mvp_z; vec4 mvp_w;\n"
    "    vec4 camera_pos;\n"
    "    vec4 ambient;\n"
    "    vec4 mat_albedo;\n"
    "    vec4 mat_pbr;\n"
    "    vec4 mat_emissive;\n"
    "    vec4 l0_pk; vec4 l0_dr; vec4 l0_ci; vec4 l0_cp;\n"
    "    vec4 l1_pk; vec4 l1_dr; vec4 l1_ci; vec4 l1_cp;\n"
    "    vec4 l2_pk; vec4 l2_dr; vec4 l2_ci; vec4 l2_cp;\n"
    "    vec4 l3_pk; vec4 l3_dr; vec4 l3_ci; vec4 l3_cp;\n"
    "} u;\n"
    "layout(set=1, binding=0, std140) uniform Env {\n"
    "    vec4 lvp_x; vec4 lvp_y; vec4 lvp_z; vec4 lvp_w;\n"
    "    vec4 shadow_params;\n"
    "    vec4 sky_zenith;\n"
    "    vec4 sky_horizon;\n"
    "    vec4 sky_ground;\n"
    "    vec4 sun_dir_ibl;\n"
    "} env;\n"
    "layout(set=1, binding=7, std140) uniform Ext3D {\n"
    "    vec4 pbr_ext;\n"
    "    vec4 sss_color_wrap;\n"
    "    vec4 fog_color_mode;\n"
    "    vec4 fog_params;\n"
    "    vec4 fog_height;\n"
    "    vec4 lvp1_x; vec4 lvp1_y; vec4 lvp1_z; vec4 lvp1_w;\n"
    "    vec4 csm_params;\n"
    "    vec4 extra_meta;\n"
    "    vec4 extra_lights[48];\n"
    "} ext;\n"
    "bool extIsActive() {\n"
    "    return ext.pbr_ext.x > 0.5 || ext.pbr_ext.y > 0.0 || ext.pbr_ext.w > 0.0 ||\n"
    "           ext.fog_color_mode.w > 0.5 || ext.extra_meta.x > 0.5 ||\n"
    "           ext.csm_params.x > 0.5 || ext.csm_params.z > 0.0;\n"
    "}\n"
    "layout(location=0) out vec2 v_uv;\n"
    "layout(location=1) out vec3 v_other;\n"
    "layout(location=2) out vec3 v_dir0;\n"
    "layout(location=3) out vec3 v_wpos;\n"
    "layout(location=4) out vec3 v_wnrm;\n"
    "layout(location=5) out vec3 v_base_rgb;\n"
    "layout(location=6) out float v_alpha;\n"
    "vec3 evalLight(vec3 wpos, vec3 nn, vec3 vdir, vec3 baseRgb, float diffFactor, vec3 specTint, float shininess, float matSpec, vec4 pk, vec4 dr, vec4 ci, vec4 cp) {\n"
    "    int kind = int(pk.w + 0.5);\n"
    "    if (kind == 0) return vec3(0.0);\n"
    "    vec3 lvec = vec3(0.0);\n"
    "    float atten = 0.0;\n"
    "    if (kind == 1) {\n"
    "        float ll = length(dr.xyz);\n"
    "        lvec = (ll > 1e-8) ? (dr.xyz / ll) : vec3(0.0);\n"
    "        atten = 1.0;\n"
    "    } else {\n"
    "        vec3 toL = pk.xyz - wpos;\n"
    "        float dist = length(toL);\n"
    "        if (dist <= 0.0001) return vec3(0.0);\n"
    "        lvec = toL / dist;\n"
    "        float norm = (dr.w > 0.001) ? clamp(1.0 - dist / dr.w, 0.0, 1.0) : 1.0;\n"
    "        float dAtt = (norm * norm) / (1.0 + 0.09 * dist + 0.032 * dist * dist);\n"
    "        if (kind == 3) {\n"
    "            float al = length(dr.xyz);\n"
    "            vec3 axis = (al > 1e-8) ? (dr.xyz / al) : vec3(0.0);\n"
    "            float ct = dot(-lvec, axis);\n"
    "            float span = max(cp.x - cp.y, 0.0001);\n"
    "            atten = dAtt * clamp((ct - cp.y) / span, 0.0, 1.0);\n"
    "        } else {\n"
    "            atten = dAtt;\n"
    "        }\n"
    "    }\n"
    "    if (atten <= 0.0) return vec3(0.0);\n"
    "    float ndl = max(dot(nn, lvec), 0.0);\n"
    "    float spec = 0.0;\n"
    "    if (ndl > 0.0 && matSpec > 0.0) {\n"
    "        vec3 hv = lvec + vdir;\n"
    "        float hl = length(hv);\n"
    "        vec3 hn = (hl > 1e-8) ? (hv / hl) : vec3(0.0);\n"
    "        float ndh = max(dot(nn, hn), 0.0);\n"
    "        if (ndh > 0.0) spec = pow(ndh, shininess) * matSpec;\n"
    "    }\n"
    "    return (baseRgb * diffFactor * ndl + specTint * spec) * ci.xyz * (ci.w * atten);\n"
    "}\n"
    "void main() {\n"
    "    mat4 mvp = mat4(u.mvp_x, u.mvp_y, u.mvp_z, u.mvp_w);\n"
    "    vec4 clip = mvp * vec4(a_pos, 1.0);\n"
    "    clip.y = -clip.y;\n"
    "    gl_Position = clip;\n"
    "    v_uv = a_uv;\n"
    "    v_wpos = a_pos;\n"
    "    vec3 baseRgb = a_col.rgb * u.mat_albedo.rgb;\n"
    "    float baseA = a_col.a * u.mat_albedo.a;\n"
    "    float nl = length(a_nrm);\n"
    "    vec3 nn = (nl > 1e-8) ? (a_nrm / nl) : vec3(0.0);\n"
    "    v_wnrm = nn;\n"
    "    vec3 vd = u.camera_pos.xyz - a_pos;\n"
    "    float vl = length(vd);\n"
    "    vec3 vdir = (vl > 1e-8) ? (vd / vl) : vec3(0.0);\n"
    "    float metal = clamp(u.mat_pbr.x, 0.0, 1.0);\n"
    "    float sm = clamp(1.0 - u.mat_pbr.y, 0.0, 1.0);\n"
    "    float shininess = 4.0 + 124.0 * sm * sm;\n"
    "    float diffFactor = 1.0 - 0.5 * metal;\n"
    "    vec3 specTint = vec3(1.0) + (baseRgb - vec3(1.0)) * metal;\n"
    "    int vs_pbr_flags = int(u.camera_pos.w + 0.5);\n"
    "    if (vs_pbr_flags != 0 || extIsActive()) {\n"
    "        v_other = vec3(0.0);\n"
    "        v_dir0 = vec3(0.0);\n"
    "    } else {\n"
    "        vec3 other = baseRgb * (u.ambient.rgb * u.ambient.w);\n"
    "        vec3 dir0 = evalLight(a_pos, nn, vdir, baseRgb, diffFactor, specTint, shininess, u.mat_pbr.z, u.l0_pk, u.l0_dr, u.l0_ci, u.l0_cp);\n"
    "        other += evalLight(a_pos, nn, vdir, baseRgb, diffFactor, specTint, shininess, u.mat_pbr.z, u.l1_pk, u.l1_dr, u.l1_ci, u.l1_cp);\n"
    "        other += evalLight(a_pos, nn, vdir, baseRgb, diffFactor, specTint, shininess, u.mat_pbr.z, u.l2_pk, u.l2_dr, u.l2_ci, u.l2_cp);\n"
    "        other += evalLight(a_pos, nn, vdir, baseRgb, diffFactor, specTint, shininess, u.mat_pbr.z, u.l3_pk, u.l3_dr, u.l3_ci, u.l3_cp);\n"
    "        other += u.mat_emissive.rgb * u.mat_pbr.w;\n"
    "        if (env.shadow_params.x < 0.5) {\n"
    "            vec3 sum = other + dir0;\n"
    "            float v_max = (u.l3_cp.w > 0.5) ? 65504.0 : 1.0;\n"
    "            v_other = (env.sky_zenith.w > 0.5 && env.sky_horizon.w > 0.0) ? sum : clamp(sum, 0.0, v_max);\n"
    "            v_dir0 = vec3(0.0);\n"
    "        } else {\n"
    "            v_other = other;\n"
    "            v_dir0 = dir0;\n"
    "        }\n"
    "    }\n"
    "    v_base_rgb = baseRgb;\n"
    "    v_alpha = clamp(baseA, 0.0, 1.0);\n"
    "}\n";

static const char *const kFletchVkVs3DInst =
    "#version 450\n"
    "layout(location=0) in vec3 a_pos;\n"
    "layout(location=1) in vec3 a_nrm;\n"
    "layout(location=2) in vec2 a_uv;\n"
    "layout(location=3) in vec4 a_col;\n"
    "struct Inst { vec4 mx; vec4 my; vec4 mz; vec4 mw; vec4 tint; };\n"
    "layout(set=0, binding=0, std140) uniform U3D {\n"
    "    vec4 mvp_x; vec4 mvp_y; vec4 mvp_z; vec4 mvp_w;\n"
    "    vec4 camera_pos;\n"
    "    vec4 ambient;\n"
    "    vec4 mat_albedo;\n"
    "    vec4 mat_pbr;\n"
    "    vec4 mat_emissive;\n"
    "    vec4 l0_pk; vec4 l0_dr; vec4 l0_ci; vec4 l0_cp;\n"
    "    vec4 l1_pk; vec4 l1_dr; vec4 l1_ci; vec4 l1_cp;\n"
    "    vec4 l2_pk; vec4 l2_dr; vec4 l2_ci; vec4 l2_cp;\n"
    "    vec4 l3_pk; vec4 l3_dr; vec4 l3_ci; vec4 l3_cp;\n"
    "} u;\n"
    "layout(set=1, binding=0, std140) uniform Env {\n"
    "    vec4 lvp_x; vec4 lvp_y; vec4 lvp_z; vec4 lvp_w;\n"
    "    vec4 shadow_params;\n"
    "    vec4 sky_zenith;\n"
    "    vec4 sky_horizon;\n"
    "    vec4 sky_ground;\n"
    "    vec4 sun_dir_ibl;\n"
    "} env;\n"
    "layout(set=1, binding=7, std140) uniform Ext3D {\n"
    "    vec4 pbr_ext;\n"
    "    vec4 sss_color_wrap;\n"
    "    vec4 fog_color_mode;\n"
    "    vec4 fog_params;\n"
    "    vec4 fog_height;\n"
    "    vec4 lvp1_x; vec4 lvp1_y; vec4 lvp1_z; vec4 lvp1_w;\n"
    "    vec4 csm_params;\n"
    "    vec4 extra_meta;\n"
    "    vec4 extra_lights[48];\n"
    "} ext;\n"
    "bool extIsActive() {\n"
    "    return ext.pbr_ext.x > 0.5 || ext.pbr_ext.y > 0.0 || ext.pbr_ext.w > 0.0 ||\n"
    "           ext.fog_color_mode.w > 0.5 || ext.extra_meta.x > 0.5 ||\n"
    "           ext.csm_params.x > 0.5 || ext.csm_params.z > 0.0;\n"
    "}\n"
    "layout(set=1, binding=2, std430) readonly buffer Insts { Inst items[]; } insts;\n"
    "layout(location=0) out vec2 v_uv;\n"
    "layout(location=1) out vec3 v_other;\n"
    "layout(location=2) out vec3 v_dir0;\n"
    "layout(location=3) out vec3 v_wpos;\n"
    "layout(location=4) out vec3 v_wnrm;\n"
    "layout(location=5) out vec3 v_base_rgb;\n"
    "layout(location=6) out float v_alpha;\n"
    "vec3 evalLight(vec3 wpos, vec3 nn, vec3 vdir, vec3 baseRgb, float diffFactor, vec3 specTint, float shininess, float matSpec, vec4 pk, vec4 dr, vec4 ci, vec4 cp) {\n"
    "    int kind = int(pk.w + 0.5);\n"
    "    if (kind == 0) return vec3(0.0);\n"
    "    vec3 lvec = vec3(0.0);\n"
    "    float atten = 0.0;\n"
    "    if (kind == 1) {\n"
    "        float ll = length(dr.xyz);\n"
    "        lvec = (ll > 1e-8) ? (dr.xyz / ll) : vec3(0.0);\n"
    "        atten = 1.0;\n"
    "    } else {\n"
    "        vec3 toL = pk.xyz - wpos;\n"
    "        float dist = length(toL);\n"
    "        if (dist <= 0.0001) return vec3(0.0);\n"
    "        lvec = toL / dist;\n"
    "        float norm = (dr.w > 0.001) ? clamp(1.0 - dist / dr.w, 0.0, 1.0) : 1.0;\n"
    "        float dAtt = (norm * norm) / (1.0 + 0.09 * dist + 0.032 * dist * dist);\n"
    "        if (kind == 3) {\n"
    "            float al = length(dr.xyz);\n"
    "            vec3 axis = (al > 1e-8) ? (dr.xyz / al) : vec3(0.0);\n"
    "            float ct = dot(-lvec, axis);\n"
    "            float span = max(cp.x - cp.y, 0.0001);\n"
    "            atten = dAtt * clamp((ct - cp.y) / span, 0.0, 1.0);\n"
    "        } else {\n"
    "            atten = dAtt;\n"
    "        }\n"
    "    }\n"
    "    if (atten <= 0.0) return vec3(0.0);\n"
    "    float ndl = max(dot(nn, lvec), 0.0);\n"
    "    float spec = 0.0;\n"
    "    if (ndl > 0.0 && matSpec > 0.0) {\n"
    "        vec3 hv = lvec + vdir;\n"
    "        float hl = length(hv);\n"
    "        vec3 hn = (hl > 1e-8) ? (hv / hl) : vec3(0.0);\n"
    "        float ndh = max(dot(nn, hn), 0.0);\n"
    "        if (ndh > 0.0) spec = pow(ndh, shininess) * matSpec;\n"
    "    }\n"
    "    return (baseRgb * diffFactor * ndl + specTint * spec) * ci.xyz * (ci.w * atten);\n"
    "}\n"
    "void main() {\n"
    "    Inst ins = insts.items[gl_InstanceIndex];\n"
    "    mat4 mod = mat4(ins.mx, ins.my, ins.mz, ins.mw);\n"
    "    vec3 wpos = (mod * vec4(a_pos, 1.0)).xyz;\n"
    "    vec3 wn = (mod * vec4(a_nrm, 0.0)).xyz;\n"
    "    mat4 mvp = mat4(u.mvp_x, u.mvp_y, u.mvp_z, u.mvp_w);\n"
    "    vec4 clip = mvp * vec4(wpos, 1.0);\n"
    "    clip.y = -clip.y;\n"
    "    gl_Position = clip;\n"
    "    v_uv = a_uv;\n"
    "    v_wpos = wpos;\n"
    "    vec4 vcol = a_col * ins.tint;\n"
    "    vec3 baseRgb = vcol.rgb * u.mat_albedo.rgb;\n"
    "    float baseA = vcol.a * u.mat_albedo.a;\n"
    "    float nl = length(wn);\n"
    "    vec3 nn = (nl > 1e-8) ? (wn / nl) : vec3(0.0);\n"
    "    v_wnrm = nn;\n"
    "    vec3 vd = u.camera_pos.xyz - wpos;\n"
    "    float vl = length(vd);\n"
    "    vec3 vdir = (vl > 1e-8) ? (vd / vl) : vec3(0.0);\n"
    "    float metal = clamp(u.mat_pbr.x, 0.0, 1.0);\n"
    "    float sm = clamp(1.0 - u.mat_pbr.y, 0.0, 1.0);\n"
    "    float shininess = 4.0 + 124.0 * sm * sm;\n"
    "    float diffFactor = 1.0 - 0.5 * metal;\n"
    "    vec3 specTint = vec3(1.0) + (baseRgb - vec3(1.0)) * metal;\n"
    "    int vs_pbr_flags = int(u.camera_pos.w + 0.5);\n"
    "    if (vs_pbr_flags != 0 || extIsActive()) {\n"
    "        v_other = vec3(0.0);\n"
    "        v_dir0 = vec3(0.0);\n"
    "    } else {\n"
    "        vec3 other = baseRgb * (u.ambient.rgb * u.ambient.w);\n"
    "        vec3 dir0 = evalLight(wpos, nn, vdir, baseRgb, diffFactor, specTint, shininess, u.mat_pbr.z, u.l0_pk, u.l0_dr, u.l0_ci, u.l0_cp);\n"
    "        other += evalLight(wpos, nn, vdir, baseRgb, diffFactor, specTint, shininess, u.mat_pbr.z, u.l1_pk, u.l1_dr, u.l1_ci, u.l1_cp);\n"
    "        other += evalLight(wpos, nn, vdir, baseRgb, diffFactor, specTint, shininess, u.mat_pbr.z, u.l2_pk, u.l2_dr, u.l2_ci, u.l2_cp);\n"
    "        other += evalLight(wpos, nn, vdir, baseRgb, diffFactor, specTint, shininess, u.mat_pbr.z, u.l3_pk, u.l3_dr, u.l3_ci, u.l3_cp);\n"
    "        other += u.mat_emissive.rgb * u.mat_pbr.w;\n"
    "        if (env.shadow_params.x < 0.5) {\n"
    "            vec3 sum = other + dir0;\n"
    "            float v_max = (u.l3_cp.w > 0.5) ? 65504.0 : 1.0;\n"
    "            v_other = (env.sky_zenith.w > 0.5 && env.sky_horizon.w > 0.0) ? sum : clamp(sum, 0.0, v_max);\n"
    "            v_dir0 = vec3(0.0);\n"
    "        } else {\n"
    "            v_other = other;\n"
    "            v_dir0 = dir0;\n"
    "        }\n"
    "    }\n"
    "    v_base_rgb = baseRgb;\n"
    "    v_alpha = clamp(baseA, 0.0, 1.0);\n"
    "}\n";

static const char *const kFletchVkFs3D =
    "#version 450\n"
    "layout(set=0, binding=0, std140) uniform U3D {\n"
    "    vec4 mvp_x; vec4 mvp_y; vec4 mvp_z; vec4 mvp_w;\n"
    "    vec4 camera_pos;\n"
    "    vec4 ambient;\n"
    "    vec4 mat_albedo;\n"
    "    vec4 mat_pbr;\n"
    "    vec4 mat_emissive;\n"
    "    vec4 l0_pk; vec4 l0_dr; vec4 l0_ci; vec4 l0_cp;\n"
    "    vec4 l1_pk; vec4 l1_dr; vec4 l1_ci; vec4 l1_cp;\n"
    "    vec4 l2_pk; vec4 l2_dr; vec4 l2_ci; vec4 l2_cp;\n"
    "    vec4 l3_pk; vec4 l3_dr; vec4 l3_ci; vec4 l3_cp;\n"
    "} u;\n"
    "layout(set=0, binding=1) uniform sampler2D u_tex;\n"
    "layout(set=1, binding=0, std140) uniform Env {\n"
    "    vec4 lvp_x; vec4 lvp_y; vec4 lvp_z; vec4 lvp_w;\n"
    "    vec4 shadow_params;\n"
    "    vec4 sky_zenith;\n"
    "    vec4 sky_horizon;\n"
    "    vec4 sky_ground;\n"
    "    vec4 sun_dir_ibl;\n"
    "} env;\n"
    "layout(set=1, binding=1) uniform sampler2D u_shadow;\n"
    "layout(set=1, binding=4) uniform sampler2D u_normal_tex;\n"
    "layout(set=1, binding=5) uniform sampler2D u_mr_tex;\n"
    "layout(set=1, binding=6) uniform sampler2D u_em_tex;\n"
    "layout(set=1, binding=7, std140) uniform Ext3D {\n"
    "    vec4 pbr_ext;\n"
    "    vec4 sss_color_wrap;\n"
    "    vec4 fog_color_mode;\n"
    "    vec4 fog_params;\n"
    "    vec4 fog_height;\n"
    "    vec4 lvp1_x; vec4 lvp1_y; vec4 lvp1_z; vec4 lvp1_w;\n"
    "    vec4 csm_params;\n"
    "    vec4 extra_meta;\n"
    "    vec4 extra_lights[48];\n"
    "} ext;\n"
    "bool extIsActive() {\n"
    "    return ext.pbr_ext.x > 0.5 || ext.pbr_ext.y > 0.0 || ext.pbr_ext.w > 0.0 ||\n"
    "           ext.fog_color_mode.w > 0.5 || ext.extra_meta.x > 0.5 ||\n"
    "           ext.csm_params.x > 0.5 || ext.csm_params.z > 0.0;\n"
    "}\n"
    "layout(location=0) in vec2 v_uv;\n"
    "layout(location=1) in vec3 v_other;\n"
    "layout(location=2) in vec3 v_dir0;\n"
    "layout(location=3) in vec3 v_wpos;\n"
    "layout(location=4) in vec3 v_wnrm;\n"
    "layout(location=5) in vec3 v_base_rgb;\n"
    "layout(location=6) in float v_alpha;\n"
    "layout(location=0) out vec4 o_col;\n"
    "vec3 evalLight(vec3 wpos, vec3 nn, vec3 vdir, vec3 baseRgb, float diffFactor, vec3 specTint, float shininess, float matSpec, vec4 pk, vec4 dr, vec4 ci, vec4 cp) {\n"
    "    int kind = int(pk.w + 0.5);\n"
    "    if (kind == 0) return vec3(0.0);\n"
    "    vec3 lvec = vec3(0.0);\n"
    "    float atten = 0.0;\n"
    "    if (kind == 1) {\n"
    "        float ll = length(dr.xyz);\n"
    "        lvec = (ll > 1e-8) ? (dr.xyz / ll) : vec3(0.0);\n"
    "        atten = 1.0;\n"
    "    } else {\n"
    "        vec3 toL = pk.xyz - wpos;\n"
    "        float dist = length(toL);\n"
    "        if (dist <= 0.0001) return vec3(0.0);\n"
    "        lvec = toL / dist;\n"
    "        float norm = (dr.w > 0.001) ? clamp(1.0 - dist / dr.w, 0.0, 1.0) : 1.0;\n"
    "        float dAtt = (norm * norm) / (1.0 + 0.09 * dist + 0.032 * dist * dist);\n"
    "        if (kind == 3) {\n"
    "            float al = length(dr.xyz);\n"
    "            vec3 axis = (al > 1e-8) ? (dr.xyz / al) : vec3(0.0);\n"
    "            float ct = dot(-lvec, axis);\n"
    "            float span = max(cp.x - cp.y, 0.0001);\n"
    "            atten = dAtt * clamp((ct - cp.y) / span, 0.0, 1.0);\n"
    "        } else {\n"
    "            atten = dAtt;\n"
    "        }\n"
    "    }\n"
    "    if (atten <= 0.0) return vec3(0.0);\n"
    "    float ndl = max(dot(nn, lvec), 0.0);\n"
    "    float spec = 0.0;\n"
    "    if (ndl > 0.0 && matSpec > 0.0) {\n"
    "        vec3 hv = lvec + vdir;\n"
    "        float hl = length(hv);\n"
    "        vec3 hn = (hl > 1e-8) ? (hv / hl) : vec3(0.0);\n"
    "        float ndh = max(dot(nn, hn), 0.0);\n"
    "        if (ndh > 0.0) spec = pow(ndh, shininess) * matSpec;\n"
    "    }\n"
    "    return (baseRgb * diffFactor * ndl + specTint * spec) * ci.xyz * (ci.w * atten);\n"
    "}\n"
    "vec3 evalSky(vec3 dir, float max_rgb) {\n"
    "    float dl = length(dir);\n"
    "    vec3 d = (dl > 1e-8) ? (dir / dl) : vec3(0.0);\n"
    "    float up = clamp(d.y, 0.0, 1.0);\n"
    "    float dn = clamp(-d.y, 0.0, 1.0);\n"
    "    float mid = 1.0 - up - dn;\n"
    "    vec3 col = env.sky_horizon.xyz * mid + env.sky_zenith.xyz * up + env.sky_ground.xyz * dn;\n"
    "    float sg = env.sun_dir_ibl.w;\n"
    "    if (sg > 0.0) {\n"
    "        float sl = length(env.sun_dir_ibl.xyz);\n"
    "        vec3 sd_v = (sl > 1e-8) ? (env.sun_dir_ibl.xyz / sl) : vec3(0.0, 1.0, 0.0);\n"
    "        float sd = max(dot(d, sd_v), 0.0);\n"
    "        float g2 = sd * sd; float g8 = g2 * g2 * g2 * g2; float g32 = g8 * g8 * g8 * g8;\n"
    "        col += vec3(1.0, 0.96, 0.85) * (g32 * sg);\n"
    "    }\n"
    "    return clamp(col, 0.0, max_rgb);\n"
    "}\n"
    "vec3 srgbToLin3(vec3 c) {\n"
    "    vec3 cl = clamp(c, 0.0, 1.0);\n"
    "    return mix(cl / 12.92, pow((cl + vec3(0.055)) / 1.055, vec3(2.4)), step(vec3(0.04045), cl));\n"
    "}\n"
    "float ggxNdf(float ndh, float a2) {\n"
    "    float d = ndh * ndh * (a2 - 1.0) + 1.0;\n"
    "    return a2 / max(3.14159265 * d * d, 1e-6);\n"
    "}\n"
    "float smithGgx(float ndv, float ndl, float k) {\n"
    "    return (ndv / max(ndv * (1.0 - k) + k, 1e-6)) * (ndl / max(ndl * (1.0 - k) + k, 1e-6));\n"
    "}\n"
    "vec3 evalGgxLight(vec3 wpos, vec3 nn, vec3 vdir, vec3 baseRgb, float metal, float rough, vec4 pk, vec4 dr, vec4 ci, vec4 cp) {\n"
    "    int kind = int(pk.w + 0.5);\n"
    "    if (kind == 0) return vec3(0.0);\n"
    "    vec3 lvec = vec3(0.0);\n"
    "    float atten = 0.0;\n"
    "    if (kind == 1) {\n"
    "        float ll = length(dr.xyz);\n"
    "        lvec = (ll > 1e-8) ? (dr.xyz / ll) : vec3(0.0);\n"
    "        atten = 1.0;\n"
    "    } else {\n"
    "        vec3 toL = pk.xyz - wpos;\n"
    "        float dist = length(toL);\n"
    "        if (dist <= 0.0001) return vec3(0.0);\n"
    "        lvec = toL / dist;\n"
    "        float norm = (dr.w > 0.001) ? clamp(1.0 - dist / dr.w, 0.0, 1.0) : 1.0;\n"
    "        float dAtt = (norm * norm) / (1.0 + 0.09 * dist + 0.032 * dist * dist);\n"
    "        if (kind == 3) {\n"
    "            float al = length(dr.xyz);\n"
    "            vec3 axis = (al > 1e-8) ? (dr.xyz / al) : vec3(0.0);\n"
    "            float ct = dot(-lvec, axis);\n"
    "            float span = max(cp.x - cp.y, 0.0001);\n"
    "            atten = dAtt * clamp((ct - cp.y) / span, 0.0, 1.0);\n"
    "        } else {\n"
    "            atten = dAtt;\n"
    "        }\n"
    "    }\n"
    "    if (atten <= 0.0) return vec3(0.0);\n"
    "    float ndl = max(dot(nn, lvec), 0.0);\n"
    "    float ndv = max(dot(nn, vdir), 0.001);\n"
    "    float r = clamp(rough, 0.04, 1.0);\n"
    "    float alpha = r * r;\n"
    "    float a2 = alpha * alpha;\n"
    "    float k = ((r + 1.0) * (r + 1.0)) * 0.125;\n"
    "    float specScale = clamp(ext.extra_meta.y, 0.0, 2.0);\n"
    "    vec3 f0 = mix(vec3(0.04 * specScale), baseRgb, metal);\n"
    "    vec3 diff = vec3(0.0);\n"
    "    vec3 spec = vec3(0.0);\n"
    "    if (ndl > 0.0) {\n"
    "        vec3 hv = lvec + vdir;\n"
    "        float hl = length(hv);\n"
    "        vec3 hn = (hl > 1e-8) ? (hv / hl) : nn;\n"
    "        float ndh = max(dot(nn, hn), 0.0);\n"
    "        float vdh = max(dot(vdir, hn), 0.0);\n"
    "        float om = 1.0 - vdh;\n"
    "        float om2 = om * om;\n"
    "        vec3 f = f0 + (vec3(1.0) - f0) * (om2 * om2 * om);\n"
    "        float d = ggxNdf(ndh, a2);\n"
    "        float g = smithGgx(ndv, ndl, k);\n"
    "        float denom = max(4.0 * ndv * ndl, 1e-4);\n"
    "        spec = (d * g * f) / denom * ndl;\n"
    "        vec3 kd = (vec3(1.0) - f) * (1.0 - metal);\n"
    "        diff = kd * baseRgb * ndl;\n"
    "        if (ext.pbr_ext.y > 0.0) {\n"
    "            float cr = clamp(ext.pbr_ext.z, 0.04, 1.0);\n"
    "            float ca2 = (cr * cr) * (cr * cr);\n"
    "            float ck = ((cr + 1.0) * (cr + 1.0)) * 0.125;\n"
    "            float cf = (0.04 + 0.96 * (om2 * om2 * om)) * clamp(ext.pbr_ext.y, 0.0, 1.0);\n"
    "            float cd = ggxNdf(ndh, ca2);\n"
    "            float cg = smithGgx(ndv, ndl, ck);\n"
    "            float cs = (cd * cg * cf) / denom * ndl;\n"
    "            spec = spec * (1.0 - cf * 0.5) + vec3(cs);\n"
    "        }\n"
    "    }\n"
    "    vec3 sss = vec3(0.0);\n"
    "    if (ext.pbr_ext.w > 0.0) {\n"
    "        float wrap = clamp(ext.sss_color_wrap.w, 0.0, 1.0);\n"
    "        float wndl = clamp((dot(nn, lvec) + wrap) / (1.0 + wrap), 0.0, 1.0);\n"
    "        float back = max(dot(vdir, -lvec), 0.0);\n"
    "        float sa = (wndl * 0.5 + back * back * 0.5) * clamp(ext.pbr_ext.w, 0.0, 2.0) * (1.0 - metal);\n"
    "        sss = srgbToLin3(ext.sss_color_wrap.xyz) * baseRgb * sa;\n"
    "    }\n"
    "    return (diff + spec + sss) * ci.xyz * (ci.w * atten);\n"
    "}\n"
    "vec2 vogel(int i, int total, float rot) {\n"
    "    float r = sqrt((float(i) + 0.5) / float(total));\n"
    "    float th = float(i) * 2.39996323 + rot;\n"
    "    return vec2(cos(th) * r, sin(th) * r);\n"
    "}\n"
    "vec3 applyFog(vec3 col, vec3 wpos, vec3 camPos, float maxRgb) {\n"
    "    float mode = ext.fog_color_mode.w;\n"
    "    if (mode < 0.5 || ext.fog_height.z <= 0.0) return col;\n"
    "    float dist = length(wpos - camPos);\n"
    "    float fd = 0.0;\n"
    "    if (mode < 1.5) {\n"
    "        fd = clamp((dist - ext.fog_params.x) / max(ext.fog_params.y - ext.fog_params.x, 0.0001), 0.0, 1.0);\n"
    "    } else if (mode < 2.5) {\n"
    "        fd = clamp(1.0 - exp(-ext.fog_params.z * dist), 0.0, 1.0);\n"
    "    } else {\n"
    "        float d = ext.fog_params.z * dist;\n"
    "        fd = clamp(1.0 - exp(-(d * d)), 0.0, 1.0);\n"
    "    }\n"
    "    float fh = 0.0;\n"
    "    if (ext.fog_height.y > 0.0 && ext.fog_params.w > 0.0) {\n"
    "        float dy = max(wpos.y - ext.fog_height.x, 0.0);\n"
    "        fh = clamp(exp(-dy * ext.fog_params.w) * ext.fog_height.y * (1.0 - exp(-dist * 0.08)), 0.0, 1.0);\n"
    "    }\n"
    "    float ff = clamp(max(fd, fh), 0.0, ext.fog_height.z);\n"
    "    vec3 fcol = ext.fog_color_mode.xyz;\n"
    "    if (ext.fog_height.w > 0.0) {\n"
    "        fcol = mix(fcol, evalSky(wpos - camPos, maxRgb), ext.fog_height.w);\n"
    "    }\n"
    "    return mix(col, fcol, ff);\n"
    "}\n"
    "void main() {\n"
    "    float sh = 1.0;\n"
    "    if (env.shadow_params.x > 0.5) {\n"
    "        bool useCsm = ext.csm_params.x > 0.5;\n"
    "        float camDist = length(v_wpos - u.camera_pos.xyz);\n"
    "        bool useC1 = useCsm && (camDist > ext.csm_params.y);\n"
    "        mat4 lvp = useC1 ? mat4(ext.lvp1_x, ext.lvp1_y, ext.lvp1_z, ext.lvp1_w) : mat4(env.lvp_x, env.lvp_y, env.lvp_z, env.lvp_w);\n"
    "        vec4 lc = lvp * vec4(v_wpos, 1.0);\n"
    "        if (lc.w > 1e-6) {\n"
    "            vec3 ndc = lc.xyz / lc.w;\n"
    "            float uxLoc = ndc.x * 0.5 + 0.5;\n"
    "            float uvy = 0.5 - ndc.y * 0.5;\n"
    "            if (ndc.z >= 0.0 && ndc.z <= 1.0 && uxLoc >= 0.0 && uxLoc <= 1.0 && uvy >= 0.0 && uvy <= 1.0) {\n"
    "                float uOff = useCsm ? (useC1 ? 0.5 : 0.0) : 0.0;\n"
    "                float uScale = useCsm ? 0.5 : 1.0;\n"
    "                float invSz = env.shadow_params.w;\n"
    "                float bias = env.shadow_params.y;\n"
    "                float pcss = ext.csm_params.z;\n"
    "                if (pcss > 0.0) {\n"
    "                    float rot = fract(sin(dot(v_wpos.xz, vec2(12.9898, 78.233))) * 43758.5453) * 6.2831853;\n"
    "                    float blkSum = 0.0;\n"
    "                    float blkCnt = 0.0;\n"
    "                    for (int bi = 0; bi < 8; bi++) {\n"
    "                        vec2 vo = vogel(bi, 8, rot) * (invSz * 6.0);\n"
    "                        float su = clamp(uxLoc + vo.x, 0.0, 1.0) * uScale + uOff;\n"
    "                        float sv = clamp(uvy + vo.y, 0.0, 1.0);\n"
    "                        float md = texture(u_shadow, vec2(su, sv)).r;\n"
    "                        if (ndc.z - bias > md) { blkSum += md; blkCnt += 1.0; }\n"
    "                    }\n"
    "                    float rad = 1.0;\n"
    "                    if (blkCnt > 0.0) {\n"
    "                        float avg = blkSum / blkCnt;\n"
    "                        rad = clamp(((ndc.z - avg) / max(avg, 0.001)) * pcss * 6.0, 1.0, 8.0);\n"
    "                    }\n"
    "                    float occ = 0.0;\n"
    "                    for (int pi = 0; pi < 16; pi++) {\n"
    "                        vec2 vo = vogel(pi, 16, rot + 1.1) * (invSz * rad);\n"
    "                        float su = clamp(uxLoc + vo.x, 0.0, 1.0) * uScale + uOff;\n"
    "                        float sv = clamp(uvy + vo.y, 0.0, 1.0);\n"
    "                        float md = texture(u_shadow, vec2(su, sv)).r;\n"
    "                        if (ndc.z - bias > md) occ += 1.0;\n"
    "                    }\n"
    "                    sh = 1.0 - (occ / 16.0) * env.shadow_params.z;\n"
    "                } else {\n"
    "                    float occ = 0.0;\n"
    "                    for (int dy = -1; dy <= 1; dy++) {\n"
    "                        for (int dx = -1; dx <= 1; dx++) {\n"
    "                            float su = clamp(uxLoc + float(dx) * invSz, 0.0, 1.0) * uScale + uOff;\n"
    "                            float sv = clamp(uvy + float(dy) * invSz, 0.0, 1.0);\n"
    "                            float md = texture(u_shadow, vec2(su, sv)).r;\n"
    "                            if (ndc.z - bias > md) occ += 1.0;\n"
    "                        }\n"
    "                    }\n"
    "                    sh = 1.0 - (occ / 9.0) * env.shadow_params.z;\n"
    "                }\n"
    "            }\n"
    "        }\n"
    "    }\n"
    "    float max_rgb = (u.l3_cp.w > 0.5) ? 65504.0 : 1.0;\n"
    "    int pbr_flags = int(u.camera_pos.w + 0.5);\n"
    "    bool useExt = extIsActive();\n"
    "    bool ggxOn = (ext.pbr_ext.x > 0.5 || ext.pbr_ext.y > 0.0 || ext.pbr_ext.w > 0.0);\n"
    "    if (pbr_flags != 0 || useExt) {\n"
    "        vec4 alb = texture(u_tex, v_uv);\n"
    "        vec3 base_rgb = (ggxOn ? srgbToLin3(v_base_rgb) : v_base_rgb) * alb.rgb;\n"
    "        float nlen = length(v_wnrm);\n"
    "        vec3 nn = (nlen > 1e-8) ? (v_wnrm / nlen) : vec3(0.0, 1.0, 0.0);\n"
    "        if ((pbr_flags & 1) != 0) {\n"
    "            vec3 dp1 = dFdx(v_wpos);\n"
    "            vec3 dp2 = dFdy(v_wpos);\n"
    "            vec2 duv1 = dFdx(v_uv);\n"
    "            vec2 duv2 = dFdy(v_uv);\n"
    "            float det = duv1.x * duv2.y - duv2.x * duv1.y;\n"
    "            vec3 t = vec3(0.0);\n"
    "            vec3 b = vec3(0.0);\n"
    "            if (abs(det) > 1e-8) {\n"
    "                float inv_d = 1.0 / det;\n"
    "                vec3 tr = (dp1 * duv2.y - dp2 * duv1.y) * inv_d;\n"
    "                vec3 br = (dp2 * duv1.x - dp1 * duv2.x) * inv_d;\n"
    "                t = tr - nn * dot(nn, tr);\n"
    "                b = br - nn * dot(nn, br);\n"
    "                float tl = length(t);\n"
    "                float bl = length(b);\n"
    "                t = (tl > 1e-8) ? (t / tl) : vec3(0.0);\n"
    "                b = (bl > 1e-8) ? (b / bl) : vec3(0.0);\n"
    "            }\n"
    "            if (dot(t, t) <= 1e-8 || dot(b, b) <= 1e-8) {\n"
    "                vec3 up = (abs(nn.y) < 0.999) ? vec3(0.0, 1.0, 0.0) : vec3(1.0, 0.0, 0.0);\n"
    "                t = normalize(cross(up, nn));\n"
    "                b = cross(nn, t);\n"
    "            }\n"
    "            vec3 nm = texture(u_normal_tex, v_uv).rgb * 2.0 - 1.0;\n"
    "            nm.xy *= u.mat_emissive.w;\n"
    "            float ml = length(nm);\n"
    "            nm = (ml > 1e-8) ? (nm / ml) : vec3(0.0, 0.0, 1.0);\n"
    "            vec3 pn = t * nm.x + b * nm.y + nn * nm.z;\n"
    "            float pl = length(pn);\n"
    "            if (pl > 1e-8) nn = pn / pl;\n"
    "        }\n"
    "        float eff_metal = clamp(u.mat_pbr.x, 0.0, 1.0);\n"
    "        float eff_rough = clamp(u.mat_pbr.y, 0.04, 1.0);\n"
    "        float ao = 1.0;\n"
    "        if ((pbr_flags & 2) != 0) {\n"
    "            vec3 mr = texture(u_mr_tex, v_uv).rgb;\n"
    "            if ((pbr_flags & 8) != 0) {\n"
    "                ao = 1.0 + (mr.r - 1.0) * clamp(u.l3_cp.z, 0.0, 1.0);\n"
    "            }\n"
    "            eff_rough = clamp(u.mat_pbr.y * mr.g, 0.04, 1.0);\n"
    "            eff_metal = clamp(u.mat_pbr.x * mr.b, 0.0, 1.0);\n"
    "        }\n"
    "        float sm = clamp(1.0 - eff_rough, 0.0, 1.0);\n"
    "        float shininess = 4.0 + 124.0 * sm * sm;\n"
    "        float diff_f = 1.0 - 0.5 * eff_metal;\n"
    "        vec3 spec_tint = vec3(1.0) + (base_rgb - vec3(1.0)) * eff_metal;\n"
    "        vec3 vd = u.camera_pos.xyz - v_wpos;\n"
    "        float vl = length(vd);\n"
    "        vec3 vdir = (vl > 1e-8) ? (vd / vl) : vec3(0.0, 0.0, 1.0);\n"
    "        vec3 lit = base_rgb * (u.ambient.rgb * u.ambient.w * ao);\n"
    "        if (ggxOn) {\n"
    "            lit += evalGgxLight(v_wpos, nn, vdir, base_rgb, eff_metal, eff_rough, u.l0_pk, u.l0_dr, u.l0_ci, u.l0_cp) * sh;\n"
    "            lit += evalGgxLight(v_wpos, nn, vdir, base_rgb, eff_metal, eff_rough, u.l1_pk, u.l1_dr, u.l1_ci, u.l1_cp);\n"
    "            lit += evalGgxLight(v_wpos, nn, vdir, base_rgb, eff_metal, eff_rough, u.l2_pk, u.l2_dr, u.l2_ci, u.l2_cp);\n"
    "            lit += evalGgxLight(v_wpos, nn, vdir, base_rgb, eff_metal, eff_rough, u.l3_pk, u.l3_dr, u.l3_ci, u.l3_cp);\n"
    "        } else {\n"
    "            lit += evalLight(v_wpos, nn, vdir, base_rgb, diff_f, spec_tint, shininess, u.mat_pbr.z, u.l0_pk, u.l0_dr, u.l0_ci, u.l0_cp) * sh;\n"
    "            lit += evalLight(v_wpos, nn, vdir, base_rgb, diff_f, spec_tint, shininess, u.mat_pbr.z, u.l1_pk, u.l1_dr, u.l1_ci, u.l1_cp);\n"
    "            lit += evalLight(v_wpos, nn, vdir, base_rgb, diff_f, spec_tint, shininess, u.mat_pbr.z, u.l2_pk, u.l2_dr, u.l2_ci, u.l2_cp);\n"
    "            lit += evalLight(v_wpos, nn, vdir, base_rgb, diff_f, spec_tint, shininess, u.mat_pbr.z, u.l3_pk, u.l3_dr, u.l3_ci, u.l3_cp);\n"
    "        }\n"
    "        int extraN = int(ext.extra_meta.x + 0.5);\n"
    "        for (int ei = 0; ei < 12; ei++) {\n"
    "            if (ei >= extraN) break;\n"
    "            vec4 epk = ext.extra_lights[ei * 4];\n"
    "            vec4 edr = ext.extra_lights[ei * 4 + 1];\n"
    "            vec4 eci = ext.extra_lights[ei * 4 + 2];\n"
    "            vec4 ecp = ext.extra_lights[ei * 4 + 3];\n"
    "            if (ggxOn) {\n"
    "                lit += evalGgxLight(v_wpos, nn, vdir, base_rgb, eff_metal, eff_rough, epk, edr, eci, ecp);\n"
    "            } else {\n"
    "                lit += evalLight(v_wpos, nn, vdir, base_rgb, diff_f, spec_tint, shininess, u.mat_pbr.z, epk, edr, eci, ecp);\n"
    "            }\n"
    "        }\n"
    "        if (env.sky_zenith.w > 0.5 && env.sky_horizon.w > 0.0) {\n"
    "            vec3 hemi = evalSky(nn, max_rgb);\n"
    "            vec3 refl = nn * (2.0 * dot(nn, vdir)) - vdir;\n"
    "            vec3 env_s = evalSky(refl, max_rgb);\n"
    "            float cc_boost = (ext.pbr_ext.y > 0.0) ? (ext.pbr_ext.y * (1.0 - ext.pbr_ext.z) * 0.5) : 0.0;\n"
    "            float sw = (0.25 + 0.75 * eff_metal) * sm + cc_boost;\n"
    "            lit += (base_rgb * hemi * 0.5 * ao + env_s * sw) * env.sky_horizon.w;\n"
    "        }\n"
    "        vec3 em = (ggxOn ? srgbToLin3(u.mat_emissive.rgb) : u.mat_emissive.rgb) * u.mat_pbr.w;\n"
    "        if ((pbr_flags & 4) != 0) {\n"
    "            em *= texture(u_em_tex, v_uv).rgb;\n"
    "        }\n"
    "        lit += em;\n"
    "        lit = applyFog(lit, v_wpos, u.camera_pos.xyz, max_rgb);\n"
    "        o_col = vec4(clamp(lit, 0.0, max_rgb), clamp(v_alpha * alb.a, 0.0, 1.0));\n"
    "        if (o_col.a <= 0.0) discard;\n"
    "        return;\n"
    "    }\n"
    "    vec3 lit = v_other + v_dir0 * sh;\n"
    "    if (env.sky_zenith.w > 0.5 && env.sky_horizon.w > 0.0) {\n"
    "        float nl = length(v_wnrm);\n"
    "        vec3 wn = (nl > 1e-8) ? (v_wnrm / nl) : vec3(0.0, 1.0, 0.0);\n"
    "        vec3 hemi = evalSky(wn, max_rgb);\n"
    "        vec3 vd = u.camera_pos.xyz - v_wpos;\n"
    "        float vl = length(vd);\n"
    "        vec3 vdir = (vl > 1e-8) ? (vd / vl) : vec3(0.0, 0.0, 1.0);\n"
    "        vec3 refl = wn * (2.0 * dot(wn, vdir)) - vdir;\n"
    "        vec3 env_s = evalSky(refl, max_rgb);\n"
    "        float metal = clamp(u.mat_pbr.x, 0.0, 1.0);\n"
    "        float sm = clamp(1.0 - u.mat_pbr.y, 0.0, 1.0);\n"
    "        float spec_w = (0.25 + 0.75 * metal) * sm;\n"
    "        lit += (v_base_rgb * hemi * 0.5 + env_s * spec_w) * env.sky_horizon.w;\n"
    "    }\n"
    "    o_col = texture(u_tex, v_uv) * vec4(clamp(lit, 0.0, max_rgb), v_alpha);\n"
    "    if (o_col.a <= 0.0) discard;\n"
    "}\n";

static const char *const kFletchVkVsShadow =
    "#version 450\n"
    "layout(location=0) in vec3 a_pos;\n"
    "layout(location=1) in vec3 a_nrm;\n"
    "layout(location=2) in vec2 a_uv;\n"
    "layout(location=3) in vec4 a_col;\n"
    "layout(set=1, binding=0, std140) uniform Env {\n"
    "    vec4 lvp_x; vec4 lvp_y; vec4 lvp_z; vec4 lvp_w;\n"
    "    vec4 shadow_params; vec4 sky_zenith; vec4 sky_horizon; vec4 sky_ground; vec4 sun_dir_ibl;\n"
    "} env;\n"
    "void main() {\n"
    "    mat4 lvp = mat4(env.lvp_x, env.lvp_y, env.lvp_z, env.lvp_w);\n"
    "    vec4 clip = lvp * vec4(a_pos, 1.0);\n"
    "    clip.y = -clip.y;\n"
    "    gl_Position = clip;\n"
    "}\n";

static const char *const kFletchVkVsShadowInst =
    "#version 450\n"
    "layout(location=0) in vec3 a_pos;\n"
    "layout(location=1) in vec3 a_nrm;\n"
    "layout(location=2) in vec2 a_uv;\n"
    "layout(location=3) in vec4 a_col;\n"
    "struct Inst { vec4 mx; vec4 my; vec4 mz; vec4 mw; vec4 tint; };\n"
    "layout(set=1, binding=0, std140) uniform Env {\n"
    "    vec4 lvp_x; vec4 lvp_y; vec4 lvp_z; vec4 lvp_w;\n"
    "    vec4 shadow_params; vec4 sky_zenith; vec4 sky_horizon; vec4 sky_ground; vec4 sun_dir_ibl;\n"
    "} env;\n"
    "layout(set=1, binding=2, std430) readonly buffer Insts { Inst items[]; } insts;\n"
    "void main() {\n"
    "    Inst ins = insts.items[gl_InstanceIndex];\n"
    "    mat4 mod = mat4(ins.mx, ins.my, ins.mz, ins.mw);\n"
    "    mat4 lvp = mat4(env.lvp_x, env.lvp_y, env.lvp_z, env.lvp_w);\n"
    "    vec4 clip = lvp * (mod * vec4(a_pos, 1.0));\n"
    "    clip.y = -clip.y;\n"
    "    gl_Position = clip;\n"
    "}\n";

static const char *const kFletchVkVsSkybox =
    "#version 450\n"
    "layout(location=0) out vec2 v_ndc;\n"
    "void main() {\n"
    "    float x = (gl_VertexIndex == 1) ? 3.0 : -1.0;\n"
    "    float y = (gl_VertexIndex == 2) ? 3.0 : -1.0;\n"
    "    gl_Position = vec4(x, y, 1.0, 1.0);\n"
    "    v_ndc = vec2(x, -y);\n"
    "}\n";

static const char *const kFletchVkFsSkybox =
    "#version 450\n"
    "layout(set=1, binding=0, std140) uniform Env {\n"
    "    vec4 lvp_x; vec4 lvp_y; vec4 lvp_z; vec4 lvp_w;\n"
    "    vec4 shadow_params; vec4 sky_zenith; vec4 sky_horizon; vec4 sky_ground; vec4 sun_dir_ibl;\n"
    "} env;\n"
    "layout(set=1, binding=3, std140) uniform SkyU {\n"
    "    vec4 ivp_x; vec4 ivp_y; vec4 ivp_z; vec4 ivp_w; vec4 cam_pos;\n"
    "} su;\n"
    "layout(location=0) in vec2 v_ndc;\n"
    "layout(location=0) out vec4 o_col;\n"
    "void main() {\n"
    "    mat4 ivp = mat4(su.ivp_x, su.ivp_y, su.ivp_z, su.ivp_w);\n"
    "    vec4 far_h = ivp * vec4(v_ndc.x, v_ndc.y, 1.0, 1.0);\n"
    "    vec3 far_p = (abs(far_h.w) > 1e-6) ? (far_h.xyz / far_h.w) : vec3(0.0, 1.0, 0.0);\n"
    "    vec3 dir = far_p - su.cam_pos.xyz;\n"
    "    float dl = length(dir);\n"
    "    vec3 d = (dl > 1e-8) ? (dir / dl) : vec3(0.0);\n"
    "    float up = clamp(d.y, 0.0, 1.0);\n"
    "    float dn = clamp(-d.y, 0.0, 1.0);\n"
    "    float mid = 1.0 - up - dn;\n"
    "    vec3 col = env.sky_horizon.xyz * mid + env.sky_zenith.xyz * up + env.sky_ground.xyz * dn;\n"
    "    float sg = env.sun_dir_ibl.w;\n"
    "    if (sg > 0.0) {\n"
    "        float sl = length(env.sun_dir_ibl.xyz);\n"
    "        vec3 sd_v = (sl > 1e-8) ? (env.sun_dir_ibl.xyz / sl) : vec3(0.0, 1.0, 0.0);\n"
    "        float sd = max(dot(d, sd_v), 0.0);\n"
    "        float g2 = sd * sd; float g8 = g2 * g2 * g2 * g2; float g32 = g8 * g8 * g8 * g8;\n"
    "        col += vec3(1.0, 0.96, 0.85) * (g32 * sg);\n"
    "    }\n"
    "    float sky_max = (su.cam_pos.w > 1.5) ? 65504.0 : 1.0;\n"
    "    o_col = vec4(clamp(col, 0.0, sky_max), 1.0);\n"
    "}\n";

static const char *const kFletchVkFs =
    "#version 450\n"
    "layout(set=0, binding=1) uniform sampler2D u_tex;\n"
    "layout(location=0) in vec2 v_uv;\n"
    "layout(location=1) in vec4 v_col;\n"
    "layout(location=0) out vec4 o_col;\n"
    "void main() {\n"
    "    o_col = texture(u_tex, v_uv) * v_col;\n"
    "}\n";

static uint32_t vk_find_mem_type(VkPhysicalDevice phys, uint32_t bits, VkMemoryPropertyFlags want) {
    VkPhysicalDeviceMemoryProperties props;
    vkGetPhysicalDeviceMemoryProperties(phys, &props);
    for (uint32_t i = 0u; i < props.memoryTypeCount; i++) {
        if ((bits & (1u << i)) != 0u && (props.memoryTypes[i].propertyFlags & want) == want) {
            return i;
        }
    }
    return UINT32_MAX;
}

static int vk_create_buffer(
    FletchLinuxWindow *win,
    VkDeviceSize size,
    VkBufferUsageFlags usage,
    VkMemoryPropertyFlags mem_flags,
    VkBuffer *out_buf,
    VkDeviceMemory *out_mem
) {
    VkBufferCreateInfo bci = {
        .sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO,
        .size = size,
        .usage = usage,
        .sharingMode = VK_SHARING_MODE_EXCLUSIVE,
    };
    if (vkCreateBuffer(win->vk_dev, &bci, NULL, out_buf) != VK_SUCCESS) return 0;
    VkMemoryRequirements req;
    vkGetBufferMemoryRequirements(win->vk_dev, *out_buf, &req);
    uint32_t mt = vk_find_mem_type(win->vk_phys, req.memoryTypeBits, mem_flags);
    if (mt == UINT32_MAX) {
        vkDestroyBuffer(win->vk_dev, *out_buf, NULL);
        *out_buf = VK_NULL_HANDLE;
        return 0;
    }
    VkMemoryAllocateInfo mai = {
        .sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO,
        .allocationSize = req.size,
        .memoryTypeIndex = mt,
    };
    if (vkAllocateMemory(win->vk_dev, &mai, NULL, out_mem) != VK_SUCCESS) {
        vkDestroyBuffer(win->vk_dev, *out_buf, NULL);
        *out_buf = VK_NULL_HANDLE;
        return 0;
    }
    if (vkBindBufferMemory(win->vk_dev, *out_buf, *out_mem, 0u) != VK_SUCCESS) {
        vkFreeMemory(win->vk_dev, *out_mem, NULL);
        vkDestroyBuffer(win->vk_dev, *out_buf, NULL);
        *out_buf = VK_NULL_HANDLE;
        *out_mem = VK_NULL_HANDLE;
        return 0;
    }
    return 1;
}

static int vk_create_image_ex(
    FletchLinuxWindow *win,
    uint32_t w,
    uint32_t h,
    uint32_t mip_levels,
    VkSampleCountFlagBits samples,
    VkFormat fmt,
    VkImageUsageFlags usage,
    VkImageAspectFlags aspect,
    VkImage *out_img,
    VkDeviceMemory *out_mem,
    VkImageView *out_view
) {
    VkImageCreateInfo ici = {
        .sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO,
        .imageType = VK_IMAGE_TYPE_2D,
        .format = fmt,
        .extent = { .width = w, .height = h, .depth = 1u },
        .mipLevels = mip_levels,
        .arrayLayers = 1u,
        .samples = samples,
        .tiling = VK_IMAGE_TILING_OPTIMAL,
        .usage = usage,
        .sharingMode = VK_SHARING_MODE_EXCLUSIVE,
        .initialLayout = VK_IMAGE_LAYOUT_UNDEFINED,
    };
    if (vkCreateImage(win->vk_dev, &ici, NULL, out_img) != VK_SUCCESS) return 0;
    VkMemoryRequirements req;
    vkGetImageMemoryRequirements(win->vk_dev, *out_img, &req);
    uint32_t mt = vk_find_mem_type(win->vk_phys, req.memoryTypeBits, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
    if (mt == UINT32_MAX) {
        vkDestroyImage(win->vk_dev, *out_img, NULL);
        *out_img = VK_NULL_HANDLE;
        return 0;
    }
    VkMemoryAllocateInfo mai = {
        .sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO,
        .allocationSize = req.size,
        .memoryTypeIndex = mt,
    };
    if (vkAllocateMemory(win->vk_dev, &mai, NULL, out_mem) != VK_SUCCESS) {
        vkDestroyImage(win->vk_dev, *out_img, NULL);
        *out_img = VK_NULL_HANDLE;
        return 0;
    }
    if (vkBindImageMemory(win->vk_dev, *out_img, *out_mem, 0u) != VK_SUCCESS) {
        vkFreeMemory(win->vk_dev, *out_mem, NULL);
        vkDestroyImage(win->vk_dev, *out_img, NULL);
        *out_img = VK_NULL_HANDLE;
        *out_mem = VK_NULL_HANDLE;
        return 0;
    }
    VkImageViewCreateInfo vci = {
        .sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO,
        .image = *out_img,
        .viewType = VK_IMAGE_VIEW_TYPE_2D,
        .format = fmt,
        .subresourceRange = {
            .aspectMask = aspect,
            .baseMipLevel = 0u,
            .levelCount = mip_levels,
            .baseArrayLayer = 0u,
            .layerCount = 1u,
        },
    };
    if (vkCreateImageView(win->vk_dev, &vci, NULL, out_view) != VK_SUCCESS) {
        vkFreeMemory(win->vk_dev, *out_mem, NULL);
        vkDestroyImage(win->vk_dev, *out_img, NULL);
        *out_img = VK_NULL_HANDLE;
        *out_mem = VK_NULL_HANDLE;
        return 0;
    }
    return 1;
}

static int vk_create_image(
    FletchLinuxWindow *win,
    uint32_t w,
    uint32_t h,
    VkFormat fmt,
    VkImageUsageFlags usage,
    VkImageAspectFlags aspect,
    VkImage *out_img,
    VkDeviceMemory *out_mem,
    VkImageView *out_view
) {
    return vk_create_image_ex(win, w, h, 1u, VK_SAMPLE_COUNT_1_BIT, fmt, usage, aspect, out_img, out_mem, out_view);
}

static VkCommandBuffer vk_begin_once(FletchLinuxWindow *win) {
    if (win->vk_once_cb == VK_NULL_HANDLE || win->vk_once_fence == VK_NULL_HANDLE) return VK_NULL_HANDLE;
    if (vkResetCommandBuffer(win->vk_once_cb, 0u) != VK_SUCCESS) return VK_NULL_HANDLE;
    VkCommandBufferBeginInfo bi = {
        .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO,
        .flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT,
    };
    if (vkBeginCommandBuffer(win->vk_once_cb, &bi) != VK_SUCCESS) return VK_NULL_HANDLE;
    return win->vk_once_cb;
}

static int vk_end_once(FletchLinuxWindow *win, VkCommandBuffer cb) {
    if (vkEndCommandBuffer(cb) != VK_SUCCESS) return 0;
    VkSubmitInfo si = {
        .sType = VK_STRUCTURE_TYPE_SUBMIT_INFO,
        .commandBufferCount = 1u,
        .pCommandBuffers = &cb,
    };
    if (win->vk_once_fence != VK_NULL_HANDLE && vkResetFences(win->vk_dev, 1u, &win->vk_once_fence) == VK_SUCCESS) {
        VkResult sr = vkQueueSubmit(win->vk_queue, 1u, &si, win->vk_once_fence);
        if (sr != VK_SUCCESS) {
            if (sr == VK_ERROR_DEVICE_LOST) {
                win->vk_ready = 0;
                win->vk_lost = 1;
            }
            return 0;
        }
        if (vkWaitForFences(win->vk_dev, 1u, &win->vk_once_fence, VK_TRUE, UINT64_MAX) != VK_SUCCESS) {
            if (vkDeviceWaitIdle(win->vk_dev) != VK_SUCCESS) {
                win->vk_ready = 0;
                win->vk_lost = 1;
                return 0;
            }
            return -1;
        }
        return 1;
    }
    VkResult sr2 = vkQueueSubmit(win->vk_queue, 1u, &si, VK_NULL_HANDLE);
    if (sr2 != VK_SUCCESS) {
        if (sr2 == VK_ERROR_DEVICE_LOST) {
            win->vk_ready = 0;
            win->vk_lost = 1;
        }
        return 0;
    }
    if (vkQueueWaitIdle(win->vk_queue) != VK_SUCCESS) {
        if (vkDeviceWaitIdle(win->vk_dev) != VK_SUCCESS) {
            win->vk_ready = 0;
            win->vk_lost = 1;
            return 0;
        }
        return -1;
    }
    return 1;
}

static void vk_transition_image_ex(
    VkCommandBuffer cb,
    VkImage img,
    VkImageAspectFlags aspect,
    uint32_t base_mip,
    uint32_t mip_count,
    VkImageLayout old_l,
    VkImageLayout new_l
) {
    if (old_l == new_l) return;
    VkImageMemoryBarrier bar = {
        .sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER,
        .oldLayout = old_l,
        .newLayout = new_l,
        .srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
        .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
        .image = img,
        .subresourceRange = {
            .aspectMask = aspect,
            .baseMipLevel = base_mip,
            .levelCount = mip_count,
            .baseArrayLayer = 0u,
            .layerCount = 1u,
        },
        .srcAccessMask = VK_ACCESS_MEMORY_WRITE_BIT | VK_ACCESS_MEMORY_READ_BIT,
        .dstAccessMask = VK_ACCESS_MEMORY_WRITE_BIT | VK_ACCESS_MEMORY_READ_BIT,
    };
    vkCmdPipelineBarrier(
        cb,
        VK_PIPELINE_STAGE_ALL_COMMANDS_BIT,
        VK_PIPELINE_STAGE_ALL_COMMANDS_BIT,
        0u,
        0u, NULL,
        0u, NULL,
        1u, &bar
    );
}

static void vk_transition_image(
    VkCommandBuffer cb,
    VkImage img,
    VkImageLayout old_l,
    VkImageLayout new_l
) {
    vk_transition_image_ex(cb, img, VK_IMAGE_ASPECT_COLOR_BIT, 0u, 1u, old_l, new_l);
}

static uint32_t vk_aniso_bucket(uint32_t aniso) {
    if (aniso >= 16u) return 4u;
    if (aniso >= 8u) return 3u;
    if (aniso >= 4u) return 2u;
    if (aniso >= 2u) return 1u;
    return 0u;
}

static VkSampler vk_tex_sampler(FletchLinuxWindow *win, const FletchVkTexSlot *slot) {
    uint32_t fi = (slot->filter <= 2u) ? (uint32_t)slot->filter : 1u;
    uint32_t wi = (uint32_t)(slot->wrap & 1u);
    uint32_t ab = slot->aniso <= 4u ? (uint32_t)slot->aniso : 0u;
    return win->vk_samplers[(fi * 2u + wi) * 5u + ab];
}

static void vk_update_tex_desc(FletchLinuxWindow *win, FletchVkTexSlot *slot) {
    if (slot->desc == VK_NULL_HANDLE || slot->view == VK_NULL_HANDLE) return;
    VkDescriptorBufferInfo dbi = {
        .buffer = win->vk_ubo3d,
        .offset = 0u,
        .range = 512u,
    };
    VkDescriptorImageInfo dii = {
        .sampler = vk_tex_sampler(win, slot),
        .imageView = slot->view,
        .imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
    };
    VkWriteDescriptorSet writes[2] = {
        {
            .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,
            .dstSet = slot->desc,
            .dstBinding = 0u,
            .descriptorCount = 1u,
            .descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER,
            .pBufferInfo = &dbi,
        },
        {
            .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,
            .dstSet = slot->desc,
            .dstBinding = 1u,
            .descriptorCount = 1u,
            .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,
            .pImageInfo = &dii,
        },
    };
    vkUpdateDescriptorSets(win->vk_dev, 2u, writes, 0u, NULL);
}

static int vk_alloc_tex_desc(FletchLinuxWindow *win, FletchVkTexSlot *slot) {
    VkDescriptorSetAllocateInfo dsai = {
        .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO,
        .descriptorPool = win->vk_desc_pool,
        .descriptorSetCount = 1u,
        .pSetLayouts = &win->vk_dsl,
    };
    if (vkAllocateDescriptorSets(win->vk_dev, &dsai, &slot->desc) != VK_SUCCESS) return 0;
    vk_update_tex_desc(win, slot);
    return 1;
}

static int vk_ensure_dyn_buf(
    FletchLinuxWindow *win,
    VkBufferUsageFlags usage,
    VkDeviceSize min_cap,
    VkDeviceSize need,
    VkBuffer *buf,
    VkDeviceMemory *mem,
    void **ptr,
    VkDeviceSize *cap
);

static int vk_upload_tex_region(
    FletchLinuxWindow *win,
    FletchVkTexSlot *slot,
    uint32_t x,
    uint32_t y,
    uint32_t w,
    uint32_t h,
    const uint8_t *rgba,
    size_t len
) {
    if (rgba == NULL || w == 0u || h == 0u) return 0;
    if ((size_t)w > SIZE_MAX / 4u || (size_t)h > SIZE_MAX / 4u / (size_t)w) return 0;
    size_t need = (size_t)w * (size_t)h * 4u;
    if (len < need || x > slot->width || w > slot->width - x || y > slot->height || h > slot->height - y) return 0;
    if (!vk_ensure_dyn_buf(win, VK_BUFFER_USAGE_TRANSFER_SRC_BIT, 65536u, (VkDeviceSize)need,
            &win->vk_stg_buf, &win->vk_stg_mem, &win->vk_stg_ptr, &win->vk_stg_cap)) {
        return 0;
    }
    memcpy(win->vk_stg_ptr, rgba, need);

    VkCommandBuffer cb = vk_begin_once(win);
    if (cb == VK_NULL_HANDLE) return 0;
    vk_transition_image(cb, slot->image, slot->layout, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
    VkBufferImageCopy region = {
        .bufferOffset = 0u,
        .imageSubresource = {
            .aspectMask = VK_IMAGE_ASPECT_COLOR_BIT,
            .mipLevel = 0u,
            .baseArrayLayer = 0u,
            .layerCount = 1u,
        },
        .imageOffset = { .x = (int32_t)x, .y = (int32_t)y, .z = 0 },
        .imageExtent = { .width = w, .height = h, .depth = 1u },
    };
    vkCmdCopyBufferToImage(cb, win->vk_stg_buf, slot->image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1u, &region);
    if (slot->mip_levels > 1u) {
        int32_t mw = (int32_t)slot->width;
        int32_t mh = (int32_t)slot->height;
        for (uint32_t lv = 1u; lv < slot->mip_levels; lv++) {
            vk_transition_image_ex(cb, slot->image, VK_IMAGE_ASPECT_COLOR_BIT, lv - 1u, 1u,
                VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);
            vk_transition_image_ex(cb, slot->image, VK_IMAGE_ASPECT_COLOR_BIT, lv, 1u,
                slot->layout, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
            int32_t nw = mw > 1 ? mw / 2 : 1;
            int32_t nh = mh > 1 ? mh / 2 : 1;
            VkImageBlit blit = {
                .srcSubresource = { .aspectMask = VK_IMAGE_ASPECT_COLOR_BIT, .mipLevel = lv - 1u, .baseArrayLayer = 0u, .layerCount = 1u },
                .srcOffsets = { { 0, 0, 0 }, { mw, mh, 1 } },
                .dstSubresource = { .aspectMask = VK_IMAGE_ASPECT_COLOR_BIT, .mipLevel = lv, .baseArrayLayer = 0u, .layerCount = 1u },
                .dstOffsets = { { 0, 0, 0 }, { nw, nh, 1 } },
            };
            vkCmdBlitImage(cb, slot->image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, slot->image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1u, &blit, VK_FILTER_LINEAR);
            vk_transition_image_ex(cb, slot->image, VK_IMAGE_ASPECT_COLOR_BIT, lv - 1u, 1u,
                VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
            mw = nw; mh = nh;
        }
        vk_transition_image_ex(cb, slot->image, VK_IMAGE_ASPECT_COLOR_BIT, slot->mip_levels - 1u, 1u,
            VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
    } else {
        vk_transition_image(cb, slot->image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
    }
    int sub_ok = vk_end_once(win, cb);
    if (sub_ok != 0) slot->layout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
    return sub_ok > 0 ? 1 : 0;
}

static VkShaderModule vk_compile_glsl(FletchLinuxWindow *win, shaderc_compiler_t comp, const char *src, shaderc_shader_kind kind) {
    shaderc_compilation_result_t res = shaderc_compile_into_spv(comp, src, strlen(src), kind, "fletch.glsl", "main", NULL);
    if (res == NULL || shaderc_result_get_compilation_status(res) != shaderc_compilation_status_success) {
        if (res != NULL) shaderc_result_release(res);
        return VK_NULL_HANDLE;
    }
    VkShaderModuleCreateInfo smci = {
        .sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO,
        .codeSize = shaderc_result_get_length(res),
        .pCode = (const uint32_t *)shaderc_result_get_bytes(res),
    };
    VkShaderModule mod = VK_NULL_HANDLE;
    (void)vkCreateShaderModule(win->vk_dev, &smci, NULL, &mod);
    shaderc_result_release(res);
    return mod;
}

static VkPipelineColorBlendAttachmentState vk_blend_state(uint32_t mode) {
    VkPipelineColorBlendAttachmentState b = {
        .blendEnable = VK_TRUE,
        .colorBlendOp = VK_BLEND_OP_ADD,
        .alphaBlendOp = VK_BLEND_OP_ADD,
        .colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT | VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT,
    };
    if (mode == 1u) { // Additive
        b.srcColorBlendFactor = VK_BLEND_FACTOR_SRC_ALPHA;
        b.dstColorBlendFactor = VK_BLEND_FACTOR_ONE;
        b.srcAlphaBlendFactor = VK_BLEND_FACTOR_ZERO;
        b.dstAlphaBlendFactor = VK_BLEND_FACTOR_ONE;
    } else if (mode == 2u) { // Multiply
        b.srcColorBlendFactor = VK_BLEND_FACTOR_DST_COLOR;
        b.dstColorBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
        b.srcAlphaBlendFactor = VK_BLEND_FACTOR_ZERO;
        b.dstAlphaBlendFactor = VK_BLEND_FACTOR_ONE;
    } else if (mode == 3u) { // Premultiplied
        b.srcColorBlendFactor = VK_BLEND_FACTOR_ONE;
        b.dstColorBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
        b.srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE;
        b.dstAlphaBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
    } else { // Alpha
        b.srcColorBlendFactor = VK_BLEND_FACTOR_SRC_ALPHA;
        b.dstColorBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
        b.srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE;
        b.dstAlphaBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
    }
    return b;
}

static VkRenderPass vk_create_rp_fmt(FletchLinuxWindow *win, VkFormat color_fmt, int load_existing, VkSampleCountFlagBits samples) {
    VkAttachmentDescription atts[2] = {
        {
            .format = color_fmt,
            .samples = samples,
            .loadOp = load_existing ? VK_ATTACHMENT_LOAD_OP_LOAD : VK_ATTACHMENT_LOAD_OP_CLEAR,
            .storeOp = VK_ATTACHMENT_STORE_OP_STORE,
            .stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE,
            .stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE,
            .initialLayout = load_existing ? VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL : VK_IMAGE_LAYOUT_UNDEFINED,
            .finalLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
        },
        {
            .format = win->vk_depth_fmt,
            .samples = samples,
            .loadOp = load_existing ? VK_ATTACHMENT_LOAD_OP_LOAD : VK_ATTACHMENT_LOAD_OP_CLEAR,
            .storeOp = VK_ATTACHMENT_STORE_OP_STORE,
            .stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE,
            .stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE,
            .initialLayout = load_existing ? VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL : VK_IMAGE_LAYOUT_UNDEFINED,
            .finalLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL,
        },
    };
    VkAttachmentReference col_ref = { .attachment = 0u, .layout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL };
    VkAttachmentReference dep_ref = { .attachment = 1u, .layout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL };
    VkSubpassDescription sub = {
        .pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS,
        .colorAttachmentCount = 1u,
        .pColorAttachments = &col_ref,
        .pDepthStencilAttachment = &dep_ref,
    };
    VkRenderPassCreateInfo rpci = {
        .sType = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO,
        .attachmentCount = 2u,
        .pAttachments = atts,
        .subpassCount = 1u,
        .pSubpasses = &sub,
    };
    VkRenderPass rp = VK_NULL_HANDLE;
    (void)vkCreateRenderPass(win->vk_dev, &rpci, NULL, &rp);
    return rp;
}

static VkRenderPass vk_create_rp_ex(FletchLinuxWindow *win, int load_existing, VkSampleCountFlagBits samples) {
    return vk_create_rp_fmt(win, VK_FORMAT_R8G8B8A8_UNORM, load_existing, samples);
}

static VkRenderPass vk_create_rp(FletchLinuxWindow *win, int load_existing) {
    return vk_create_rp_ex(win, load_existing, VK_SAMPLE_COUNT_1_BIT);
}

static VkRenderPass vk_create_shadow_rp(FletchLinuxWindow *win, int load_existing) {
    VkAttachmentDescription att = {
        .format = VK_FORMAT_D32_SFLOAT,
        .samples = VK_SAMPLE_COUNT_1_BIT,
        .loadOp = load_existing ? VK_ATTACHMENT_LOAD_OP_LOAD : VK_ATTACHMENT_LOAD_OP_CLEAR,
        .storeOp = VK_ATTACHMENT_STORE_OP_STORE,
        .stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE,
        .stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE,
        .initialLayout = load_existing ? VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL : VK_IMAGE_LAYOUT_UNDEFINED,
        .finalLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL,
    };
    VkAttachmentReference dep_ref = { .attachment = 0u, .layout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL };
    VkSubpassDescription sub = {
        .pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS,
        .colorAttachmentCount = 0u,
        .pColorAttachments = NULL,
        .pDepthStencilAttachment = &dep_ref,
    };
    VkRenderPassCreateInfo rpci = {
        .sType = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO,
        .attachmentCount = 1u,
        .pAttachments = &att,
        .subpassCount = 1u,
        .pSubpasses = &sub,
    };
    VkRenderPass rp = VK_NULL_HANDLE;
    (void)vkCreateRenderPass(win->vk_dev, &rpci, NULL, &rp);
    return rp;
}

static VkPipeline vk_create_pipeline_ex(
    FletchLinuxWindow *win,
    VkShaderModule vs,
    VkShaderModule fs,
    int is_3d,
    int no_vertex,
    int has_color,
    uint32_t blend_mode,
    VkSampleCountFlagBits samples,
    VkPipelineLayout layout,
    VkRenderPass rp,
    VkBool32 depth_test,
    VkBool32 depth_write,
    VkCompareOp depth_cmp,
    VkCullModeFlags cull_mode
) {
    VkPipelineShaderStageCreateInfo stages[2];
    uint32_t stage_count = 0u;
    stages[stage_count++] = (VkPipelineShaderStageCreateInfo){
        .sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,
        .stage = VK_SHADER_STAGE_VERTEX_BIT,
        .module = vs,
        .pName = "main",
    };
    if (fs != VK_NULL_HANDLE) {
        stages[stage_count++] = (VkPipelineShaderStageCreateInfo){
            .sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,
            .stage = VK_SHADER_STAGE_FRAGMENT_BIT,
            .module = fs,
            .pName = "main",
        };
    }
    VkVertexInputBindingDescription bind = {
        .binding = 0u,
        .stride = is_3d ? (uint32_t)sizeof(FletchLinuxVertex3D) : (uint32_t)sizeof(FletchLinuxVertex2D),
        .inputRate = VK_VERTEX_INPUT_RATE_VERTEX,
    };
    VkVertexInputAttributeDescription attrs_2d[3] = {
        { .location = 0u, .binding = 0u, .format = VK_FORMAT_R32G32_SFLOAT, .offset = 0u },
        { .location = 1u, .binding = 0u, .format = VK_FORMAT_R32G32_SFLOAT, .offset = 8u },
        { .location = 2u, .binding = 0u, .format = VK_FORMAT_R8G8B8A8_UNORM, .offset = 16u },
    };
    VkVertexInputAttributeDescription attrs_3d[4] = {
        { .location = 0u, .binding = 0u, .format = VK_FORMAT_R32G32B32_SFLOAT, .offset = 0u },
        { .location = 1u, .binding = 0u, .format = VK_FORMAT_R32G32B32_SFLOAT, .offset = 12u },
        { .location = 2u, .binding = 0u, .format = VK_FORMAT_R32G32_SFLOAT, .offset = 24u },
        { .location = 3u, .binding = 0u, .format = VK_FORMAT_R8G8B8A8_UNORM, .offset = 32u },
    };
    VkPipelineVertexInputStateCreateInfo vi = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO,
        .vertexBindingDescriptionCount = no_vertex ? 0u : 1u,
        .pVertexBindingDescriptions = no_vertex ? NULL : &bind,
        .vertexAttributeDescriptionCount = no_vertex ? 0u : (is_3d ? 4u : 3u),
        .pVertexAttributeDescriptions = no_vertex ? NULL : (is_3d ? attrs_3d : attrs_2d),
    };
    VkPipelineInputAssemblyStateCreateInfo ia = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO,
        .topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST,
    };
    VkPipelineViewportStateCreateInfo vp = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO,
        .viewportCount = 1u,
        .scissorCount = 1u,
    };
    VkPipelineRasterizationStateCreateInfo rs = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO,
        .polygonMode = VK_POLYGON_MODE_FILL,
        .cullMode = is_3d ? cull_mode : VK_CULL_MODE_NONE,
        .frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE,
        .lineWidth = 1.0f,
    };
    VkPipelineMultisampleStateCreateInfo ms = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO,
        .rasterizationSamples = samples,
    };
    VkPipelineDepthStencilStateCreateInfo ds = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO,
        .depthTestEnable = depth_test,
        .depthWriteEnable = depth_write,
        .depthCompareOp = depth_cmp,
    };
    VkPipelineColorBlendAttachmentState ba = vk_blend_state(blend_mode);
    VkPipelineColorBlendStateCreateInfo cb = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO,
        .attachmentCount = has_color ? 1u : 0u,
        .pAttachments = has_color ? &ba : NULL,
    };
    VkDynamicState dyns[2] = { VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR };
    VkPipelineDynamicStateCreateInfo dy = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO,
        .dynamicStateCount = 2u,
        .pDynamicStates = dyns,
    };
    VkGraphicsPipelineCreateInfo pci = {
        .sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO,
        .stageCount = stage_count,
        .pStages = stages,
        .pVertexInputState = &vi,
        .pInputAssemblyState = &ia,
        .pViewportState = &vp,
        .pRasterizationState = &rs,
        .pMultisampleState = &ms,
        .pDepthStencilState = &ds,
        .pColorBlendState = &cb,
        .pDynamicState = &dy,
        .layout = layout,
        .renderPass = rp,
        .subpass = 0u,
    };
    VkPipeline pipe = VK_NULL_HANDLE;
    (void)vkCreateGraphicsPipelines(win->vk_dev, VK_NULL_HANDLE, 1u, &pci, NULL, &pipe);
    return pipe;
}

static VkPipeline vk_create_pipeline(FletchLinuxWindow *win, VkShaderModule vs, VkShaderModule fs, int is_3d, uint32_t blend_mode) {
    return vk_create_pipeline_ex(
        win, vs, fs, is_3d, 0, 1, blend_mode, VK_SAMPLE_COUNT_1_BIT,
        is_3d ? win->vk_pipe_layout_3d : win->vk_pipe_layout,
        win->vk_rp_load,
        is_3d ? VK_TRUE : VK_FALSE,
        is_3d ? VK_TRUE : VK_FALSE,
        VK_COMPARE_OP_LESS,
        VK_CULL_MODE_NONE
    );
}

static VkPipeline vk_get_or_create_3d_pipe(
    FletchLinuxWindow *win,
    int use_c3d,
    uint32_t sh_slot,
    uint32_t sh_gen,
    uint32_t bm,
    int has_inst,
    int is_hdr,
    int is_msaa,
    uint32_t depth_test,
    uint32_t depth_no_write,
    uint32_t cull_mode
) {
    FletchVkDynPipeKey key;
    memset(&key, 0, sizeof(key));
    key.sh_slot = use_c3d ? sh_slot : 0u;
    key.sh_gen = use_c3d ? sh_gen : 0u;
    key.blend_mode = (uint8_t)(bm < 4u ? bm : 0u);
    key.has_inst = has_inst ? 1u : 0u;
    key.is_hdr = is_hdr ? 1u : 0u;
    key.is_msaa = is_msaa ? 1u : 0u;
    key.depth_test = (uint8_t)(depth_test <= 2u ? depth_test : 0u);
    key.depth_no_write = depth_no_write ? 1u : 0u;
    key.cull_mode = (uint8_t)(cull_mode <= 2u ? cull_mode : 0u);
    for (size_t i = 0u; i < win->vk_dyn_pipes_len; i++) {
        if (memcmp(&win->vk_dyn_pipes[i].key, &key, sizeof(key)) == 0) {
            return win->vk_dyn_pipes[i].pipe;
        }
    }
    VkShaderModule vs = VK_NULL_HANDLE;
    VkShaderModule fs = VK_NULL_HANDLE;
    if (use_c3d) {
        if ((size_t)sh_slot >= win->vk_sh3d_len) return VK_NULL_HANDLE;
        FletchVkShader3DSlot *cs = &win->vk_shaders_3d[sh_slot];
        if (!cs->alive || cs->gen != sh_gen) return VK_NULL_HANDLE;
        vs = has_inst ? cs->vsi_mod : cs->vs_mod;
        fs = cs->fs_mod;
    } else {
        vs = has_inst ? win->vk_vs3i : win->vk_vs3;
        fs = win->vk_fs3;
    }
    if (vs == VK_NULL_HANDLE || fs == VK_NULL_HANDLE) return VK_NULL_HANDLE;
    VkRenderPass rp = is_hdr
        ? (is_msaa && win->vk_rp_hdr_msaa_load != VK_NULL_HANDLE ? win->vk_rp_hdr_msaa_load : win->vk_rp_hdr_load)
        : (is_msaa && win->vk_rp_msaa_load != VK_NULL_HANDLE ? win->vk_rp_msaa_load : win->vk_rp_load);
    if (rp == VK_NULL_HANDLE) return VK_NULL_HANDLE;
    VkSampleCountFlagBits samples = (is_msaa && ((is_hdr && win->vk_rp_hdr_msaa_load != VK_NULL_HANDLE) || (!is_hdr && win->vk_rp_msaa_load != VK_NULL_HANDLE)))
        ? win->vk_msaa_max : VK_SAMPLE_COUNT_1_BIT;
    VkCompareOp cmp = (key.depth_test == 2u) ? VK_COMPARE_OP_ALWAYS
        : (key.depth_test == 1u) ? VK_COMPARE_OP_LESS_OR_EQUAL : VK_COMPARE_OP_LESS;
    VkBool32 dw = key.depth_no_write ? VK_FALSE : VK_TRUE;
    VkCullModeFlags cm = (key.cull_mode == 1u) ? VK_CULL_MODE_BACK_BIT
        : (key.cull_mode == 2u) ? VK_CULL_MODE_FRONT_BIT : VK_CULL_MODE_NONE;
    VkPipeline pipe = vk_create_pipeline_ex(win, vs, fs, 1, 0, 1, key.blend_mode, samples, win->vk_pipe_layout_3d, rp, VK_TRUE, dw, cmp, cm);
    if (pipe == VK_NULL_HANDLE) return VK_NULL_HANDLE;
    if (win->vk_dyn_pipes_len == win->vk_dyn_pipes_cap) {
        size_t nc = win->vk_dyn_pipes_cap == 0u ? 16u : win->vk_dyn_pipes_cap * 2u;
        FletchVkDynPipe *np = realloc(win->vk_dyn_pipes, nc * sizeof(FletchVkDynPipe));
        if (np == NULL) {
            vkDestroyPipeline(win->vk_dev, pipe, NULL);
            return VK_NULL_HANDLE;
        }
        win->vk_dyn_pipes = np;
        win->vk_dyn_pipes_cap = nc;
    }
    win->vk_dyn_pipes[win->vk_dyn_pipes_len].key = key;
    win->vk_dyn_pipes[win->vk_dyn_pipes_len].pipe = pipe;
    win->vk_dyn_pipes_len++;
    return pipe;
}

static void vk_update_env_shadow_view(FletchLinuxWindow *win, VkImageView view) {
    if (!win->vk_ready || win->vk_dev == VK_NULL_HANDLE || win->vk_env_desc == VK_NULL_HANDLE || view == VK_NULL_HANDLE) return;
    VkDescriptorImageInfo sii = {
        .sampler = win->vk_shadow_sampler,
        .imageView = view,
        .imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
    };
    VkWriteDescriptorSet ws[2];
    uint32_t wn = 0u;
    ws[wn++] = (VkWriteDescriptorSet){
        .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,
        .dstSet = win->vk_env_desc,
        .dstBinding = 1u,
        .descriptorCount = 1u,
        .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,
        .pImageInfo = &sii,
    };
    if (win->vk_sh_desc != VK_NULL_HANDLE) {
        ws[wn++] = (VkWriteDescriptorSet){
            .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,
            .dstSet = win->vk_sh_desc,
            .dstBinding = 4u,
            .descriptorCount = 1u,
            .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,
            .pImageInfo = &sii,
        };
    }
    vkUpdateDescriptorSets(win->vk_dev, wn, ws, 0u, NULL);
}

static void vk_update_env_inst_buf(FletchLinuxWindow *win, VkBuffer buf, VkDeviceSize range) {
    if (win->vk_env_desc == VK_NULL_HANDLE || buf == VK_NULL_HANDLE) return;
    if (win->bound_inst_buf == buf && win->bound_inst_size == range) return;
    VkDescriptorBufferInfo ibi = {
        .buffer = buf,
        .offset = 0u,
        .range = range,
    };
    VkWriteDescriptorSet w = {
        .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,
        .dstSet = win->vk_env_desc,
        .dstBinding = 2u,
        .descriptorCount = 1u,
        .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,
        .pBufferInfo = &ibi,
    };
    vkUpdateDescriptorSets(win->vk_dev, 1u, &w, 0u, NULL);
    win->bound_inst_buf = buf;
    win->bound_inst_size = range;
}

static int vk_ensure_dyn_buf(
    FletchLinuxWindow *win,
    VkBufferUsageFlags usage,
    VkDeviceSize min_cap,
    VkDeviceSize need,
    VkBuffer *buf,
    VkDeviceMemory *mem,
    void **ptr,
    VkDeviceSize *cap
) {
    if (need == 0u) return 1;
    if (*buf != VK_NULL_HANDLE && *ptr != NULL && *cap >= need) return 1;
    VkDeviceSize next_cap = (*cap >= min_cap) ? *cap : min_cap;
    while (next_cap < need) {
        if (next_cap > UINT64_MAX / 2u) { next_cap = need; break; }
        next_cap *= 2u;
    }
    VkBuffer nb = VK_NULL_HANDLE;
    VkDeviceMemory nm = VK_NULL_HANDLE;
    if (!vk_create_buffer(win, next_cap, usage,
            VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
            &nb, &nm)) {
        return 0;
    }
    void *np = NULL;
    if (vkMapMemory(win->vk_dev, nm, 0u, next_cap, 0u, &np) != VK_SUCCESS || np == NULL) {
        vkDestroyBuffer(win->vk_dev, nb, NULL);
        vkFreeMemory(win->vk_dev, nm, NULL);
        return 0;
    }
    if (*buf != VK_NULL_HANDLE) {
        if (*ptr != NULL) vkUnmapMemory(win->vk_dev, *mem);
        vkDestroyBuffer(win->vk_dev, *buf, NULL);
        vkFreeMemory(win->vk_dev, *mem, NULL);
    }
    *buf = nb;
    *mem = nm;
    *ptr = np;
    *cap = next_cap;
    return 1;
}

static VkFramebuffer vk_create_fb(FletchLinuxWindow *win, VkImageView col, VkImageView dep, uint32_t w, uint32_t h) {
    VkImageView views[2] = { col, dep };
    VkFramebufferCreateInfo fbci = {
        .sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO,
        .renderPass = win->vk_rp_load,
        .attachmentCount = 2u,
        .pAttachments = views,
        .width = w,
        .height = h,
        .layers = 1u,
    };
    VkFramebuffer fb = VK_NULL_HANDLE;
    (void)vkCreateFramebuffer(win->vk_dev, &fbci, NULL, &fb);
    return fb;
}

static void vk_active_target(
    FletchLinuxWindow *win,
    VkImage *out_img,
    VkImageLayout **out_layout,
    VkFramebuffer *out_fb,
    uint32_t *out_w,
    uint32_t *out_h,
    int32_t **out_pending_clear,
    uint8_t **out_clear_rgba
) {
    if (win->vk_rt_depth > 0) {
        int32_t rt_i = win->vk_rt_stack[win->vk_rt_depth - 1];
        FletchVkRtSlot *rt = &win->vk_rt[rt_i];
        FletchVkTexSlot *tx = &win->vk_tex[rt->tex_slot];
        if (rt->msaa_samples > 1u && rt->msaa_color_img != VK_NULL_HANDLE) {
            *out_img = rt->msaa_color_img;
            *out_layout = &rt->msaa_color_layout;
        } else {
            *out_img = tx->image;
            *out_layout = &tx->layout;
        }
        *out_fb = rt->fb;
        *out_w = rt->width;
        *out_h = rt->height;
        *out_pending_clear = &rt->pending_clear;
        *out_clear_rgba = rt->clear_rgba;
    } else {
        *out_img = win->vk_color_img;
        *out_layout = &win->vk_color_layout;
        *out_fb = win->vk_fb;
        *out_w = win->vk_color_w > 0u ? win->vk_color_w : win->width;
        *out_h = win->vk_color_h > 0u ? win->vk_color_h : win->height;
        *out_pending_clear = &win->pending_clear;
        *out_clear_rgba = win->clear_rgba;
    }
}

static int vk_active_is_hdr(const FletchLinuxWindow *win) {
    if (win->vk_rt_depth > 0) {
        int32_t rt_i = win->vk_rt_stack[win->vk_rt_depth - 1];
        if (rt_i >= 0 && (size_t)rt_i < win->vk_rt_len && win->vk_rt[rt_i].alive) {
            return win->vk_rt[rt_i].hdr != 0u;
        }
    }
    return 0;
}

static VkRenderPass vk_active_rp(const FletchLinuxWindow *win, int do_clear, int is_msaa, int is_hdr) {
    if (is_hdr) {
        if (is_msaa) return do_clear ? win->vk_rp_hdr_msaa_clear : win->vk_rp_hdr_msaa_load;
        return do_clear ? win->vk_rp_hdr_clear : win->vk_rp_hdr_load;
    }
    if (is_msaa) return do_clear ? win->vk_rp_msaa_clear : win->vk_rp_msaa_load;
    return do_clear ? win->vk_rp_clear : win->vk_rp_load;
}

static VkImageAspectFlags vk_depth_barrier_aspect(const FletchLinuxWindow *win) {
    return (win->vk_depth_fmt == VK_FORMAT_D32_SFLOAT)
        ? VK_IMAGE_ASPECT_DEPTH_BIT
        : (VK_IMAGE_ASPECT_DEPTH_BIT | VK_IMAGE_ASPECT_STENCIL_BIT);
}

static void vk_prepare_active_rt_depth(FletchLinuxWindow *win, VkCommandBuffer cb, int do_clear) {
    if (do_clear || win->vk_rt_depth <= 0) return;
    int32_t rt_i = win->vk_rt_stack[win->vk_rt_depth - 1];
    if (rt_i < 0 || (size_t)rt_i >= win->vk_rt_len) return;
    FletchVkRtSlot *rt = &win->vk_rt[rt_i];
    VkImageAspectFlags d_aspect = vk_depth_barrier_aspect(win);
    if (rt->msaa_samples > 1u) {
        if (rt->msaa_depth_img != VK_NULL_HANDLE && rt->msaa_depth_layout != VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL) {
            vk_transition_image_ex(cb, rt->msaa_depth_img, d_aspect, 0u, 1u,
                rt->msaa_depth_layout, VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL);
        }
    } else if (rt->depth_img != VK_NULL_HANDLE && rt->depth_layout != VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL) {
        vk_transition_image_ex(cb, rt->depth_img, d_aspect, 0u, 1u,
            rt->depth_layout, VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL);
    }
}

static void vk_mark_active_rt_depth_attached(FletchLinuxWindow *win) {
    if (win->vk_rt_depth <= 0) return;
    int32_t rt_i = win->vk_rt_stack[win->vk_rt_depth - 1];
    if (rt_i < 0 || (size_t)rt_i >= win->vk_rt_len) return;
    FletchVkRtSlot *rt = &win->vk_rt[rt_i];
    if (rt->msaa_samples > 1u) {
        rt->msaa_depth_layout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;
    } else {
        rt->depth_layout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;
        if (rt->depth_tex_gen != 0u && rt->depth_tex_slot < win->vk_tex_len) {
            win->vk_tex[rt->depth_tex_slot].layout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;
        }
    }
}

static int vk_is_active_rt_tex(const FletchLinuxWindow *win, uint32_t tex_slot, uint32_t tex_gen) {
    if (win->vk_rt_depth <= 0 || tex_gen == 0u || tex_slot >= win->vk_tex_len) return 0;
    int32_t rt_i = win->vk_rt_stack[win->vk_rt_depth - 1];
    if (rt_i < 0 || (size_t)rt_i >= win->vk_rt_len) return 0;
    const FletchVkRtSlot *rt = &win->vk_rt[rt_i];
    if (!rt->alive) return 0;
    if (rt->tex_slot == tex_slot && win->vk_tex[tex_slot].gen == tex_gen) return 1;
    if (rt->depth_tex_gen != 0u && rt->depth_tex_slot == tex_slot && win->vk_tex[tex_slot].gen == tex_gen) return 1;
    return 0;
}

static void vk_reclaim_tex_slot(FletchLinuxWindow *win, uint32_t slot) {
    if (slot >= win->vk_tex_len) return;
    win->vk_tex[slot].alive = 0u;
    win->vk_tex[slot].rt_owned = 0u;
    win->vk_tex[slot].is_depth = 0u;
    win->vk_tex[slot].is_compressed = 0u;
    win->vk_tex[slot].mip_levels = 0u;
    if (win->vk_tex_free_len == win->vk_tex_free_cap) {
        size_t nc = win->vk_tex_free_cap == 0u ? 16u : win->vk_tex_free_cap * 2u;
        uint32_t *nf = realloc(win->vk_tex_free, nc * sizeof(uint32_t));
        if (nf != NULL) { win->vk_tex_free = nf; win->vk_tex_free_cap = nc; }
    }
    if (win->vk_tex_free_len < win->vk_tex_free_cap) win->vk_tex_free[win->vk_tex_free_len++] = slot;
}

static void vk_reclaim_rt_slot(FletchLinuxWindow *win, uint32_t slot) {
    if (slot >= win->vk_rt_len) return;
    win->vk_rt[slot].alive = 0u;
    if (win->vk_rt_free_len == win->vk_rt_free_cap) {
        size_t nc = win->vk_rt_free_cap == 0u ? 8u : win->vk_rt_free_cap * 2u;
        uint32_t *nf = realloc(win->vk_rt_free, nc * sizeof(uint32_t));
        if (nf != NULL) { win->vk_rt_free = nf; win->vk_rt_free_cap = nc; }
    }
    if (win->vk_rt_free_len < win->vk_rt_free_cap) win->vk_rt_free[win->vk_rt_free_len++] = slot;
}

static int vk_flush_main_clear(FletchLinuxWindow *win) {
    if (win->vk_lost) return 0;
    if (!win->vk_ready || !win->pending_clear || win->vk_fb == VK_NULL_HANDLE) return 1;
    uint32_t aw = win->vk_color_w > 0u ? win->vk_color_w : win->width;
    uint32_t ah = win->vk_color_h > 0u ? win->vk_color_h : win->height;
    if (aw == 0u || ah == 0u) return 0;
    VkCommandBuffer cb = vk_begin_once(win);
    if (cb == VK_NULL_HANDLE) return 0;
    VkClearValue clears[2];
    clears[0].color.float32[0] = (float)win->clear_rgba[0] / 255.0f;
    clears[0].color.float32[1] = (float)win->clear_rgba[1] / 255.0f;
    clears[0].color.float32[2] = (float)win->clear_rgba[2] / 255.0f;
    clears[0].color.float32[3] = (float)win->clear_rgba[3] / 255.0f;
    clears[1].depthStencil.depth = 1.0f;
    clears[1].depthStencil.stencil = 0u;
    VkRenderPassBeginInfo rpbi = {
        .sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO,
        .renderPass = win->vk_rp_clear,
        .framebuffer = win->vk_fb,
        .renderArea = { .offset = { 0, 0 }, .extent = { aw, ah } },
        .clearValueCount = 2u,
        .pClearValues = clears,
    };
    vkCmdBeginRenderPass(cb, &rpbi, VK_SUBPASS_CONTENTS_INLINE);
    vkCmdEndRenderPass(cb);
    int sub_ok = vk_end_once(win, cb);
    if (sub_ok != 0) {
        win->vk_color_layout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
        win->pending_clear = 0;
    }
    return sub_ok > 0 ? 1 : 0;
}

static int vk_resize_main_target(FletchLinuxWindow *win, uint32_t w, uint32_t h) {
    if (!win->vk_ready || w == 0u || h == 0u) return 0;
    if (win->vk_color_w == w && win->vk_color_h == h && win->vk_fb != VK_NULL_HANDLE) return 1;
    if (vkDeviceWaitIdle(win->vk_dev) == VK_ERROR_DEVICE_LOST) {
        win->vk_ready = 0;
        win->vk_lost = 1;
        return 0;
    }
    VkImage nc_img = VK_NULL_HANDLE, nd_img = VK_NULL_HANDLE;
    VkDeviceMemory nc_mem = VK_NULL_HANDLE, nd_mem = VK_NULL_HANDLE;
    VkImageView nc_view = VK_NULL_HANDLE, nd_view = VK_NULL_HANDLE;
    VkFramebuffer nfb = VK_NULL_HANDLE;
    if (!vk_create_image(win, w, h, VK_FORMAT_R8G8B8A8_UNORM,
            VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT,
            VK_IMAGE_ASPECT_COLOR_BIT, &nc_img, &nc_mem, &nc_view)) return 0;
    if (!vk_create_image(win, w, h, win->vk_depth_fmt,
            VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT,
            VK_IMAGE_ASPECT_DEPTH_BIT, &nd_img, &nd_mem, &nd_view)) {
        vkDestroyImageView(win->vk_dev, nc_view, NULL);
        vkDestroyImage(win->vk_dev, nc_img, NULL);
        vkFreeMemory(win->vk_dev, nc_mem, NULL);
        return 0;
    }
    nfb = vk_create_fb(win, nc_view, nd_view, w, h);
    if (nfb == VK_NULL_HANDLE) {
        vkDestroyImageView(win->vk_dev, nd_view, NULL);
        vkDestroyImage(win->vk_dev, nd_img, NULL);
        vkFreeMemory(win->vk_dev, nd_mem, NULL);
        vkDestroyImageView(win->vk_dev, nc_view, NULL);
        vkDestroyImage(win->vk_dev, nc_img, NULL);
        vkFreeMemory(win->vk_dev, nc_mem, NULL);
        return 0;
    }
    if (win->vk_fb != VK_NULL_HANDLE) vkDestroyFramebuffer(win->vk_dev, win->vk_fb, NULL);
    if (win->vk_depth_view != VK_NULL_HANDLE) vkDestroyImageView(win->vk_dev, win->vk_depth_view, NULL);
    if (win->vk_depth_img != VK_NULL_HANDLE) vkDestroyImage(win->vk_dev, win->vk_depth_img, NULL);
    if (win->vk_depth_mem != VK_NULL_HANDLE) vkFreeMemory(win->vk_dev, win->vk_depth_mem, NULL);
    if (win->vk_color_view != VK_NULL_HANDLE) vkDestroyImageView(win->vk_dev, win->vk_color_view, NULL);
    if (win->vk_color_img != VK_NULL_HANDLE) vkDestroyImage(win->vk_dev, win->vk_color_img, NULL);
    if (win->vk_color_mem != VK_NULL_HANDLE) vkFreeMemory(win->vk_dev, win->vk_color_mem, NULL);
    win->vk_color_img = nc_img; win->vk_color_mem = nc_mem; win->vk_color_view = nc_view;
    win->vk_depth_img = nd_img; win->vk_depth_mem = nd_mem; win->vk_depth_view = nd_view;
    win->vk_fb = nfb;
    win->vk_color_w = w; win->vk_color_h = h;
    win->vk_color_layout = VK_IMAGE_LAYOUT_UNDEFINED;
    win->pending_clear = 1;
    return 1;
}

static int vk_recreate_sc_semaphores(FletchLinuxWindow *win) {
    if (win->vk_dev == VK_NULL_HANDLE || win->vk_lost) return 0;
    if (vkDeviceWaitIdle(win->vk_dev) == VK_ERROR_DEVICE_LOST) {
        win->vk_ready = 0;
        win->vk_lost = 1;
        return 0;
    }
    if (win->vk_sem_acq != VK_NULL_HANDLE) { vkDestroySemaphore(win->vk_dev, win->vk_sem_acq, NULL); win->vk_sem_acq = VK_NULL_HANDLE; }
    if (win->vk_sem_done != VK_NULL_HANDLE) { vkDestroySemaphore(win->vk_dev, win->vk_sem_done, NULL); win->vk_sem_done = VK_NULL_HANDLE; }
    VkSemaphoreCreateInfo smci = { .sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO };
    VkResult sr_acq = vkCreateSemaphore(win->vk_dev, &smci, NULL, &win->vk_sem_acq);
    if (sr_acq != VK_SUCCESS) {
        if (sr_acq == VK_ERROR_DEVICE_LOST) { win->vk_ready = 0; win->vk_lost = 1; }
        win->vk_sem_acq = VK_NULL_HANDLE;
        return 0;
    }
    VkResult sr_done = vkCreateSemaphore(win->vk_dev, &smci, NULL, &win->vk_sem_done);
    if (sr_done != VK_SUCCESS) {
        if (sr_done == VK_ERROR_DEVICE_LOST) { win->vk_ready = 0; win->vk_lost = 1; }
        vkDestroySemaphore(win->vk_dev, win->vk_sem_acq, NULL);
        win->vk_sem_acq = VK_NULL_HANDLE;
        win->vk_sem_done = VK_NULL_HANDLE;
        return 0;
    }
    return 1;
}

static void vk_destroy_swapchain(FletchLinuxWindow *win) {
    if (win->vk_dev == VK_NULL_HANDLE) return;
    free(win->vk_sc_images);
    win->vk_sc_images = NULL;
    win->vk_sc_count = 0u;
    if (win->vk_swapchain != VK_NULL_HANDLE) {
        vkDestroySwapchainKHR(win->vk_dev, win->vk_swapchain, NULL);
        win->vk_swapchain = VK_NULL_HANDLE;
    }
}

static int vk_create_swapchain(FletchLinuxWindow *win) {
    if (win->vk_surface == VK_NULL_HANDLE || win->vk_dev == VK_NULL_HANDLE) return -1;
    win->vk_sc_dirty = 1;
    if (win->vk_sem_acq == VK_NULL_HANDLE || win->vk_sem_done == VK_NULL_HANDLE) {
        if (!vk_recreate_sc_semaphores(win)) return -1;
    }
    VkSurfaceCapabilitiesKHR caps;
    VkResult sc_cap = vkGetPhysicalDeviceSurfaceCapabilitiesKHR(win->vk_phys, win->vk_surface, &caps);
    if (sc_cap != VK_SUCCESS) {
        if (sc_cap == VK_ERROR_DEVICE_LOST) { win->vk_ready = 0; win->vk_lost = 1; }
        return -1;
    }
    uint32_t fmt_count = 0u;
    VkResult sc_fc = vkGetPhysicalDeviceSurfaceFormatsKHR(win->vk_phys, win->vk_surface, &fmt_count, NULL);
    if (sc_fc != VK_SUCCESS || fmt_count == 0u) {
        if (sc_fc == VK_ERROR_DEVICE_LOST) { win->vk_ready = 0; win->vk_lost = 1; }
        return -1;
    }
    VkSurfaceFormatKHR *fmts = calloc(fmt_count, sizeof(VkSurfaceFormatKHR));
    if (fmts == NULL) return -1;
    VkResult sc_fl = vkGetPhysicalDeviceSurfaceFormatsKHR(win->vk_phys, win->vk_surface, &fmt_count, fmts);
    if (sc_fl != VK_SUCCESS || fmt_count == 0u) {
        free(fmts);
        if (sc_fl == VK_ERROR_DEVICE_LOST) { win->vk_ready = 0; win->vk_lost = 1; }
        return -1;
    }
    VkSurfaceFormatKHR chosen = fmts[0];
    for (uint32_t i = 0u; i < fmt_count; i++) {
        if (fmts[i].format == VK_FORMAT_B8G8R8A8_UNORM || fmts[i].format == VK_FORMAT_R8G8B8A8_UNORM) {
            chosen = fmts[i];
            break;
        }
    }
    free(fmts);
    VkExtent2D ext = caps.currentExtent;
    uint32_t wl_s = wl_scale_int(win);
    if (ext.width == 0xFFFFFFFFu || ext.height == 0xFFFFFFFFu) {
        ext.width = win->width * wl_s;
        ext.height = win->height * wl_s;
        if (ext.width < caps.minImageExtent.width) ext.width = caps.minImageExtent.width;
        if (ext.width > caps.maxImageExtent.width) ext.width = caps.maxImageExtent.width;
        if (ext.height < caps.minImageExtent.height) ext.height = caps.minImageExtent.height;
        if (ext.height > caps.maxImageExtent.height) ext.height = caps.maxImageExtent.height;
        if (wl_s > 1u) {
            ext.width = (ext.width / wl_s) * wl_s;
            ext.height = (ext.height / wl_s) * wl_s;
        }
    }
    // Deferred transient minimized extent (0x0) returns 0; hard errors return -1.
    if (ext.width == 0u || ext.height == 0u) return 0;
    uint32_t img_count = caps.minImageCount + 1u;
    if (caps.maxImageCount > 0u && img_count > caps.maxImageCount) img_count = caps.maxImageCount;
    VkImageUsageFlags usage = VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;
    if ((caps.supportedUsageFlags & VK_IMAGE_USAGE_TRANSFER_DST_BIT) == 0u) {
        return -1;
    }
    static const VkCompositeAlphaFlagBitsKHR kAlphaPref[4] = {
        VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR,
        VK_COMPOSITE_ALPHA_INHERIT_BIT_KHR,
        VK_COMPOSITE_ALPHA_PRE_MULTIPLIED_BIT_KHR,
        VK_COMPOSITE_ALPHA_POST_MULTIPLIED_BIT_KHR,
    };
    VkCompositeAlphaFlagBitsKHR comp_alpha = (VkCompositeAlphaFlagBitsKHR)0;
    for (uint32_t ai = 0u; ai < 4u; ai++) {
        if ((caps.supportedCompositeAlpha & kAlphaPref[ai]) != 0u) {
            comp_alpha = kAlphaPref[ai];
            break;
        }
    }
    if (comp_alpha == (VkCompositeAlphaFlagBitsKHR)0) return -1;
    vk_destroy_swapchain(win);
    VkSwapchainCreateInfoKHR sci = {
        .sType = VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR,
        .surface = win->vk_surface,
        .minImageCount = img_count,
        .imageFormat = chosen.format,
        .imageColorSpace = chosen.colorSpace,
        .imageExtent = ext,
        .imageArrayLayers = 1u,
        .imageUsage = usage,
        .imageSharingMode = VK_SHARING_MODE_EXCLUSIVE,
        .preTransform = caps.currentTransform,
        .compositeAlpha = comp_alpha,
        .presentMode = VK_PRESENT_MODE_FIFO_KHR,
        .clipped = VK_TRUE,
    };
    VkResult sc_cr = vkCreateSwapchainKHR(win->vk_dev, &sci, NULL, &win->vk_swapchain);
    if (sc_cr != VK_SUCCESS) {
        win->vk_swapchain = VK_NULL_HANDLE;
        if (sc_cr == VK_ERROR_DEVICE_LOST) { win->vk_ready = 0; win->vk_lost = 1; }
        return -1;
    }
    win->vk_sc_fmt = chosen.format;
    win->vk_sc_extent = ext;
    uint32_t sc_n = 0u;
    VkResult sc_ic = vkGetSwapchainImagesKHR(win->vk_dev, win->vk_swapchain, &sc_n, NULL);
    if (sc_ic != VK_SUCCESS || sc_n == 0u) {
        vk_destroy_swapchain(win);
        if (sc_ic == VK_ERROR_DEVICE_LOST) { win->vk_ready = 0; win->vk_lost = 1; }
        return -1;
    }
    win->vk_sc_images = calloc(sc_n, sizeof(VkImage));
    if (win->vk_sc_images == NULL) {
        vk_destroy_swapchain(win);
        return -1;
    }
    VkResult sc_il = vkGetSwapchainImagesKHR(win->vk_dev, win->vk_swapchain, &sc_n, win->vk_sc_images);
    if (sc_il != VK_SUCCESS || sc_n == 0u) {
        vk_destroy_swapchain(win);
        if (sc_il == VK_ERROR_DEVICE_LOST) { win->vk_ready = 0; win->vk_lost = 1; }
        return -1;
    }
    win->vk_sc_count = sc_n;
    win->vk_sc_dirty = 0;
    return 1;
}

static const char *const kFletchVkVsFsq =
    "#version 450\n"
    "void main() {\n"
    "    vec2 p = vec2(float((gl_VertexIndex << 1) & 2), float(gl_VertexIndex & 2));\n"
    "    gl_Position = vec4(p * 2.0 - 1.0, 0.0, 1.0);\n"
    "}\n";

static const char *const kFletchVkFsDepthResolve =
    "#version 450\n"
    "layout(set=0, binding=0) uniform sampler2DMS u_msaa_depth;\n"
    "void main() {\n"
    "    gl_FragDepth = texelFetch(u_msaa_depth, ivec2(gl_FragCoord.xy), 0).r;\n"
    "}\n";

static VkPipeline vk_create_depth_resolve_pipe(FletchLinuxWindow *win, VkShaderModule fs) {
    VkPipelineShaderStageCreateInfo stages[2] = {
        { .sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, .stage = VK_SHADER_STAGE_VERTEX_BIT, .module = win->vk_sh_vs, .pName = "main" },
        { .sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, .stage = VK_SHADER_STAGE_FRAGMENT_BIT, .module = fs, .pName = "main" },
    };
    VkPipelineVertexInputStateCreateInfo vi = { .sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO };
    VkPipelineInputAssemblyStateCreateInfo ia = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO,
        .topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST,
    };
    VkPipelineViewportStateCreateInfo vp = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO,
        .viewportCount = 1u,
        .scissorCount = 1u,
    };
    VkPipelineRasterizationStateCreateInfo rs = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO,
        .polygonMode = VK_POLYGON_MODE_FILL,
        .cullMode = VK_CULL_MODE_NONE,
        .frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE,
        .lineWidth = 1.0f,
    };
    VkPipelineMultisampleStateCreateInfo ms = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO,
        .rasterizationSamples = VK_SAMPLE_COUNT_1_BIT,
    };
    VkPipelineDepthStencilStateCreateInfo ds = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO,
        .depthTestEnable = VK_TRUE,
        .depthWriteEnable = VK_TRUE,
        .depthCompareOp = VK_COMPARE_OP_ALWAYS,
    };
    VkPipelineColorBlendStateCreateInfo cb = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO,
        .attachmentCount = 0u,
    };
    VkDynamicState dyns[2] = { VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR };
    VkPipelineDynamicStateCreateInfo dy = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO,
        .dynamicStateCount = 2u,
        .pDynamicStates = dyns,
    };
    VkGraphicsPipelineCreateInfo pci = {
        .sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO,
        .stageCount = 2u,
        .pStages = stages,
        .pVertexInputState = &vi,
        .pInputAssemblyState = &ia,
        .pViewportState = &vp,
        .pRasterizationState = &rs,
        .pMultisampleState = &ms,
        .pDepthStencilState = &ds,
        .pColorBlendState = &cb,
        .pDynamicState = &dy,
        .layout = win->vk_depth_res_layout,
        .renderPass = win->vk_rp_shadow_clear,
        .subpass = 0u,
    };
    VkPipeline pipe = VK_NULL_HANDLE;
    (void)vkCreateGraphicsPipelines(win->vk_dev, VK_NULL_HANDLE, 1u, &pci, NULL, &pipe);
    return pipe;
}

static VkPipeline vk_create_shader_pipe_rp(FletchLinuxWindow *win, VkShaderModule fs, uint32_t blend_mode, VkSampleCountFlagBits samples, VkRenderPass rp) {
    VkPipelineShaderStageCreateInfo stages[2] = {
        { .sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, .stage = VK_SHADER_STAGE_VERTEX_BIT, .module = win->vk_sh_vs, .pName = "main" },
        { .sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, .stage = VK_SHADER_STAGE_FRAGMENT_BIT, .module = fs, .pName = "main" },
    };
    VkPipelineVertexInputStateCreateInfo vi = { .sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO };
    VkPipelineInputAssemblyStateCreateInfo ia = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO,
        .topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST,
    };
    VkPipelineViewportStateCreateInfo vp = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO,
        .viewportCount = 1u,
        .scissorCount = 1u,
    };
    VkPipelineRasterizationStateCreateInfo rs = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO,
        .polygonMode = VK_POLYGON_MODE_FILL,
        .cullMode = VK_CULL_MODE_NONE,
        .frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE,
        .lineWidth = 1.0f,
    };
    VkPipelineMultisampleStateCreateInfo ms = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO,
        .rasterizationSamples = samples,
    };
    VkPipelineDepthStencilStateCreateInfo ds = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO,
        .depthTestEnable = VK_FALSE,
        .depthWriteEnable = VK_FALSE,
    };
    VkPipelineColorBlendAttachmentState ba = vk_blend_state(blend_mode);
    VkPipelineColorBlendStateCreateInfo cb = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO,
        .attachmentCount = 1u,
        .pAttachments = &ba,
    };
    VkDynamicState dyns[2] = { VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR };
    VkPipelineDynamicStateCreateInfo dy = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO,
        .dynamicStateCount = 2u,
        .pDynamicStates = dyns,
    };
    VkGraphicsPipelineCreateInfo pci = {
        .sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO,
        .stageCount = 2u,
        .pStages = stages,
        .pVertexInputState = &vi,
        .pInputAssemblyState = &ia,
        .pViewportState = &vp,
        .pRasterizationState = &rs,
        .pMultisampleState = &ms,
        .pDepthStencilState = &ds,
        .pColorBlendState = &cb,
        .pDynamicState = &dy,
        .layout = win->vk_sh_layout,
        .renderPass = rp,
        .subpass = 0u,
    };
    VkPipeline pipe = VK_NULL_HANDLE;
    (void)vkCreateGraphicsPipelines(win->vk_dev, VK_NULL_HANDLE, 1u, &pci, NULL, &pipe);
    return pipe;
}

static VkPipeline vk_create_shader_pipe(FletchLinuxWindow *win, VkShaderModule fs, uint32_t blend_mode, int is_msaa) {
    return vk_create_shader_pipe_rp(win, fs, blend_mode, is_msaa ? win->vk_msaa_max : VK_SAMPLE_COUNT_1_BIT, is_msaa ? win->vk_rp_msaa_load : win->vk_rp_load);
}

static void vk_destroy_renderer(FletchLinuxWindow *win) {
    if (win->vk_dev == VK_NULL_HANDLE) return;
    vkDeviceWaitIdle(win->vk_dev);
    vk_destroy_swapchain(win);
    if (win->vk_sem_acq != VK_NULL_HANDLE) { vkDestroySemaphore(win->vk_dev, win->vk_sem_acq, NULL); win->vk_sem_acq = VK_NULL_HANDLE; }
    if (win->vk_sem_done != VK_NULL_HANDLE) { vkDestroySemaphore(win->vk_dev, win->vk_sem_done, NULL); win->vk_sem_done = VK_NULL_HANDLE; }
    if (win->vk_shaders != NULL) {
        for (size_t i = 0u; i < win->vk_sh_len; i++) {
            for (int b = 0; b < 4; b++) {
                if (win->vk_shaders[i].pipes[b] != VK_NULL_HANDLE) {
                    vkDestroyPipeline(win->vk_dev, win->vk_shaders[i].pipes[b], NULL);
                }
                if (win->vk_shaders[i].pipes_msaa[b] != VK_NULL_HANDLE) {
                    vkDestroyPipeline(win->vk_dev, win->vk_shaders[i].pipes_msaa[b], NULL);
                }
                if (win->vk_shaders[i].pipes_hdr[b] != VK_NULL_HANDLE) {
                    vkDestroyPipeline(win->vk_dev, win->vk_shaders[i].pipes_hdr[b], NULL);
                }
                if (win->vk_shaders[i].pipes_msaa_hdr[b] != VK_NULL_HANDLE) {
                    vkDestroyPipeline(win->vk_dev, win->vk_shaders[i].pipes_msaa_hdr[b], NULL);
                }
            }
        }
        free(win->vk_shaders);
        win->vk_shaders = NULL;
    }
    free(win->vk_sh_free);
    win->vk_sh_free = NULL;
    if (win->vk_shaders_3d != NULL) {
        for (size_t i = 0u; i < win->vk_sh3d_len; i++) {
            for (int b = 0; b < 4; b++) {
                if (win->vk_shaders_3d[i].pipes[b] != VK_NULL_HANDLE) vkDestroyPipeline(win->vk_dev, win->vk_shaders_3d[i].pipes[b], NULL);
                if (win->vk_shaders_3d[i].pipes_inst[b] != VK_NULL_HANDLE) vkDestroyPipeline(win->vk_dev, win->vk_shaders_3d[i].pipes_inst[b], NULL);
                if (win->vk_shaders_3d[i].pipes_msaa[b] != VK_NULL_HANDLE) vkDestroyPipeline(win->vk_dev, win->vk_shaders_3d[i].pipes_msaa[b], NULL);
                if (win->vk_shaders_3d[i].pipes_inst_msaa[b] != VK_NULL_HANDLE) vkDestroyPipeline(win->vk_dev, win->vk_shaders_3d[i].pipes_inst_msaa[b], NULL);
                if (win->vk_shaders_3d[i].pipes_hdr[b] != VK_NULL_HANDLE) vkDestroyPipeline(win->vk_dev, win->vk_shaders_3d[i].pipes_hdr[b], NULL);
                if (win->vk_shaders_3d[i].pipes_inst_hdr[b] != VK_NULL_HANDLE) vkDestroyPipeline(win->vk_dev, win->vk_shaders_3d[i].pipes_inst_hdr[b], NULL);
                if (win->vk_shaders_3d[i].pipes_msaa_hdr[b] != VK_NULL_HANDLE) vkDestroyPipeline(win->vk_dev, win->vk_shaders_3d[i].pipes_msaa_hdr[b], NULL);
                if (win->vk_shaders_3d[i].pipes_inst_msaa_hdr[b] != VK_NULL_HANDLE) vkDestroyPipeline(win->vk_dev, win->vk_shaders_3d[i].pipes_inst_msaa_hdr[b], NULL);
            }
            if (win->vk_shaders_3d[i].pipe_shadow != VK_NULL_HANDLE) vkDestroyPipeline(win->vk_dev, win->vk_shaders_3d[i].pipe_shadow, NULL);
            if (win->vk_shaders_3d[i].pipe_shadow_inst != VK_NULL_HANDLE) vkDestroyPipeline(win->vk_dev, win->vk_shaders_3d[i].pipe_shadow_inst, NULL);
            if (win->vk_shaders_3d[i].vs_mod != VK_NULL_HANDLE) vkDestroyShaderModule(win->vk_dev, win->vk_shaders_3d[i].vs_mod, NULL);
            if (win->vk_shaders_3d[i].vsi_mod != VK_NULL_HANDLE) vkDestroyShaderModule(win->vk_dev, win->vk_shaders_3d[i].vsi_mod, NULL);
            if (win->vk_shaders_3d[i].fs_mod != VK_NULL_HANDLE) vkDestroyShaderModule(win->vk_dev, win->vk_shaders_3d[i].fs_mod, NULL);
        }
        free(win->vk_shaders_3d);
        win->vk_shaders_3d = NULL;
    }
    free(win->vk_sh3d_free);
    win->vk_sh3d_free = NULL;
    if (win->vk_dyn_pipes != NULL) {
        for (size_t i = 0u; i < win->vk_dyn_pipes_len; i++) {
            if (win->vk_dyn_pipes[i].pipe != VK_NULL_HANDLE) vkDestroyPipeline(win->vk_dev, win->vk_dyn_pipes[i].pipe, NULL);
        }
        free(win->vk_dyn_pipes);
        win->vk_dyn_pipes = NULL;
    }
    win->vk_dyn_pipes_len = 0u;
    win->vk_dyn_pipes_cap = 0u;
    if (win->vk_vs3 != VK_NULL_HANDLE) { vkDestroyShaderModule(win->vk_dev, win->vk_vs3, NULL); win->vk_vs3 = VK_NULL_HANDLE; }
    if (win->vk_vs3i != VK_NULL_HANDLE) { vkDestroyShaderModule(win->vk_dev, win->vk_vs3i, NULL); win->vk_vs3i = VK_NULL_HANDLE; }
    if (win->vk_fs3 != VK_NULL_HANDLE) { vkDestroyShaderModule(win->vk_dev, win->vk_fs3, NULL); win->vk_fs3 = VK_NULL_HANDLE; }
    if (win->vk_depth_res_pipe != VK_NULL_HANDLE) { vkDestroyPipeline(win->vk_dev, win->vk_depth_res_pipe, NULL); win->vk_depth_res_pipe = VK_NULL_HANDLE; }
    if (win->vk_depth_res_layout != VK_NULL_HANDLE) { vkDestroyPipelineLayout(win->vk_dev, win->vk_depth_res_layout, NULL); win->vk_depth_res_layout = VK_NULL_HANDLE; }
    if (win->vk_depth_res_dsl != VK_NULL_HANDLE) { vkDestroyDescriptorSetLayout(win->vk_dev, win->vk_depth_res_dsl, NULL); win->vk_depth_res_dsl = VK_NULL_HANDLE; }
    if (win->vk_shaderc != NULL) { shaderc_compiler_release(win->vk_shaderc); win->vk_shaderc = NULL; }
    if (win->vk_sh_vs != VK_NULL_HANDLE) { vkDestroyShaderModule(win->vk_dev, win->vk_sh_vs, NULL); win->vk_sh_vs = VK_NULL_HANDLE; }
    if (win->vk_sh_layout != VK_NULL_HANDLE) { vkDestroyPipelineLayout(win->vk_dev, win->vk_sh_layout, NULL); win->vk_sh_layout = VK_NULL_HANDLE; }
    if (win->vk_sh_dsl != VK_NULL_HANDLE) { vkDestroyDescriptorSetLayout(win->vk_dev, win->vk_sh_dsl, NULL); win->vk_sh_dsl = VK_NULL_HANDLE; }
    if (win->vk_sh_frame_ptr != NULL) { vkUnmapMemory(win->vk_dev, win->vk_sh_frame_mem); win->vk_sh_frame_ptr = NULL; }
    if (win->vk_sh_frame_ubo != VK_NULL_HANDLE) { vkDestroyBuffer(win->vk_dev, win->vk_sh_frame_ubo, NULL); win->vk_sh_frame_ubo = VK_NULL_HANDLE; }
    if (win->vk_sh_frame_mem != VK_NULL_HANDLE) { vkFreeMemory(win->vk_dev, win->vk_sh_frame_mem, NULL); win->vk_sh_frame_mem = VK_NULL_HANDLE; }
    if (win->vk_sh_params_ptr != NULL) { vkUnmapMemory(win->vk_dev, win->vk_sh_params_mem); win->vk_sh_params_ptr = NULL; }
    if (win->vk_sh_params_ubo != VK_NULL_HANDLE) { vkDestroyBuffer(win->vk_dev, win->vk_sh_params_ubo, NULL); win->vk_sh_params_ubo = VK_NULL_HANDLE; }
    if (win->vk_sh_params_mem != VK_NULL_HANDLE) { vkFreeMemory(win->vk_dev, win->vk_sh_params_mem, NULL); win->vk_sh_params_mem = VK_NULL_HANDLE; }
    if (win->vk_rt != NULL) {
        for (size_t i = 0u; i < win->vk_rt_len; i++) {
            if (win->vk_rt[i].depth_res_fb != VK_NULL_HANDLE) vkDestroyFramebuffer(win->vk_dev, win->vk_rt[i].depth_res_fb, NULL);
            if (win->vk_rt[i].fb != VK_NULL_HANDLE) vkDestroyFramebuffer(win->vk_dev, win->vk_rt[i].fb, NULL);
            if (win->vk_rt[i].msaa_depth_view != VK_NULL_HANDLE) vkDestroyImageView(win->vk_dev, win->vk_rt[i].msaa_depth_view, NULL);
            if (win->vk_rt[i].msaa_depth_img != VK_NULL_HANDLE) vkDestroyImage(win->vk_dev, win->vk_rt[i].msaa_depth_img, NULL);
            if (win->vk_rt[i].msaa_depth_mem != VK_NULL_HANDLE) vkFreeMemory(win->vk_dev, win->vk_rt[i].msaa_depth_mem, NULL);
            if (win->vk_rt[i].msaa_color_view != VK_NULL_HANDLE) vkDestroyImageView(win->vk_dev, win->vk_rt[i].msaa_color_view, NULL);
            if (win->vk_rt[i].msaa_color_img != VK_NULL_HANDLE) vkDestroyImage(win->vk_dev, win->vk_rt[i].msaa_color_img, NULL);
            if (win->vk_rt[i].msaa_color_mem != VK_NULL_HANDLE) vkFreeMemory(win->vk_dev, win->vk_rt[i].msaa_color_mem, NULL);
            if (win->vk_rt[i].depth_tex_gen == 0u) {
                if (win->vk_rt[i].depth_view != VK_NULL_HANDLE) vkDestroyImageView(win->vk_dev, win->vk_rt[i].depth_view, NULL);
                if (win->vk_rt[i].depth_img != VK_NULL_HANDLE) vkDestroyImage(win->vk_dev, win->vk_rt[i].depth_img, NULL);
                if (win->vk_rt[i].depth_mem != VK_NULL_HANDLE) vkFreeMemory(win->vk_dev, win->vk_rt[i].depth_mem, NULL);
            }
        }
        free(win->vk_rt);
        win->vk_rt = NULL;
    }
    free(win->vk_rt_free);
    win->vk_rt_free = NULL;
    if (win->vk_tex != NULL) {
        for (size_t i = 0u; i < win->vk_tex_len; i++) {
            if (win->vk_tex[i].view != VK_NULL_HANDLE) vkDestroyImageView(win->vk_dev, win->vk_tex[i].view, NULL);
            if (win->vk_tex[i].image != VK_NULL_HANDLE) vkDestroyImage(win->vk_dev, win->vk_tex[i].image, NULL);
            if (win->vk_tex[i].memory != VK_NULL_HANDLE) vkFreeMemory(win->vk_dev, win->vk_tex[i].memory, NULL);
        }
        free(win->vk_tex);
        win->vk_tex = NULL;
    }
    free(win->vk_tex_free);
    win->vk_tex_free = NULL;
    if (win->vk_meshes != NULL) {
        for (size_t i = 0u; i < win->vk_mesh_len; i++) {
            if (win->vk_meshes[i].ibuf != VK_NULL_HANDLE) vkDestroyBuffer(win->vk_dev, win->vk_meshes[i].ibuf, NULL);
            if (win->vk_meshes[i].imem != VK_NULL_HANDLE) vkFreeMemory(win->vk_dev, win->vk_meshes[i].imem, NULL);
            if (win->vk_meshes[i].vbuf != VK_NULL_HANDLE) vkDestroyBuffer(win->vk_dev, win->vk_meshes[i].vbuf, NULL);
            if (win->vk_meshes[i].vmem != VK_NULL_HANDLE) vkFreeMemory(win->vk_dev, win->vk_meshes[i].vmem, NULL);
        }
        free(win->vk_meshes);
        win->vk_meshes = NULL;
    }
    free(win->vk_mesh_free);
    win->vk_mesh_free = NULL;
    if (win->vk_white.view != VK_NULL_HANDLE) vkDestroyImageView(win->vk_dev, win->vk_white.view, NULL);
    if (win->vk_white.image != VK_NULL_HANDLE) vkDestroyImage(win->vk_dev, win->vk_white.image, NULL);
    if (win->vk_white.memory != VK_NULL_HANDLE) vkFreeMemory(win->vk_dev, win->vk_white.memory, NULL);
    if (win->vk_fb != VK_NULL_HANDLE) vkDestroyFramebuffer(win->vk_dev, win->vk_fb, NULL);
    if (win->vk_depth_view != VK_NULL_HANDLE) vkDestroyImageView(win->vk_dev, win->vk_depth_view, NULL);
    if (win->vk_depth_img != VK_NULL_HANDLE) vkDestroyImage(win->vk_dev, win->vk_depth_img, NULL);
    if (win->vk_depth_mem != VK_NULL_HANDLE) vkFreeMemory(win->vk_dev, win->vk_depth_mem, NULL);
    if (win->vk_color_view != VK_NULL_HANDLE) vkDestroyImageView(win->vk_dev, win->vk_color_view, NULL);
    if (win->vk_color_img != VK_NULL_HANDLE) vkDestroyImage(win->vk_dev, win->vk_color_img, NULL);
    if (win->vk_color_mem != VK_NULL_HANDLE) vkFreeMemory(win->vk_dev, win->vk_color_mem, NULL);
    if (win->vk_shadow_fb != VK_NULL_HANDLE) { vkDestroyFramebuffer(win->vk_dev, win->vk_shadow_fb, NULL); win->vk_shadow_fb = VK_NULL_HANDLE; }
    if (win->vk_shadow_view != VK_NULL_HANDLE) { vkDestroyImageView(win->vk_dev, win->vk_shadow_view, NULL); win->vk_shadow_view = VK_NULL_HANDLE; }
    if (win->vk_shadow_img != VK_NULL_HANDLE) { vkDestroyImage(win->vk_dev, win->vk_shadow_img, NULL); win->vk_shadow_img = VK_NULL_HANDLE; }
    if (win->vk_shadow_mem != VK_NULL_HANDLE) { vkFreeMemory(win->vk_dev, win->vk_shadow_mem, NULL); win->vk_shadow_mem = VK_NULL_HANDLE; }
    if (win->vk_dummy_shadow_view != VK_NULL_HANDLE) { vkDestroyImageView(win->vk_dev, win->vk_dummy_shadow_view, NULL); win->vk_dummy_shadow_view = VK_NULL_HANDLE; }
    if (win->vk_dummy_shadow_img != VK_NULL_HANDLE) { vkDestroyImage(win->vk_dev, win->vk_dummy_shadow_img, NULL); win->vk_dummy_shadow_img = VK_NULL_HANDLE; }
    if (win->vk_dummy_shadow_mem != VK_NULL_HANDLE) { vkFreeMemory(win->vk_dev, win->vk_dummy_shadow_mem, NULL); win->vk_dummy_shadow_mem = VK_NULL_HANDLE; }
    if (win->vk_stg_ptr != NULL) { vkUnmapMemory(win->vk_dev, win->vk_stg_mem); win->vk_stg_ptr = NULL; }
    if (win->vk_stg_buf != VK_NULL_HANDLE) { vkDestroyBuffer(win->vk_dev, win->vk_stg_buf, NULL); win->vk_stg_buf = VK_NULL_HANDLE; }
    if (win->vk_stg_mem != VK_NULL_HANDLE) { vkFreeMemory(win->vk_dev, win->vk_stg_mem, NULL); win->vk_stg_mem = VK_NULL_HANDLE; }
    win->vk_stg_cap = 0u;
    if (win->vk_dyn_inst_ptr != NULL) { vkUnmapMemory(win->vk_dev, win->vk_dyn_inst_mem); win->vk_dyn_inst_ptr = NULL; }
    if (win->vk_dyn_inst_buf != VK_NULL_HANDLE) { vkDestroyBuffer(win->vk_dev, win->vk_dyn_inst_buf, NULL); win->vk_dyn_inst_buf = VK_NULL_HANDLE; }
    if (win->vk_dyn_inst_mem != VK_NULL_HANDLE) { vkFreeMemory(win->vk_dev, win->vk_dyn_inst_mem, NULL); win->vk_dyn_inst_mem = VK_NULL_HANDLE; }
    win->vk_dyn_inst_cap = 0u;
    win->bound_inst_buf = VK_NULL_HANDLE;
    win->bound_inst_size = 0u;
    if (win->vk_dyn_ib_ptr != NULL) { vkUnmapMemory(win->vk_dev, win->vk_dyn_ib_mem); win->vk_dyn_ib_ptr = NULL; }
    if (win->vk_dyn_ib != VK_NULL_HANDLE) { vkDestroyBuffer(win->vk_dev, win->vk_dyn_ib, NULL); win->vk_dyn_ib = VK_NULL_HANDLE; }
    if (win->vk_dyn_ib_mem != VK_NULL_HANDLE) { vkFreeMemory(win->vk_dev, win->vk_dyn_ib_mem, NULL); win->vk_dyn_ib_mem = VK_NULL_HANDLE; }
    win->vk_dyn_ib_cap = 0u;
    if (win->vk_dyn_vb_ptr != NULL) { vkUnmapMemory(win->vk_dev, win->vk_dyn_vb_mem); win->vk_dyn_vb_ptr = NULL; }
    if (win->vk_dyn_vb != VK_NULL_HANDLE) { vkDestroyBuffer(win->vk_dev, win->vk_dyn_vb, NULL); win->vk_dyn_vb = VK_NULL_HANDLE; }
    if (win->vk_dyn_vb_mem != VK_NULL_HANDLE) { vkFreeMemory(win->vk_dev, win->vk_dyn_vb_mem, NULL); win->vk_dyn_vb_mem = VK_NULL_HANDLE; }
    win->vk_dyn_vb_cap = 0u;
    if (win->vk_dummy_inst_buf != VK_NULL_HANDLE) { vkDestroyBuffer(win->vk_dev, win->vk_dummy_inst_buf, NULL); win->vk_dummy_inst_buf = VK_NULL_HANDLE; }
    if (win->vk_dummy_inst_mem != VK_NULL_HANDLE) { vkFreeMemory(win->vk_dev, win->vk_dummy_inst_mem, NULL); win->vk_dummy_inst_mem = VK_NULL_HANDLE; }
    if (win->vk_sky_ptr != NULL) { vkUnmapMemory(win->vk_dev, win->vk_sky_mem); win->vk_sky_ptr = NULL; }
    if (win->vk_sky_ubo != VK_NULL_HANDLE) { vkDestroyBuffer(win->vk_dev, win->vk_sky_ubo, NULL); win->vk_sky_ubo = VK_NULL_HANDLE; }
    if (win->vk_sky_mem != VK_NULL_HANDLE) { vkFreeMemory(win->vk_dev, win->vk_sky_mem, NULL); win->vk_sky_mem = VK_NULL_HANDLE; }
    if (win->vk_env_ptr != NULL) { vkUnmapMemory(win->vk_dev, win->vk_env_mem); win->vk_env_ptr = NULL; }
    if (win->vk_env_ubo != VK_NULL_HANDLE) { vkDestroyBuffer(win->vk_dev, win->vk_env_ubo, NULL); win->vk_env_ubo = VK_NULL_HANDLE; }
    if (win->vk_env_mem != VK_NULL_HANDLE) { vkFreeMemory(win->vk_dev, win->vk_env_mem, NULL); win->vk_env_mem = VK_NULL_HANDLE; }
    if (win->vk_ext3d_ptr != NULL) { vkUnmapMemory(win->vk_dev, win->vk_ext3d_mem); win->vk_ext3d_ptr = NULL; }
    if (win->vk_ext3d_ubo != VK_NULL_HANDLE) { vkDestroyBuffer(win->vk_dev, win->vk_ext3d_ubo, NULL); win->vk_ext3d_ubo = VK_NULL_HANDLE; }
    if (win->vk_ext3d_mem != VK_NULL_HANDLE) { vkFreeMemory(win->vk_dev, win->vk_ext3d_mem, NULL); win->vk_ext3d_mem = VK_NULL_HANDLE; }
    if (win->vk_ubo3d_ptr != NULL) vkUnmapMemory(win->vk_dev, win->vk_ubo3d_mem);
    if (win->vk_ubo3d != VK_NULL_HANDLE) vkDestroyBuffer(win->vk_dev, win->vk_ubo3d, NULL);
    if (win->vk_ubo3d_mem != VK_NULL_HANDLE) vkFreeMemory(win->vk_dev, win->vk_ubo3d_mem, NULL);
    for (int i = 0; i < 4; i++) {
        if (win->vk_pipe2d[i] != VK_NULL_HANDLE) vkDestroyPipeline(win->vk_dev, win->vk_pipe2d[i], NULL);
        if (win->vk_pipe3d[i] != VK_NULL_HANDLE) vkDestroyPipeline(win->vk_dev, win->vk_pipe3d[i], NULL);
        if (win->vk_pipe3d_inst[i] != VK_NULL_HANDLE) vkDestroyPipeline(win->vk_dev, win->vk_pipe3d_inst[i], NULL);
        if (win->vk_pipe2d_msaa[i] != VK_NULL_HANDLE) vkDestroyPipeline(win->vk_dev, win->vk_pipe2d_msaa[i], NULL);
        if (win->vk_pipe3d_msaa[i] != VK_NULL_HANDLE) vkDestroyPipeline(win->vk_dev, win->vk_pipe3d_msaa[i], NULL);
        if (win->vk_pipe3d_inst_msaa[i] != VK_NULL_HANDLE) vkDestroyPipeline(win->vk_dev, win->vk_pipe3d_inst_msaa[i], NULL);
        if (win->vk_pipe2d_hdr[i] != VK_NULL_HANDLE) vkDestroyPipeline(win->vk_dev, win->vk_pipe2d_hdr[i], NULL);
        if (win->vk_pipe3d_hdr[i] != VK_NULL_HANDLE) vkDestroyPipeline(win->vk_dev, win->vk_pipe3d_hdr[i], NULL);
        if (win->vk_pipe3d_inst_hdr[i] != VK_NULL_HANDLE) vkDestroyPipeline(win->vk_dev, win->vk_pipe3d_inst_hdr[i], NULL);
        if (win->vk_pipe2d_msaa_hdr[i] != VK_NULL_HANDLE) vkDestroyPipeline(win->vk_dev, win->vk_pipe2d_msaa_hdr[i], NULL);
        if (win->vk_pipe3d_msaa_hdr[i] != VK_NULL_HANDLE) vkDestroyPipeline(win->vk_dev, win->vk_pipe3d_msaa_hdr[i], NULL);
        if (win->vk_pipe3d_inst_msaa_hdr[i] != VK_NULL_HANDLE) vkDestroyPipeline(win->vk_dev, win->vk_pipe3d_inst_msaa_hdr[i], NULL);
    }
    if (win->vk_pipe_sky != VK_NULL_HANDLE) vkDestroyPipeline(win->vk_dev, win->vk_pipe_sky, NULL);
    if (win->vk_pipe_sky_msaa != VK_NULL_HANDLE) vkDestroyPipeline(win->vk_dev, win->vk_pipe_sky_msaa, NULL);
    if (win->vk_pipe_sky_hdr != VK_NULL_HANDLE) vkDestroyPipeline(win->vk_dev, win->vk_pipe_sky_hdr, NULL);
    if (win->vk_pipe_sky_msaa_hdr != VK_NULL_HANDLE) vkDestroyPipeline(win->vk_dev, win->vk_pipe_sky_msaa_hdr, NULL);
    if (win->vk_pipe_shadow != VK_NULL_HANDLE) vkDestroyPipeline(win->vk_dev, win->vk_pipe_shadow, NULL);
    if (win->vk_pipe_shadow_inst != VK_NULL_HANDLE) vkDestroyPipeline(win->vk_dev, win->vk_pipe_shadow_inst, NULL);
    for (int i = 0; i < 30; i++) {
        if (win->vk_samplers[i] != VK_NULL_HANDLE) vkDestroySampler(win->vk_dev, win->vk_samplers[i], NULL);
    }
    if (win->vk_shadow_sampler != VK_NULL_HANDLE) vkDestroySampler(win->vk_dev, win->vk_shadow_sampler, NULL);
    if (win->vk_pipe_layout_3d != VK_NULL_HANDLE) vkDestroyPipelineLayout(win->vk_dev, win->vk_pipe_layout_3d, NULL);
    if (win->vk_pipe_layout != VK_NULL_HANDLE) vkDestroyPipelineLayout(win->vk_dev, win->vk_pipe_layout, NULL);
    if (win->vk_rp_clear != VK_NULL_HANDLE) vkDestroyRenderPass(win->vk_dev, win->vk_rp_clear, NULL);
    if (win->vk_rp_load != VK_NULL_HANDLE) vkDestroyRenderPass(win->vk_dev, win->vk_rp_load, NULL);
    if (win->vk_rp_msaa_clear != VK_NULL_HANDLE) vkDestroyRenderPass(win->vk_dev, win->vk_rp_msaa_clear, NULL);
    if (win->vk_rp_msaa_load != VK_NULL_HANDLE) vkDestroyRenderPass(win->vk_dev, win->vk_rp_msaa_load, NULL);
    if (win->vk_rp_hdr_clear != VK_NULL_HANDLE) vkDestroyRenderPass(win->vk_dev, win->vk_rp_hdr_clear, NULL);
    if (win->vk_rp_hdr_load != VK_NULL_HANDLE) vkDestroyRenderPass(win->vk_dev, win->vk_rp_hdr_load, NULL);
    if (win->vk_rp_hdr_msaa_clear != VK_NULL_HANDLE) vkDestroyRenderPass(win->vk_dev, win->vk_rp_hdr_msaa_clear, NULL);
    if (win->vk_rp_hdr_msaa_load != VK_NULL_HANDLE) vkDestroyRenderPass(win->vk_dev, win->vk_rp_hdr_msaa_load, NULL);
    if (win->vk_rp_shadow_clear != VK_NULL_HANDLE) vkDestroyRenderPass(win->vk_dev, win->vk_rp_shadow_clear, NULL);
    if (win->vk_rp_shadow_load != VK_NULL_HANDLE) vkDestroyRenderPass(win->vk_dev, win->vk_rp_shadow_load, NULL);
    if (win->vk_desc_pool != VK_NULL_HANDLE) vkDestroyDescriptorPool(win->vk_dev, win->vk_desc_pool, NULL);
    if (win->vk_env_dsl != VK_NULL_HANDLE) vkDestroyDescriptorSetLayout(win->vk_dev, win->vk_env_dsl, NULL);
    if (win->vk_dsl != VK_NULL_HANDLE) vkDestroyDescriptorSetLayout(win->vk_dev, win->vk_dsl, NULL);
    if (win->vk_once_fence != VK_NULL_HANDLE) { vkDestroyFence(win->vk_dev, win->vk_once_fence, NULL); win->vk_once_fence = VK_NULL_HANDLE; }
    win->vk_once_cb = VK_NULL_HANDLE;
    if (win->vk_cmd_pool != VK_NULL_HANDLE) vkDestroyCommandPool(win->vk_dev, win->vk_cmd_pool, NULL);
    vkDestroyDevice(win->vk_dev, NULL);
    win->vk_dev = VK_NULL_HANDLE;
    win->vk_ready = 0;
}

static int vk_has_dev_ext(VkPhysicalDevice phys, const char *want) {
    uint32_t count = 0u;
    if (vkEnumerateDeviceExtensionProperties(phys, NULL, &count, NULL) != VK_SUCCESS || count == 0u) return 0;
    VkExtensionProperties *exts = calloc(count, sizeof(VkExtensionProperties));
    if (exts == NULL) return 0;
    int found = 0;
    if (vkEnumerateDeviceExtensionProperties(phys, NULL, &count, exts) == VK_SUCCESS) {
        for (uint32_t i = 0u; i < count; i++) {
            if (strcmp(exts[i].extensionName, want) == 0) { found = 1; break; }
        }
    }
    free(exts);
    return found;
}

static int vk_init_renderer(FletchLinuxWindow *win, VkPhysicalDevice phys, uint32_t qfam) {
    win->vk_phys = phys;
    win->vk_qfam = qfam;
    float prio = 1.0f;
    VkDeviceQueueCreateInfo qci = {
        .sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO,
        .queueFamilyIndex = qfam,
        .queueCount = 1u,
        .pQueuePriorities = &prio,
    };
    const char *dev_exts[1] = { VK_KHR_SWAPCHAIN_EXTENSION_NAME };
    int want_sc = (win->vk_surface != VK_NULL_HANDLE && vk_has_dev_ext(phys, VK_KHR_SWAPCHAIN_EXTENSION_NAME)) ? 1 : 0;
    VkPhysicalDeviceFeatures phys_feats;
    vkGetPhysicalDeviceFeatures(phys, &phys_feats);
    VkPhysicalDeviceFeatures en_feats;
    memset(&en_feats, 0, sizeof(en_feats));
    en_feats.textureCompressionBC = phys_feats.textureCompressionBC;
    en_feats.textureCompressionASTC_LDR = phys_feats.textureCompressionASTC_LDR;
    en_feats.samplerAnisotropy = phys_feats.samplerAnisotropy;
    VkDeviceCreateInfo dci = {
        .sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO,
        .queueCreateInfoCount = 1u,
        .pQueueCreateInfos = &qci,
        .enabledExtensionCount = want_sc ? 1u : 0u,
        .ppEnabledExtensionNames = want_sc ? dev_exts : NULL,
        .pEnabledFeatures = &en_feats,
    };
    if (vkCreateDevice(phys, &dci, NULL, &win->vk_dev) != VK_SUCCESS) return 0;
    win->vk_bc_ok = phys_feats.textureCompressionBC ? 1 : 0;
    win->vk_astc_ok = phys_feats.textureCompressionASTC_LDR ? 1 : 0;
    win->vk_aniso_ok = phys_feats.samplerAnisotropy ? 1 : 0;
    VkPhysicalDeviceProperties aniso_props;
    vkGetPhysicalDeviceProperties(phys, &aniso_props);
    win->vk_max_aniso = (win->vk_aniso_ok && aniso_props.limits.maxSamplerAnisotropy >= 1.0f)
        ? aniso_props.limits.maxSamplerAnisotropy : 1.0f;
    vkGetDeviceQueue(win->vk_dev, qfam, 0u, &win->vk_queue);

    win->vk_depth_fmt = VK_FORMAT_D32_SFLOAT;
    VkFormatProperties fp;
    vkGetPhysicalDeviceFormatProperties(phys, win->vk_depth_fmt, &fp);
    if ((fp.optimalTilingFeatures & VK_FORMAT_FEATURE_DEPTH_STENCIL_ATTACHMENT_BIT) == 0u) {
        win->vk_depth_fmt = VK_FORMAT_D24_UNORM_S8_UINT;
        vkGetPhysicalDeviceFormatProperties(phys, win->vk_depth_fmt, &fp);
    }
    win->vk_depth_sampled_ok = ((fp.optimalTilingFeatures & VK_FORMAT_FEATURE_SAMPLED_IMAGE_BIT) != 0u) ? 1 : 0;
    VkFormatProperties hdr_fp;
    vkGetPhysicalDeviceFormatProperties(phys, VK_FORMAT_R16G16B16A16_SFLOAT, &hdr_fp);
    VkFormatFeatureFlags hdr_need = VK_FORMAT_FEATURE_COLOR_ATTACHMENT_BIT | VK_FORMAT_FEATURE_SAMPLED_IMAGE_BIT |
        VK_FORMAT_FEATURE_TRANSFER_SRC_BIT | VK_FORMAT_FEATURE_TRANSFER_DST_BIT;
    win->vk_hdr_ok = ((hdr_fp.optimalTilingFeatures & hdr_need) == hdr_need) ? 1 : 0;

    VkCommandPoolCreateInfo cpci = {
        .sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO,
        .queueFamilyIndex = qfam,
        .flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT,
    };
    if (vkCreateCommandPool(win->vk_dev, &cpci, NULL, &win->vk_cmd_pool) != VK_SUCCESS) goto fail;
    VkCommandBufferAllocateInfo oai = {
        .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO,
        .commandPool = win->vk_cmd_pool,
        .level = VK_COMMAND_BUFFER_LEVEL_PRIMARY,
        .commandBufferCount = 1u,
    };
    if (vkAllocateCommandBuffers(win->vk_dev, &oai, &win->vk_once_cb) != VK_SUCCESS) goto fail;
    VkFenceCreateInfo fci = {
        .sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO,
    };
    if (vkCreateFence(win->vk_dev, &fci, NULL, &win->vk_once_fence) != VK_SUCCESS) goto fail;

    VkDescriptorSetLayoutBinding bindings[2] = {
        { .binding = 0u, .descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, .descriptorCount = 1u, .stageFlags = VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT },
        { .binding = 1u, .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, .descriptorCount = 1u, .stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT },
    };
    VkDescriptorSetLayoutCreateInfo dslci = {
        .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO,
        .bindingCount = 2u,
        .pBindings = bindings,
    };
    if (vkCreateDescriptorSetLayout(win->vk_dev, &dslci, NULL, &win->vk_dsl) != VK_SUCCESS) goto fail;

    VkDescriptorSetLayoutBinding env_bindings[14] = {
        { .binding = 0u, .descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, .descriptorCount = 1u, .stageFlags = VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT },
        { .binding = 1u, .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, .descriptorCount = 1u, .stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT },
        { .binding = 2u, .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, .descriptorCount = 1u, .stageFlags = VK_SHADER_STAGE_VERTEX_BIT },
        { .binding = 3u, .descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, .descriptorCount = 1u, .stageFlags = VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT },
        { .binding = 4u, .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, .descriptorCount = 1u, .stageFlags = VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT },
        { .binding = 5u, .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, .descriptorCount = 1u, .stageFlags = VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT },
        { .binding = 6u, .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, .descriptorCount = 1u, .stageFlags = VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT },
        { .binding = 7u, .descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, .descriptorCount = 1u, .stageFlags = VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT },
        { .binding = 8u, .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, .descriptorCount = 1u, .stageFlags = VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT },
        { .binding = 9u, .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, .descriptorCount = 1u, .stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT },
        { .binding = 10u, .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, .descriptorCount = 1u, .stageFlags = VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT },
        { .binding = 11u, .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, .descriptorCount = 1u, .stageFlags = VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT },
        { .binding = 12u, .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, .descriptorCount = 1u, .stageFlags = VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT },
        { .binding = 13u, .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, .descriptorCount = 1u, .stageFlags = VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT },
    };
    VkDescriptorSetLayoutCreateInfo env_dslci = {
        .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO,
        .bindingCount = 14u,
        .pBindings = env_bindings,
    };
    if (vkCreateDescriptorSetLayout(win->vk_dev, &env_dslci, NULL, &win->vk_env_dsl) != VK_SUCCESS) goto fail;

    VkDescriptorPoolSize pools[3] = {
        { .type = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, .descriptorCount = 640u },
        { .type = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, .descriptorCount = 704u },
        { .type = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, .descriptorCount = 16u },
    };
    VkDescriptorPoolCreateInfo dpci = {
        .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO,
        .flags = VK_DESCRIPTOR_POOL_CREATE_FREE_DESCRIPTOR_SET_BIT,
        .maxSets = 600u,
        .poolSizeCount = 3u,
        .pPoolSizes = pools,
    };
    if (vkCreateDescriptorPool(win->vk_dev, &dpci, NULL, &win->vk_desc_pool) != VK_SUCCESS) goto fail;

    VkPushConstantRange pcr = { .stageFlags = VK_SHADER_STAGE_VERTEX_BIT, .offset = 0u, .size = 8u };
    VkPipelineLayoutCreateInfo plci = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,
        .setLayoutCount = 1u,
        .pSetLayouts = &win->vk_dsl,
        .pushConstantRangeCount = 1u,
        .pPushConstantRanges = &pcr,
    };
    if (vkCreatePipelineLayout(win->vk_dev, &plci, NULL, &win->vk_pipe_layout) != VK_SUCCESS) goto fail;

    VkDescriptorSetLayout dsls3d[2] = { win->vk_dsl, win->vk_env_dsl };
    VkPipelineLayoutCreateInfo plci3d = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,
        .setLayoutCount = 2u,
        .pSetLayouts = dsls3d,
        .pushConstantRangeCount = 1u,
        .pPushConstantRanges = &pcr,
    };
    if (vkCreatePipelineLayout(win->vk_dev, &plci3d, NULL, &win->vk_pipe_layout_3d) != VK_SUCCESS) goto fail;

    VkPhysicalDeviceProperties dev_props;
    vkGetPhysicalDeviceProperties(phys, &dev_props);
    VkSampleCountFlags sc_mask = dev_props.limits.framebufferColorSampleCounts & dev_props.limits.framebufferDepthSampleCounts;
    if ((sc_mask & VK_SAMPLE_COUNT_4_BIT) != 0u) win->vk_msaa_max = VK_SAMPLE_COUNT_4_BIT;
    else if ((sc_mask & VK_SAMPLE_COUNT_2_BIT) != 0u) win->vk_msaa_max = VK_SAMPLE_COUNT_2_BIT;
    else win->vk_msaa_max = VK_SAMPLE_COUNT_1_BIT;

    win->vk_rp_clear = vk_create_rp(win, 0);
    win->vk_rp_load = vk_create_rp(win, 1);
    win->vk_rp_shadow_clear = vk_create_shadow_rp(win, 0);
    win->vk_rp_shadow_load = vk_create_shadow_rp(win, 1);
    if (win->vk_rp_clear == VK_NULL_HANDLE || win->vk_rp_load == VK_NULL_HANDLE ||
        win->vk_rp_shadow_clear == VK_NULL_HANDLE || win->vk_rp_shadow_load == VK_NULL_HANDLE) goto fail;
    if (win->vk_msaa_max > VK_SAMPLE_COUNT_1_BIT) {
        win->vk_rp_msaa_clear = vk_create_rp_ex(win, 0, win->vk_msaa_max);
        win->vk_rp_msaa_load = vk_create_rp_ex(win, 1, win->vk_msaa_max);
        if (win->vk_rp_msaa_clear == VK_NULL_HANDLE || win->vk_rp_msaa_load == VK_NULL_HANDLE) {
            if (win->vk_rp_msaa_clear != VK_NULL_HANDLE) { vkDestroyRenderPass(win->vk_dev, win->vk_rp_msaa_clear, NULL); win->vk_rp_msaa_clear = VK_NULL_HANDLE; }
            if (win->vk_rp_msaa_load != VK_NULL_HANDLE) { vkDestroyRenderPass(win->vk_dev, win->vk_rp_msaa_load, NULL); win->vk_rp_msaa_load = VK_NULL_HANDLE; }
            win->vk_msaa_max = VK_SAMPLE_COUNT_1_BIT;
        }
    }
    if (win->vk_hdr_ok) {
        win->vk_rp_hdr_clear = vk_create_rp_fmt(win, VK_FORMAT_R16G16B16A16_SFLOAT, 0, VK_SAMPLE_COUNT_1_BIT);
        win->vk_rp_hdr_load = vk_create_rp_fmt(win, VK_FORMAT_R16G16B16A16_SFLOAT, 1, VK_SAMPLE_COUNT_1_BIT);
        if (win->vk_rp_hdr_clear == VK_NULL_HANDLE || win->vk_rp_hdr_load == VK_NULL_HANDLE) {
            if (win->vk_rp_hdr_clear != VK_NULL_HANDLE) { vkDestroyRenderPass(win->vk_dev, win->vk_rp_hdr_clear, NULL); win->vk_rp_hdr_clear = VK_NULL_HANDLE; }
            if (win->vk_rp_hdr_load != VK_NULL_HANDLE) { vkDestroyRenderPass(win->vk_dev, win->vk_rp_hdr_load, NULL); win->vk_rp_hdr_load = VK_NULL_HANDLE; }
            win->vk_hdr_ok = 0;
        } else if (win->vk_msaa_max > VK_SAMPLE_COUNT_1_BIT) {
            win->vk_rp_hdr_msaa_clear = vk_create_rp_fmt(win, VK_FORMAT_R16G16B16A16_SFLOAT, 0, win->vk_msaa_max);
            win->vk_rp_hdr_msaa_load = vk_create_rp_fmt(win, VK_FORMAT_R16G16B16A16_SFLOAT, 1, win->vk_msaa_max);
            if (win->vk_rp_hdr_msaa_clear == VK_NULL_HANDLE || win->vk_rp_hdr_msaa_load == VK_NULL_HANDLE) {
                if (win->vk_rp_hdr_msaa_clear != VK_NULL_HANDLE) { vkDestroyRenderPass(win->vk_dev, win->vk_rp_hdr_msaa_clear, NULL); win->vk_rp_hdr_msaa_clear = VK_NULL_HANDLE; }
                if (win->vk_rp_hdr_msaa_load != VK_NULL_HANDLE) { vkDestroyRenderPass(win->vk_dev, win->vk_rp_hdr_msaa_load, NULL); win->vk_rp_hdr_msaa_load = VK_NULL_HANDLE; }
            }
        }
    }

    static const float kAnisoLevels[5] = { 1.0f, 2.0f, 4.0f, 8.0f, 16.0f };
    for (uint32_t fi = 0u; fi < 3u; fi++) {
        for (uint32_t wi = 0u; wi < 2u; wi++) {
            for (uint32_t ab = 0u; ab < 5u; ab++) {
                VkFilter flt = (fi >= 1u) ? VK_FILTER_LINEAR : VK_FILTER_NEAREST;
                VkSamplerMipmapMode mmm = (fi == 2u) ? VK_SAMPLER_MIPMAP_MODE_LINEAR : VK_SAMPLER_MIPMAP_MODE_NEAREST;
                VkSamplerAddressMode am = (wi != 0u) ? VK_SAMPLER_ADDRESS_MODE_REPEAT : VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
                float want_aniso = kAnisoLevels[ab];
                VkBool32 use_aniso = (win->vk_aniso_ok && ab > 0u) ? VK_TRUE : VK_FALSE;
                float max_a = use_aniso ? (want_aniso < win->vk_max_aniso ? want_aniso : win->vk_max_aniso) : 1.0f;
                VkSamplerCreateInfo sci = {
                    .sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO,
                    .magFilter = flt,
                    .minFilter = flt,
                    .mipmapMode = mmm,
                    .addressModeU = am,
                    .addressModeV = am,
                    .addressModeW = am,
                    .anisotropyEnable = use_aniso,
                    .maxAnisotropy = max_a,
                    .maxLod = (fi == 2u) ? VK_LOD_CLAMP_NONE : 0.0f,
                };
                if (vkCreateSampler(win->vk_dev, &sci, NULL, &win->vk_samplers[(fi * 2u + wi) * 5u + ab]) != VK_SUCCESS) goto fail;
            }
        }
    }
    VkSamplerCreateInfo sh_sci = {
        .sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO,
        .magFilter = VK_FILTER_NEAREST,
        .minFilter = VK_FILTER_NEAREST,
        .mipmapMode = VK_SAMPLER_MIPMAP_MODE_NEAREST,
        .addressModeU = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE,
        .addressModeV = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE,
        .addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE,
    };
    if (vkCreateSampler(win->vk_dev, &sh_sci, NULL, &win->vk_shadow_sampler) != VK_SUCCESS) goto fail;

    if (win->vk_shaderc == NULL) {
        win->vk_shaderc = shaderc_compiler_initialize();
    }
    if (win->vk_shaderc == NULL) goto fail;
    VkShaderModule vs2 = vk_compile_glsl(win, win->vk_shaderc, kFletchVkVs2D, shaderc_glsl_vertex_shader);
    VkShaderModule vs3 = vk_compile_glsl(win, win->vk_shaderc, kFletchVkVs3D, shaderc_glsl_vertex_shader);
    VkShaderModule vs3i = vk_compile_glsl(win, win->vk_shaderc, kFletchVkVs3DInst, shaderc_glsl_vertex_shader);
    VkShaderModule vssh = vk_compile_glsl(win, win->vk_shaderc, kFletchVkVsShadow, shaderc_glsl_vertex_shader);
    VkShaderModule vsshi = vk_compile_glsl(win, win->vk_shaderc, kFletchVkVsShadowInst, shaderc_glsl_vertex_shader);
    VkShaderModule vssky = vk_compile_glsl(win, win->vk_shaderc, kFletchVkVsSkybox, shaderc_glsl_vertex_shader);
    VkShaderModule fs = vk_compile_glsl(win, win->vk_shaderc, kFletchVkFs, shaderc_glsl_fragment_shader);
    VkShaderModule fs3 = vk_compile_glsl(win, win->vk_shaderc, kFletchVkFs3D, shaderc_glsl_fragment_shader);
    VkShaderModule fssky = vk_compile_glsl(win, win->vk_shaderc, kFletchVkFsSkybox, shaderc_glsl_fragment_shader);
    win->vk_sh_vs = vk_compile_glsl(win, win->vk_shaderc, kFletchVkVsFsq, shaderc_glsl_vertex_shader);
    if (vs2 == VK_NULL_HANDLE || vs3 == VK_NULL_HANDLE || vs3i == VK_NULL_HANDLE ||
        vssh == VK_NULL_HANDLE || vsshi == VK_NULL_HANDLE || vssky == VK_NULL_HANDLE ||
        fs == VK_NULL_HANDLE || fs3 == VK_NULL_HANDLE || fssky == VK_NULL_HANDLE ||
        win->vk_sh_vs == VK_NULL_HANDLE) {
        if (vs2 != VK_NULL_HANDLE) vkDestroyShaderModule(win->vk_dev, vs2, NULL);
        if (vs3 != VK_NULL_HANDLE) vkDestroyShaderModule(win->vk_dev, vs3, NULL);
        if (vs3i != VK_NULL_HANDLE) vkDestroyShaderModule(win->vk_dev, vs3i, NULL);
        if (vssh != VK_NULL_HANDLE) vkDestroyShaderModule(win->vk_dev, vssh, NULL);
        if (vsshi != VK_NULL_HANDLE) vkDestroyShaderModule(win->vk_dev, vsshi, NULL);
        if (vssky != VK_NULL_HANDLE) vkDestroyShaderModule(win->vk_dev, vssky, NULL);
        if (fs != VK_NULL_HANDLE) vkDestroyShaderModule(win->vk_dev, fs, NULL);
        if (fs3 != VK_NULL_HANDLE) vkDestroyShaderModule(win->vk_dev, fs3, NULL);
        if (fssky != VK_NULL_HANDLE) vkDestroyShaderModule(win->vk_dev, fssky, NULL);
        goto fail;
    }
    for (uint32_t i = 0u; i < 4u; i++) {
        win->vk_pipe2d[i] = vk_create_pipeline(win, vs2, fs, 0, i);
        win->vk_pipe3d[i] = vk_create_pipeline(win, vs3, fs3, 1, i);
        win->vk_pipe3d_inst[i] = vk_create_pipeline(win, vs3i, fs3, 1, i);
        if (win->vk_msaa_max > VK_SAMPLE_COUNT_1_BIT) {
            win->vk_pipe2d_msaa[i] = vk_create_pipeline_ex(win, vs2, fs, 0, 0, 1, i, win->vk_msaa_max, win->vk_pipe_layout, win->vk_rp_msaa_load, VK_FALSE, VK_FALSE, VK_COMPARE_OP_ALWAYS, VK_CULL_MODE_NONE);
            win->vk_pipe3d_msaa[i] = vk_create_pipeline_ex(win, vs3, fs3, 1, 0, 1, i, win->vk_msaa_max, win->vk_pipe_layout_3d, win->vk_rp_msaa_load, VK_TRUE, VK_TRUE, VK_COMPARE_OP_LESS, VK_CULL_MODE_NONE);
            win->vk_pipe3d_inst_msaa[i] = vk_create_pipeline_ex(win, vs3i, fs3, 1, 0, 1, i, win->vk_msaa_max, win->vk_pipe_layout_3d, win->vk_rp_msaa_load, VK_TRUE, VK_TRUE, VK_COMPARE_OP_LESS, VK_CULL_MODE_NONE);
        }
    }
    win->vk_pipe_sky = vk_create_pipeline_ex(win, vssky, fssky, 0, 1, 1, 0u, VK_SAMPLE_COUNT_1_BIT, win->vk_pipe_layout_3d, win->vk_rp_load, VK_TRUE, VK_FALSE, VK_COMPARE_OP_LESS_OR_EQUAL, VK_CULL_MODE_NONE);
    if (win->vk_msaa_max > VK_SAMPLE_COUNT_1_BIT) {
        win->vk_pipe_sky_msaa = vk_create_pipeline_ex(win, vssky, fssky, 0, 1, 1, 0u, win->vk_msaa_max, win->vk_pipe_layout_3d, win->vk_rp_msaa_load, VK_TRUE, VK_FALSE, VK_COMPARE_OP_LESS_OR_EQUAL, VK_CULL_MODE_NONE);
    }
    if (win->vk_hdr_ok && win->vk_rp_hdr_load != VK_NULL_HANDLE) {
        for (uint32_t i = 0u; i < 4u; i++) {
            win->vk_pipe2d_hdr[i] = vk_create_pipeline_ex(win, vs2, fs, 0, 0, 1, i, VK_SAMPLE_COUNT_1_BIT, win->vk_pipe_layout, win->vk_rp_hdr_load, VK_FALSE, VK_FALSE, VK_COMPARE_OP_ALWAYS, VK_CULL_MODE_NONE);
            win->vk_pipe3d_hdr[i] = vk_create_pipeline_ex(win, vs3, fs3, 1, 0, 1, i, VK_SAMPLE_COUNT_1_BIT, win->vk_pipe_layout_3d, win->vk_rp_hdr_load, VK_TRUE, VK_TRUE, VK_COMPARE_OP_LESS, VK_CULL_MODE_NONE);
            win->vk_pipe3d_inst_hdr[i] = vk_create_pipeline_ex(win, vs3i, fs3, 1, 0, 1, i, VK_SAMPLE_COUNT_1_BIT, win->vk_pipe_layout_3d, win->vk_rp_hdr_load, VK_TRUE, VK_TRUE, VK_COMPARE_OP_LESS, VK_CULL_MODE_NONE);
            if (win->vk_rp_hdr_msaa_load != VK_NULL_HANDLE) {
                win->vk_pipe2d_msaa_hdr[i] = vk_create_pipeline_ex(win, vs2, fs, 0, 0, 1, i, win->vk_msaa_max, win->vk_pipe_layout, win->vk_rp_hdr_msaa_load, VK_FALSE, VK_FALSE, VK_COMPARE_OP_ALWAYS, VK_CULL_MODE_NONE);
                win->vk_pipe3d_msaa_hdr[i] = vk_create_pipeline_ex(win, vs3, fs3, 1, 0, 1, i, win->vk_msaa_max, win->vk_pipe_layout_3d, win->vk_rp_hdr_msaa_load, VK_TRUE, VK_TRUE, VK_COMPARE_OP_LESS, VK_CULL_MODE_NONE);
                win->vk_pipe3d_inst_msaa_hdr[i] = vk_create_pipeline_ex(win, vs3i, fs3, 1, 0, 1, i, win->vk_msaa_max, win->vk_pipe_layout_3d, win->vk_rp_hdr_msaa_load, VK_TRUE, VK_TRUE, VK_COMPARE_OP_LESS, VK_CULL_MODE_NONE);
            }
        }
        win->vk_pipe_sky_hdr = vk_create_pipeline_ex(win, vssky, fssky, 0, 1, 1, 0u, VK_SAMPLE_COUNT_1_BIT, win->vk_pipe_layout_3d, win->vk_rp_hdr_load, VK_TRUE, VK_FALSE, VK_COMPARE_OP_LESS_OR_EQUAL, VK_CULL_MODE_NONE);
        if (win->vk_rp_hdr_msaa_load != VK_NULL_HANDLE) {
            win->vk_pipe_sky_msaa_hdr = vk_create_pipeline_ex(win, vssky, fssky, 0, 1, 1, 0u, win->vk_msaa_max, win->vk_pipe_layout_3d, win->vk_rp_hdr_msaa_load, VK_TRUE, VK_FALSE, VK_COMPARE_OP_LESS_OR_EQUAL, VK_CULL_MODE_NONE);
        }
        int hdr_pipes_ok = (win->vk_pipe_sky_hdr != VK_NULL_HANDLE);
        for (uint32_t i = 0u; i < 4u; i++) {
            if (win->vk_pipe2d_hdr[i] == VK_NULL_HANDLE || win->vk_pipe3d_hdr[i] == VK_NULL_HANDLE || win->vk_pipe3d_inst_hdr[i] == VK_NULL_HANDLE) {
                hdr_pipes_ok = 0;
            }
        }
        if (!hdr_pipes_ok) {
            for (uint32_t i = 0u; i < 4u; i++) {
                if (win->vk_pipe2d_hdr[i] != VK_NULL_HANDLE) { vkDestroyPipeline(win->vk_dev, win->vk_pipe2d_hdr[i], NULL); win->vk_pipe2d_hdr[i] = VK_NULL_HANDLE; }
                if (win->vk_pipe3d_hdr[i] != VK_NULL_HANDLE) { vkDestroyPipeline(win->vk_dev, win->vk_pipe3d_hdr[i], NULL); win->vk_pipe3d_hdr[i] = VK_NULL_HANDLE; }
                if (win->vk_pipe3d_inst_hdr[i] != VK_NULL_HANDLE) { vkDestroyPipeline(win->vk_dev, win->vk_pipe3d_inst_hdr[i], NULL); win->vk_pipe3d_inst_hdr[i] = VK_NULL_HANDLE; }
            }
            if (win->vk_pipe_sky_hdr != VK_NULL_HANDLE) { vkDestroyPipeline(win->vk_dev, win->vk_pipe_sky_hdr, NULL); win->vk_pipe_sky_hdr = VK_NULL_HANDLE; }
            win->vk_hdr_ok = 0;
        }
    }
    if (win->vk_depth_fmt == VK_FORMAT_D32_SFLOAT && win->vk_depth_sampled_ok && win->vk_msaa_max > VK_SAMPLE_COUNT_1_BIT) {
        VkDescriptorSetLayoutBinding dr_b = { .binding = 0u, .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, .descriptorCount = 1u, .stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT };
        VkDescriptorSetLayoutCreateInfo dr_dslci = { .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO, .bindingCount = 1u, .pBindings = &dr_b };
        if (vkCreateDescriptorSetLayout(win->vk_dev, &dr_dslci, NULL, &win->vk_depth_res_dsl) == VK_SUCCESS) {
            VkPipelineLayoutCreateInfo dr_plci = { .sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO, .setLayoutCount = 1u, .pSetLayouts = &win->vk_depth_res_dsl };
            if (vkCreatePipelineLayout(win->vk_dev, &dr_plci, NULL, &win->vk_depth_res_layout) == VK_SUCCESS) {
                VkShaderModule fs_dr = vk_compile_glsl(win, win->vk_shaderc, kFletchVkFsDepthResolve, shaderc_glsl_fragment_shader);
                if (fs_dr != VK_NULL_HANDLE) {
                    win->vk_depth_res_pipe = vk_create_depth_resolve_pipe(win, fs_dr);
                    vkDestroyShaderModule(win->vk_dev, fs_dr, NULL);
                }
            }
        }
    }
    win->vk_pipe_shadow = vk_create_pipeline_ex(win, vssh, VK_NULL_HANDLE, 1, 0, 0, 0u, VK_SAMPLE_COUNT_1_BIT, win->vk_pipe_layout_3d, win->vk_rp_shadow_load, VK_TRUE, VK_TRUE, VK_COMPARE_OP_LESS, VK_CULL_MODE_NONE);
    win->vk_pipe_shadow_inst = vk_create_pipeline_ex(win, vsshi, VK_NULL_HANDLE, 1, 0, 0, 0u, VK_SAMPLE_COUNT_1_BIT, win->vk_pipe_layout_3d, win->vk_rp_shadow_load, VK_TRUE, VK_TRUE, VK_COMPARE_OP_LESS, VK_CULL_MODE_NONE);
    vkDestroyShaderModule(win->vk_dev, vs2, NULL);
    win->vk_vs3 = vs3;
    win->vk_vs3i = vs3i;
    win->vk_fs3 = fs3;
    vkDestroyShaderModule(win->vk_dev, vssh, NULL);
    vkDestroyShaderModule(win->vk_dev, vsshi, NULL);
    vkDestroyShaderModule(win->vk_dev, vssky, NULL);
    vkDestroyShaderModule(win->vk_dev, fs, NULL);
    vkDestroyShaderModule(win->vk_dev, fssky, NULL);
    for (uint32_t i = 0u; i < 4u; i++) {
        if (win->vk_pipe2d[i] == VK_NULL_HANDLE || win->vk_pipe3d[i] == VK_NULL_HANDLE || win->vk_pipe3d_inst[i] == VK_NULL_HANDLE) goto fail;
    }
    if (win->vk_pipe_sky == VK_NULL_HANDLE || win->vk_pipe_shadow == VK_NULL_HANDLE || win->vk_pipe_shadow_inst == VK_NULL_HANDLE) goto fail;
    if (win->vk_msaa_max > VK_SAMPLE_COUNT_1_BIT) {
        int msaa_ok = (win->vk_pipe_sky_msaa != VK_NULL_HANDLE);
        for (uint32_t i = 0u; i < 4u; i++) {
            if (win->vk_pipe2d_msaa[i] == VK_NULL_HANDLE || win->vk_pipe3d_msaa[i] == VK_NULL_HANDLE || win->vk_pipe3d_inst_msaa[i] == VK_NULL_HANDLE) {
                msaa_ok = 0;
            }
        }
        if (!msaa_ok) {
            for (uint32_t i = 0u; i < 4u; i++) {
                if (win->vk_pipe2d_msaa[i] != VK_NULL_HANDLE) { vkDestroyPipeline(win->vk_dev, win->vk_pipe2d_msaa[i], NULL); win->vk_pipe2d_msaa[i] = VK_NULL_HANDLE; }
                if (win->vk_pipe3d_msaa[i] != VK_NULL_HANDLE) { vkDestroyPipeline(win->vk_dev, win->vk_pipe3d_msaa[i], NULL); win->vk_pipe3d_msaa[i] = VK_NULL_HANDLE; }
                if (win->vk_pipe3d_inst_msaa[i] != VK_NULL_HANDLE) { vkDestroyPipeline(win->vk_dev, win->vk_pipe3d_inst_msaa[i], NULL); win->vk_pipe3d_inst_msaa[i] = VK_NULL_HANDLE; }
            }
            if (win->vk_pipe_sky_msaa != VK_NULL_HANDLE) { vkDestroyPipeline(win->vk_dev, win->vk_pipe_sky_msaa, NULL); win->vk_pipe_sky_msaa = VK_NULL_HANDLE; }
            if (win->vk_rp_msaa_clear != VK_NULL_HANDLE) { vkDestroyRenderPass(win->vk_dev, win->vk_rp_msaa_clear, NULL); win->vk_rp_msaa_clear = VK_NULL_HANDLE; }
            if (win->vk_rp_msaa_load != VK_NULL_HANDLE) { vkDestroyRenderPass(win->vk_dev, win->vk_rp_msaa_load, NULL); win->vk_rp_msaa_load = VK_NULL_HANDLE; }
            win->vk_msaa_max = VK_SAMPLE_COUNT_1_BIT;
        }
    }

    if (!vk_create_buffer(win, 512u, VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT,
            VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
            &win->vk_ubo3d, &win->vk_ubo3d_mem)) goto fail;
    if (vkMapMemory(win->vk_dev, win->vk_ubo3d_mem, 0u, 512u, 0u, &win->vk_ubo3d_ptr) != VK_SUCCESS || win->vk_ubo3d_ptr == NULL) goto fail;
    if (!vk_create_buffer(win, sizeof(FletchLinuxEnvShadowUniforms), VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT,
            VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
            &win->vk_env_ubo, &win->vk_env_mem)) goto fail;
    if (vkMapMemory(win->vk_dev, win->vk_env_mem, 0u, sizeof(FletchLinuxEnvShadowUniforms), 0u, &win->vk_env_ptr) != VK_SUCCESS || win->vk_env_ptr == NULL) goto fail;
    memset(&win->vk_env3d, 0, sizeof(win->vk_env3d));
    memset(win->vk_env_ptr, 0, sizeof(win->vk_env3d));
    if (!vk_create_buffer(win, 1024u, VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT,
            VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
            &win->vk_sky_ubo, &win->vk_sky_mem)) goto fail;
    if (vkMapMemory(win->vk_dev, win->vk_sky_mem, 0u, 1024u, 0u, &win->vk_sky_ptr) != VK_SUCCESS || win->vk_sky_ptr == NULL) goto fail;
    memset(win->vk_sky_ptr, 0, 1024u);
    if (!vk_create_buffer(win, sizeof(FletchLinuxExt3DUniforms), VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT,
            VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
            &win->vk_ext3d_ubo, &win->vk_ext3d_mem)) goto fail;
    if (vkMapMemory(win->vk_dev, win->vk_ext3d_mem, 0u, sizeof(FletchLinuxExt3DUniforms), 0u, &win->vk_ext3d_ptr) != VK_SUCCESS || win->vk_ext3d_ptr == NULL) goto fail;
    memset(&win->vk_ext3d, 0, sizeof(win->vk_ext3d));
    win->vk_ext3d.pbr_ext[2] = 0.2f;
    win->vk_ext3d.extra_meta[1] = 1.0f;
    win->vk_ext3d.fog_height[2] = 1.0f;
    memcpy(win->vk_ext3d_ptr, &win->vk_ext3d, sizeof(win->vk_ext3d));
    if (!vk_create_buffer(win, sizeof(FletchLinuxInstance3D), VK_BUFFER_USAGE_STORAGE_BUFFER_BIT,
            VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
            &win->vk_dummy_inst_buf, &win->vk_dummy_inst_mem)) goto fail;
    if (!vk_create_image(win, 1u, 1u, VK_FORMAT_D32_SFLOAT,
            VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT,
            VK_IMAGE_ASPECT_DEPTH_BIT, &win->vk_dummy_shadow_img, &win->vk_dummy_shadow_mem, &win->vk_dummy_shadow_view)) goto fail;
    {
        VkFramebuffer dfb = VK_NULL_HANDLE;
        VkFramebufferCreateInfo dfbci = {
            .sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO,
            .renderPass = win->vk_rp_shadow_clear,
            .attachmentCount = 1u,
            .pAttachments = &win->vk_dummy_shadow_view,
            .width = 1u,
            .height = 1u,
            .layers = 1u,
        };
        if (vkCreateFramebuffer(win->vk_dev, &dfbci, NULL, &dfb) != VK_SUCCESS) goto fail;
        VkCommandBuffer init_cb = vk_begin_once(win);
        if (init_cb == VK_NULL_HANDLE) {
            vkDestroyFramebuffer(win->vk_dev, dfb, NULL);
            goto fail;
        }
        VkClearValue cv;
        cv.depthStencil.depth = 1.0f;
        cv.depthStencil.stencil = 0u;
        VkRenderPassBeginInfo drp = {
            .sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO,
            .renderPass = win->vk_rp_shadow_clear,
            .framebuffer = dfb,
            .renderArea = { .offset = { 0, 0 }, .extent = { 1u, 1u } },
            .clearValueCount = 1u,
            .pClearValues = &cv,
        };
        vkCmdBeginRenderPass(init_cb, &drp, VK_SUBPASS_CONTENTS_INLINE);
        vkCmdEndRenderPass(init_cb);
        vk_transition_image_ex(init_cb, win->vk_dummy_shadow_img, VK_IMAGE_ASPECT_DEPTH_BIT, 0u, 1u,
            VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
        if (vk_end_once(win, init_cb) <= 0) {
            vkDestroyFramebuffer(win->vk_dev, dfb, NULL);
            goto fail;
        }
        vkDestroyFramebuffer(win->vk_dev, dfb, NULL);
    }
    VkDescriptorSetAllocateInfo env_dsai = {
        .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO,
        .descriptorPool = win->vk_desc_pool,
        .descriptorSetCount = 1u,
        .pSetLayouts = &win->vk_env_dsl,
    };
    if (vkAllocateDescriptorSets(win->vk_dev, &env_dsai, &win->vk_env_desc) != VK_SUCCESS) goto fail;
    {
        VkDescriptorBufferInfo ebi = { .buffer = win->vk_env_ubo, .offset = 0u, .range = sizeof(FletchLinuxEnvShadowUniforms) };
        VkDescriptorImageInfo sii = { .sampler = win->vk_shadow_sampler, .imageView = win->vk_dummy_shadow_view, .imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL };
        VkDescriptorBufferInfo ibi = { .buffer = win->vk_dummy_inst_buf, .offset = 0u, .range = sizeof(FletchLinuxInstance3D) };
        VkDescriptorBufferInfo sbi = { .buffer = win->vk_sky_ubo, .offset = 0u, .range = 1024u };
        VkDescriptorBufferInfo xbi = { .buffer = win->vk_ext3d_ubo, .offset = 0u, .range = sizeof(FletchLinuxExt3DUniforms) };
        VkWriteDescriptorSet ew[5] = {
            { .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = win->vk_env_desc, .dstBinding = 0u, .descriptorCount = 1u, .descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, .pBufferInfo = &ebi },
            { .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = win->vk_env_desc, .dstBinding = 1u, .descriptorCount = 1u, .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, .pImageInfo = &sii },
            { .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = win->vk_env_desc, .dstBinding = 2u, .descriptorCount = 1u, .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, .pBufferInfo = &ibi },
            { .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = win->vk_env_desc, .dstBinding = 3u, .descriptorCount = 1u, .descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, .pBufferInfo = &sbi },
            { .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = win->vk_env_desc, .dstBinding = 7u, .descriptorCount = 1u, .descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, .pBufferInfo = &xbi },
        };
        vkUpdateDescriptorSets(win->vk_dev, 5u, ew, 0u, NULL);
        win->bound_inst_buf = win->vk_dummy_inst_buf;
        win->bound_inst_size = sizeof(FletchLinuxInstance3D);
    }

    // Custom WGSL fragment shader pipeline layout + Frame/Params UBOs + source (binding 2) + depth (binding 3) + shadow (binding 4).
    VkDescriptorSetLayoutBinding sh_bindings[5] = {
        { .binding = 0u, .descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, .descriptorCount = 1u, .stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT },
        { .binding = 1u, .descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, .descriptorCount = 1u, .stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT },
        { .binding = 2u, .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, .descriptorCount = 1u, .stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT },
        { .binding = 3u, .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, .descriptorCount = 1u, .stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT },
        { .binding = 4u, .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, .descriptorCount = 1u, .stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT },
    };
    VkDescriptorSetLayoutCreateInfo sh_dslci = {
        .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO,
        .bindingCount = 5u,
        .pBindings = sh_bindings,
    };
    if (vkCreateDescriptorSetLayout(win->vk_dev, &sh_dslci, NULL, &win->vk_sh_dsl) != VK_SUCCESS) goto fail;
    VkPipelineLayoutCreateInfo sh_plci = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,
        .setLayoutCount = 1u,
        .pSetLayouts = &win->vk_sh_dsl,
    };
    if (vkCreatePipelineLayout(win->vk_dev, &sh_plci, NULL, &win->vk_sh_layout) != VK_SUCCESS) goto fail;
    if (!vk_create_buffer(win, 32u, VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT,
            VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
            &win->vk_sh_frame_ubo, &win->vk_sh_frame_mem)) goto fail;
    if (vkMapMemory(win->vk_dev, win->vk_sh_frame_mem, 0u, 32u, 0u, &win->vk_sh_frame_ptr) != VK_SUCCESS || win->vk_sh_frame_ptr == NULL) goto fail;
    if (!vk_create_buffer(win, 4096u, VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT,
            VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
            &win->vk_sh_params_ubo, &win->vk_sh_params_mem)) goto fail;
    if (vkMapMemory(win->vk_dev, win->vk_sh_params_mem, 0u, 4096u, 0u, &win->vk_sh_params_ptr) != VK_SUCCESS || win->vk_sh_params_ptr == NULL) goto fail;
    memset(win->vk_sh_params_ptr, 0, 4096u);
    VkDescriptorSetAllocateInfo sh_dsai = {
        .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO,
        .descriptorPool = win->vk_desc_pool,
        .descriptorSetCount = 1u,
        .pSetLayouts = &win->vk_sh_dsl,
    };
    if (vkAllocateDescriptorSets(win->vk_dev, &sh_dsai, &win->vk_sh_desc) != VK_SUCCESS) goto fail;
    VkDescriptorBufferInfo sh_fbi = { .buffer = win->vk_sh_frame_ubo, .offset = 0u, .range = 32u };
    VkDescriptorBufferInfo sh_pbi = { .buffer = win->vk_sh_params_ubo, .offset = 0u, .range = 4096u };
    VkWriteDescriptorSet sh_writes[2] = {
        { .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = win->vk_sh_desc, .dstBinding = 0u, .descriptorCount = 1u, .descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, .pBufferInfo = &sh_fbi },
        { .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = win->vk_sh_desc, .dstBinding = 1u, .descriptorCount = 1u, .descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, .pBufferInfo = &sh_pbi },
    };
    vkUpdateDescriptorSets(win->vk_dev, 2u, sh_writes, 0u, NULL);

    if (want_sc) {
        VkSemaphoreCreateInfo smci = { .sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO };
        if (vkCreateSemaphore(win->vk_dev, &smci, NULL, &win->vk_sem_acq) == VK_SUCCESS &&
            vkCreateSemaphore(win->vk_dev, &smci, NULL, &win->vk_sem_done) == VK_SUCCESS) {
            (void)vk_create_swapchain(win);
        }
    }

    uint32_t phys_w = win->width * wl_scale_int(win);
    uint32_t phys_h = win->height * wl_scale_int(win);
    if (!vk_create_image(win, phys_w, phys_h, VK_FORMAT_R8G8B8A8_UNORM,
            VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT,
            VK_IMAGE_ASPECT_COLOR_BIT, &win->vk_color_img, &win->vk_color_mem, &win->vk_color_view)) goto fail;
    if (!vk_create_image(win, phys_w, phys_h, win->vk_depth_fmt,
            VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT,
            VK_IMAGE_ASPECT_DEPTH_BIT, &win->vk_depth_img, &win->vk_depth_mem, &win->vk_depth_view)) goto fail;
    win->vk_fb = vk_create_fb(win, win->vk_color_view, win->vk_depth_view, phys_w, phys_h);
    if (win->vk_fb == VK_NULL_HANDLE) goto fail;
    win->vk_color_layout = VK_IMAGE_LAYOUT_UNDEFINED;
    win->vk_color_w = phys_w;
    win->vk_color_h = phys_h;

    win->vk_white.width = 1u;
    win->vk_white.height = 1u;
    if (!vk_create_image(win, 1u, 1u, VK_FORMAT_R8G8B8A8_UNORM,
            VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT,
            VK_IMAGE_ASPECT_COLOR_BIT, &win->vk_white.image, &win->vk_white.memory, &win->vk_white.view)) goto fail;
    win->vk_white.layout = VK_IMAGE_LAYOUT_UNDEFINED;
    uint8_t white_px[4] = { 255u, 255u, 255u, 255u };
    if (!vk_upload_tex_region(win, &win->vk_white, 0u, 0u, 1u, 1u, white_px, 4u)) goto fail;
    if (!vk_alloc_tex_desc(win, &win->vk_white)) goto fail;
    win->vk_white.alive = 1u;
    VkDescriptorImageInfo sh_wii = {
        .sampler = win->vk_samplers[0],
        .imageView = win->vk_white.view,
        .imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
    };
    VkDescriptorImageInfo sh_dii = {
        .sampler = win->vk_shadow_sampler,
        .imageView = win->vk_dummy_shadow_view,
        .imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
    };
    VkWriteDescriptorSet sh_wds[3] = {
        { .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = win->vk_sh_desc, .dstBinding = 2u, .descriptorCount = 1u, .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, .pImageInfo = &sh_wii },
        { .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = win->vk_sh_desc, .dstBinding = 3u, .descriptorCount = 1u, .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, .pImageInfo = &sh_dii },
        { .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = win->vk_sh_desc, .dstBinding = 4u, .descriptorCount = 1u, .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, .pImageInfo = &sh_dii },
    };
    vkUpdateDescriptorSets(win->vk_dev, 3u, sh_wds, 0u, NULL);
    VkDescriptorImageInfo pbr_init_ii = {
        .sampler = win->vk_samplers[0],
        .imageView = win->vk_white.view,
        .imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
    };
    VkWriteDescriptorSet pbr_init_w[9] = {
        { .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = win->vk_env_desc, .dstBinding = 4u, .descriptorCount = 1u, .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, .pImageInfo = &pbr_init_ii },
        { .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = win->vk_env_desc, .dstBinding = 5u, .descriptorCount = 1u, .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, .pImageInfo = &pbr_init_ii },
        { .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = win->vk_env_desc, .dstBinding = 6u, .descriptorCount = 1u, .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, .pImageInfo = &pbr_init_ii },
        { .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = win->vk_env_desc, .dstBinding = 8u, .descriptorCount = 1u, .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, .pImageInfo = &pbr_init_ii },
        { .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = win->vk_env_desc, .dstBinding = 9u, .descriptorCount = 1u, .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, .pImageInfo = &sh_dii },
        { .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = win->vk_env_desc, .dstBinding = 10u, .descriptorCount = 1u, .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, .pImageInfo = &pbr_init_ii },
        { .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = win->vk_env_desc, .dstBinding = 11u, .descriptorCount = 1u, .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, .pImageInfo = &pbr_init_ii },
        { .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = win->vk_env_desc, .dstBinding = 12u, .descriptorCount = 1u, .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, .pImageInfo = &pbr_init_ii },
        { .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = win->vk_env_desc, .dstBinding = 13u, .descriptorCount = 1u, .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, .pImageInfo = &pbr_init_ii },
    };
    vkUpdateDescriptorSets(win->vk_dev, 9u, pbr_init_w, 0u, NULL);
    win->bound_pbr_normal_view = win->vk_white.view;
    win->bound_pbr_mr_view = win->vk_white.view;
    win->bound_pbr_em_view = win->vk_white.view;
    win->bound_pbr_normal_samp = win->vk_samplers[0];
    win->bound_pbr_mr_samp = win->vk_samplers[0];
    win->bound_pbr_em_samp = win->vk_samplers[0];
    for (uint32_t bi = 0u; bi < 5u; bi++) {
        win->bound_c3d_aux_view[bi] = win->vk_white.view;
        win->bound_c3d_aux_samp[bi] = win->vk_samplers[0];
    }
    win->bound_c3d_sdepth_view = win->vk_dummy_shadow_view;
    win->bound_sh_view = win->vk_white.view;
    win->bound_sh_samp = win->vk_samplers[0];
    win->bound_sh_depth_view = win->vk_dummy_shadow_view;
    win->vk_ready = 1;
    win->pending_clear = 1;
    return 1;

fail:
    vk_destroy_renderer(win);
    return 0;
}

static VkDescriptorSet vk_lookup_desc(FletchLinuxWindow *win, uint32_t slot, uint32_t gen) {
    if (gen == 0u || slot >= win->vk_tex_len) return win->vk_white.desc;
    FletchVkTexSlot *s = &win->vk_tex[slot];
    if (!s->alive || s->gen != gen || s->desc == VK_NULL_HANDLE) return win->vk_white.desc;
    return s->desc;
}

static uint32_t vk_active_msaa(FletchLinuxWindow *win) {
    if (win->vk_rt_depth > 0) {
        int32_t rt_i = win->vk_rt_stack[win->vk_rt_depth - 1];
        if (rt_i >= 0 && (size_t)rt_i < win->vk_rt_len && win->vk_rt[rt_i].msaa_samples > 1u) {
            return win->vk_rt[rt_i].msaa_samples;
        }
    }
    return 1u;
}

static int vk_submit_common(
    FletchLinuxWindow *win,
    int is_3d,
    const void *verts,
    size_t vert_bytes,
    const uint32_t *indices,
    size_t index_count,
    const FletchLinuxDrawCmd *cmds,
    size_t cmd_count,
    const FletchLinuxInstance3D *instances,
    size_t instance_count,
    const FletchLinuxUniforms3D *uniforms,
    VkBuffer static_vb,
    VkBuffer static_ib
) {
    int use_static = (static_vb != VK_NULL_HANDLE && static_ib != VK_NULL_HANDLE);
    if (is_3d && win->vk_shadow_active && win->vk_shadow_fb != VK_NULL_HANDLE) {
        if ((!use_static && index_count > SIZE_MAX / sizeof(uint32_t)) || (instances != NULL && instance_count > SIZE_MAX / sizeof(FletchLinuxInstance3D))) return 0;
        if (vert_bytes == 0u || index_count == 0u) return 1;
        VkBuffer vb = static_vb;
        VkBuffer ib = static_ib;
        if (!use_static) {
            size_t idx_bytes = index_count * sizeof(uint32_t);
            if (!vk_ensure_dyn_buf(win, VK_BUFFER_USAGE_VERTEX_BUFFER_BIT, 65536u, (VkDeviceSize)vert_bytes,
                    &win->vk_dyn_vb, &win->vk_dyn_vb_mem, &win->vk_dyn_vb_ptr, &win->vk_dyn_vb_cap)) return 0;
            if (!vk_ensure_dyn_buf(win, VK_BUFFER_USAGE_INDEX_BUFFER_BIT, 32768u, (VkDeviceSize)idx_bytes,
                    &win->vk_dyn_ib, &win->vk_dyn_ib_mem, &win->vk_dyn_ib_ptr, &win->vk_dyn_ib_cap)) return 0;
            memcpy(win->vk_dyn_vb_ptr, verts, vert_bytes);
            memcpy(win->vk_dyn_ib_ptr, indices, idx_bytes);
            vb = win->vk_dyn_vb;
            ib = win->vk_dyn_ib;
        }
        int has_inst = 0;
        if (instances != NULL && instance_count > 0u) {
            size_t ibytes = instance_count * sizeof(FletchLinuxInstance3D);
            VkDeviceSize prev_cap = win->vk_dyn_inst_cap;
            if (!vk_ensure_dyn_buf(win, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, 16384u, (VkDeviceSize)ibytes,
                    &win->vk_dyn_inst_buf, &win->vk_dyn_inst_mem, &win->vk_dyn_inst_ptr, &win->vk_dyn_inst_cap)) {
                return 0;
            }
            if (win->vk_dyn_inst_cap != prev_cap) {
                win->bound_inst_buf = VK_NULL_HANDLE;
                win->bound_inst_size = 0u;
            }
            memcpy(win->vk_dyn_inst_ptr, instances, ibytes);
            vk_update_env_inst_buf(win, win->vk_dyn_inst_buf, win->vk_dyn_inst_cap);
            has_inst = 1;
        }
        const FletchLinuxEnvShadowUniforms *senv = (win->vk_shadow_csm && win->vk_shadow_cascade) ? &win->vk_shadow_vp1 : &win->vk_env3d;
        memcpy(win->vk_env_ptr, senv, sizeof(*senv));
        int use_c3d_sh = (win->vk_c3d_active && (size_t)win->vk_c3d_slot < win->vk_sh3d_len &&
            win->vk_shaders_3d[win->vk_c3d_slot].alive && win->vk_shaders_3d[win->vk_c3d_slot].gen == win->vk_c3d_gen &&
            win->vk_shaders_3d[win->vk_c3d_slot].pipe_shadow != VK_NULL_HANDLE);
        if (use_c3d_sh) {
            FletchLinuxShader3DScene sc_sh = win->vk_c3d_scene;
            memcpy(sc_sh.vp, senv->light_vp, sizeof(sc_sh.vp));
            memcpy(win->vk_ubo3d_ptr, &sc_sh, sizeof(FletchLinuxShader3DScene));
            memcpy(win->vk_sky_ptr, win->vk_c3d_params, 1024u);
            VkImageView av[8];
            VkSampler as[8];
            for (uint32_t ai = 0u; ai < 8u; ai++) {
                av[ai] = win->vk_white.view;
                as[ai] = win->vk_samplers[0];
                if (win->vk_c3d_aux_gen[ai] != 0u && win->vk_c3d_aux_slot[ai] < win->vk_tex_len) {
                    FletchVkTexSlot *ts = &win->vk_tex[win->vk_c3d_aux_slot[ai]];
                    if (ts->alive && ts->gen == win->vk_c3d_aux_gen[ai] && ts->view != VK_NULL_HANDLE &&
                        ts->image != win->vk_shadow_img && ts->layout == VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL) {
                        av[ai] = ts->view;
                        as[ai] = vk_tex_sampler(win, ts);
                    }
                }
            }
            VkDescriptorImageInfo aii[8];
            VkWriteDescriptorSet aw[8];
            uint32_t awn = 0u;
            uint32_t abind[8] = { 4u, 5u, 6u, 8u, 10u, 11u, 12u, 13u };
            VkImageView *bvs[8] = {
                &win->bound_pbr_normal_view, &win->bound_pbr_mr_view, &win->bound_pbr_em_view,
                &win->bound_c3d_aux_view[0], &win->bound_c3d_aux_view[1], &win->bound_c3d_aux_view[2],
                &win->bound_c3d_aux_view[3], &win->bound_c3d_aux_view[4],
            };
            VkSampler *bss[8] = {
                &win->bound_pbr_normal_samp, &win->bound_pbr_mr_samp, &win->bound_pbr_em_samp,
                &win->bound_c3d_aux_samp[0], &win->bound_c3d_aux_samp[1], &win->bound_c3d_aux_samp[2],
                &win->bound_c3d_aux_samp[3], &win->bound_c3d_aux_samp[4],
            };
            for (uint32_t ai = 0u; ai < 8u; ai++) {
                if (av[ai] != *bvs[ai] || as[ai] != *bss[ai]) {
                    aii[awn] = (VkDescriptorImageInfo){ .sampler = as[ai], .imageView = av[ai], .imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL };
                    aw[awn] = (VkWriteDescriptorSet){ .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = win->vk_env_desc, .dstBinding = abind[ai], .descriptorCount = 1u, .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, .pImageInfo = &aii[awn] };
                    *bvs[ai] = av[ai];
                    *bss[ai] = as[ai];
                    awn++;
                }
            }
            if (awn > 0u) vkUpdateDescriptorSets(win->vk_dev, awn, aw, 0u, NULL);
        }
        VkCommandBuffer cb = vk_begin_once(win);
        if (cb != VK_NULL_HANDLE) {
            uint32_t sw = win->vk_shadow_w ? win->vk_shadow_w : win->vk_shadow_size;
            uint32_t sh = win->vk_shadow_h ? win->vk_shadow_h : win->vk_shadow_size;
            int do_clear = (win->vk_shadow_pending_clear || win->vk_shadow_layout == VK_IMAGE_LAYOUT_UNDEFINED);
            if (!do_clear && win->vk_shadow_layout != VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL) {
                vk_transition_image_ex(cb, win->vk_shadow_img, VK_IMAGE_ASPECT_DEPTH_BIT, 0u, 1u,
                    win->vk_shadow_layout, VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL);
            }
            VkClearValue cv;
            cv.depthStencil.depth = 1.0f;
            cv.depthStencil.stencil = 0u;
            VkRenderPassBeginInfo rpbi = {
                .sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO,
                .renderPass = do_clear ? win->vk_rp_shadow_clear : win->vk_rp_shadow_load,
                .framebuffer = win->vk_shadow_fb,
                .renderArea = { .offset = { 0, 0 }, .extent = { sw, sh } },
                .clearValueCount = do_clear ? 1u : 0u,
                .pClearValues = do_clear ? &cv : NULL,
            };
            vkCmdBeginRenderPass(cb, &rpbi, VK_SUBPASS_CONTENTS_INLINE);
            VkPipeline sh_pipe = use_c3d_sh
                ? (has_inst && win->vk_shaders_3d[win->vk_c3d_slot].pipe_shadow_inst != VK_NULL_HANDLE
                    ? win->vk_shaders_3d[win->vk_c3d_slot].pipe_shadow_inst
                    : win->vk_shaders_3d[win->vk_c3d_slot].pipe_shadow)
                : (has_inst ? win->vk_pipe_shadow_inst : win->vk_pipe_shadow);
            vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, sh_pipe);
            int32_t vx = (win->vk_shadow_csm && win->vk_shadow_cascade) ? (int32_t)win->vk_shadow_size : 0;
            VkViewport vp = { .x = (float)vx, .y = 0.0f, .width = (float)win->vk_shadow_size, .height = (float)win->vk_shadow_size, .minDepth = 0.0f, .maxDepth = 1.0f };
            VkRect2D sc = { .offset = { vx, 0 }, .extent = { win->vk_shadow_size, win->vk_shadow_size } };
            vkCmdSetViewport(cb, 0u, 1u, &vp);
            vkCmdSetScissor(cb, 0u, 1u, &sc);
            VkDescriptorSet sets[2] = { win->vk_white.desc, win->vk_env_desc };
            vkCmdBindDescriptorSets(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, win->vk_pipe_layout_3d, 0u, 2u, sets, 0u, NULL);
            VkDeviceSize off = 0u;
            vkCmdBindVertexBuffers(cb, 0u, 1u, &vb, &off);
            vkCmdBindIndexBuffer(cb, ib, 0u, VK_INDEX_TYPE_UINT32);
            uint32_t ic = has_inst ? (uint32_t)instance_count : 1u;
            for (size_t i = 0u; i < cmd_count; i++) {
                vkCmdDrawIndexed(cb, cmds[i].index_count, ic, cmds[i].first_index, 0, 0u);
            }
            vkCmdEndRenderPass(cb);
            int sh_ok = vk_end_once(win, cb);
            if (sh_ok != 0) {
                win->vk_shadow_layout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;
                win->vk_shadow_pending_clear = 0;
            }
            return sh_ok > 0 ? 1 : 0;
        }
        return 0;
    }

    VkImage img = VK_NULL_HANDLE;
    VkImageLayout *layout = NULL;
    VkFramebuffer fb = VK_NULL_HANDLE;
    uint32_t aw = 0u, ah = 0u;
    int32_t *pend_clear = NULL;
    uint8_t *clr = NULL;
    vk_active_target(win, &img, &layout, &fb, &aw, &ah, &pend_clear, &clr);
    if (fb == VK_NULL_HANDLE || aw == 0u || ah == 0u) return 0;

    VkRect2D sc = { .offset = { .x = 0, .y = 0 }, .extent = { .width = aw, .height = ah } };
    if (win->scissor_enabled) {
        float sx_scale = (win->vk_rt_depth == 0 && win->width > 0u) ? ((float)aw / (float)win->width) : 1.0f;
        float sy_scale = (win->vk_rt_depth == 0 && win->height > 0u) ? ((float)ah / (float)win->height) : 1.0f;
        int64_t x0 = (int64_t)((float)win->scissor_x * sx_scale);
        int64_t y0 = (int64_t)((float)win->scissor_y * sy_scale);
        int64_t x1 = (int64_t)((float)(win->scissor_x + win->scissor_w) * sx_scale + 0.5f);
        int64_t y1 = (int64_t)((float)(win->scissor_y + win->scissor_h) * sy_scale + 0.5f);
        if (x0 < 0) x0 = 0;
        if (y0 < 0) y0 = 0;
        if (x1 > (int64_t)aw) x1 = (int64_t)aw;
        if (y1 > (int64_t)ah) y1 = (int64_t)ah;
        if (x1 <= x0 || y1 <= y0) return 1;
        sc.offset.x = (int32_t)x0;
        sc.offset.y = (int32_t)y0;
        sc.extent.width = (uint32_t)(x1 - x0);
        sc.extent.height = (uint32_t)(y1 - y0);
    }

    int use_c3d = (is_3d && win->vk_c3d_active && (size_t)win->vk_c3d_slot < win->vk_sh3d_len &&
        win->vk_shaders_3d[win->vk_c3d_slot].alive && win->vk_shaders_3d[win->vk_c3d_slot].gen == win->vk_c3d_gen);
    if (is_3d && uniforms != NULL) {
        if (use_c3d) {
            FletchLinuxShader3DScene sc_copy = win->vk_c3d_scene;
            sc_copy.env_params[0] = vk_active_is_hdr(win) ? 65504.0f : 1.0f;
            memcpy(win->vk_ubo3d_ptr, &sc_copy, sizeof(FletchLinuxShader3DScene));
            memcpy(win->vk_sky_ptr, win->vk_c3d_params, 1024u);
        } else {
            FletchLinuxUniforms3D u_copy = *uniforms;
            u_copy.l3_cone[3] = vk_active_is_hdr(win) ? 1.0f : 0.0f;
            memcpy(win->vk_ubo3d_ptr, &u_copy, sizeof(FletchLinuxUniforms3D));
        }
        memcpy(win->vk_env_ptr, &win->vk_env3d, sizeof(win->vk_env3d));
        FletchLinuxExt3DUniforms ext_copy = win->vk_ext3d;
        ext_copy.extra_meta[2] = (float)aw;
        ext_copy.extra_meta[3] = (float)ah;
        memcpy(win->vk_ext3d_ptr, &ext_copy, sizeof(ext_copy));
    }

    if ((!use_static && index_count > SIZE_MAX / sizeof(uint32_t)) || (instances != NULL && instance_count > SIZE_MAX / sizeof(FletchLinuxInstance3D))) return 0;
    if (vert_bytes == 0u || index_count == 0u) return 1;
    VkBuffer vb = static_vb;
    VkBuffer ib = static_ib;
    if (!use_static) {
        size_t idx_bytes = index_count * sizeof(uint32_t);
        if (!vk_ensure_dyn_buf(win, VK_BUFFER_USAGE_VERTEX_BUFFER_BIT, 65536u, (VkDeviceSize)vert_bytes,
                &win->vk_dyn_vb, &win->vk_dyn_vb_mem, &win->vk_dyn_vb_ptr, &win->vk_dyn_vb_cap)) return 0;
        if (!vk_ensure_dyn_buf(win, VK_BUFFER_USAGE_INDEX_BUFFER_BIT, 32768u, (VkDeviceSize)idx_bytes,
                &win->vk_dyn_ib, &win->vk_dyn_ib_mem, &win->vk_dyn_ib_ptr, &win->vk_dyn_ib_cap)) return 0;
        memcpy(win->vk_dyn_vb_ptr, verts, vert_bytes);
        memcpy(win->vk_dyn_ib_ptr, indices, idx_bytes);
        vb = win->vk_dyn_vb;
        ib = win->vk_dyn_ib;
    }

    int has_inst = 0;
    if (is_3d && instances != NULL && instance_count > 0u) {
        size_t ibytes = instance_count * sizeof(FletchLinuxInstance3D);
        VkDeviceSize prev_cap = win->vk_dyn_inst_cap;
        if (!vk_ensure_dyn_buf(win, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, 16384u, (VkDeviceSize)ibytes,
                &win->vk_dyn_inst_buf, &win->vk_dyn_inst_mem, &win->vk_dyn_inst_ptr, &win->vk_dyn_inst_cap)) {
            return 0;
        }
        if (win->vk_dyn_inst_cap != prev_cap) {
            win->bound_inst_buf = VK_NULL_HANDLE;
            win->bound_inst_size = 0u;
        }
        memcpy(win->vk_dyn_inst_ptr, instances, ibytes);
        vk_update_env_inst_buf(win, win->vk_dyn_inst_buf, win->vk_dyn_inst_cap);
        has_inst = 1;
    }

    VkPipeline pipe = VK_NULL_HANDLE;
    uint32_t bm = win->blend_mode < 4u ? win->blend_mode : 0u;
    int is_msaa = (vk_active_msaa(win) > 1u);
    int is_hdr = vk_active_is_hdr(win);
    if (is_3d) {
        if (win->rs3d_depth_test != 0u || win->rs3d_depth_no_write != 0u || win->rs3d_cull_mode != 0u) {
            pipe = vk_get_or_create_3d_pipe(win, use_c3d, win->vk_c3d_slot, win->vk_c3d_gen, bm, has_inst, is_hdr, is_msaa,
                win->rs3d_depth_test, win->rs3d_depth_no_write, win->rs3d_cull_mode);
        } else if (use_c3d) {
            FletchVkShader3DSlot *cs = &win->vk_shaders_3d[win->vk_c3d_slot];
            if (has_inst) {
                pipe = is_hdr ? (is_msaa && cs->pipes_inst_msaa_hdr[bm] != VK_NULL_HANDLE ? cs->pipes_inst_msaa_hdr[bm] : cs->pipes_inst_hdr[bm])
                              : (is_msaa && cs->pipes_inst_msaa[bm] != VK_NULL_HANDLE ? cs->pipes_inst_msaa[bm] : cs->pipes_inst[bm]);
            } else {
                pipe = is_hdr ? (is_msaa && cs->pipes_msaa_hdr[bm] != VK_NULL_HANDLE ? cs->pipes_msaa_hdr[bm] : cs->pipes_hdr[bm])
                              : (is_msaa && cs->pipes_msaa[bm] != VK_NULL_HANDLE ? cs->pipes_msaa[bm] : cs->pipes[bm]);
            }
        } else if (has_inst) {
            pipe = is_hdr ? (is_msaa ? win->vk_pipe3d_inst_msaa_hdr[bm] : win->vk_pipe3d_inst_hdr[bm])
                          : (is_msaa ? win->vk_pipe3d_inst_msaa[bm] : win->vk_pipe3d_inst[bm]);
        } else {
            pipe = is_hdr ? (is_msaa ? win->vk_pipe3d_msaa_hdr[bm] : win->vk_pipe3d_hdr[bm])
                          : (is_msaa ? win->vk_pipe3d_msaa[bm] : win->vk_pipe3d[bm]);
        }
    } else {
        pipe = is_hdr ? (is_msaa ? win->vk_pipe2d_msaa_hdr[bm] : win->vk_pipe2d_hdr[bm])
                      : (is_msaa ? win->vk_pipe2d_msaa[bm] : win->vk_pipe2d[bm]);
    }
    if (pipe == VK_NULL_HANDLE) return 0;

    VkCommandBuffer cb = vk_begin_once(win);
    if (cb == VK_NULL_HANDLE) return 0;
    int do_clear = (*pend_clear || *layout == VK_IMAGE_LAYOUT_UNDEFINED);
    if (!do_clear) {
        vk_transition_image(cb, img, *layout, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);
    }
    vk_prepare_active_rt_depth(win, cb, do_clear);
    VkClearValue clears[2];
    clears[0].color.float32[0] = (float)clr[0] / 255.0f;
    clears[0].color.float32[1] = (float)clr[1] / 255.0f;
    clears[0].color.float32[2] = (float)clr[2] / 255.0f;
    clears[0].color.float32[3] = (float)clr[3] / 255.0f;
    clears[1].depthStencil.depth = 1.0f;
    clears[1].depthStencil.stencil = 0u;
    VkRenderPass rp = vk_active_rp(win, do_clear, is_msaa, is_hdr);
    VkRenderPassBeginInfo rpbi = {
        .sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO,
        .renderPass = rp,
        .framebuffer = fb,
        .renderArea = { .offset = { 0, 0 }, .extent = { aw, ah } },
        .clearValueCount = do_clear ? 2u : 0u,
        .pClearValues = do_clear ? clears : NULL,
    };
    if (is_3d) {
        int pbr_flags = (uniforms != NULL) ? (int)(uniforms->camera_pos[3] + 0.5f) : 0;
        VkImageView nm_v = win->vk_white.view;
        VkImageView mr_v = win->vk_white.view;
        VkImageView em_v = win->vk_white.view;
        VkImageView av_hi[5] = { win->vk_white.view, win->vk_white.view, win->vk_white.view, win->vk_white.view, win->vk_white.view };
        VkImageView sd_v = win->vk_dummy_shadow_view;
        VkSampler nm_s = win->vk_samplers[0];
        VkSampler mr_s = win->vk_samplers[0];
        VkSampler em_s = win->vk_samplers[0];
        VkSampler as_hi[5] = { win->vk_samplers[0], win->vk_samplers[0], win->vk_samplers[0], win->vk_samplers[0], win->vk_samplers[0] };
        if (use_c3d) {
            VkImageView *avs[8] = { &nm_v, &mr_v, &em_v, &av_hi[0], &av_hi[1], &av_hi[2], &av_hi[3], &av_hi[4] };
            VkSampler *ass[8] = { &nm_s, &mr_s, &em_s, &as_hi[0], &as_hi[1], &as_hi[2], &as_hi[3], &as_hi[4] };
            for (uint32_t ai = 0u; ai < 8u; ai++) {
                if (win->vk_c3d_aux_gen[ai] != 0u && win->vk_c3d_aux_slot[ai] < win->vk_tex_len) {
                    FletchVkTexSlot *ts = &win->vk_tex[win->vk_c3d_aux_slot[ai]];
                    if (ts->alive && ts->gen == win->vk_c3d_aux_gen[ai] && ts->view != VK_NULL_HANDLE && ts->image != img && !vk_is_active_rt_tex(win, win->vk_c3d_aux_slot[ai], win->vk_c3d_aux_gen[ai]) && ts->layout == VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL) {
                        *avs[ai] = ts->view;
                        *ass[ai] = vk_tex_sampler(win, ts);
                    }
                }
            }
            if (win->vk_c3d_depth_gen != 0u && win->vk_c3d_depth_slot < win->vk_tex_len) {
                FletchVkTexSlot *ts = &win->vk_tex[win->vk_c3d_depth_slot];
                if (ts->alive && ts->gen == win->vk_c3d_depth_gen && ts->is_depth && ts->view != VK_NULL_HANDLE && ts->image != img && !vk_is_active_rt_tex(win, win->vk_c3d_depth_slot, win->vk_c3d_depth_gen) && ts->layout == VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL) {
                    sd_v = ts->view;
                }
            }
        } else if ((pbr_flags & 1) != 0 && win->pbr_normal_gen != 0u && win->pbr_normal_slot < win->vk_tex_len) {
            FletchVkTexSlot *ts = &win->vk_tex[win->pbr_normal_slot];
            if (ts->alive && ts->gen == win->pbr_normal_gen && ts->view != VK_NULL_HANDLE && ts->image != img && !vk_is_active_rt_tex(win, win->pbr_normal_slot, win->pbr_normal_gen) && ts->layout == VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL) {
                nm_v = ts->view;
                nm_s = vk_tex_sampler(win, ts);
            }
        }
        if (!use_c3d && (pbr_flags & 2) != 0 && win->pbr_mr_gen != 0u && win->pbr_mr_slot < win->vk_tex_len) {
            FletchVkTexSlot *ts = &win->vk_tex[win->pbr_mr_slot];
            if (ts->alive && ts->gen == win->pbr_mr_gen && ts->view != VK_NULL_HANDLE && ts->image != img && !vk_is_active_rt_tex(win, win->pbr_mr_slot, win->pbr_mr_gen) && ts->layout == VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL) {
                mr_v = ts->view;
                mr_s = vk_tex_sampler(win, ts);
            }
        }
        if (!use_c3d && (pbr_flags & 4) != 0 && win->pbr_em_gen != 0u && win->pbr_em_slot < win->vk_tex_len) {
            FletchVkTexSlot *ts = &win->vk_tex[win->pbr_em_slot];
            if (ts->alive && ts->gen == win->pbr_em_gen && ts->view != VK_NULL_HANDLE && ts->image != img && !vk_is_active_rt_tex(win, win->pbr_em_slot, win->pbr_em_gen) && ts->layout == VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL) {
                em_v = ts->view;
                em_s = vk_tex_sampler(win, ts);
            }
        }
        VkDescriptorImageInfo ii_n = { .sampler = nm_s, .imageView = nm_v, .imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL };
        VkDescriptorImageInfo ii_m = { .sampler = mr_s, .imageView = mr_v, .imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL };
        VkDescriptorImageInfo ii_e = { .sampler = em_s, .imageView = em_v, .imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL };
        VkDescriptorImageInfo ii_a[5];
        VkDescriptorImageInfo ii_sd = { .sampler = win->vk_shadow_sampler, .imageView = sd_v, .imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL };
        VkWriteDescriptorSet pw[9];
        uint32_t pw_n = 0u;
        if (nm_v != win->bound_pbr_normal_view || nm_s != win->bound_pbr_normal_samp) {
            pw[pw_n++] = (VkWriteDescriptorSet){ .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = win->vk_env_desc, .dstBinding = 4u, .descriptorCount = 1u, .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, .pImageInfo = &ii_n };
            win->bound_pbr_normal_view = nm_v;
            win->bound_pbr_normal_samp = nm_s;
        }
        if (mr_v != win->bound_pbr_mr_view || mr_s != win->bound_pbr_mr_samp) {
            pw[pw_n++] = (VkWriteDescriptorSet){ .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = win->vk_env_desc, .dstBinding = 5u, .descriptorCount = 1u, .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, .pImageInfo = &ii_m };
            win->bound_pbr_mr_view = mr_v;
            win->bound_pbr_mr_samp = mr_s;
        }
        if (em_v != win->bound_pbr_em_view || em_s != win->bound_pbr_em_samp) {
            pw[pw_n++] = (VkWriteDescriptorSet){ .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = win->vk_env_desc, .dstBinding = 6u, .descriptorCount = 1u, .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, .pImageInfo = &ii_e };
            win->bound_pbr_em_view = em_v;
            win->bound_pbr_em_samp = em_s;
        }
        static const uint32_t abind_hi[5] = { 8u, 10u, 11u, 12u, 13u };
        for (uint32_t ai = 0u; ai < 5u; ai++) {
            ii_a[ai] = (VkDescriptorImageInfo){ .sampler = as_hi[ai], .imageView = av_hi[ai], .imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL };
            if (av_hi[ai] != win->bound_c3d_aux_view[ai] || as_hi[ai] != win->bound_c3d_aux_samp[ai]) {
                pw[pw_n++] = (VkWriteDescriptorSet){ .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = win->vk_env_desc, .dstBinding = abind_hi[ai], .descriptorCount = 1u, .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, .pImageInfo = &ii_a[ai] };
                win->bound_c3d_aux_view[ai] = av_hi[ai];
                win->bound_c3d_aux_samp[ai] = as_hi[ai];
            }
        }
        if (sd_v != win->bound_c3d_sdepth_view) {
            pw[pw_n++] = (VkWriteDescriptorSet){ .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = win->vk_env_desc, .dstBinding = 9u, .descriptorCount = 1u, .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, .pImageInfo = &ii_sd };
            win->bound_c3d_sdepth_view = sd_v;
        }
        if (pw_n > 0u) vkUpdateDescriptorSets(win->vk_dev, pw_n, pw, 0u, NULL);
    }
    vkCmdBeginRenderPass(cb, &rpbi, VK_SUBPASS_CONTENTS_INLINE);
    VkPipelineLayout play = is_3d ? win->vk_pipe_layout_3d : win->vk_pipe_layout;
    vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, pipe);
    VkViewport vp = { .x = 0.0f, .y = 0.0f, .width = (float)aw, .height = (float)ah, .minDepth = 0.0f, .maxDepth = 1.0f };
    vkCmdSetViewport(cb, 0u, 1u, &vp);
    vkCmdSetScissor(cb, 0u, 1u, &sc);
    float pc[2] = {
        (win->vk_rt_depth == 0 && win->width > 0u) ? (float)win->width : (float)aw,
        (win->vk_rt_depth == 0 && win->height > 0u) ? (float)win->height : (float)ah
    };
    vkCmdPushConstants(cb, play, VK_SHADER_STAGE_VERTEX_BIT, 0u, 8u, pc);
    VkDeviceSize off = 0u;
    vkCmdBindVertexBuffers(cb, 0u, 1u, &vb, &off);
    vkCmdBindIndexBuffer(cb, ib, 0u, VK_INDEX_TYPE_UINT32);
    if (is_3d) {
        vkCmdBindDescriptorSets(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, play, 1u, 1u, &win->vk_env_desc, 0u, NULL);
    }
    uint32_t ic = (is_3d && has_inst) ? (uint32_t)instance_count : 1u;
    for (size_t i = 0u; i < cmd_count; i++) {
        VkDescriptorSet ds = win->vk_white.desc;
        if (cmds[i].tex_gen != 0u && cmds[i].tex_slot < win->vk_tex_len) {
            FletchVkTexSlot *ts = &win->vk_tex[cmds[i].tex_slot];
            if (ts->alive && ts->gen == cmds[i].tex_gen && ts->image != img && !vk_is_active_rt_tex(win, cmds[i].tex_slot, cmds[i].tex_gen) && ts->layout == VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL) {
                ds = vk_lookup_desc(win, cmds[i].tex_slot, cmds[i].tex_gen);
            }
        }
        vkCmdBindDescriptorSets(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, play, 0u, 1u, &ds, 0u, NULL);
        vkCmdDrawIndexed(cb, cmds[i].index_count, ic, cmds[i].first_index, 0, 0u);
    }
    vkCmdEndRenderPass(cb);
    int sub_ok = vk_end_once(win, cb);
    if (sub_ok != 0) {
        *layout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
        *pend_clear = 0;
        vk_mark_active_rt_depth_attached(win);
    }
    return sub_ok > 0 ? 1 : 0;
}
#endif // FLETCH_HAVE_VK_RENDER

static int vk_has_inst_ext(const char *want) {
    uint32_t count = 0u;
    if (vkEnumerateInstanceExtensionProperties(NULL, &count, NULL) != VK_SUCCESS || count == 0u) return 0;
    VkExtensionProperties *exts = calloc(count, sizeof(VkExtensionProperties));
    if (exts == NULL) return 0;
    int found = 0;
    if (vkEnumerateInstanceExtensionProperties(NULL, &count, exts) == VK_SUCCESS) {
        for (uint32_t i = 0u; i < count; i++) {
            if (strcmp(exts[i].extensionName, want) == 0) { found = 1; break; }
        }
    }
    free(exts);
    return found;
}

static void try_init_vulkan(FletchLinuxWindow *win) {
    const char *inst_exts[2];
    uint32_t inst_ext_count = 0u;
    int want_surf = 0;
    if (vk_has_inst_ext(VK_KHR_SURFACE_EXTENSION_NAME)) {
#if FLETCH_HAVE_WAYLAND
        if (win->backend == FLETCH_BACKEND_WAYLAND && win->wl_display != NULL && win->wl_surface != NULL &&
            vk_has_inst_ext(VK_KHR_WAYLAND_SURFACE_EXTENSION_NAME)) {
            inst_exts[0] = VK_KHR_SURFACE_EXTENSION_NAME;
            inst_exts[1] = VK_KHR_WAYLAND_SURFACE_EXTENSION_NAME;
            inst_ext_count = 2u;
            want_surf = 1;
        }
#endif
#if FLETCH_HAVE_X11
        if (!want_surf && win->backend == FLETCH_BACKEND_X11 && win->x11_display != NULL &&
            vk_has_inst_ext(VK_KHR_XLIB_SURFACE_EXTENSION_NAME)) {
            inst_exts[0] = VK_KHR_SURFACE_EXTENSION_NAME;
            inst_exts[1] = VK_KHR_XLIB_SURFACE_EXTENSION_NAME;
            inst_ext_count = 2u;
            want_surf = 1;
        }
#endif
    }
    VkApplicationInfo app = {
        .sType = VK_STRUCTURE_TYPE_APPLICATION_INFO,
        .pApplicationName = "fletch",
        .applicationVersion = VK_MAKE_VERSION(0, 1, 0),
        .pEngineName = "fletch",
        .engineVersion = VK_MAKE_VERSION(0, 1, 0),
        .apiVersion = VK_API_VERSION_1_0,
    };
    VkInstanceCreateInfo ci = {
        .sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO,
        .pApplicationInfo = &app,
        .enabledExtensionCount = inst_ext_count,
        .ppEnabledExtensionNames = inst_ext_count > 0u ? inst_exts : NULL,
    };
    VkInstance inst = VK_NULL_HANDLE;
    if (vkCreateInstance(&ci, NULL, &inst) != VK_SUCCESS || inst == VK_NULL_HANDLE) {
        return;
    }
    win->vk_instance = inst;
    if (want_surf) {
#if FLETCH_HAVE_WAYLAND
        if (win->backend == FLETCH_BACKEND_WAYLAND) {
            VkWaylandSurfaceCreateInfoKHR wci = {
                .sType = VK_STRUCTURE_TYPE_WAYLAND_SURFACE_CREATE_INFO_KHR,
                .display = win->wl_display,
                .surface = win->wl_surface,
            };
            (void)vkCreateWaylandSurfaceKHR(inst, &wci, NULL, &win->vk_surface);
        }
#endif
#if FLETCH_HAVE_X11
        if (win->backend == FLETCH_BACKEND_X11 && win->vk_surface == VK_NULL_HANDLE) {
            VkXlibSurfaceCreateInfoKHR xci = {
                .sType = VK_STRUCTURE_TYPE_XLIB_SURFACE_CREATE_INFO_KHR,
                .dpy = win->x11_display,
                .window = win->x11_window,
            };
            (void)vkCreateXlibSurfaceKHR(inst, &xci, NULL, &win->vk_surface);
        }
#endif
    }
    uint32_t dev_count = 0u;
    VkPhysicalDevice best_phys = VK_NULL_HANDLE;
    uint32_t best_qfam = 0u;
    int best_score = -1;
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
                        int found_q = -1;
                        int found_present = 0;
                        for (uint32_t q = 0u; q < qcap; q++) {
                            if ((qprops[q].queueFlags & VK_QUEUE_GRAPHICS_BIT) == 0u) continue;
                            VkBool32 sup = VK_FALSE;
                            if (win->vk_surface != VK_NULL_HANDLE) {
                                (void)vkGetPhysicalDeviceSurfaceSupportKHR(devs[i], q, win->vk_surface, &sup);
                            }
                            if (found_q < 0 || (!found_present && sup == VK_TRUE)) {
                                found_q = (int)q;
                                found_present = (sup == VK_TRUE) ? 1 : 0;
                            }
                        }
                        if (found_q >= 0) {
                            gfx += 1u;
                            VkPhysicalDeviceProperties dp;
                            vkGetPhysicalDeviceProperties(devs[i], &dp);
                            int score = 1;
                            if (dp.deviceType == VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU) score = 5;
                            else if (dp.deviceType == VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU) score = 4;
                            else if (dp.deviceType == VK_PHYSICAL_DEVICE_TYPE_VIRTUAL_GPU) score = 3;
                            else if (dp.deviceType == VK_PHYSICAL_DEVICE_TYPE_CPU) score = 2;
                            if (found_present) score += 10;
                            if (score > best_score) {
                                best_score = score;
                                best_phys = devs[i];
                                best_qfam = (uint32_t)found_q;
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
#if FLETCH_HAVE_VK_RENDER
    if (best_phys != VK_NULL_HANDLE) {
        (void)vk_init_renderer(win, best_phys, best_qfam);
    }
#else
    (void)best_phys;
    (void)best_qfam;
    (void)best_score;
#endif
}
#endif

static int32_t validate_draw_cmds(
    size_t index_count,
    const FletchLinuxDrawCmd *cmds,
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

uint64_t fletch_linux_offscreen_create(uint32_t w, uint32_t h) {
    if (w == 0u || h == 0u) return 0u;
    FletchLinuxWindow *win = calloc(1u, sizeof(FletchLinuxWindow));
    if (win == NULL) return 0u;
    win->width = w;
    win->height = h;
    win->backend = FLETCH_BACKEND_HEADLESS;
    win->clear_rgba[3] = 255u;
    win->pending_clear = 1;
#if FLETCH_HAVE_JOYSTICK
    for (int i = 0; i < 4; i++) {
        win->js_fds[i] = -1;
        win->js_ev_fds[i] = -1;
        win->js_ff_id[i] = -1;
    }
#endif
#if FLETCH_HAVE_VULKAN
    try_init_vulkan(win);
#endif
    return (uint64_t)(uintptr_t)win;
}

uint64_t fletch_linux_window_create(const char *title, uint32_t w, uint32_t h) {
    if (w == 0u || h == 0u) {
        return 0u;
    }
    FletchLinuxWindow *win = calloc(1u, sizeof(FletchLinuxWindow));
    if (win == NULL) {
        return 0u;
    }
    win->width = w;
    win->height = h;
    win->backend = FLETCH_BACKEND_HEADLESS;
#if FLETCH_HAVE_JOYSTICK
    for (int i = 0; i < 4; i++) {
        win->js_fds[i] = -1;
        win->js_ev_fds[i] = -1;
        win->js_ff_id[i] = -1;
    }
#endif

#if FLETCH_HAVE_WAYLAND
    (void)try_init_wayland(win, title);
#endif
#if FLETCH_HAVE_X11
    if (win->backend == FLETCH_BACKEND_HEADLESS) {
        (void)try_init_x11(win, title, w, h);
    }
#else
    (void)title;
#endif
#if FLETCH_HAVE_VULKAN
    try_init_vulkan(win);
#endif
    return (uint64_t)(uintptr_t)win;
}

void fletch_linux_window_destroy(uint64_t handle) {
    if (handle == 0u) {
        return;
    }
    FletchLinuxWindow *win = (FletchLinuxWindow *)(uintptr_t)handle;
#if FLETCH_HAVE_VK_RENDER
    vk_destroy_renderer(win);
#endif
#if FLETCH_HAVE_VULKAN
    if (win->vk_surface != VK_NULL_HANDLE && win->vk_instance != VK_NULL_HANDLE) {
        vkDestroySurfaceKHR(win->vk_instance, win->vk_surface, NULL);
        win->vk_surface = VK_NULL_HANDLE;
    }
    if (win->vk_instance != VK_NULL_HANDLE) {
        vkDestroyInstance(win->vk_instance, NULL);
        win->vk_instance = VK_NULL_HANDLE;
    }
#endif
#if FLETCH_HAVE_WAYLAND
    wl_cleanup(win);
#endif
#if FLETCH_HAVE_X11
    if (win->x11_display != NULL) {
        if (win->x11_blank_cursor != None) {
            XFreeCursor(win->x11_display, win->x11_blank_cursor);
            win->x11_blank_cursor = None;
        }
        for (int ci = 0; ci < 11; ci++) {
            if (win->x11_cursors_loaded[ci]) {
                XFreeCursor(win->x11_display, win->x11_cursors[ci]);
                win->x11_cursors_loaded[ci] = 0u;
            }
        }
        if (win->x11_xic != NULL) { XDestroyIC(win->x11_xic); win->x11_xic = NULL; }
        if (win->x11_xim != NULL) { XCloseIM(win->x11_xim); win->x11_xim = NULL; }
        XDestroyWindow(win->x11_display, win->x11_window);
        XCloseDisplay(win->x11_display);
        win->x11_display = NULL;
    }
#endif
#if FLETCH_HAVE_JOYSTICK
    for (int i = 0; i < 4; i++) {
#if FLETCH_HAVE_FF_RUMBLE
        if (win->js_ev_fds[i] >= 0) {
            if (win->js_ff_id[i] >= 0) {
                struct input_event stop_ev;
                memset(&stop_ev, 0, sizeof(stop_ev));
                stop_ev.type = EV_FF;
                stop_ev.code = (uint16_t)win->js_ff_id[i];
                stop_ev.value = 0;
                ssize_t wr = write(win->js_ev_fds[i], &stop_ev, sizeof(stop_ev));
                (void)wr;
                (void)ioctl(win->js_ev_fds[i], EVIOCRMFF, win->js_ff_id[i]);
                win->js_ff_id[i] = -1;
            }
            win->js_ff_active[i] = 0u;
            win->js_ff_end_ns[i] = 0u;
            (void)close(win->js_ev_fds[i]);
            win->js_ev_fds[i] = -1;
        }
#endif
        if (win->js_fds[i] >= 0) {
            (void)close(win->js_fds[i]);
            win->js_fds[i] = -1;
        }
    }
#endif
    free(win);
}

uint32_t fletch_linux_width(uint64_t handle) {
    if (handle == 0u) return 0u;
    return ((FletchLinuxWindow *)(uintptr_t)handle)->width;
}

uint32_t fletch_linux_height(uint64_t handle) {
    if (handle == 0u) return 0u;
    return ((FletchLinuxWindow *)(uintptr_t)handle)->height;
}

uint64_t fletch_linux_now_ns(void) {
    struct timespec ts;
    if (clock_gettime(CLOCK_MONOTONIC, &ts) != 0) {
        return 0u;
    }
    return (uint64_t)ts.tv_sec * 1000000000ull + (uint64_t)ts.tv_nsec;
}

uint32_t fletch_linux_poll_events(uint64_t handle, FletchLinuxEvent *out_events, size_t cap) {
    if (handle == 0u) {
        return 0u;
    }
    FletchLinuxWindow *win = (FletchLinuxWindow *)(uintptr_t)handle;

#if FLETCH_HAVE_WAYLAND
    if (win->backend == FLETCH_BACKEND_WAYLAND && win->wl_display != NULL) {
        int wl_err = (wl_display_get_error(win->wl_display) != 0);
        while (!wl_err && wl_display_prepare_read(win->wl_display) != 0) {
            if (wl_display_dispatch_pending(win->wl_display) < 0 || wl_display_get_error(win->wl_display) != 0) {
                wl_err = 1;
                break;
            }
        }
        if (wl_err) {
            linux_push_event(win, FLETCH_EV_CLOSE, 0u, 0.0f, 0.0f);
        } else {
            while (wl_display_flush(win->wl_display) < 0 && errno == EAGAIN) {
                struct pollfd wfd = { .fd = wl_display_get_fd(win->wl_display), .events = POLLOUT, .revents = 0 };
                if (poll(&wfd, 1, 0) <= 0) break;
            }
            struct pollfd pfd = { .fd = wl_display_get_fd(win->wl_display), .events = POLLIN, .revents = 0 };
            if (poll(&pfd, 1, 0) > 0 && (pfd.revents & POLLIN) != 0) {
                (void)wl_display_read_events(win->wl_display);
            } else {
                wl_display_cancel_read(win->wl_display);
            }
            if (wl_display_dispatch_pending(win->wl_display) < 0 || wl_display_get_error(win->wl_display) != 0) {
                linux_push_event(win, FLETCH_EV_CLOSE, 0u, 0.0f, 0.0f);
            }
        }
        if (win->wl_rep_active) {
            int32_t rate = win->wl_repeat_rate > 0 ? win->wl_repeat_rate : (win->wl_repeat_rate == 0 ? 25 : 0);
            if (rate > 0) {
                uint64_t interval_ns = 1000000000ull / (uint64_t)rate;
                uint64_t now = fletch_linux_now_ns();
                int emitted = 0;
                while (now >= win->wl_rep_next_ns && emitted < 16) {
                    linux_push_event(win, FLETCH_EV_KEY_REPEAT, win->wl_rep_key, 0.0f, 0.0f);
                    if (win->wl_rep_cp >= 32u && win->wl_rep_cp != 0x7Fu) {
                        linux_push_event(win, FLETCH_EV_CHAR, win->wl_rep_cp, 0.0f, 0.0f);
                    }
                    win->wl_rep_next_ns += interval_ns;
                    emitted += 1;
                }
            }
        }
    }
#endif

#if FLETCH_HAVE_X11
    if (win->backend == FLETCH_BACKEND_X11 && win->x11_display != NULL) {
        while (XPending(win->x11_display) > 0) {
            XEvent xev;
            XNextEvent(win->x11_display, &xev);
            if (win->x11_xic != NULL && XFilterEvent(&xev, None)) {
                continue;
            }
            switch (xev.type) {
                case FocusIn:
                    if (win->x11_xic != NULL) XSetICFocus(win->x11_xic);
                    break;
                case FocusOut:
                    if (win->x11_xic != NULL) XUnsetICFocus(win->x11_xic);
                    win->ime_preedit[0] = '\0';
                    win->ime_cursor = 0u;
                    for (uint32_t kc = 1u; kc < 256u; kc++) {
                        if (win->x11_key_down[kc] != 0u) {
                            uint32_t evdev_kc = kc >= 8u ? kc - 8u : kc;
                            linux_push_event(win, FLETCH_EV_KEY_UP, evdev_kc, 0.0f, 0.0f);
                        }
                    }
                    memset(win->x11_key_down, 0, sizeof(win->x11_key_down));
                    break;
                case KeyPress: {
                    uint32_t kc = xev.xkey.keycode;
                    if (kc > 0u) {
                        uint32_t evdev_kc = kc >= 8u ? kc - 8u : kc;
                        int is_rep = (kc < 256u && win->x11_key_down[kc] != 0u);
                        if (kc < 256u) win->x11_key_down[kc] = 1u;
                        linux_push_event(win, is_rep ? FLETCH_EV_KEY_REPEAT : FLETCH_EV_KEY_DOWN, evdev_kc, 0.0f, 0.0f);
                    }
#if FLETCH_HAVE_X11_XUTIL
                    if (kc == 0u || (xev.xkey.state & (ControlMask | Mod1Mask | Mod4Mask)) == 0u) {
                        if (win->x11_xic != NULL) {
                            char ch_buf[64];
                            Status st = 0;
                            KeySym ks = NoSymbol;
                            int n = Xutf8LookupString(win->x11_xic, &xev.xkey, ch_buf, (int)sizeof(ch_buf) - 1, &ks, &st);
                            if (st == XBufferOverflow && n > 0) {
                                char *big = (char *)malloc((size_t)n + 1u);
                                if (big != NULL) {
                                    n = Xutf8LookupString(win->x11_xic, &xev.xkey, big, n, &ks, &st);
                                    if (n > 0 && (st == XLookupChars || st == XLookupBoth)) {
                                        linux_push_utf8_chars(win, big, (size_t)n);
                                    }
                                    free(big);
                                }
                            } else if (n > 0 && (st == XLookupChars || st == XLookupBoth)) {
                                linux_push_utf8_chars(win, ch_buf, (size_t)n);
                            }
                        } else {
                            char ch_buf[16];
                            int n = XLookupString(&xev.xkey, ch_buf, (int)sizeof(ch_buf), NULL, NULL);
                            for (int ci = 0; ci < n; ci++) {
                                uint8_t b = (uint8_t)ch_buf[ci];
                                if (b >= 32u && b != 127u) {
                                    linux_push_event(win, FLETCH_EV_CHAR, (uint32_t)b, 0.0f, 0.0f);
                                }
                            }
                        }
                    }
#endif
                    break;
                }
                case KeyRelease: {
                    uint32_t kc = xev.xkey.keycode;
                    if (!win->x11_xkb_detectable && XEventsQueued(win->x11_display, QueuedAfterReading) > 0) {
                        XEvent next_ev;
                        XPeekEvent(win->x11_display, &next_ev);
                        if (next_ev.type == KeyPress && next_ev.xkey.time == xev.xkey.time && next_ev.xkey.keycode == kc) {
                            break;
                        }
                    }
                    if (kc < 256u) win->x11_key_down[kc] = 0u;
                    linux_push_event(win, FLETCH_EV_KEY_UP, kc >= 8u ? kc - 8u : kc, 0.0f, 0.0f);
                    break;
                }
                case ButtonPress: {
                    unsigned int b = xev.xbutton.button;
                    if (b == 4u) {
                        linux_push_event(win, FLETCH_EV_MOUSE_WHEEL, 0u, 0.0f, 1.0f);
                    } else if (b == 5u) {
                        linux_push_event(win, FLETCH_EV_MOUSE_WHEEL, 0u, 0.0f, -1.0f);
                    } else {
                        uint32_t code = (b == 1u) ? 0u : (b == 3u) ? 1u : (b == 2u) ? 2u : (uint32_t)b;
                        linux_push_event(win, FLETCH_EV_MOUSE_DOWN, code, (float)xev.xbutton.x, (float)xev.xbutton.y);
                    }
                    break;
                }
                case ButtonRelease: {
                    unsigned int b = xev.xbutton.button;
                    if (b != 4u && b != 5u) {
                        uint32_t code = (b == 1u) ? 0u : (b == 3u) ? 1u : (b == 2u) ? 2u : (uint32_t)b;
                        linux_push_event(win, FLETCH_EV_MOUSE_UP, code, (float)xev.xbutton.x, (float)xev.xbutton.y);
                    }
                    break;
                }
                case MotionNotify:
                    linux_push_event(win, FLETCH_EV_MOUSE_MOVE, 0u, (float)xev.xmotion.x, (float)xev.xmotion.y);
                    break;
                case ConfigureNotify:
                    if (xev.xconfigure.width > 0 && xev.xconfigure.height > 0) {
                        uint32_t nw = (uint32_t)xev.xconfigure.width;
                        uint32_t nh = (uint32_t)xev.xconfigure.height;
                        if (nw != win->width || nh != win->height) {
                            win->width = nw;
                            win->height = nh;
#if FLETCH_HAVE_VK_RENDER
                            win->vk_sc_dirty = 1;
#endif
                            linux_push_event(win, FLETCH_EV_RESIZE, 0u, (float)nw, (float)nh);
                        }
                    }
                    break;
                case ClientMessage:
                    if ((Atom)xev.xclient.data.l[0] == win->x11_wm_delete) {
                        linux_push_event(win, FLETCH_EV_CLOSE, 0u, 0.0f, 0.0f);
                    } else if (xev.xclient.message_type == win->x11_xdnd_enter) {
                        Window src = (Window)xev.xclient.data.l[0];
                        win->x11_xdnd_source = src;
                        win->x11_xdnd_accept = 0;
                        if ((xev.xclient.data.l[1] & 1L) != 0L) {
                            Atom at = None;
                            int af = 0;
                            unsigned long ic = 0ul, ba = 0ul;
                            unsigned char *td = NULL;
                            if (XGetWindowProperty(win->x11_display, src, win->x11_xdnd_type_list, 0L, 1024L, False, AnyPropertyType, &at, &af, &ic, &ba, &td) == Success && td != NULL) {
                                if (af == 32) {
                                    Atom *atoms = (Atom *)td;
                                    for (unsigned long ai = 0ul; ai < ic; ai++) {
                                        if (atoms[ai] == win->x11_uri_list) { win->x11_xdnd_accept = 1; break; }
                                    }
                                }
                                XFree(td);
                            }
                        } else {
                            for (int ai = 2; ai < 5; ai++) {
                                if ((Atom)xev.xclient.data.l[ai] == win->x11_uri_list) { win->x11_xdnd_accept = 1; break; }
                            }
                        }
                    } else if (xev.xclient.message_type == win->x11_xdnd_leave) {
                        win->x11_xdnd_source = None;
                        win->x11_xdnd_accept = 0;
                    } else if (xev.xclient.message_type == win->x11_xdnd_position) {
                        Window src = (Window)xev.xclient.data.l[0];
                        win->x11_xdnd_source = src;
                        XEvent reply;
                        memset(&reply, 0, sizeof(reply));
                        reply.xclient.type = ClientMessage;
                        reply.xclient.display = win->x11_display;
                        reply.xclient.window = src;
                        reply.xclient.message_type = win->x11_xdnd_status;
                        reply.xclient.format = 32;
                        reply.xclient.data.l[0] = (long)win->x11_window;
                        reply.xclient.data.l[1] = win->x11_xdnd_accept ? 1L : 0L;
                        reply.xclient.data.l[2] = 0L;
                        reply.xclient.data.l[3] = 0L;
                        reply.xclient.data.l[4] = win->x11_xdnd_accept ? (long)win->x11_xdnd_action_copy : 0L;
                        XSendEvent(win->x11_display, src, False, NoEventMask, &reply);
                        XFlush(win->x11_display);
                    } else if (xev.xclient.message_type == win->x11_xdnd_drop) {
                        Window src = (Window)xev.xclient.data.l[0];
                        win->x11_xdnd_source = src;
                        if (!win->x11_xdnd_accept) {
                            XEvent fin;
                            memset(&fin, 0, sizeof(fin));
                            fin.xclient.type = ClientMessage;
                            fin.xclient.display = win->x11_display;
                            fin.xclient.window = src;
                            fin.xclient.message_type = win->x11_xdnd_finished;
                            fin.xclient.format = 32;
                            fin.xclient.data.l[0] = (long)win->x11_window;
                            fin.xclient.data.l[1] = 0L;
                            fin.xclient.data.l[2] = 0L;
                            XSendEvent(win->x11_display, src, False, NoEventMask, &fin);
                            XFlush(win->x11_display);
                            win->x11_xdnd_source = None;
                        } else {
                            Time ts = (Time)xev.xclient.data.l[2];
                            if (ts == 0) ts = CurrentTime;
                            XConvertSelection(win->x11_display, win->x11_xdnd_selection, win->x11_uri_list, win->x11_prop_target, win->x11_window, ts);
                            XFlush(win->x11_display);
                        }
                    }
                    break;
                case SelectionNotify:
                    if (xev.xselection.selection == win->x11_xdnd_selection || xev.xselection.property == win->x11_prop_target) {
                        int ok_drop = 0;
                        if (xev.xselection.property == win->x11_prop_target && xev.xselection.property != None) {
                            Atom actual_type = None;
                            int actual_fmt = 0;
                            unsigned long item_count = 0ul, bytes_after = 0ul;
                            unsigned char *data = NULL;
                            if (XGetWindowProperty(win->x11_display, win->x11_window, win->x11_prop_target, 0L, 65536L, False, AnyPropertyType, &actual_type, &actual_fmt, &item_count, &bytes_after, &data) == Success && data != NULL) {
                                if (actual_fmt == 8 && item_count > 0ul) {
                                    uint32_t before = win->drop_count;
                                    linux_queue_uri_list_drops(win, data, (size_t)item_count);
                                    if (win->drop_count > before) ok_drop = 1;
                                }
                                XFree(data);
                            }
                            XDeleteProperty(win->x11_display, win->x11_window, win->x11_prop_target);
                        }
                        if (win->x11_xdnd_source != None) {
                            XEvent fin;
                            memset(&fin, 0, sizeof(fin));
                            fin.xclient.type = ClientMessage;
                            fin.xclient.display = win->x11_display;
                            fin.xclient.window = win->x11_xdnd_source;
                            fin.xclient.message_type = win->x11_xdnd_finished;
                            fin.xclient.format = 32;
                            fin.xclient.data.l[0] = (long)win->x11_window;
                            fin.xclient.data.l[1] = ok_drop ? 1L : 0L;
                            fin.xclient.data.l[2] = ok_drop ? (long)win->x11_xdnd_action_copy : 0L;
                            XSendEvent(win->x11_display, win->x11_xdnd_source, False, NoEventMask, &fin);
                            XFlush(win->x11_display);
                            win->x11_xdnd_source = None;
                        }
                        win->x11_xdnd_accept = 0;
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
        win->ev_head = (win->ev_head + 1u) % FLETCH_LINUX_EV_CAP;
        win->ev_count -= 1u;
        n += 1u;
    }
    return n;
}

int32_t fletch_linux_vk_is_active(uint64_t handle) {
#if FLETCH_HAVE_VK_RENDER
    if (handle == 0u) return 0;
    FletchLinuxWindow *win = (FletchLinuxWindow *)(uintptr_t)handle;
    return (win->vk_ready && !win->vk_lost) ? 1 : 0;
#else
    (void)handle;
    return 0;
#endif
}

static uint64_t fletch_linux_tex_create_impl(uint64_t handle, uint32_t w, uint32_t h, const uint8_t *rgba, size_t len, int is_srgb) {
#if FLETCH_HAVE_VK_RENDER
    if (handle == 0u || w == 0u || h == 0u || rgba == NULL) return 0u;
    FletchLinuxWindow *win = (FletchLinuxWindow *)(uintptr_t)handle;
    if (!win->vk_ready) return 0u;
    if ((size_t)w > SIZE_MAX / 4u || (size_t)h > SIZE_MAX / 4u / (size_t)w) return 0u;
    size_t need = (size_t)w * (size_t)h * 4u;
    if (len < need) return 0u;
    uint32_t slot = 0u;
    if (win->vk_tex_free_len > 0u) {
        slot = win->vk_tex_free[--win->vk_tex_free_len];
    } else {
        if (win->vk_tex_len == win->vk_tex_cap) {
            size_t nc = win->vk_tex_cap == 0u ? 16u : win->vk_tex_cap * 2u;
            FletchVkTexSlot *nt = realloc(win->vk_tex, nc * sizeof(FletchVkTexSlot));
            if (nt == NULL) return 0u;
            memset(nt + win->vk_tex_cap, 0, (nc - win->vk_tex_cap) * sizeof(FletchVkTexSlot));
            win->vk_tex = nt;
            win->vk_tex_cap = nc;
        }
        slot = (uint32_t)win->vk_tex_len++;
        win->vk_tex[slot].gen = 1u;
    }
    FletchVkTexSlot *s = &win->vk_tex[slot];
    s->width = w;
    s->height = h;
    s->mip_levels = 1u;
    s->filter = 0u;
    s->wrap = 0u;
    s->aniso = 0u;
    s->is_srgb = is_srgb ? 1u : 0u;
    s->rt_owned = 0u;
    s->is_depth = 0u;
    s->is_compressed = 0u;
    s->layout = VK_IMAGE_LAYOUT_UNDEFINED;
    if (!vk_create_image(win, w, h, is_srgb ? VK_FORMAT_R8G8B8A8_SRGB : VK_FORMAT_R8G8B8A8_UNORM,
            VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT,
            VK_IMAGE_ASPECT_COLOR_BIT, &s->image, &s->memory, &s->view)) {
        vk_reclaim_tex_slot(win, slot);
        return 0u;
    }
    if (!vk_upload_tex_region(win, s, 0u, 0u, w, h, rgba, len) || !vk_alloc_tex_desc(win, s)) {
        if (s->view != VK_NULL_HANDLE) vkDestroyImageView(win->vk_dev, s->view, NULL);
        if (s->image != VK_NULL_HANDLE) vkDestroyImage(win->vk_dev, s->image, NULL);
        if (s->memory != VK_NULL_HANDLE) vkFreeMemory(win->vk_dev, s->memory, NULL);
        s->view = VK_NULL_HANDLE; s->image = VK_NULL_HANDLE; s->memory = VK_NULL_HANDLE;
        vk_reclaim_tex_slot(win, slot);
        return 0u;
    }
    s->alive = 1u;
    return (uint64_t)slot | ((uint64_t)s->gen << 32u);
#else
    (void)handle; (void)w; (void)h; (void)rgba; (void)len; (void)is_srgb;
    return 0u;
#endif
}

uint64_t fletch_linux_tex_create(uint64_t handle, uint32_t w, uint32_t h, const uint8_t *rgba, size_t len) {
    return fletch_linux_tex_create_impl(handle, w, h, rgba, len, 0);
}

uint64_t fletch_linux_tex_create_srgb(uint64_t handle, uint32_t w, uint32_t h, const uint8_t *rgba, size_t len) {
    return fletch_linux_tex_create_impl(handle, w, h, rgba, len, 1);
}

#if FLETCH_HAVE_VK_RENDER
static VkFormat vk_compressed_fmt(uint32_t fmt) {
    switch (fmt) {
        case 0u: return VK_FORMAT_R8G8B8A8_UNORM;
        case 1u: return VK_FORMAT_R8G8B8A8_SRGB;
        case 2u: return VK_FORMAT_BC3_UNORM_BLOCK;
        case 3u: return VK_FORMAT_BC3_SRGB_BLOCK;
        case 4u: return VK_FORMAT_BC7_UNORM_BLOCK;
        case 5u: return VK_FORMAT_BC7_SRGB_BLOCK;
        case 6u: return VK_FORMAT_ASTC_4x4_UNORM_BLOCK;
        case 7u: return VK_FORMAT_ASTC_4x4_SRGB_BLOCK;
        default: return VK_FORMAT_UNDEFINED;
    }
}
#endif

int32_t fletch_linux_supports_compressed_texture(uint64_t handle, uint32_t fmt) {
#if FLETCH_HAVE_VK_RENDER
    if (handle == 0u || fmt > 7u) return 0;
    FletchLinuxWindow *win = (FletchLinuxWindow *)(uintptr_t)handle;
    if (!win->vk_ready || win->vk_phys == VK_NULL_HANDLE) return 0;
    if (fmt >= 2u && fmt <= 5u && !win->vk_bc_ok) return 0;
    if ((fmt == 6u || fmt == 7u) && !win->vk_astc_ok) return 0;
    VkFormat vf = vk_compressed_fmt(fmt);
    if (vf == VK_FORMAT_UNDEFINED) return 0;
    VkFormatProperties fp;
    vkGetPhysicalDeviceFormatProperties(win->vk_phys, vf, &fp);
    VkFormatFeatureFlags need = VK_FORMAT_FEATURE_SAMPLED_IMAGE_BIT | VK_FORMAT_FEATURE_TRANSFER_DST_BIT;
    return ((fp.optimalTilingFeatures & need) == need) ? 1 : 0;
#else
    (void)handle; (void)fmt;
    return 0;
#endif
}

uint64_t fletch_linux_tex_create_compressed(uint64_t handle, uint32_t w, uint32_t h, uint32_t fmt, uint32_t mip_count, const uint8_t *mip_bytes, size_t total_len, const uint64_t *mip_offsets, size_t offsets_len, const uint64_t *mip_sizes, size_t sizes_len) {
#if FLETCH_HAVE_VK_RENDER
    if (handle == 0u || w == 0u || h == 0u || w > 16384u || h > 16384u || fmt > 7u) return 0u;
    if (mip_count == 0u || mip_count > 16u || mip_bytes == NULL || mip_offsets == NULL || mip_sizes == NULL) return 0u;
    uint32_t max_dim = w > h ? w : h;
    uint32_t max_mips = 1u;
    while (max_dim > 1u) { max_dim >>= 1u; max_mips += 1u; }
    if (mip_count > max_mips) return 0u;
    if (offsets_len < (size_t)mip_count || sizes_len < (size_t)mip_count) return 0u;
    FletchLinuxWindow *win = (FletchLinuxWindow *)(uintptr_t)handle;
    if (!win->vk_ready || !fletch_linux_supports_compressed_texture(handle, fmt)) return 0u;
    uint32_t is_blk = (fmt >= 2u && fmt <= 7u) ? 1u : 0u;
    if (is_blk && (((w & 3u) != 0u) || ((h & 3u) != 0u))) return 0u;
    VkFormat vf = vk_compressed_fmt(fmt);
    size_t stg_offsets[16];
    size_t need_sizes[16];
    size_t stg_total = 0u;
    for (uint32_t lv = 0u; lv < mip_count; lv++) {
        uint32_t mw = (w >> lv) > 0u ? (w >> lv) : 1u;
        uint32_t mh = (h >> lv) > 0u ? (h >> lv) : 1u;
        size_t need = is_blk ? (size_t)((mw + 3u) / 4u) * (size_t)((mh + 3u) / 4u) * 16u : (size_t)mw * (size_t)mh * 4u;
        uint64_t off = mip_offsets[lv];
        uint64_t sz = mip_sizes[lv];
        if (off > (uint64_t)total_len || sz > (uint64_t)total_len - off || sz < (uint64_t)need) return 0u;
        size_t aligned = (stg_total + 15u) & ~(size_t)15u;
        if (aligned < stg_total || aligned > SIZE_MAX - need) return 0u;
        stg_offsets[lv] = aligned;
        need_sizes[lv] = need;
        stg_total = aligned + need;
    }
    if (!vk_ensure_dyn_buf(win, VK_BUFFER_USAGE_TRANSFER_SRC_BIT, 65536u, (VkDeviceSize)stg_total,
            &win->vk_stg_buf, &win->vk_stg_mem, &win->vk_stg_ptr, &win->vk_stg_cap)) {
        return 0u;
    }
    for (uint32_t lv = 0u; lv < mip_count; lv++) {
        memcpy((uint8_t *)win->vk_stg_ptr + stg_offsets[lv], mip_bytes + (size_t)mip_offsets[lv], need_sizes[lv]);
    }
    uint32_t slot = 0u;
    if (win->vk_tex_free_len > 0u) {
        slot = win->vk_tex_free[--win->vk_tex_free_len];
    } else {
        if (win->vk_tex_len == win->vk_tex_cap) {
            size_t nc = win->vk_tex_cap == 0u ? 16u : win->vk_tex_cap * 2u;
            FletchVkTexSlot *nt = realloc(win->vk_tex, nc * sizeof(FletchVkTexSlot));
            if (nt == NULL) return 0u;
            memset(nt + win->vk_tex_cap, 0, (nc - win->vk_tex_cap) * sizeof(FletchVkTexSlot));
            win->vk_tex = nt;
            win->vk_tex_cap = nc;
        }
        slot = (uint32_t)win->vk_tex_len++;
        win->vk_tex[slot].gen = 1u;
    }
    FletchVkTexSlot *s = &win->vk_tex[slot];
    s->width = w; s->height = h; s->mip_levels = mip_count; s->filter = 0u; s->wrap = 0u; s->aniso = 0u;
    s->is_srgb = (fmt == 1u || fmt == 3u || fmt == 5u || fmt == 7u) ? 1u : 0u;
    s->rt_owned = 0u; s->is_depth = 0u; s->is_compressed = (uint8_t)is_blk; s->layout = VK_IMAGE_LAYOUT_UNDEFINED;
    if (!vk_create_image_ex(win, w, h, mip_count, VK_SAMPLE_COUNT_1_BIT, vf,
            VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT,
            VK_IMAGE_ASPECT_COLOR_BIT, &s->image, &s->memory, &s->view)) {
        vk_reclaim_tex_slot(win, slot);
        return 0u;
    }
    VkCommandBuffer cb = vk_begin_once(win);
    if (cb == VK_NULL_HANDLE) {
        vkDestroyImageView(win->vk_dev, s->view, NULL); vkDestroyImage(win->vk_dev, s->image, NULL); vkFreeMemory(win->vk_dev, s->memory, NULL);
        s->view = VK_NULL_HANDLE; s->image = VK_NULL_HANDLE; s->memory = VK_NULL_HANDLE;
        vk_reclaim_tex_slot(win, slot);
        return 0u;
    }
    vk_transition_image_ex(cb, s->image, VK_IMAGE_ASPECT_COLOR_BIT, 0u, mip_count, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
    for (uint32_t lv = 0u; lv < mip_count; lv++) {
        uint32_t mw = (w >> lv) > 0u ? (w >> lv) : 1u;
        uint32_t mh = (h >> lv) > 0u ? (h >> lv) : 1u;
        VkBufferImageCopy reg = {
            .bufferOffset = (VkDeviceSize)stg_offsets[lv],
            .imageSubresource = { .aspectMask = VK_IMAGE_ASPECT_COLOR_BIT, .mipLevel = lv, .baseArrayLayer = 0u, .layerCount = 1u },
            .imageOffset = { .x = 0, .y = 0, .z = 0 },
            .imageExtent = { .width = mw, .height = mh, .depth = 1u },
        };
        vkCmdCopyBufferToImage(cb, win->vk_stg_buf, s->image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1u, &reg);
    }
    vk_transition_image_ex(cb, s->image, VK_IMAGE_ASPECT_COLOR_BIT, 0u, mip_count, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
    if (vk_end_once(win, cb) <= 0 || !vk_alloc_tex_desc(win, s)) {
        vkDestroyImageView(win->vk_dev, s->view, NULL); vkDestroyImage(win->vk_dev, s->image, NULL); vkFreeMemory(win->vk_dev, s->memory, NULL);
        s->view = VK_NULL_HANDLE; s->image = VK_NULL_HANDLE; s->memory = VK_NULL_HANDLE;
        vk_reclaim_tex_slot(win, slot);
        return 0u;
    }
    s->layout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
    s->alive = 1u;
    return (uint64_t)slot | ((uint64_t)s->gen << 32u);
#else
    (void)handle; (void)w; (void)h; (void)fmt; (void)mip_count; (void)mip_bytes; (void)total_len; (void)mip_offsets; (void)offsets_len; (void)mip_sizes; (void)sizes_len;
    return 0u;
#endif
}

#if FLETCH_HAVE_VK_RENDER
static void vk_unbind_view_from_shared_descs(FletchLinuxWindow *win, VkImageView old_view) {
    if (old_view == VK_NULL_HANDLE || win->vk_white.view == VK_NULL_HANDLE) return;
    VkDescriptorImageInfo wi = {
        .sampler = win->vk_samplers[0],
        .imageView = win->vk_white.view,
        .imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
    };
    VkWriteDescriptorSet ws[12];
    uint32_t wn = 0u;
    VkDescriptorImageInfo di = {
        .sampler = win->vk_shadow_sampler,
        .imageView = win->vk_dummy_shadow_view,
        .imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
    };
    if (win->vk_env_desc != VK_NULL_HANDLE) {
        if (win->bound_pbr_normal_view == old_view) {
            ws[wn++] = (VkWriteDescriptorSet){ .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = win->vk_env_desc, .dstBinding = 4u, .descriptorCount = 1u, .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, .pImageInfo = &wi };
            win->bound_pbr_normal_view = win->vk_white.view;
            win->bound_pbr_normal_samp = win->vk_samplers[0];
        }
        if (win->bound_pbr_mr_view == old_view) {
            ws[wn++] = (VkWriteDescriptorSet){ .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = win->vk_env_desc, .dstBinding = 5u, .descriptorCount = 1u, .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, .pImageInfo = &wi };
            win->bound_pbr_mr_view = win->vk_white.view;
            win->bound_pbr_mr_samp = win->vk_samplers[0];
        }
        if (win->bound_pbr_em_view == old_view) {
            ws[wn++] = (VkWriteDescriptorSet){ .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = win->vk_env_desc, .dstBinding = 6u, .descriptorCount = 1u, .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, .pImageInfo = &wi };
            win->bound_pbr_em_view = win->vk_white.view;
            win->bound_pbr_em_samp = win->vk_samplers[0];
        }
        static const uint32_t abind_hi[5] = { 8u, 10u, 11u, 12u, 13u };
        for (uint32_t ai = 0u; ai < 5u; ai++) {
            if (win->bound_c3d_aux_view[ai] == old_view) {
                ws[wn++] = (VkWriteDescriptorSet){ .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = win->vk_env_desc, .dstBinding = abind_hi[ai], .descriptorCount = 1u, .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, .pImageInfo = &wi };
                win->bound_c3d_aux_view[ai] = win->vk_white.view;
                win->bound_c3d_aux_samp[ai] = win->vk_samplers[0];
            }
        }
        if (win->bound_c3d_sdepth_view == old_view && win->vk_dummy_shadow_view != VK_NULL_HANDLE) {
            ws[wn++] = (VkWriteDescriptorSet){ .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = win->vk_env_desc, .dstBinding = 9u, .descriptorCount = 1u, .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, .pImageInfo = &di };
            win->bound_c3d_sdepth_view = win->vk_dummy_shadow_view;
        }
    }
    if (win->vk_sh_desc != VK_NULL_HANDLE && win->bound_sh_view == old_view) {
        ws[wn++] = (VkWriteDescriptorSet){ .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = win->vk_sh_desc, .dstBinding = 2u, .descriptorCount = 1u, .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, .pImageInfo = &wi };
        win->bound_sh_view = win->vk_white.view;
        win->bound_sh_samp = win->vk_samplers[0];
    }
    if (win->vk_sh_desc != VK_NULL_HANDLE && win->bound_sh_depth_view == old_view && win->vk_dummy_shadow_view != VK_NULL_HANDLE) {
        ws[wn++] = (VkWriteDescriptorSet){ .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = win->vk_sh_desc, .dstBinding = 3u, .descriptorCount = 1u, .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, .pImageInfo = &di };
        win->bound_sh_depth_view = win->vk_dummy_shadow_view;
    }
    if (wn > 0u) vkUpdateDescriptorSets(win->vk_dev, wn, ws, 0u, NULL);
}
#endif

int32_t fletch_linux_tex_update(uint64_t handle, uint32_t slot, uint32_t gen, const uint8_t *rgba, size_t len) {
#if FLETCH_HAVE_VK_RENDER
    if (handle == 0u || gen == 0u || rgba == NULL) return 0;
    FletchLinuxWindow *win = (FletchLinuxWindow *)(uintptr_t)handle;
    if (!win->vk_ready || slot >= win->vk_tex_len) return 0;
    FletchVkTexSlot *s = &win->vk_tex[slot];
    if (!s->alive || s->gen != gen || s->rt_owned || s->is_depth || s->is_compressed) return 0;
    return vk_upload_tex_region(win, s, 0u, 0u, s->width, s->height, rgba, len);
#else
    (void)handle; (void)slot; (void)gen; (void)rgba; (void)len;
    return 0;
#endif
}

int32_t fletch_linux_tex_update_rec(uint64_t handle, uint32_t slot, uint32_t gen, uint32_t x, uint32_t y, uint32_t w, uint32_t h, const uint8_t *rgba, size_t len) {
#if FLETCH_HAVE_VK_RENDER
    if (handle == 0u || gen == 0u || rgba == NULL || w == 0u || h == 0u) return 0;
    FletchLinuxWindow *win = (FletchLinuxWindow *)(uintptr_t)handle;
    if (!win->vk_ready || slot >= win->vk_tex_len) return 0;
    FletchVkTexSlot *s = &win->vk_tex[slot];
    if (!s->alive || s->gen != gen || s->rt_owned || s->is_depth || s->is_compressed) return 0;
    return vk_upload_tex_region(win, s, x, y, w, h, rgba, len);
#else
    (void)handle; (void)slot; (void)gen; (void)x; (void)y; (void)w; (void)h; (void)rgba; (void)len;
    return 0;
#endif
}

void fletch_linux_tex_set_filter(uint64_t handle, uint32_t slot, uint32_t gen, uint32_t filter) {
#if FLETCH_HAVE_VK_RENDER
    if (handle == 0u || gen == 0u) return;
    FletchLinuxWindow *win = (FletchLinuxWindow *)(uintptr_t)handle;
    if (!win->vk_ready || slot >= win->vk_tex_len) return;
    FletchVkTexSlot *s = &win->vk_tex[slot];
    if (!s->alive || s->gen != gen || s->is_depth) return;
    s->filter = (uint8_t)(filter <= 2u ? filter : 1u);
    vk_update_tex_desc(win, s);
#else
    (void)handle; (void)slot; (void)gen; (void)filter;
#endif
}

int32_t fletch_linux_tex_gen_mipmaps(uint64_t handle, uint32_t slot, uint32_t gen) {
#if FLETCH_HAVE_VK_RENDER
    if (handle == 0u || gen == 0u) return 0;
    FletchLinuxWindow *win = (FletchLinuxWindow *)(uintptr_t)handle;
    if (!win->vk_ready || slot >= win->vk_tex_len) return 0;
    FletchVkTexSlot *s = &win->vk_tex[slot];
    if (!s->alive || s->gen != gen || s->image == VK_NULL_HANDLE || s->rt_owned || s->is_depth) return 0;
    if (s->is_compressed) return (s->mip_levels > 1u) ? 1 : 0;
    if (s->width <= 1u && s->height <= 1u) return 1;
    uint32_t max_dim = s->width > s->height ? s->width : s->height;
    uint32_t mips = 1u;
    while (max_dim > 1u) { max_dim >>= 1u; mips += 1u; }
    if (s->mip_levels >= mips) return 1;
    if (vkDeviceWaitIdle(win->vk_dev) == VK_ERROR_DEVICE_LOST) {
        win->vk_ready = 0;
        win->vk_lost = 1;
        return 0;
    }
    VkImage new_img = VK_NULL_HANDLE;
    VkDeviceMemory new_mem = VK_NULL_HANDLE;
    VkImageView new_view = VK_NULL_HANDLE;
    if (!vk_create_image_ex(win, s->width, s->height, mips, VK_SAMPLE_COUNT_1_BIT,
            s->is_srgb ? VK_FORMAT_R8G8B8A8_SRGB : VK_FORMAT_R8G8B8A8_UNORM,
            VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_SAMPLED_BIT,
            VK_IMAGE_ASPECT_COLOR_BIT, &new_img, &new_mem, &new_view)) {
        return 0;
    }
    VkCommandBuffer cb = vk_begin_once(win);
    if (cb == VK_NULL_HANDLE) {
        vkDestroyImageView(win->vk_dev, new_view, NULL);
        vkDestroyImage(win->vk_dev, new_img, NULL);
        vkFreeMemory(win->vk_dev, new_mem, NULL);
        return 0;
    }
    vk_transition_image_ex(cb, s->image, VK_IMAGE_ASPECT_COLOR_BIT, 0u, 1u, s->layout, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);
    vk_transition_image_ex(cb, new_img, VK_IMAGE_ASPECT_COLOR_BIT, 0u, mips, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
    VkImageCopy cp = {
        .srcSubresource = { .aspectMask = VK_IMAGE_ASPECT_COLOR_BIT, .mipLevel = 0u, .baseArrayLayer = 0u, .layerCount = 1u },
        .dstSubresource = { .aspectMask = VK_IMAGE_ASPECT_COLOR_BIT, .mipLevel = 0u, .baseArrayLayer = 0u, .layerCount = 1u },
        .extent = { .width = s->width, .height = s->height, .depth = 1u },
    };
    vkCmdCopyImage(cb, s->image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, new_img, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1u, &cp);
    int32_t mw = (int32_t)s->width;
    int32_t mh = (int32_t)s->height;
    for (uint32_t lv = 1u; lv < mips; lv++) {
        vk_transition_image_ex(cb, new_img, VK_IMAGE_ASPECT_COLOR_BIT, lv - 1u, 1u, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);
        int32_t nw = mw > 1 ? mw / 2 : 1;
        int32_t nh = mh > 1 ? mh / 2 : 1;
        VkImageBlit blit = {
            .srcSubresource = { .aspectMask = VK_IMAGE_ASPECT_COLOR_BIT, .mipLevel = lv - 1u, .baseArrayLayer = 0u, .layerCount = 1u },
            .srcOffsets = { { 0, 0, 0 }, { mw, mh, 1 } },
            .dstSubresource = { .aspectMask = VK_IMAGE_ASPECT_COLOR_BIT, .mipLevel = lv, .baseArrayLayer = 0u, .layerCount = 1u },
            .dstOffsets = { { 0, 0, 0 }, { nw, nh, 1 } },
        };
        vkCmdBlitImage(cb, new_img, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, new_img, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1u, &blit, VK_FILTER_LINEAR);
        vk_transition_image_ex(cb, new_img, VK_IMAGE_ASPECT_COLOR_BIT, lv - 1u, 1u, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
        mw = nw; mh = nh;
    }
    vk_transition_image_ex(cb, new_img, VK_IMAGE_ASPECT_COLOR_BIT, mips - 1u, 1u, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
    int mip_ok = vk_end_once(win, cb);
    if (mip_ok <= 0) {
        if (mip_ok != 0) s->layout = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
        vkDestroyImageView(win->vk_dev, new_view, NULL);
        vkDestroyImage(win->vk_dev, new_img, NULL);
        vkFreeMemory(win->vk_dev, new_mem, NULL);
        return 0;
    }
    vk_unbind_view_from_shared_descs(win, s->view);
    vkDestroyImageView(win->vk_dev, s->view, NULL);
    vkDestroyImage(win->vk_dev, s->image, NULL);
    vkFreeMemory(win->vk_dev, s->memory, NULL);
    s->image = new_img; s->memory = new_mem; s->view = new_view;
    s->mip_levels = mips;
    s->layout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
    vk_update_tex_desc(win, s);
    return 1;
#else
    (void)handle; (void)slot; (void)gen;
    return 0;
#endif
}

void fletch_linux_tex_set_wrap(uint64_t handle, uint32_t slot, uint32_t gen, uint32_t wrap) {
#if FLETCH_HAVE_VK_RENDER
    if (handle == 0u || gen == 0u) return;
    FletchLinuxWindow *win = (FletchLinuxWindow *)(uintptr_t)handle;
    if (!win->vk_ready || slot >= win->vk_tex_len) return;
    FletchVkTexSlot *s = &win->vk_tex[slot];
    if (!s->alive || s->gen != gen) return;
    s->wrap = (uint8_t)(wrap ? 1u : 0u);
    vk_update_tex_desc(win, s);
#else
    (void)handle; (void)slot; (void)gen; (void)wrap;
#endif
}

void fletch_linux_tex_set_anisotropy(uint64_t handle, uint32_t slot, uint32_t gen, uint32_t aniso) {
#if FLETCH_HAVE_VK_RENDER
    if (handle == 0u || gen == 0u) return;
    FletchLinuxWindow *win = (FletchLinuxWindow *)(uintptr_t)handle;
    if (!win->vk_ready || slot >= win->vk_tex_len) return;
    FletchVkTexSlot *s = &win->vk_tex[slot];
    if (!s->alive || s->gen != gen || s->is_depth) return;
    s->aniso = (uint8_t)vk_aniso_bucket(aniso);
    vk_update_tex_desc(win, s);
#else
    (void)handle; (void)slot; (void)gen; (void)aniso;
#endif
}

static int32_t vk_tex_destroy_internal(uint64_t handle, uint32_t slot, uint32_t gen, int32_t allow_rt_owned) {
#if FLETCH_HAVE_VK_RENDER
    if (handle == 0u || gen == 0u) return 0;
    FletchLinuxWindow *win = (FletchLinuxWindow *)(uintptr_t)handle;
    if (!win->vk_ready || slot >= win->vk_tex_len) return 0;
    FletchVkTexSlot *s = &win->vk_tex[slot];
    if (!s->alive || s->gen != gen || (!allow_rt_owned && s->rt_owned)) return 0;
    if (vkDeviceWaitIdle(win->vk_dev) == VK_ERROR_DEVICE_LOST) {
        win->vk_ready = 0;
        win->vk_lost = 1;
    }
    vk_unbind_view_from_shared_descs(win, s->view);
    if (win->pbr_normal_slot == slot && win->pbr_normal_gen == gen) { win->pbr_normal_slot = 0u; win->pbr_normal_gen = 0u; }
    if (win->pbr_mr_slot == slot && win->pbr_mr_gen == gen) { win->pbr_mr_slot = 0u; win->pbr_mr_gen = 0u; }
    if (win->pbr_em_slot == slot && win->pbr_em_gen == gen) { win->pbr_em_slot = 0u; win->pbr_em_gen = 0u; }
    if (s->desc != VK_NULL_HANDLE) { vkFreeDescriptorSets(win->vk_dev, win->vk_desc_pool, 1u, &s->desc); s->desc = VK_NULL_HANDLE; }
    if (s->view != VK_NULL_HANDLE) { vkDestroyImageView(win->vk_dev, s->view, NULL); s->view = VK_NULL_HANDLE; }
    if (s->image != VK_NULL_HANDLE) { vkDestroyImage(win->vk_dev, s->image, NULL); s->image = VK_NULL_HANDLE; }
    if (s->memory != VK_NULL_HANDLE) { vkFreeMemory(win->vk_dev, s->memory, NULL); s->memory = VK_NULL_HANDLE; }
    s->alive = 0u;
    s->rt_owned = 0u;
    s->is_depth = 0u;
    s->is_compressed = 0u;
    s->aniso = 0u;
    s->is_srgb = 0u;
    s->mip_levels = 0u;
    s->gen = (s->gen == 0xFFFFFFFFu) ? 1u : s->gen + 1u;
    if (win->vk_tex_free_len == win->vk_tex_free_cap) {
        size_t nc = win->vk_tex_free_cap == 0u ? 16u : win->vk_tex_free_cap * 2u;
        uint32_t *nf = realloc(win->vk_tex_free, nc * sizeof(uint32_t));
        if (nf != NULL) { win->vk_tex_free = nf; win->vk_tex_free_cap = nc; }
    }
    if (win->vk_tex_free_len < win->vk_tex_free_cap) win->vk_tex_free[win->vk_tex_free_len++] = slot;
    return win->vk_lost ? 0 : 1;
#else
    (void)handle; (void)slot; (void)gen; (void)allow_rt_owned;
    return 0;
#endif
}

int32_t fletch_linux_tex_destroy(uint64_t handle, uint32_t slot, uint32_t gen) {
    return vk_tex_destroy_internal(handle, slot, gen, 0);
}

int32_t fletch_linux_tex_valid(uint64_t handle, uint32_t slot, uint32_t gen) {
#if FLETCH_HAVE_VK_RENDER
    if (handle == 0u || gen == 0u) return 0;
    FletchLinuxWindow *win = (FletchLinuxWindow *)(uintptr_t)handle;
    if (!win->vk_ready || slot >= win->vk_tex_len) return 0;
    return (win->vk_tex[slot].alive && win->vk_tex[slot].gen == gen) ? 1 : 0;
#else
    (void)handle; (void)slot; (void)gen;
    return 0;
#endif
}

uint64_t fletch_linux_rt_create(uint64_t handle, uint32_t w, uint32_t h) {
    return fletch_linux_rt_create_ex(handle, w, h, 1u, 0);
}

uint64_t fletch_linux_rt_create_msaa(uint64_t handle, uint32_t w, uint32_t h, uint32_t samples) {
    return fletch_linux_rt_create_ex(handle, w, h, samples, 0);
}

uint64_t fletch_linux_rt_create_ex(uint64_t handle, uint32_t w, uint32_t h, uint32_t samples, int32_t hdr) {
#if FLETCH_HAVE_VK_RENDER
    if (handle == 0u || w == 0u || h == 0u) return 0u;
    FletchLinuxWindow *win = (FletchLinuxWindow *)(uintptr_t)handle;
    if (!win->vk_ready) return 0u;
    int use_hdr = (hdr != 0 && win->vk_hdr_ok && win->vk_rp_hdr_load != VK_NULL_HANDLE);
    VkFormat color_fmt = use_hdr ? VK_FORMAT_R16G16B16A16_SFLOAT : VK_FORMAT_R8G8B8A8_UNORM;
    int msaa_pipes_ok = use_hdr
        ? (win->vk_rp_hdr_msaa_clear != VK_NULL_HANDLE && win->vk_rp_hdr_msaa_load != VK_NULL_HANDLE &&
           win->vk_pipe2d_msaa_hdr[0] != VK_NULL_HANDLE && win->vk_pipe3d_msaa_hdr[0] != VK_NULL_HANDLE &&
           win->vk_pipe3d_inst_msaa_hdr[0] != VK_NULL_HANDLE && win->vk_pipe_sky_msaa_hdr != VK_NULL_HANDLE)
        : (win->vk_rp_msaa_clear != VK_NULL_HANDLE && win->vk_rp_msaa_load != VK_NULL_HANDLE);
    uint32_t msaa = (samples >= 2u && win->vk_msaa_max > VK_SAMPLE_COUNT_1_BIT && msaa_pipes_ok) ? (uint32_t)win->vk_msaa_max : 1u;

    uint32_t tslot = 0u;
    if (win->vk_tex_free_len > 0u) tslot = win->vk_tex_free[--win->vk_tex_free_len];
    else {
        if (win->vk_tex_len == win->vk_tex_cap) {
            size_t nc = win->vk_tex_cap == 0u ? 16u : win->vk_tex_cap * 2u;
            FletchVkTexSlot *nt = realloc(win->vk_tex, nc * sizeof(FletchVkTexSlot));
            if (nt == NULL) return 0u;
            memset(nt + win->vk_tex_cap, 0, (nc - win->vk_tex_cap) * sizeof(FletchVkTexSlot));
            win->vk_tex = nt; win->vk_tex_cap = nc;
        }
        tslot = (uint32_t)win->vk_tex_len++;
        win->vk_tex[tslot].gen = 1u;
    }
    FletchVkTexSlot *ts = &win->vk_tex[tslot];
    ts->width = w; ts->height = h; ts->mip_levels = 1u; ts->filter = use_hdr ? 1u : 0u; ts->wrap = 0u; ts->aniso = 0u; ts->is_srgb = 0u; ts->is_compressed = 0u; ts->rt_owned = 1u; ts->is_depth = 0u; ts->layout = VK_IMAGE_LAYOUT_UNDEFINED;
    if (!vk_create_image(win, w, h, color_fmt,
            VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT,
            VK_IMAGE_ASPECT_COLOR_BIT, &ts->image, &ts->memory, &ts->view)) {
        ts->rt_owned = 0u;
        vk_reclaim_tex_slot(win, tslot);
        return 0u;
    }
    if (!vk_alloc_tex_desc(win, ts)) {
        ts->alive = 1u;
        (void)vk_tex_destroy_internal(handle, tslot, ts->gen, 1);
        return 0u;
    }
    ts->alive = 1u;

    VkImageUsageFlags d_usage = VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT | (win->vk_depth_sampled_ok ? VK_IMAGE_USAGE_SAMPLED_BIT : 0u);
    VkImage d_img = VK_NULL_HANDLE;
    VkDeviceMemory d_mem = VK_NULL_HANDLE;
    VkImageView d_view = VK_NULL_HANDLE;
    if (!vk_create_image(win, w, h, win->vk_depth_fmt, d_usage, VK_IMAGE_ASPECT_DEPTH_BIT, &d_img, &d_mem, &d_view)) {
        (void)vk_tex_destroy_internal(handle, tslot, ts->gen, 1);
        return 0u;
    }

    uint32_t dslot = 0u;
    uint32_t dgen = 0u;
    if (win->vk_depth_sampled_ok) {
        if (win->vk_tex_free_len > 0u) dslot = win->vk_tex_free[--win->vk_tex_free_len];
        else {
            if (win->vk_tex_len == win->vk_tex_cap) {
                size_t nc = win->vk_tex_cap == 0u ? 16u : win->vk_tex_cap * 2u;
                FletchVkTexSlot *nt = realloc(win->vk_tex, nc * sizeof(FletchVkTexSlot));
                if (nt == NULL) {
                    vkDestroyImageView(win->vk_dev, d_view, NULL);
                    vkDestroyImage(win->vk_dev, d_img, NULL);
                    vkFreeMemory(win->vk_dev, d_mem, NULL);
                    (void)vk_tex_destroy_internal(handle, tslot, ts->gen, 1);
                    return 0u;
                }
                memset(nt + win->vk_tex_cap, 0, (nc - win->vk_tex_cap) * sizeof(FletchVkTexSlot));
                win->vk_tex = nt; win->vk_tex_cap = nc;
            }
            dslot = (uint32_t)win->vk_tex_len++;
            win->vk_tex[dslot].gen = 1u;
        }
        ts = &win->vk_tex[tslot];
        FletchVkTexSlot *ds = &win->vk_tex[dslot];
        ds->image = d_img; ds->memory = d_mem; ds->view = d_view;
        ds->width = w; ds->height = h; ds->mip_levels = 1u;
        ds->filter = 0u; ds->wrap = 0u; ds->aniso = 0u; ds->is_srgb = 0u; ds->is_compressed = 0u; ds->rt_owned = 1u; ds->is_depth = 1u;
        ds->layout = VK_IMAGE_LAYOUT_UNDEFINED;
        ds->alive = 1u;
        if (!vk_alloc_tex_desc(win, ds)) {
            (void)vk_tex_destroy_internal(handle, dslot, ds->gen, 1);
            (void)vk_tex_destroy_internal(handle, tslot, ts->gen, 1);
            return 0u;
        }
        dgen = ds->gen;
    }

    VkCommandBuffer cb = vk_begin_once(win);
    if (cb == VK_NULL_HANDLE) {
        if (dgen != 0u) (void)vk_tex_destroy_internal(handle, dslot, dgen, 1);
        else { vkDestroyImageView(win->vk_dev, d_view, NULL); vkDestroyImage(win->vk_dev, d_img, NULL); vkFreeMemory(win->vk_dev, d_mem, NULL); }
        (void)vk_tex_destroy_internal(handle, tslot, win->vk_tex[tslot].gen, 1);
        return 0u;
    }
    ts = &win->vk_tex[tslot];
    vk_transition_image(cb, ts->image, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
    if (win->vk_depth_sampled_ok) {
        vk_transition_image_ex(cb, d_img, vk_depth_barrier_aspect(win), 0u, 1u,
            VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
    }
    int rt_ok = vk_end_once(win, cb);
    if (rt_ok <= 0) {
        if (dgen != 0u) (void)vk_tex_destroy_internal(handle, dslot, dgen, 1);
        else { vkDestroyImageView(win->vk_dev, d_view, NULL); vkDestroyImage(win->vk_dev, d_img, NULL); vkFreeMemory(win->vk_dev, d_mem, NULL); }
        (void)vk_tex_destroy_internal(handle, tslot, win->vk_tex[tslot].gen, 1);
        return 0u;
    }
    ts->layout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
    if (dgen != 0u) win->vk_tex[dslot].layout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;

    uint32_t rslot = 0u;
    if (win->vk_rt_free_len > 0u) rslot = win->vk_rt_free[--win->vk_rt_free_len];
    else {
        if (win->vk_rt_len == win->vk_rt_cap) {
            size_t nc = win->vk_rt_cap == 0u ? 8u : win->vk_rt_cap * 2u;
            FletchVkRtSlot *nr = realloc(win->vk_rt, nc * sizeof(FletchVkRtSlot));
            if (nr == NULL) {
                if (dgen != 0u) (void)vk_tex_destroy_internal(handle, dslot, dgen, 1);
                else { vkDestroyImageView(win->vk_dev, d_view, NULL); vkDestroyImage(win->vk_dev, d_img, NULL); vkFreeMemory(win->vk_dev, d_mem, NULL); }
                (void)vk_tex_destroy_internal(handle, tslot, win->vk_tex[tslot].gen, 1);
                return 0u;
            }
            memset(nr + win->vk_rt_cap, 0, (nc - win->vk_rt_cap) * sizeof(FletchVkRtSlot));
            win->vk_rt = nr; win->vk_rt_cap = nc;
        }
        rslot = (uint32_t)win->vk_rt_len++;
        win->vk_rt[rslot].gen = 1u;
    }
    FletchVkRtSlot *rt = &win->vk_rt[rslot];
    rt->depth_img = d_img;
    rt->depth_mem = (dgen != 0u) ? VK_NULL_HANDLE : d_mem;
    rt->depth_view = d_view;
    rt->depth_layout = win->vk_depth_sampled_ok ? VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL : VK_IMAGE_LAYOUT_UNDEFINED;
    rt->msaa_depth_layout = VK_IMAGE_LAYOUT_UNDEFINED;
    rt->msaa_color_layout = VK_IMAGE_LAYOUT_UNDEFINED;
    rt->depth_res_fb = VK_NULL_HANDLE;
    rt->depth_res_desc = VK_NULL_HANDLE;
    rt->fb = VK_NULL_HANDLE;
    rt->tex_slot = tslot; rt->tex_gen = win->vk_tex[tslot].gen;
    rt->depth_tex_slot = dslot; rt->depth_tex_gen = dgen;
    rt->hdr = use_hdr ? 1u : 0u;
    rt->width = w; rt->height = h; rt->pending_clear = 1;
    rt->msaa_samples = 1u;
    memset(rt->clear_rgba, 0, 4u);

    VkRenderPass rp_1x = use_hdr ? win->vk_rp_hdr_load : win->vk_rp_load;
    VkRenderPass rp_ms = use_hdr ? win->vk_rp_hdr_msaa_load : win->vk_rp_msaa_load;
    if (msaa > 1u) {
        int can_sample_msaa_d = 0;
        if (win->vk_depth_fmt == VK_FORMAT_D32_SFLOAT && win->vk_depth_res_pipe != VK_NULL_HANDLE &&
            win->vk_depth_res_dsl != VK_NULL_HANDLE) {
            VkImageFormatProperties ifp;
            if (vkGetPhysicalDeviceImageFormatProperties(win->vk_phys, win->vk_depth_fmt, VK_IMAGE_TYPE_2D,
                    VK_IMAGE_TILING_OPTIMAL,
                    VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT, 0u, &ifp) == VK_SUCCESS &&
                (ifp.sampleCounts & win->vk_msaa_max) != 0u) {
                can_sample_msaa_d = 1;
            }
        }
        VkImageUsageFlags md_usage = VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT | (can_sample_msaa_d ? VK_IMAGE_USAGE_SAMPLED_BIT : 0u);
        if (vk_create_image_ex(win, w, h, 1u, win->vk_msaa_max, color_fmt,
                VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT,
                VK_IMAGE_ASPECT_COLOR_BIT, &rt->msaa_color_img, &rt->msaa_color_mem, &rt->msaa_color_view) &&
            vk_create_image_ex(win, w, h, 1u, win->vk_msaa_max, win->vk_depth_fmt,
                md_usage, VK_IMAGE_ASPECT_DEPTH_BIT, &rt->msaa_depth_img, &rt->msaa_depth_mem, &rt->msaa_depth_view)) {
            VkImageView views[2] = { rt->msaa_color_view, rt->msaa_depth_view };
            VkFramebufferCreateInfo fbci = {
                .sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO,
                .renderPass = rp_ms,
                .attachmentCount = 2u,
                .pAttachments = views,
                .width = w,
                .height = h,
                .layers = 1u,
            };
            if (vkCreateFramebuffer(win->vk_dev, &fbci, NULL, &rt->fb) == VK_SUCCESS) {
                rt->msaa_samples = msaa;
                if (can_sample_msaa_d) {
                    VkFramebufferCreateInfo dr_fbci = {
                        .sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO,
                        .renderPass = win->vk_rp_shadow_clear,
                        .attachmentCount = 1u,
                        .pAttachments = &rt->depth_view,
                        .width = w,
                        .height = h,
                        .layers = 1u,
                    };
                    VkDescriptorSetAllocateInfo dr_dsai = {
                        .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO,
                        .descriptorPool = win->vk_desc_pool,
                        .descriptorSetCount = 1u,
                        .pSetLayouts = &win->vk_depth_res_dsl,
                    };
                    if (vkCreateFramebuffer(win->vk_dev, &dr_fbci, NULL, &rt->depth_res_fb) == VK_SUCCESS &&
                        vkAllocateDescriptorSets(win->vk_dev, &dr_dsai, &rt->depth_res_desc) == VK_SUCCESS) {
                        VkDescriptorImageInfo dr_ii = {
                            .sampler = win->vk_shadow_sampler,
                            .imageView = rt->msaa_depth_view,
                            .imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
                        };
                        VkWriteDescriptorSet dr_w = {
                            .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,
                            .dstSet = rt->depth_res_desc,
                            .dstBinding = 0u,
                            .descriptorCount = 1u,
                            .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,
                            .pImageInfo = &dr_ii,
                        };
                        vkUpdateDescriptorSets(win->vk_dev, 1u, &dr_w, 0u, NULL);
                    } else {
                        if (rt->depth_res_fb != VK_NULL_HANDLE) { vkDestroyFramebuffer(win->vk_dev, rt->depth_res_fb, NULL); rt->depth_res_fb = VK_NULL_HANDLE; }
                        if (rt->depth_res_desc != VK_NULL_HANDLE) { vkFreeDescriptorSets(win->vk_dev, win->vk_desc_pool, 1u, &rt->depth_res_desc); rt->depth_res_desc = VK_NULL_HANDLE; }
                    }
                }
            }
        }
        if (rt->fb == VK_NULL_HANDLE) {
            if (rt->msaa_depth_view != VK_NULL_HANDLE) { vkDestroyImageView(win->vk_dev, rt->msaa_depth_view, NULL); rt->msaa_depth_view = VK_NULL_HANDLE; }
            if (rt->msaa_depth_img != VK_NULL_HANDLE) { vkDestroyImage(win->vk_dev, rt->msaa_depth_img, NULL); rt->msaa_depth_img = VK_NULL_HANDLE; }
            if (rt->msaa_depth_mem != VK_NULL_HANDLE) { vkFreeMemory(win->vk_dev, rt->msaa_depth_mem, NULL); rt->msaa_depth_mem = VK_NULL_HANDLE; }
            if (rt->msaa_color_view != VK_NULL_HANDLE) { vkDestroyImageView(win->vk_dev, rt->msaa_color_view, NULL); rt->msaa_color_view = VK_NULL_HANDLE; }
            if (rt->msaa_color_img != VK_NULL_HANDLE) { vkDestroyImage(win->vk_dev, rt->msaa_color_img, NULL); rt->msaa_color_img = VK_NULL_HANDLE; }
            if (rt->msaa_color_mem != VK_NULL_HANDLE) { vkFreeMemory(win->vk_dev, rt->msaa_color_mem, NULL); rt->msaa_color_mem = VK_NULL_HANDLE; }
        }
    }
    if (rt->fb == VK_NULL_HANDLE) {
        VkImageView views[2] = { win->vk_tex[tslot].view, rt->depth_view };
        VkFramebufferCreateInfo fbci = {
            .sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO,
            .renderPass = rp_1x,
            .attachmentCount = 2u,
            .pAttachments = views,
            .width = w,
            .height = h,
            .layers = 1u,
        };
        if (vkCreateFramebuffer(win->vk_dev, &fbci, NULL, &rt->fb) != VK_SUCCESS) {
            if (dgen != 0u) {
                rt->depth_img = VK_NULL_HANDLE; rt->depth_mem = VK_NULL_HANDLE; rt->depth_view = VK_NULL_HANDLE;
                (void)vk_tex_destroy_internal(handle, dslot, dgen, 1);
            } else {
                vkDestroyImageView(win->vk_dev, rt->depth_view, NULL); rt->depth_view = VK_NULL_HANDLE;
                vkDestroyImage(win->vk_dev, rt->depth_img, NULL); rt->depth_img = VK_NULL_HANDLE;
                vkFreeMemory(win->vk_dev, rt->depth_mem, NULL); rt->depth_mem = VK_NULL_HANDLE;
            }
            (void)vk_tex_destroy_internal(handle, tslot, win->vk_tex[tslot].gen, 1);
            vk_reclaim_rt_slot(win, rslot);
            return 0u;
        }
    }
    rt->alive = 1u;
    return (uint64_t)rslot | ((uint64_t)rt->gen << 32u);
#else
    (void)handle; (void)w; (void)h; (void)samples; (void)hdr;
    return 0u;
#endif
}

uint64_t fletch_linux_rt_depth_tex_packed(uint64_t handle, uint32_t rt_slot, uint32_t rt_gen) {
#if FLETCH_HAVE_VK_RENDER
    if (handle == 0u || rt_gen == 0u) return 0u;
    FletchLinuxWindow *win = (FletchLinuxWindow *)(uintptr_t)handle;
    if (!win->vk_ready || rt_slot >= win->vk_rt_len) return 0u;
    FletchVkRtSlot *rt = &win->vk_rt[rt_slot];
    if (!rt->alive || rt->gen != rt_gen || rt->depth_tex_gen == 0u) return 0u;
    return (uint64_t)rt->depth_tex_slot | ((uint64_t)rt->depth_tex_gen << 32u);
#else
    (void)handle; (void)rt_slot; (void)rt_gen;
    return 0u;
#endif
}

uint64_t fletch_linux_rt_tex_packed(uint64_t handle, uint32_t rt_slot, uint32_t rt_gen) {
#if FLETCH_HAVE_VK_RENDER
    if (handle == 0u || rt_gen == 0u) return 0u;
    FletchLinuxWindow *win = (FletchLinuxWindow *)(uintptr_t)handle;
    if (!win->vk_ready || rt_slot >= win->vk_rt_len) return 0u;
    FletchVkRtSlot *rt = &win->vk_rt[rt_slot];
    if (!rt->alive || rt->gen != rt_gen) return 0u;
    return (uint64_t)rt->tex_slot | ((uint64_t)rt->tex_gen << 32u);
#else
    (void)handle; (void)rt_slot; (void)rt_gen;
    return 0u;
#endif
}

int32_t fletch_linux_rt_destroy(uint64_t handle, uint32_t rt_slot, uint32_t rt_gen) {
#if FLETCH_HAVE_VK_RENDER
    if (handle == 0u || rt_gen == 0u) return 0;
    FletchLinuxWindow *win = (FletchLinuxWindow *)(uintptr_t)handle;
    if (!win->vk_ready || rt_slot >= win->vk_rt_len) return 0;
    for (int32_t si = 0; si < win->vk_rt_depth; si++) {
        if (win->vk_rt_stack[si] == (int32_t)rt_slot) return 0;
    }
    FletchVkRtSlot *rt = &win->vk_rt[rt_slot];
    if (!rt->alive || rt->gen != rt_gen) return 0;
    if (vkDeviceWaitIdle(win->vk_dev) == VK_ERROR_DEVICE_LOST) {
        win->vk_ready = 0;
        win->vk_lost = 1;
    }
    if (rt->depth_res_fb != VK_NULL_HANDLE) { vkDestroyFramebuffer(win->vk_dev, rt->depth_res_fb, NULL); rt->depth_res_fb = VK_NULL_HANDLE; }
    if (rt->depth_res_desc != VK_NULL_HANDLE) { vkFreeDescriptorSets(win->vk_dev, win->vk_desc_pool, 1u, &rt->depth_res_desc); rt->depth_res_desc = VK_NULL_HANDLE; }
    if (rt->fb != VK_NULL_HANDLE) { vkDestroyFramebuffer(win->vk_dev, rt->fb, NULL); rt->fb = VK_NULL_HANDLE; }
    if (rt->msaa_depth_view != VK_NULL_HANDLE) { vkDestroyImageView(win->vk_dev, rt->msaa_depth_view, NULL); rt->msaa_depth_view = VK_NULL_HANDLE; }
    if (rt->msaa_depth_img != VK_NULL_HANDLE) { vkDestroyImage(win->vk_dev, rt->msaa_depth_img, NULL); rt->msaa_depth_img = VK_NULL_HANDLE; }
    if (rt->msaa_depth_mem != VK_NULL_HANDLE) { vkFreeMemory(win->vk_dev, rt->msaa_depth_mem, NULL); rt->msaa_depth_mem = VK_NULL_HANDLE; }
    if (rt->msaa_color_view != VK_NULL_HANDLE) { vkDestroyImageView(win->vk_dev, rt->msaa_color_view, NULL); rt->msaa_color_view = VK_NULL_HANDLE; }
    if (rt->msaa_color_img != VK_NULL_HANDLE) { vkDestroyImage(win->vk_dev, rt->msaa_color_img, NULL); rt->msaa_color_img = VK_NULL_HANDLE; }
    if (rt->msaa_color_mem != VK_NULL_HANDLE) { vkFreeMemory(win->vk_dev, rt->msaa_color_mem, NULL); rt->msaa_color_mem = VK_NULL_HANDLE; }
    rt->msaa_samples = 1u;
    if (rt->depth_tex_gen != 0u) {
        rt->depth_img = VK_NULL_HANDLE;
        rt->depth_mem = VK_NULL_HANDLE;
        rt->depth_view = VK_NULL_HANDLE;
        (void)vk_tex_destroy_internal(handle, rt->depth_tex_slot, rt->depth_tex_gen, 1);
    } else {
        if (rt->depth_view != VK_NULL_HANDLE) { vkDestroyImageView(win->vk_dev, rt->depth_view, NULL); rt->depth_view = VK_NULL_HANDLE; }
        if (rt->depth_img != VK_NULL_HANDLE) { vkDestroyImage(win->vk_dev, rt->depth_img, NULL); rt->depth_img = VK_NULL_HANDLE; }
        if (rt->depth_mem != VK_NULL_HANDLE) { vkFreeMemory(win->vk_dev, rt->depth_mem, NULL); rt->depth_mem = VK_NULL_HANDLE; }
    }
    rt->depth_tex_slot = 0u;
    rt->depth_tex_gen = 0u;
    rt->hdr = 0u;
    (void)vk_tex_destroy_internal(handle, rt->tex_slot, rt->tex_gen, 1);
    rt->alive = 0u;
    rt->gen = (rt->gen == 0xFFFFFFFFu) ? 1u : rt->gen + 1u;
    if (win->vk_rt_free_len == win->vk_rt_free_cap) {
        size_t nc = win->vk_rt_free_cap == 0u ? 8u : win->vk_rt_free_cap * 2u;
        uint32_t *nf = realloc(win->vk_rt_free, nc * sizeof(uint32_t));
        if (nf != NULL) { win->vk_rt_free = nf; win->vk_rt_free_cap = nc; }
    }
    if (win->vk_rt_free_len < win->vk_rt_free_cap) win->vk_rt_free[win->vk_rt_free_len++] = rt_slot;
    return win->vk_lost ? 0 : 1;
#else
    (void)handle; (void)rt_slot; (void)rt_gen;
    return 0;
#endif
}

int32_t fletch_linux_rt_valid(uint64_t handle, uint32_t rt_slot, uint32_t rt_gen) {
#if FLETCH_HAVE_VK_RENDER
    if (handle == 0u || rt_gen == 0u) return 0;
    FletchLinuxWindow *win = (FletchLinuxWindow *)(uintptr_t)handle;
    if (!win->vk_ready || rt_slot >= win->vk_rt_len) return 0;
    return (win->vk_rt[rt_slot].alive && win->vk_rt[rt_slot].gen == rt_gen) ? 1 : 0;
#else
    (void)handle; (void)rt_slot; (void)rt_gen;
    return 0;
#endif
}

int32_t fletch_linux_rt_copy_depth(uint64_t handle, uint32_t src_slot, uint32_t src_gen, uint32_t dst_slot, uint32_t dst_gen) {
#if FLETCH_HAVE_VK_RENDER
    if (handle == 0u || src_gen == 0u || dst_gen == 0u || src_slot == dst_slot) return 0;
    FletchLinuxWindow *win = (FletchLinuxWindow *)(uintptr_t)handle;
    if (!win->vk_ready || src_slot >= win->vk_rt_len || dst_slot >= win->vk_rt_len) return 0;
    FletchVkRtSlot *src = &win->vk_rt[src_slot];
    FletchVkRtSlot *dst = &win->vk_rt[dst_slot];
    if (!src->alive || src->gen != src_gen || !dst->alive || dst->gen != dst_gen) return 0;
    if (src->width == 0u || src->height == 0u || src->width != dst->width || src->height != dst->height) return 0;
    for (int32_t si = 0; si < win->vk_rt_depth; si++) {
        if (win->vk_rt_stack[si] == (int32_t)src_slot || win->vk_rt_stack[si] == (int32_t)dst_slot) return 0;
    }
    if (src->depth_img == VK_NULL_HANDLE || dst->depth_img == VK_NULL_HANDLE) return 0;
    if (dst->msaa_samples > 1u) return 0;
    if (src->msaa_samples > 1u && src->depth_res_fb == VK_NULL_HANDLE) return 0;
    VkCommandBuffer cb = vk_begin_once(win);
    if (cb == VK_NULL_HANDLE) return 0;
    int clear_dst_color = (dst->pending_clear != 0 && dst->tex_slot < win->vk_tex_len && win->vk_tex[dst->tex_slot].image != VK_NULL_HANDLE);
    if (clear_dst_color) {
        FletchVkTexSlot *dts = &win->vk_tex[dst->tex_slot];
        vk_transition_image(cb, dts->image, dts->layout, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
        VkClearColorValue cv;
        memset(&cv, 0, sizeof(cv));
        cv.float32[0] = (float)dst->clear_rgba[0] / 255.0f;
        cv.float32[1] = (float)dst->clear_rgba[1] / 255.0f;
        cv.float32[2] = (float)dst->clear_rgba[2] / 255.0f;
        cv.float32[3] = (float)dst->clear_rgba[3] / 255.0f;
        VkImageSubresourceRange cr = {
            .aspectMask = VK_IMAGE_ASPECT_COLOR_BIT,
            .baseMipLevel = 0u,
            .levelCount = 1u,
            .baseArrayLayer = 0u,
            .layerCount = 1u,
        };
        vkCmdClearColorImage(cb, dts->image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, &cv, 1u, &cr);
        vk_transition_image(cb, dts->image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
    }
    VkImageAspectFlags aspect = vk_depth_barrier_aspect(win);
    VkImageLayout end_layout = win->vk_depth_sampled_ok
        ? VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL
        : VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;
    int copied_src = (src->pending_clear == 0 && src->depth_layout != VK_IMAGE_LAYOUT_UNDEFINED);
    if (copied_src) {
        vk_transition_image_ex(cb, src->depth_img, aspect, 0u, 1u, src->depth_layout, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);
        vk_transition_image_ex(cb, dst->depth_img, aspect, 0u, 1u, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
        VkImageCopy region;
        memset(&region, 0, sizeof(region));
        region.srcSubresource.aspectMask = aspect;
        region.srcSubresource.layerCount = 1u;
        region.dstSubresource.aspectMask = aspect;
        region.dstSubresource.layerCount = 1u;
        region.extent.width = src->width;
        region.extent.height = src->height;
        region.extent.depth = 1u;
        vkCmdCopyImage(cb, src->depth_img, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, dst->depth_img, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1u, &region);
        vk_transition_image_ex(cb, src->depth_img, aspect, 0u, 1u, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, end_layout);
        vk_transition_image_ex(cb, dst->depth_img, aspect, 0u, 1u, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, end_layout);
    } else {
        vk_transition_image_ex(cb, dst->depth_img, aspect, 0u, 1u, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
        VkClearDepthStencilValue dsv = { .depth = 1.0f, .stencil = 0u };
        VkImageSubresourceRange dr = {
            .aspectMask = aspect,
            .baseMipLevel = 0u,
            .levelCount = 1u,
            .baseArrayLayer = 0u,
            .layerCount = 1u,
        };
        vkCmdClearDepthStencilImage(cb, dst->depth_img, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, &dsv, 1u, &dr);
        vk_transition_image_ex(cb, dst->depth_img, aspect, 0u, 1u, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, end_layout);
    }
    int ok = vk_end_once(win, cb);
    if (ok != 0) {
        if (copied_src) {
            src->depth_layout = end_layout;
            if (src->depth_tex_gen != 0u && src->depth_tex_slot < win->vk_tex_len) {
                win->vk_tex[src->depth_tex_slot].layout = end_layout;
            }
        }
        dst->depth_layout = end_layout;
        if (dst->depth_tex_gen != 0u && dst->depth_tex_slot < win->vk_tex_len) {
            win->vk_tex[dst->depth_tex_slot].layout = end_layout;
        }
        if (clear_dst_color) {
            dst->pending_clear = 0;
            win->vk_tex[dst->tex_slot].layout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
        }
    }
    return ok > 0 ? 1 : 0;
#else
    (void)handle; (void)src_slot; (void)src_gen; (void)dst_slot; (void)dst_gen;
    return 0;
#endif
}

int32_t fletch_linux_rt_begin(uint64_t handle, uint32_t rt_slot, uint32_t rt_gen) {
#if FLETCH_HAVE_VK_RENDER
    if (handle == 0u || rt_gen == 0u) return 0;
    FletchLinuxWindow *win = (FletchLinuxWindow *)(uintptr_t)handle;
    if (!win->vk_ready || win->vk_rt_depth >= 4 || rt_slot >= win->vk_rt_len) return 0;
    FletchVkRtSlot *rt = &win->vk_rt[rt_slot];
    if (!rt->alive || rt->gen != rt_gen) return 0;
    win->vk_rt_stack[win->vk_rt_depth++] = (int32_t)rt_slot;
    return 1;
#else
    (void)handle; (void)rt_slot; (void)rt_gen;
    return 0;
#endif
}

void fletch_linux_rt_pop_discard(uint64_t handle) {
#if FLETCH_HAVE_VK_RENDER
    if (handle == 0u) return;
    FletchLinuxWindow *win = (FletchLinuxWindow *)(uintptr_t)handle;
    if (win->vk_rt_depth <= 0) return;
    int32_t rt_i = win->vk_rt_stack[--win->vk_rt_depth];
    if (rt_i >= 0 && (size_t)rt_i < win->vk_rt_len) {
        win->vk_rt[rt_i].pending_clear = 0;
    }
#else
    (void)handle;
#endif
}

int32_t fletch_linux_rt_end(uint64_t handle) {
#if FLETCH_HAVE_VK_RENDER
    if (handle == 0u) return 0;
    FletchLinuxWindow *win = (FletchLinuxWindow *)(uintptr_t)handle;
    if (win->vk_rt_depth <= 0) return 0;
    if (win->vk_lost || !win->vk_ready) {
        fletch_linux_rt_pop_discard(handle);
        return 0;
    }
    int32_t rt_i = win->vk_rt_stack[--win->vk_rt_depth];
    FletchVkRtSlot *rt = &win->vk_rt[rt_i];
    if (!rt->alive || rt->tex_slot >= win->vk_tex_len) return 0;
    FletchVkTexSlot *tx = &win->vk_tex[rt->tex_slot];
    if (!tx->alive || tx->gen != rt->tex_gen) return 0;
    VkCommandBuffer cb = vk_begin_once(win);
    if (cb == VK_NULL_HANDLE) return 0;
    int did_msaa_clear = 0;
    int is_hdr = (rt->hdr != 0u);
    VkImageAspectFlags d_aspect = vk_depth_barrier_aspect(win);
    VkImageLayout msaa_src_layout = rt->msaa_color_layout;
    if (rt->msaa_samples > 1u && rt->msaa_color_img != VK_NULL_HANDLE) {
        if (rt->pending_clear || msaa_src_layout == VK_IMAGE_LAYOUT_UNDEFINED) {
            VkClearValue clears[2];
            clears[0].color.float32[0] = (float)rt->clear_rgba[0] / 255.0f;
            clears[0].color.float32[1] = (float)rt->clear_rgba[1] / 255.0f;
            clears[0].color.float32[2] = (float)rt->clear_rgba[2] / 255.0f;
            clears[0].color.float32[3] = (float)rt->clear_rgba[3] / 255.0f;
            clears[1].depthStencil.depth = 1.0f;
            clears[1].depthStencil.stencil = 0u;
            VkRenderPassBeginInfo rpbi = {
                .sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO,
                .renderPass = vk_active_rp(win, 1, 1, is_hdr),
                .framebuffer = rt->fb,
                .renderArea = { .offset = { 0, 0 }, .extent = { rt->width, rt->height } },
                .clearValueCount = 2u,
                .pClearValues = clears,
            };
            vkCmdBeginRenderPass(cb, &rpbi, VK_SUBPASS_CONTENTS_INLINE);
            vkCmdEndRenderPass(cb);
            msaa_src_layout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
            rt->msaa_depth_layout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;
            did_msaa_clear = 1;
        }
        vk_transition_image(cb, rt->msaa_color_img, msaa_src_layout, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);
        vk_transition_image(cb, tx->image, tx->layout, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
        VkImageResolve res = {
            .srcSubresource = { .aspectMask = VK_IMAGE_ASPECT_COLOR_BIT, .mipLevel = 0u, .baseArrayLayer = 0u, .layerCount = 1u },
            .dstSubresource = { .aspectMask = VK_IMAGE_ASPECT_COLOR_BIT, .mipLevel = 0u, .baseArrayLayer = 0u, .layerCount = 1u },
            .extent = { .width = rt->width, .height = rt->height, .depth = 1u },
        };
        vkCmdResolveImage(cb, rt->msaa_color_img, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, tx->image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1u, &res);
        vk_transition_image(cb, rt->msaa_color_img, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);
        vk_transition_image(cb, tx->image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
        int did_depth_res = 0;
        if (rt->depth_res_fb != VK_NULL_HANDLE && rt->depth_res_desc != VK_NULL_HANDLE &&
            win->vk_depth_res_pipe != VK_NULL_HANDLE && rt->msaa_depth_img != VK_NULL_HANDLE) {
            vk_transition_image_ex(cb, rt->msaa_depth_img, d_aspect, 0u, 1u,
                rt->msaa_depth_layout, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
            VkClearValue dcv;
            dcv.depthStencil.depth = 1.0f;
            dcv.depthStencil.stencil = 0u;
            VkRenderPassBeginInfo drpbi = {
                .sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO,
                .renderPass = win->vk_rp_shadow_clear,
                .framebuffer = rt->depth_res_fb,
                .renderArea = { .offset = { 0, 0 }, .extent = { rt->width, rt->height } },
                .clearValueCount = 1u,
                .pClearValues = &dcv,
            };
            vkCmdBeginRenderPass(cb, &drpbi, VK_SUBPASS_CONTENTS_INLINE);
            vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, win->vk_depth_res_pipe);
            VkViewport vp = { .x = 0.0f, .y = 0.0f, .width = (float)rt->width, .height = (float)rt->height, .minDepth = 0.0f, .maxDepth = 1.0f };
            VkRect2D sc = { .offset = { 0, 0 }, .extent = { rt->width, rt->height } };
            vkCmdSetViewport(cb, 0u, 1u, &vp);
            vkCmdSetScissor(cb, 0u, 1u, &sc);
            vkCmdBindDescriptorSets(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, win->vk_depth_res_layout, 0u, 1u, &rt->depth_res_desc, 0u, NULL);
            vkCmdDraw(cb, 3u, 1u, 0u, 0u);
            vkCmdEndRenderPass(cb);
            vk_transition_image_ex(cb, rt->msaa_depth_img, d_aspect, 0u, 1u,
                VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL);
            vk_transition_image_ex(cb, rt->depth_img, d_aspect, 0u, 1u,
                VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
            did_depth_res = 1;
        }
        int sub_ok = vk_end_once(win, cb);
        if (sub_ok != 0) {
            if (did_msaa_clear) rt->pending_clear = 0;
            rt->msaa_color_layout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
            tx->layout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
            if (did_depth_res) {
                rt->msaa_depth_layout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;
                rt->depth_layout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
                if (rt->depth_tex_gen != 0u && rt->depth_tex_slot < win->vk_tex_len) {
                    win->vk_tex[rt->depth_tex_slot].layout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
                }
            }
        }
        return sub_ok > 0 ? 1 : 0;
    } else {
        int did_clear = 0;
        VkImageLayout src_l = tx->layout;
        if (rt->pending_clear || src_l == VK_IMAGE_LAYOUT_UNDEFINED) {
            VkClearValue clears[2];
            clears[0].color.float32[0] = (float)rt->clear_rgba[0] / 255.0f;
            clears[0].color.float32[1] = (float)rt->clear_rgba[1] / 255.0f;
            clears[0].color.float32[2] = (float)rt->clear_rgba[2] / 255.0f;
            clears[0].color.float32[3] = (float)rt->clear_rgba[3] / 255.0f;
            clears[1].depthStencil.depth = 1.0f;
            clears[1].depthStencil.stencil = 0u;
            VkRenderPassBeginInfo rpbi = {
                .sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO,
                .renderPass = vk_active_rp(win, 1, 0, is_hdr),
                .framebuffer = rt->fb,
                .renderArea = { .offset = { 0, 0 }, .extent = { rt->width, rt->height } },
                .clearValueCount = 2u,
                .pClearValues = clears,
            };
            vkCmdBeginRenderPass(cb, &rpbi, VK_SUBPASS_CONTENTS_INLINE);
            vkCmdEndRenderPass(cb);
            src_l = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
            rt->depth_layout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;
            did_clear = 1;
        }
        vk_transition_image(cb, tx->image, src_l, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
        if (rt->depth_img != VK_NULL_HANDLE && win->vk_depth_sampled_ok && rt->depth_layout != VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL) {
            vk_transition_image_ex(cb, rt->depth_img, d_aspect, 0u, 1u,
                rt->depth_layout, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
        }
        int sub_ok = vk_end_once(win, cb);
        if (sub_ok != 0) {
            if (did_clear) rt->pending_clear = 0;
            tx->layout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
            if (rt->depth_img != VK_NULL_HANDLE && win->vk_depth_sampled_ok) {
                rt->depth_layout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
                if (rt->depth_tex_gen != 0u && rt->depth_tex_slot < win->vk_tex_len) {
                    win->vk_tex[rt->depth_tex_slot].layout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
                }
            }
        }
        return sub_ok > 0 ? 1 : 0;
    }
#else
    (void)handle;
    return 0;
#endif
}

void fletch_linux_set_blend_mode(uint64_t handle, uint32_t mode) {
    if (handle == 0u) return;
    ((FletchLinuxWindow *)(uintptr_t)handle)->blend_mode = mode < 4u ? mode : 0u;
}

void fletch_linux_set_render_state_3d(uint64_t handle, uint32_t depth_test, uint32_t depth_write, uint32_t cull_mode) {
    if (handle == 0u) return;
    FletchLinuxWindow *win = (FletchLinuxWindow *)(uintptr_t)handle;
    win->rs3d_depth_test = depth_test <= 2u ? depth_test : 0u;
    win->rs3d_depth_no_write = depth_write ? 0u : 1u;
    win->rs3d_cull_mode = cull_mode <= 2u ? cull_mode : 0u;
}

void fletch_linux_set_scissor(uint64_t handle, int32_t enabled, int32_t x, int32_t y, int32_t w, int32_t h) {
    if (handle == 0u) return;
    FletchLinuxWindow *win = (FletchLinuxWindow *)(uintptr_t)handle;
    win->scissor_enabled = enabled ? 1 : 0;
    win->scissor_x = x;
    win->scissor_y = y;
    win->scissor_w = w;
    win->scissor_h = h;
}

int32_t fletch_linux_clear_active(uint64_t handle, uint8_t r, uint8_t g, uint8_t b, uint8_t a) {
    if (handle == 0u) return 0;
    FletchLinuxWindow *win = (FletchLinuxWindow *)(uintptr_t)handle;
#if FLETCH_HAVE_VK_RENDER
    if (win->vk_lost) return 0;
    if (win->vk_ready) {
        VkImage img = VK_NULL_HANDLE;
        VkImageLayout *layout = NULL;
        VkFramebuffer fb = VK_NULL_HANDLE;
        uint32_t aw = 0u, ah = 0u;
        int32_t *pend_clear = NULL;
        uint8_t *clr = NULL;
        vk_active_target(win, &img, &layout, &fb, &aw, &ah, &pend_clear, &clr);
        if (fb == VK_NULL_HANDLE || aw == 0u || ah == 0u) return 0;
        clr[0] = r; clr[1] = g; clr[2] = b; clr[3] = a;
        VkCommandBuffer cb = vk_begin_once(win);
        if (cb != VK_NULL_HANDLE) {
            VkClearValue clears[2];
            clears[0].color.float32[0] = (float)r / 255.0f;
            clears[0].color.float32[1] = (float)g / 255.0f;
            clears[0].color.float32[2] = (float)b / 255.0f;
            clears[0].color.float32[3] = (float)a / 255.0f;
            clears[1].depthStencil.depth = 1.0f;
            clears[1].depthStencil.stencil = 0u;
            VkRenderPassBeginInfo rpbi = {
                .sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO,
                .renderPass = vk_active_rp(win, 1, vk_active_msaa(win) > 1u, vk_active_is_hdr(win)),
                .framebuffer = fb,
                .renderArea = { .offset = { 0, 0 }, .extent = { aw, ah } },
                .clearValueCount = 2u,
                .pClearValues = clears,
            };
            vkCmdBeginRenderPass(cb, &rpbi, VK_SUBPASS_CONTENTS_INLINE);
            vkCmdEndRenderPass(cb);
            int sub_ok = vk_end_once(win, cb);
            if (sub_ok != 0) {
                *layout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
                *pend_clear = 0;
                vk_mark_active_rt_depth_attached(win);
            }
            return sub_ok > 0 ? 1 : 0;
        }
        return 0;
    }
#endif
    win->clear_rgba[0] = r; win->clear_rgba[1] = g; win->clear_rgba[2] = b; win->clear_rgba[3] = a;
    win->pending_clear = 1;
    return 1;
}

int32_t fletch_linux_offscreen_readback(uint64_t handle, uint8_t *out_rgba, size_t out_len) {
#if FLETCH_HAVE_VK_RENDER
    if (handle == 0u || out_rgba == NULL) return 0;
    FletchLinuxWindow *win = (FletchLinuxWindow *)(uintptr_t)handle;
    uint32_t rw = win->vk_color_w > 0u ? win->vk_color_w : win->width;
    uint32_t rh = win->vk_color_h > 0u ? win->vk_color_h : win->height;
    if (rw == 0u || rh == 0u || (size_t)rw > SIZE_MAX / 4u || (size_t)rh > SIZE_MAX / 4u / (size_t)rw) return 0;
    size_t need = (size_t)rw * (size_t)rh * 4u;
    size_t log_need = (size_t)win->width * (size_t)win->height * 4u;
    int downsample = (rw != win->width || rh != win->height) && out_len < need && out_len >= log_need && win->width > 0u && win->height > 0u;
    if (!win->vk_ready || (!downsample && out_len < need)) return 0;
    if (!vk_flush_main_clear(win)) return 0;
    VkBuffer dst = VK_NULL_HANDLE;
    VkDeviceMemory dst_mem = VK_NULL_HANDLE;
    if (!vk_create_buffer(win, (VkDeviceSize)need, VK_BUFFER_USAGE_TRANSFER_DST_BIT,
            VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT, &dst, &dst_mem)) return 0;
    VkCommandBuffer cb = vk_begin_once(win);
    if (cb == VK_NULL_HANDLE) {
        vkFreeMemory(win->vk_dev, dst_mem, NULL);
        vkDestroyBuffer(win->vk_dev, dst, NULL);
        return 0;
    }
    vk_transition_image(cb, win->vk_color_img, win->vk_color_layout, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);
    VkBufferImageCopy region = {
        .bufferOffset = 0u,
        .imageSubresource = { .aspectMask = VK_IMAGE_ASPECT_COLOR_BIT, .mipLevel = 0u, .baseArrayLayer = 0u, .layerCount = 1u },
        .imageOffset = { 0, 0, 0 },
        .imageExtent = { rw, rh, 1u },
    };
    vkCmdCopyImageToBuffer(cb, win->vk_color_img, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, dst, 1u, &region);
    vk_transition_image(cb, win->vk_color_img, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);
    int rb_ok = vk_end_once(win, cb);
    if (rb_ok != 0) win->vk_color_layout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
    if (rb_ok <= 0) {
        vkFreeMemory(win->vk_dev, dst_mem, NULL);
        vkDestroyBuffer(win->vk_dev, dst, NULL);
        return 0;
    }

    void *ptr = NULL;
    if (vkMapMemory(win->vk_dev, dst_mem, 0u, (VkDeviceSize)need, 0u, &ptr) != VK_SUCCESS || ptr == NULL) {
        vkFreeMemory(win->vk_dev, dst_mem, NULL);
        vkDestroyBuffer(win->vk_dev, dst, NULL);
        return 0;
    }
    if (downsample) {
        const uint8_t *src = (const uint8_t *)ptr;
        for (uint32_t y = 0u; y < win->height; y++) {
            uint32_t sy = (uint32_t)(((uint64_t)y * rh) / win->height);
            for (uint32_t x = 0u; x < win->width; x++) {
                uint32_t sx = (uint32_t)(((uint64_t)x * rw) / win->width);
                memcpy(out_rgba + ((size_t)y * win->width + x) * 4u, src + ((size_t)sy * rw + sx) * 4u, 4u);
            }
        }
    } else {
        memcpy(out_rgba, ptr, need);
    }
    vkUnmapMemory(win->vk_dev, dst_mem);
    vkFreeMemory(win->vk_dev, dst_mem, NULL);
    vkDestroyBuffer(win->vk_dev, dst, NULL);
    return 1;
#else
    (void)handle; (void)out_rgba; (void)out_len;
    return 0;
#endif
}

int32_t fletch_linux_begin_frame(uint64_t handle, uint8_t r, uint8_t g, uint8_t b, uint8_t a) {
    if (handle == 0u) return 0;
    FletchLinuxWindow *win = (FletchLinuxWindow *)(uintptr_t)handle;
#if FLETCH_HAVE_VK_RENDER
    if (win->vk_lost) return 0;
    uint32_t phys_w = win->width * wl_scale_int(win);
    uint32_t phys_h = win->height * wl_scale_int(win);
    if (win->vk_ready && win->vk_rt_depth == 0 && phys_w > 0u && phys_h > 0u &&
        (win->vk_color_w != phys_w || win->vk_color_h != phys_h)) {
        if (!vk_resize_main_target(win, phys_w, phys_h)) return 0;
    }
#endif
    win->clear_rgba[0] = r;
    win->clear_rgba[1] = g;
    win->clear_rgba[2] = b;
    win->clear_rgba[3] = a;
    win->pending_clear = 1;
    win->frame_open = 1;
    return 1;
}

int32_t fletch_linux_submit_batch(
    uint64_t handle,
    const FletchLinuxVertex2D *verts,
    size_t vert_count,
    const uint32_t *indices,
    size_t index_count,
    const FletchLinuxDrawCmd *cmds,
    size_t cmd_count
) {
    if (handle == 0u) return 0;
#if FLETCH_HAVE_VK_RENDER
    FletchLinuxWindow *win = (FletchLinuxWindow *)(uintptr_t)handle;
    if (win->vk_lost) return 0;
#endif
    if (vert_count == 0u || index_count == 0u || cmd_count == 0u) return 1;
    if (verts == NULL || indices == NULL || cmds == NULL) return 0;
    if (!validate_draw_cmds(index_count, cmds, cmd_count)) return 0;
#if FLETCH_HAVE_VK_RENDER
    if (win->vk_ready) {
        if (vert_count > SIZE_MAX / sizeof(FletchLinuxVertex2D)) return 0;
        return vk_submit_common(win, 0, verts, vert_count * sizeof(FletchLinuxVertex2D), indices, index_count, cmds, cmd_count, NULL, 0u, NULL, VK_NULL_HANDLE, VK_NULL_HANDLE);
    }
#endif
    return 1;
}

int32_t fletch_linux_submit_batch_3d(
    uint64_t handle,
    const FletchLinuxVertex3D *verts,
    size_t vert_count,
    const uint32_t *indices,
    size_t index_count,
    const FletchLinuxDrawCmd *cmds,
    size_t cmd_count,
    const FletchLinuxUniforms3D *uniforms
) {
    if (handle == 0u) return 0;
#if FLETCH_HAVE_VK_RENDER
    FletchLinuxWindow *win = (FletchLinuxWindow *)(uintptr_t)handle;
    if (win->vk_lost) return 0;
#endif
    if (vert_count == 0u || index_count == 0u || cmd_count == 0u) return 1;
    if (verts == NULL || indices == NULL || cmds == NULL || uniforms == NULL) return 0;
    if (!validate_draw_cmds(index_count, cmds, cmd_count)) return 0;
#if FLETCH_HAVE_VK_RENDER
    if (win->vk_ready) {
        if (vert_count > SIZE_MAX / sizeof(FletchLinuxVertex3D)) return 0;
        return vk_submit_common(win, 1, verts, vert_count * sizeof(FletchLinuxVertex3D), indices, index_count, cmds, cmd_count, NULL, 0u, uniforms, VK_NULL_HANDLE, VK_NULL_HANDLE);
    }
#endif
    return 1;
}

int32_t fletch_linux_shadow_begin(
    uint64_t handle,
    uint32_t map_size,
    const FletchLinuxEnvShadowUniforms *env
) {
#if FLETCH_HAVE_VK_RENDER
    if (handle == 0u || env == NULL || map_size < 32u || map_size > 2048u) return 0;
    FletchLinuxWindow *win = (FletchLinuxWindow *)(uintptr_t)handle;
    if (!win->vk_ready) return 0;
    if (win->vk_shadow_img == VK_NULL_HANDLE || win->vk_shadow_w != map_size || win->vk_shadow_h != map_size) {
        if (vkDeviceWaitIdle(win->vk_dev) == VK_ERROR_DEVICE_LOST) {
            win->vk_ready = 0;
            win->vk_lost = 1;
            return 0;
        }
        vk_update_env_shadow_view(win, win->vk_dummy_shadow_view);
        if (win->vk_shadow_fb != VK_NULL_HANDLE) { vkDestroyFramebuffer(win->vk_dev, win->vk_shadow_fb, NULL); win->vk_shadow_fb = VK_NULL_HANDLE; }
        if (win->vk_shadow_view != VK_NULL_HANDLE) { vkDestroyImageView(win->vk_dev, win->vk_shadow_view, NULL); win->vk_shadow_view = VK_NULL_HANDLE; }
        if (win->vk_shadow_img != VK_NULL_HANDLE) { vkDestroyImage(win->vk_dev, win->vk_shadow_img, NULL); win->vk_shadow_img = VK_NULL_HANDLE; }
        if (win->vk_shadow_mem != VK_NULL_HANDLE) { vkFreeMemory(win->vk_dev, win->vk_shadow_mem, NULL); win->vk_shadow_mem = VK_NULL_HANDLE; }
        if (!vk_create_image(win, map_size, map_size, VK_FORMAT_D32_SFLOAT,
                VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT,
                VK_IMAGE_ASPECT_DEPTH_BIT, &win->vk_shadow_img, &win->vk_shadow_mem, &win->vk_shadow_view)) {
            win->vk_shadow_size = 0u;
            win->vk_shadow_layout = VK_IMAGE_LAYOUT_UNDEFINED;
            win->vk_shadow_active = 0;
            win->vk_shadow_pending_clear = 0;
            win->vk_env3d.shadow_params[0] = 0.0f;
            return 0;
        }
        VkFramebufferCreateInfo fbci = {
            .sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO,
            .renderPass = win->vk_rp_shadow_load,
            .attachmentCount = 1u,
            .pAttachments = &win->vk_shadow_view,
            .width = map_size,
            .height = map_size,
            .layers = 1u,
        };
        if (vkCreateFramebuffer(win->vk_dev, &fbci, NULL, &win->vk_shadow_fb) != VK_SUCCESS) {
            win->vk_shadow_fb = VK_NULL_HANDLE;
            if (win->vk_shadow_view != VK_NULL_HANDLE) { vkDestroyImageView(win->vk_dev, win->vk_shadow_view, NULL); win->vk_shadow_view = VK_NULL_HANDLE; }
            if (win->vk_shadow_img != VK_NULL_HANDLE) { vkDestroyImage(win->vk_dev, win->vk_shadow_img, NULL); win->vk_shadow_img = VK_NULL_HANDLE; }
            if (win->vk_shadow_mem != VK_NULL_HANDLE) { vkFreeMemory(win->vk_dev, win->vk_shadow_mem, NULL); win->vk_shadow_mem = VK_NULL_HANDLE; }
            win->vk_shadow_size = 0u;
            win->vk_shadow_layout = VK_IMAGE_LAYOUT_UNDEFINED;
            win->vk_shadow_active = 0;
            win->vk_shadow_pending_clear = 0;
            win->vk_env3d.shadow_params[0] = 0.0f;
            return 0;
        }
        win->vk_shadow_size = map_size;
        win->vk_shadow_w = map_size;
        win->vk_shadow_h = map_size;
        win->vk_shadow_layout = VK_IMAGE_LAYOUT_UNDEFINED;
    }
    win->vk_shadow_csm = 0;
    win->vk_shadow_cascade = 0u;
    win->vk_env3d = *env;
    vk_update_env_shadow_view(win, win->vk_dummy_shadow_view);
    win->vk_shadow_active = 1;
    win->vk_shadow_pending_clear = 1;
    return 1;
#else
    (void)handle; (void)map_size; (void)env;
    return 0;
#endif
}

int32_t fletch_linux_shadow_end(uint64_t handle) {
#if FLETCH_HAVE_VK_RENDER
    if (handle == 0u) return 0;
    FletchLinuxWindow *win = (FletchLinuxWindow *)(uintptr_t)handle;
    if (!win->vk_ready) return 0;
    if (win->vk_shadow_img != VK_NULL_HANDLE && win->vk_shadow_fb != VK_NULL_HANDLE) {
        VkCommandBuffer cb = vk_begin_once(win);
        if (cb == VK_NULL_HANDLE) {
            vk_update_env_shadow_view(win, win->vk_dummy_shadow_view);
            win->vk_env3d.shadow_params[0] = 0.0f;
            win->vk_shadow_active = 0;
            return 0;
        }
        int did_clear = 0;
        VkImageLayout sh_src_layout = win->vk_shadow_layout;
        if (win->vk_shadow_pending_clear || sh_src_layout == VK_IMAGE_LAYOUT_UNDEFINED) {
            VkClearValue cv;
            cv.depthStencil.depth = 1.0f;
            cv.depthStencil.stencil = 0u;
            VkRenderPassBeginInfo rpbi = {
                .sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO,
                .renderPass = win->vk_rp_shadow_clear,
                .framebuffer = win->vk_shadow_fb,
                .renderArea = { .offset = { 0, 0 }, .extent = { win->vk_shadow_w ? win->vk_shadow_w : win->vk_shadow_size, win->vk_shadow_h ? win->vk_shadow_h : win->vk_shadow_size } },
                .clearValueCount = 1u,
                .pClearValues = &cv,
            };
            vkCmdBeginRenderPass(cb, &rpbi, VK_SUBPASS_CONTENTS_INLINE);
            vkCmdEndRenderPass(cb);
            sh_src_layout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;
            did_clear = 1;
        }
        vk_transition_image_ex(cb, win->vk_shadow_img, VK_IMAGE_ASPECT_DEPTH_BIT, 0u, 1u,
            sh_src_layout, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
        int sh_ok = vk_end_once(win, cb);
        if (sh_ok != 0) {
            if (did_clear) win->vk_shadow_pending_clear = 0;
            win->vk_shadow_layout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
        }
        if (sh_ok > 0) {
            vk_update_env_shadow_view(win, win->vk_shadow_view);
        } else {
            vk_update_env_shadow_view(win, win->vk_dummy_shadow_view);
            win->vk_env3d.shadow_params[0] = 0.0f;
        }
        win->vk_shadow_active = 0;
        if (sh_ok <= 0) return 0;
    }
    win->vk_shadow_active = 0;
    return 1;
#else
    (void)handle;
    return 0;
#endif
}

void fletch_linux_shadow_clear(uint64_t handle) {
#if FLETCH_HAVE_VK_RENDER
    if (handle == 0u) return;
    FletchLinuxWindow *win = (FletchLinuxWindow *)(uintptr_t)handle;
    win->vk_shadow_active = 0;
    win->vk_shadow_pending_clear = 0;
    win->vk_shadow_csm = 0;
    win->vk_shadow_cascade = 0u;
    win->vk_env3d.shadow_params[0] = 0.0f;
    win->vk_ext3d.csm_params[0] = 0.0f;
    if (win->vk_ext3d_ptr != NULL) memcpy(win->vk_ext3d_ptr, &win->vk_ext3d, sizeof(win->vk_ext3d));
    if (win->vk_ready && win->vk_dummy_shadow_view != VK_NULL_HANDLE) {
        vk_update_env_shadow_view(win, win->vk_dummy_shadow_view);
    }
#else
    (void)handle;
#endif
}

void fletch_linux_set_env_3d(uint64_t handle, const FletchLinuxEnvShadowUniforms *env) {
#if FLETCH_HAVE_VK_RENDER
    if (handle == 0u || env == NULL) return;
    FletchLinuxWindow *win = (FletchLinuxWindow *)(uintptr_t)handle;
    win->vk_env3d = *env;
#else
    (void)handle; (void)env;
#endif
}

void fletch_linux_set_ext_3d(uint64_t handle, const FletchLinuxExt3DUniforms *ext) {
#if FLETCH_HAVE_VK_RENDER
    if (handle == 0u || ext == NULL) return;
    FletchLinuxWindow *win = (FletchLinuxWindow *)(uintptr_t)handle;
    win->vk_ext3d = *ext;
    if (win->vk_ext3d_ptr != NULL) memcpy(win->vk_ext3d_ptr, &win->vk_ext3d, sizeof(win->vk_ext3d));
#else
    (void)handle; (void)ext;
#endif
}

int32_t fletch_linux_begin_shadow_cascade_3d(
    uint64_t handle,
    uint32_t cascade,
    uint32_t map_size,
    const FletchLinuxEnvShadowUniforms *env
) {
#if FLETCH_HAVE_VK_RENDER
    if (handle == 0u || env == NULL || map_size < 32u || map_size > 2048u) return 0;
    FletchLinuxWindow *win = (FletchLinuxWindow *)(uintptr_t)handle;
    if (!win->vk_ready) return 0;
    uint32_t aw = map_size * 2u;
    if (win->vk_shadow_img == VK_NULL_HANDLE || win->vk_shadow_w != aw || win->vk_shadow_h != map_size) {
        if (vkDeviceWaitIdle(win->vk_dev) == VK_ERROR_DEVICE_LOST) {
            win->vk_ready = 0;
            win->vk_lost = 1;
            return 0;
        }
        vk_update_env_shadow_view(win, win->vk_dummy_shadow_view);
        if (win->vk_shadow_fb != VK_NULL_HANDLE) { vkDestroyFramebuffer(win->vk_dev, win->vk_shadow_fb, NULL); win->vk_shadow_fb = VK_NULL_HANDLE; }
        if (win->vk_shadow_view != VK_NULL_HANDLE) { vkDestroyImageView(win->vk_dev, win->vk_shadow_view, NULL); win->vk_shadow_view = VK_NULL_HANDLE; }
        if (win->vk_shadow_img != VK_NULL_HANDLE) { vkDestroyImage(win->vk_dev, win->vk_shadow_img, NULL); win->vk_shadow_img = VK_NULL_HANDLE; }
        if (win->vk_shadow_mem != VK_NULL_HANDLE) { vkFreeMemory(win->vk_dev, win->vk_shadow_mem, NULL); win->vk_shadow_mem = VK_NULL_HANDLE; }
        if (!vk_create_image(win, aw, map_size, VK_FORMAT_D32_SFLOAT,
                VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT,
                VK_IMAGE_ASPECT_DEPTH_BIT, &win->vk_shadow_img, &win->vk_shadow_mem, &win->vk_shadow_view)) {
            win->vk_shadow_size = 0u; win->vk_shadow_w = 0u; win->vk_shadow_h = 0u;
            win->vk_shadow_layout = VK_IMAGE_LAYOUT_UNDEFINED;
            win->vk_shadow_active = 0; win->vk_shadow_csm = 0; win->vk_env3d.shadow_params[0] = 0.0f;
            return 0;
        }
        VkFramebufferCreateInfo fbci = {
            .sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO,
            .renderPass = win->vk_rp_shadow_load,
            .attachmentCount = 1u,
            .pAttachments = &win->vk_shadow_view,
            .width = aw, .height = map_size, .layers = 1u,
        };
        if (vkCreateFramebuffer(win->vk_dev, &fbci, NULL, &win->vk_shadow_fb) != VK_SUCCESS) {
            win->vk_shadow_fb = VK_NULL_HANDLE;
            if (win->vk_shadow_view != VK_NULL_HANDLE) { vkDestroyImageView(win->vk_dev, win->vk_shadow_view, NULL); win->vk_shadow_view = VK_NULL_HANDLE; }
            if (win->vk_shadow_img != VK_NULL_HANDLE) { vkDestroyImage(win->vk_dev, win->vk_shadow_img, NULL); win->vk_shadow_img = VK_NULL_HANDLE; }
            if (win->vk_shadow_mem != VK_NULL_HANDLE) { vkFreeMemory(win->vk_dev, win->vk_shadow_mem, NULL); win->vk_shadow_mem = VK_NULL_HANDLE; }
            win->vk_shadow_size = 0u; win->vk_shadow_w = 0u; win->vk_shadow_h = 0u;
            win->vk_shadow_layout = VK_IMAGE_LAYOUT_UNDEFINED;
            win->vk_shadow_active = 0; win->vk_shadow_csm = 0; win->vk_env3d.shadow_params[0] = 0.0f;
            return 0;
        }
        win->vk_shadow_size = map_size;
        win->vk_shadow_w = aw;
        win->vk_shadow_h = map_size;
        win->vk_shadow_layout = VK_IMAGE_LAYOUT_UNDEFINED;
        win->vk_shadow_pending_clear = 1;
    } else if (cascade == 0u) {
        win->vk_shadow_pending_clear = 1;
    }
    if (cascade == 0u) {
        win->vk_env3d = *env;
        win->vk_shadow_cascade = 0u;
    } else {
        win->vk_shadow_vp1 = *env;
        win->vk_shadow_cascade = 1u;
    }
    win->vk_shadow_csm = 1;
    vk_update_env_shadow_view(win, win->vk_dummy_shadow_view);
    win->vk_shadow_active = 1;
    return 1;
#else
    (void)handle; (void)cascade; (void)map_size; (void)env;
    return 0;
#endif
}

#if FLETCH_HAVE_VK_RENDER
static VkShaderModule vk_compile_glsl_bytes(FletchLinuxWindow *win, shaderc_compiler_t comp, const uint8_t *src, size_t len, shaderc_shader_kind kind) {
    shaderc_compilation_result_t res = shaderc_compile_into_spv(comp, (const char *)src, len, kind, "fletch3d.glsl", "main", NULL);
    if (res == NULL || shaderc_result_get_compilation_status(res) != shaderc_compilation_status_success) {
        if (res != NULL) shaderc_result_release(res);
        return VK_NULL_HANDLE;
    }
    VkShaderModuleCreateInfo smci = {
        .sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO,
        .codeSize = shaderc_result_get_length(res),
        .pCode = (const uint32_t *)shaderc_result_get_bytes(res),
    };
    VkShaderModule mod = VK_NULL_HANDLE;
    if (vkCreateShaderModule(win->vk_dev, &smci, NULL, &mod) != VK_SUCCESS) mod = VK_NULL_HANDLE;
    shaderc_result_release(res);
    return mod;
}
#endif

uint64_t fletch_linux_shader3d_create(
    uint64_t handle,
    const uint8_t *vs_src,
    size_t vs_len,
    const uint8_t *vsi_src,
    size_t vsi_len,
    const uint8_t *fs_src,
    size_t fs_len
) {
#if FLETCH_HAVE_VK_RENDER
    if (handle == 0u || vs_src == NULL || vs_len == 0u || vsi_src == NULL || vsi_len == 0u || fs_src == NULL || fs_len == 0u) return 0u;
    FletchLinuxWindow *win = (FletchLinuxWindow *)(uintptr_t)handle;
    if (!win->vk_ready || win->vk_shaderc == NULL) return 0u;
    VkShaderModule m_vs = vk_compile_glsl_bytes(win, win->vk_shaderc, vs_src, vs_len, shaderc_glsl_vertex_shader);
    VkShaderModule m_vsi = vk_compile_glsl_bytes(win, win->vk_shaderc, vsi_src, vsi_len, shaderc_glsl_vertex_shader);
    VkShaderModule m_fs = vk_compile_glsl_bytes(win, win->vk_shaderc, fs_src, fs_len, shaderc_glsl_fragment_shader);
    if (m_vs == VK_NULL_HANDLE || m_vsi == VK_NULL_HANDLE || m_fs == VK_NULL_HANDLE) {
        if (m_vs != VK_NULL_HANDLE) vkDestroyShaderModule(win->vk_dev, m_vs, NULL);
        if (m_vsi != VK_NULL_HANDLE) vkDestroyShaderModule(win->vk_dev, m_vsi, NULL);
        if (m_fs != VK_NULL_HANDLE) vkDestroyShaderModule(win->vk_dev, m_fs, NULL);
        return 0u;
    }
    FletchVkShader3DSlot ns;
    memset(&ns, 0, sizeof(ns));
    int ok = 1;
    ns.pipe_shadow = vk_create_pipeline_ex(win, m_vs, VK_NULL_HANDLE, 1, 0, 0, 0u, VK_SAMPLE_COUNT_1_BIT, win->vk_pipe_layout_3d, win->vk_rp_shadow_load, VK_TRUE, VK_TRUE, VK_COMPARE_OP_LESS, VK_CULL_MODE_NONE);
    ns.pipe_shadow_inst = vk_create_pipeline_ex(win, m_vsi, VK_NULL_HANDLE, 1, 0, 0, 0u, VK_SAMPLE_COUNT_1_BIT, win->vk_pipe_layout_3d, win->vk_rp_shadow_load, VK_TRUE, VK_TRUE, VK_COMPARE_OP_LESS, VK_CULL_MODE_NONE);
    if (ns.pipe_shadow == VK_NULL_HANDLE || ns.pipe_shadow_inst == VK_NULL_HANDLE) ok = 0;
    for (uint32_t b = 0u; b < 4u && ok; b++) {
        ns.pipes[b] = vk_create_pipeline_ex(win, m_vs, m_fs, 1, 0, 1, b, VK_SAMPLE_COUNT_1_BIT, win->vk_pipe_layout_3d, win->vk_rp_load, VK_TRUE, VK_TRUE, VK_COMPARE_OP_LESS, VK_CULL_MODE_NONE);
        ns.pipes_inst[b] = vk_create_pipeline_ex(win, m_vsi, m_fs, 1, 0, 1, b, VK_SAMPLE_COUNT_1_BIT, win->vk_pipe_layout_3d, win->vk_rp_load, VK_TRUE, VK_TRUE, VK_COMPARE_OP_LESS, VK_CULL_MODE_NONE);
        if (ns.pipes[b] == VK_NULL_HANDLE || ns.pipes_inst[b] == VK_NULL_HANDLE) ok = 0;
        if (ok && win->vk_msaa_max > VK_SAMPLE_COUNT_1_BIT && win->vk_rp_msaa_load != VK_NULL_HANDLE) {
            ns.pipes_msaa[b] = vk_create_pipeline_ex(win, m_vs, m_fs, 1, 0, 1, b, win->vk_msaa_max, win->vk_pipe_layout_3d, win->vk_rp_msaa_load, VK_TRUE, VK_TRUE, VK_COMPARE_OP_LESS, VK_CULL_MODE_NONE);
            ns.pipes_inst_msaa[b] = vk_create_pipeline_ex(win, m_vsi, m_fs, 1, 0, 1, b, win->vk_msaa_max, win->vk_pipe_layout_3d, win->vk_rp_msaa_load, VK_TRUE, VK_TRUE, VK_COMPARE_OP_LESS, VK_CULL_MODE_NONE);
        }
        if (ok && win->vk_hdr_ok && win->vk_rp_hdr_load != VK_NULL_HANDLE) {
            ns.pipes_hdr[b] = vk_create_pipeline_ex(win, m_vs, m_fs, 1, 0, 1, b, VK_SAMPLE_COUNT_1_BIT, win->vk_pipe_layout_3d, win->vk_rp_hdr_load, VK_TRUE, VK_TRUE, VK_COMPARE_OP_LESS, VK_CULL_MODE_NONE);
            ns.pipes_inst_hdr[b] = vk_create_pipeline_ex(win, m_vsi, m_fs, 1, 0, 1, b, VK_SAMPLE_COUNT_1_BIT, win->vk_pipe_layout_3d, win->vk_rp_hdr_load, VK_TRUE, VK_TRUE, VK_COMPARE_OP_LESS, VK_CULL_MODE_NONE);
            if (ns.pipes_hdr[b] == VK_NULL_HANDLE || ns.pipes_inst_hdr[b] == VK_NULL_HANDLE) ok = 0;
            if (ok && win->vk_msaa_max > VK_SAMPLE_COUNT_1_BIT && win->vk_rp_hdr_msaa_load != VK_NULL_HANDLE) {
                ns.pipes_msaa_hdr[b] = vk_create_pipeline_ex(win, m_vs, m_fs, 1, 0, 1, b, win->vk_msaa_max, win->vk_pipe_layout_3d, win->vk_rp_hdr_msaa_load, VK_TRUE, VK_TRUE, VK_COMPARE_OP_LESS, VK_CULL_MODE_NONE);
                ns.pipes_inst_msaa_hdr[b] = vk_create_pipeline_ex(win, m_vsi, m_fs, 1, 0, 1, b, win->vk_msaa_max, win->vk_pipe_layout_3d, win->vk_rp_hdr_msaa_load, VK_TRUE, VK_TRUE, VK_COMPARE_OP_LESS, VK_CULL_MODE_NONE);
            }
        }
    }
    if (!ok) {
        vkDestroyShaderModule(win->vk_dev, m_vs, NULL);
        vkDestroyShaderModule(win->vk_dev, m_vsi, NULL);
        vkDestroyShaderModule(win->vk_dev, m_fs, NULL);
        for (int b = 0; b < 4; b++) {
            if (ns.pipes[b] != VK_NULL_HANDLE) vkDestroyPipeline(win->vk_dev, ns.pipes[b], NULL);
            if (ns.pipes_inst[b] != VK_NULL_HANDLE) vkDestroyPipeline(win->vk_dev, ns.pipes_inst[b], NULL);
            if (ns.pipes_msaa[b] != VK_NULL_HANDLE) vkDestroyPipeline(win->vk_dev, ns.pipes_msaa[b], NULL);
            if (ns.pipes_inst_msaa[b] != VK_NULL_HANDLE) vkDestroyPipeline(win->vk_dev, ns.pipes_inst_msaa[b], NULL);
            if (ns.pipes_hdr[b] != VK_NULL_HANDLE) vkDestroyPipeline(win->vk_dev, ns.pipes_hdr[b], NULL);
            if (ns.pipes_inst_hdr[b] != VK_NULL_HANDLE) vkDestroyPipeline(win->vk_dev, ns.pipes_inst_hdr[b], NULL);
            if (ns.pipes_msaa_hdr[b] != VK_NULL_HANDLE) vkDestroyPipeline(win->vk_dev, ns.pipes_msaa_hdr[b], NULL);
            if (ns.pipes_inst_msaa_hdr[b] != VK_NULL_HANDLE) vkDestroyPipeline(win->vk_dev, ns.pipes_inst_msaa_hdr[b], NULL);
        }
        if (ns.pipe_shadow != VK_NULL_HANDLE) vkDestroyPipeline(win->vk_dev, ns.pipe_shadow, NULL);
        if (ns.pipe_shadow_inst != VK_NULL_HANDLE) vkDestroyPipeline(win->vk_dev, ns.pipe_shadow_inst, NULL);
        return 0u;
    }
    uint32_t slot = 0u, gen = 1u;
    if (win->vk_sh3d_free_len > 0u) {
        slot = win->vk_sh3d_free[--win->vk_sh3d_free_len];
        gen = win->vk_shaders_3d[slot].gen;
    } else {
        if (win->vk_sh3d_len >= win->vk_sh3d_cap) {
            size_t nc = win->vk_sh3d_cap == 0u ? 16u : win->vk_sh3d_cap * 2u;
            FletchVkShader3DSlot *next = realloc(win->vk_shaders_3d, nc * sizeof(FletchVkShader3DSlot));
            if (next == NULL) {
                vkDestroyShaderModule(win->vk_dev, m_vs, NULL);
                vkDestroyShaderModule(win->vk_dev, m_vsi, NULL);
                vkDestroyShaderModule(win->vk_dev, m_fs, NULL);
                for (int b = 0; b < 4; b++) {
                    if (ns.pipes[b] != VK_NULL_HANDLE) vkDestroyPipeline(win->vk_dev, ns.pipes[b], NULL);
                    if (ns.pipes_inst[b] != VK_NULL_HANDLE) vkDestroyPipeline(win->vk_dev, ns.pipes_inst[b], NULL);
                    if (ns.pipes_msaa[b] != VK_NULL_HANDLE) vkDestroyPipeline(win->vk_dev, ns.pipes_msaa[b], NULL);
                    if (ns.pipes_inst_msaa[b] != VK_NULL_HANDLE) vkDestroyPipeline(win->vk_dev, ns.pipes_inst_msaa[b], NULL);
                    if (ns.pipes_hdr[b] != VK_NULL_HANDLE) vkDestroyPipeline(win->vk_dev, ns.pipes_hdr[b], NULL);
                    if (ns.pipes_inst_hdr[b] != VK_NULL_HANDLE) vkDestroyPipeline(win->vk_dev, ns.pipes_inst_hdr[b], NULL);
                    if (ns.pipes_msaa_hdr[b] != VK_NULL_HANDLE) vkDestroyPipeline(win->vk_dev, ns.pipes_msaa_hdr[b], NULL);
                    if (ns.pipes_inst_msaa_hdr[b] != VK_NULL_HANDLE) vkDestroyPipeline(win->vk_dev, ns.pipes_inst_msaa_hdr[b], NULL);
                }
                if (ns.pipe_shadow != VK_NULL_HANDLE) vkDestroyPipeline(win->vk_dev, ns.pipe_shadow, NULL);
                if (ns.pipe_shadow_inst != VK_NULL_HANDLE) vkDestroyPipeline(win->vk_dev, ns.pipe_shadow_inst, NULL);
                return 0u;
            }
            win->vk_shaders_3d = next;
            win->vk_sh3d_cap = nc;
        }
        slot = (uint32_t)win->vk_sh3d_len++;
        gen = 1u;
    }
    ns.vs_mod = m_vs;
    ns.vsi_mod = m_vsi;
    ns.fs_mod = m_fs;
    ns.gen = gen;
    ns.alive = 1u;
    win->vk_shaders_3d[slot] = ns;
    return ((uint64_t)gen << 32) | (uint64_t)slot;
#else
    (void)handle; (void)vs_src; (void)vs_len; (void)vsi_src; (void)vsi_len; (void)fs_src; (void)fs_len;
    return 0u;
#endif
}

int32_t fletch_linux_shader3d_destroy(uint64_t handle, uint32_t slot, uint32_t gen) {
#if FLETCH_HAVE_VK_RENDER
    if (handle == 0u || gen == 0u) return 0;
    FletchLinuxWindow *win = (FletchLinuxWindow *)(uintptr_t)handle;
    if (!win->vk_ready || (size_t)slot >= win->vk_sh3d_len) return 0;
    FletchVkShader3DSlot *cs = &win->vk_shaders_3d[slot];
    if (!cs->alive || cs->gen != gen) return 0;
    vkDeviceWaitIdle(win->vk_dev);
    for (int b = 0; b < 4; b++) {
        if (cs->pipes[b] != VK_NULL_HANDLE) { vkDestroyPipeline(win->vk_dev, cs->pipes[b], NULL); cs->pipes[b] = VK_NULL_HANDLE; }
        if (cs->pipes_inst[b] != VK_NULL_HANDLE) { vkDestroyPipeline(win->vk_dev, cs->pipes_inst[b], NULL); cs->pipes_inst[b] = VK_NULL_HANDLE; }
        if (cs->pipes_msaa[b] != VK_NULL_HANDLE) { vkDestroyPipeline(win->vk_dev, cs->pipes_msaa[b], NULL); cs->pipes_msaa[b] = VK_NULL_HANDLE; }
        if (cs->pipes_inst_msaa[b] != VK_NULL_HANDLE) { vkDestroyPipeline(win->vk_dev, cs->pipes_inst_msaa[b], NULL); cs->pipes_inst_msaa[b] = VK_NULL_HANDLE; }
        if (cs->pipes_hdr[b] != VK_NULL_HANDLE) { vkDestroyPipeline(win->vk_dev, cs->pipes_hdr[b], NULL); cs->pipes_hdr[b] = VK_NULL_HANDLE; }
        if (cs->pipes_inst_hdr[b] != VK_NULL_HANDLE) { vkDestroyPipeline(win->vk_dev, cs->pipes_inst_hdr[b], NULL); cs->pipes_inst_hdr[b] = VK_NULL_HANDLE; }
        if (cs->pipes_msaa_hdr[b] != VK_NULL_HANDLE) { vkDestroyPipeline(win->vk_dev, cs->pipes_msaa_hdr[b], NULL); cs->pipes_msaa_hdr[b] = VK_NULL_HANDLE; }
        if (cs->pipes_inst_msaa_hdr[b] != VK_NULL_HANDLE) { vkDestroyPipeline(win->vk_dev, cs->pipes_inst_msaa_hdr[b], NULL); cs->pipes_inst_msaa_hdr[b] = VK_NULL_HANDLE; }
    }
    if (cs->pipe_shadow != VK_NULL_HANDLE) { vkDestroyPipeline(win->vk_dev, cs->pipe_shadow, NULL); cs->pipe_shadow = VK_NULL_HANDLE; }
    if (cs->pipe_shadow_inst != VK_NULL_HANDLE) { vkDestroyPipeline(win->vk_dev, cs->pipe_shadow_inst, NULL); cs->pipe_shadow_inst = VK_NULL_HANDLE; }
    for (size_t di = win->vk_dyn_pipes_len; di > 0u; di--) {
        size_t idx = di - 1u;
        if (win->vk_dyn_pipes[idx].key.sh_slot == slot && win->vk_dyn_pipes[idx].key.sh_gen == gen) {
            if (win->vk_dyn_pipes[idx].pipe != VK_NULL_HANDLE) vkDestroyPipeline(win->vk_dev, win->vk_dyn_pipes[idx].pipe, NULL);
            win->vk_dyn_pipes[idx] = win->vk_dyn_pipes[--win->vk_dyn_pipes_len];
        }
    }
    if (cs->vs_mod != VK_NULL_HANDLE) { vkDestroyShaderModule(win->vk_dev, cs->vs_mod, NULL); cs->vs_mod = VK_NULL_HANDLE; }
    if (cs->vsi_mod != VK_NULL_HANDLE) { vkDestroyShaderModule(win->vk_dev, cs->vsi_mod, NULL); cs->vsi_mod = VK_NULL_HANDLE; }
    if (cs->fs_mod != VK_NULL_HANDLE) { vkDestroyShaderModule(win->vk_dev, cs->fs_mod, NULL); cs->fs_mod = VK_NULL_HANDLE; }
    cs->alive = 0u;
    cs->gen = (cs->gen == UINT32_MAX) ? 1u : (cs->gen + 1u);
    if (win->vk_c3d_active && win->vk_c3d_slot == slot && win->vk_c3d_gen == gen) win->vk_c3d_active = 0;
    if (win->vk_sh3d_free_len >= win->vk_sh3d_free_cap) {
        size_t nc = win->vk_sh3d_free_cap == 0u ? 16u : win->vk_sh3d_free_cap * 2u;
        uint32_t *next = realloc(win->vk_sh3d_free, nc * sizeof(uint32_t));
        if (next == NULL) return 1;
        win->vk_sh3d_free = next; win->vk_sh3d_free_cap = nc;
    }
    win->vk_sh3d_free[win->vk_sh3d_free_len++] = slot;
    return 1;
#else
    (void)handle; (void)slot; (void)gen;
    return 0;
#endif
}

int32_t fletch_linux_set_custom_shader_3d(
    uint64_t handle,
    uint32_t slot,
    uint32_t gen,
    uint32_t aux_tex_slot,
    uint32_t aux_tex_gen,
    const FletchLinuxShader3DScene *scene,
    const uint8_t *params_ptr,
    size_t params_len
) {
#if FLETCH_HAVE_VK_RENDER
    if (handle == 0u || gen == 0u || scene == NULL) return 0;
    FletchLinuxWindow *win = (FletchLinuxWindow *)(uintptr_t)handle;
    if (!win->vk_ready || (size_t)slot >= win->vk_sh3d_len) return 0;
    if (!win->vk_shaders_3d[slot].alive || win->vk_shaders_3d[slot].gen != gen) return 0;
    win->vk_c3d_active = 1;
    win->vk_c3d_slot = slot;
    win->vk_c3d_gen = gen;
    win->vk_c3d_aux_slot[0] = aux_tex_slot;
    win->vk_c3d_aux_gen[0] = aux_tex_gen;
    win->vk_c3d_scene = *scene;
    memset(win->vk_c3d_params, 0, sizeof(win->vk_c3d_params));
    if (params_ptr != NULL && params_len > 0u) {
        size_t cp = params_len < 1024u ? params_len : 1024u;
        memcpy(win->vk_c3d_params, params_ptr, cp);
    }
    return 1;
#else
    (void)handle; (void)slot; (void)gen; (void)aux_tex_slot; (void)aux_tex_gen; (void)scene; (void)params_ptr; (void)params_len;
    return 0;
#endif
}

void fletch_linux_set_custom_shader_3d_slot(uint64_t handle, uint32_t slot_idx, uint32_t tex_slot, uint32_t tex_gen) {
#if FLETCH_HAVE_VK_RENDER
    if (handle == 0u) return;
    FletchLinuxWindow *win = (FletchLinuxWindow *)(uintptr_t)handle;
    if (slot_idx < 8u) {
        win->vk_c3d_aux_slot[slot_idx] = tex_slot;
        win->vk_c3d_aux_gen[slot_idx] = tex_gen;
    } else if (slot_idx == 8u) {
        win->vk_c3d_depth_slot = tex_slot;
        win->vk_c3d_depth_gen = tex_gen;
    }
#else
    (void)handle; (void)slot_idx; (void)tex_slot; (void)tex_gen;
#endif
}

void fletch_linux_clear_custom_shader_3d(uint64_t handle) {
#if FLETCH_HAVE_VK_RENDER
    if (handle == 0u) return;
    FletchLinuxWindow *win = (FletchLinuxWindow *)(uintptr_t)handle;
    win->vk_c3d_active = 0;
#else
    (void)handle;
#endif
}

void fletch_linux_set_material_maps(
    uint64_t handle,
    uint32_t normal_slot,
    uint32_t normal_gen,
    uint32_t mr_slot,
    uint32_t mr_gen,
    uint32_t em_slot,
    uint32_t em_gen
) {
#if FLETCH_HAVE_VK_RENDER
    if (handle == 0u) return;
    FletchLinuxWindow *win = (FletchLinuxWindow *)(uintptr_t)handle;
    win->pbr_normal_slot = normal_slot;
    win->pbr_normal_gen = normal_gen;
    win->pbr_mr_slot = mr_slot;
    win->pbr_mr_gen = mr_gen;
    win->pbr_em_slot = em_slot;
    win->pbr_em_gen = em_gen;
#else
    (void)handle; (void)normal_slot; (void)normal_gen; (void)mr_slot; (void)mr_gen; (void)em_slot; (void)em_gen;
#endif
}

int32_t fletch_linux_draw_skybox_3d(
    uint64_t handle,
    const FletchLinuxSkyboxUniforms *sky_u,
    const FletchLinuxEnvShadowUniforms *env
) {
#if FLETCH_HAVE_VK_RENDER
    if (handle == 0u || sky_u == NULL || env == NULL) return 0;
    FletchLinuxWindow *win = (FletchLinuxWindow *)(uintptr_t)handle;
    if (!win->vk_ready) return 0;
    VkImage img = VK_NULL_HANDLE;
    VkImageLayout *layout = NULL;
    VkFramebuffer fb = VK_NULL_HANDLE;
    uint32_t aw = 0u, ah = 0u;
    int32_t *pend_clear = NULL;
    uint8_t *clr = NULL;
    vk_active_target(win, &img, &layout, &fb, &aw, &ah, &pend_clear, &clr);
    if (fb == VK_NULL_HANDLE || aw == 0u || ah == 0u) return 0;
    int is_hdr = vk_active_is_hdr(win);
    FletchLinuxSkyboxUniforms sky_copy = *sky_u;
    sky_copy.cam_pos[3] = is_hdr ? 2.0f : 1.0f;
    memcpy(win->vk_sky_ptr, &sky_copy, sizeof(FletchLinuxSkyboxUniforms));
    memcpy(win->vk_env_ptr, env, sizeof(FletchLinuxEnvShadowUniforms));
    VkCommandBuffer cb = vk_begin_once(win);
    if (cb == VK_NULL_HANDLE) return 0;
    int is_msaa = (vk_active_msaa(win) > 1u);
    int do_clear = (*pend_clear || *layout == VK_IMAGE_LAYOUT_UNDEFINED);
    if (!do_clear) vk_transition_image(cb, img, *layout, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);
    vk_prepare_active_rt_depth(win, cb, do_clear);
    VkClearValue clears[2];
    clears[0].color.float32[0] = (float)clr[0] / 255.0f;
    clears[0].color.float32[1] = (float)clr[1] / 255.0f;
    clears[0].color.float32[2] = (float)clr[2] / 255.0f;
    clears[0].color.float32[3] = (float)clr[3] / 255.0f;
    clears[1].depthStencil.depth = 1.0f;
    clears[1].depthStencil.stencil = 0u;
    VkRenderPass rp = vk_active_rp(win, do_clear, is_msaa, is_hdr);
    VkRenderPassBeginInfo rpbi = {
        .sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO,
        .renderPass = rp,
        .framebuffer = fb,
        .renderArea = { .offset = { 0, 0 }, .extent = { aw, ah } },
        .clearValueCount = do_clear ? 2u : 0u,
        .pClearValues = do_clear ? clears : NULL,
    };
    vkCmdBeginRenderPass(cb, &rpbi, VK_SUBPASS_CONTENTS_INLINE);
    VkPipeline sky_pipe = is_hdr
        ? (is_msaa ? win->vk_pipe_sky_msaa_hdr : win->vk_pipe_sky_hdr)
        : (is_msaa ? win->vk_pipe_sky_msaa : win->vk_pipe_sky);
    vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, sky_pipe);
    VkViewport vp = { .x = 0.0f, .y = 0.0f, .width = (float)aw, .height = (float)ah, .minDepth = 0.0f, .maxDepth = 1.0f };
    int64_t sx0 = 0, sy0 = 0, sx1 = (int64_t)aw, sy1 = (int64_t)ah;
    if (win->scissor_enabled) {
        double scx = (win->vk_rt_depth == 0 && win->width > 0u) ? ((double)aw / (double)win->width) : 1.0;
        double scy = (win->vk_rt_depth == 0 && win->height > 0u) ? ((double)ah / (double)win->height) : 1.0;
        int64_t rx0 = (int64_t)floor((double)win->scissor_x * scx);
        int64_t ry0 = (int64_t)floor((double)win->scissor_y * scy);
        int64_t rx1 = (int64_t)ceil(((double)win->scissor_x + (double)win->scissor_w) * scx);
        int64_t ry1 = (int64_t)ceil(((double)win->scissor_y + (double)win->scissor_h) * scy);
        if (rx0 > sx0) sx0 = rx0;
        if (ry0 > sy0) sy0 = ry0;
        if (rx1 < sx1) sx1 = rx1;
        if (ry1 < sy1) sy1 = ry1;
    }
    VkRect2D sc = {
        .offset = { (int32_t)sx0, (int32_t)sy0 },
        .extent = { (sx1 > sx0) ? (uint32_t)(sx1 - sx0) : 0u, (sy1 > sy0) ? (uint32_t)(sy1 - sy0) : 0u },
    };
    vkCmdSetViewport(cb, 0u, 1u, &vp);
    vkCmdSetScissor(cb, 0u, 1u, &sc);
    VkDescriptorSet sets[2] = { win->vk_white.desc, win->vk_env_desc };
    vkCmdBindDescriptorSets(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, win->vk_pipe_layout_3d, 0u, 2u, sets, 0u, NULL);
    if (sc.extent.width > 0u && sc.extent.height > 0u) vkCmdDraw(cb, 3u, 1u, 0u, 0u);
    vkCmdEndRenderPass(cb);
    int sub_ok = vk_end_once(win, cb);
    if (sub_ok != 0) {
        *layout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
        *pend_clear = 0;
        vk_mark_active_rt_depth_attached(win);
    }
    return sub_ok > 0 ? 1 : 0;
#else
    (void)handle; (void)sky_u; (void)env;
    return 0;
#endif
}

int32_t fletch_linux_submit_batch_3d_inst(
    uint64_t handle,
    const FletchLinuxVertex3D *verts,
    size_t vert_count,
    const uint32_t *indices,
    size_t index_count,
    const FletchLinuxDrawCmd *cmds,
    size_t cmd_count,
    const FletchLinuxInstance3D *instances,
    size_t instance_count,
    const FletchLinuxUniforms3D *uniforms
) {
    if (handle == 0u) return 0;
#if FLETCH_HAVE_VK_RENDER
    FletchLinuxWindow *win = (FletchLinuxWindow *)(uintptr_t)handle;
    if (win->vk_lost) return 0;
#endif
    if (vert_count == 0u || index_count == 0u || cmd_count == 0u || instance_count == 0u) return 1;
    if (verts == NULL || indices == NULL || cmds == NULL || instances == NULL || uniforms == NULL) return 0;
    if (!validate_draw_cmds(index_count, cmds, cmd_count)) return 0;
#if FLETCH_HAVE_VK_RENDER
    if (win->vk_ready) {
        if (vert_count > SIZE_MAX / sizeof(FletchLinuxVertex3D)) return 0;
        return vk_submit_common(win, 1, verts, vert_count * sizeof(FletchLinuxVertex3D), indices, index_count, cmds, cmd_count, instances, instance_count, uniforms, VK_NULL_HANDLE, VK_NULL_HANDLE);
    }
#endif
    return 1;
}

uint64_t fletch_linux_mesh_create(
    uint64_t handle,
    const FletchLinuxVertex3D *verts,
    size_t vert_count,
    const uint32_t *indices,
    size_t index_count
) {
#if FLETCH_HAVE_VK_RENDER
    if (handle == 0u || verts == NULL || indices == NULL) return 0u;
    if (vert_count == 0u || vert_count > UINT32_MAX || index_count < 3u || index_count > UINT32_MAX || (index_count % 3u) != 0u) return 0u;
    if (vert_count > SIZE_MAX / sizeof(FletchLinuxVertex3D) || index_count > SIZE_MAX / sizeof(uint32_t)) return 0u;
    for (size_t i = 0u; i < index_count; i++) {
        if ((size_t)indices[i] >= vert_count) return 0u;
    }
    FletchLinuxWindow *win = (FletchLinuxWindow *)(uintptr_t)handle;
    if (!win->vk_ready || win->vk_lost) return 0u;
    size_t vbytes = vert_count * sizeof(FletchLinuxVertex3D);
    size_t ibytes = index_count * sizeof(uint32_t);
    VkBuffer vbuf = VK_NULL_HANDLE, ibuf = VK_NULL_HANDLE;
    VkDeviceMemory vmem = VK_NULL_HANDLE, imem = VK_NULL_HANDLE;
    VkMemoryPropertyFlags mflags = VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT;
    if (!vk_create_buffer(win, (VkDeviceSize)vbytes, VK_BUFFER_USAGE_VERTEX_BUFFER_BIT, mflags, &vbuf, &vmem)) return 0u;
    void *ptr = NULL;
    if (vkMapMemory(win->vk_dev, vmem, 0u, (VkDeviceSize)vbytes, 0u, &ptr) != VK_SUCCESS || ptr == NULL) {
        vkDestroyBuffer(win->vk_dev, vbuf, NULL);
        vkFreeMemory(win->vk_dev, vmem, NULL);
        return 0u;
    }
    memcpy(ptr, verts, vbytes);
    vkUnmapMemory(win->vk_dev, vmem);
    if (!vk_create_buffer(win, (VkDeviceSize)ibytes, VK_BUFFER_USAGE_INDEX_BUFFER_BIT, mflags, &ibuf, &imem)) {
        vkDestroyBuffer(win->vk_dev, vbuf, NULL);
        vkFreeMemory(win->vk_dev, vmem, NULL);
        return 0u;
    }
    ptr = NULL;
    if (vkMapMemory(win->vk_dev, imem, 0u, (VkDeviceSize)ibytes, 0u, &ptr) != VK_SUCCESS || ptr == NULL) {
        vkDestroyBuffer(win->vk_dev, ibuf, NULL);
        vkFreeMemory(win->vk_dev, imem, NULL);
        vkDestroyBuffer(win->vk_dev, vbuf, NULL);
        vkFreeMemory(win->vk_dev, vmem, NULL);
        return 0u;
    }
    memcpy(ptr, indices, ibytes);
    vkUnmapMemory(win->vk_dev, imem);
    uint32_t slot = 0u;
    if (win->vk_mesh_free_len > 0u) {
        slot = win->vk_mesh_free[--win->vk_mesh_free_len];
    } else {
        if (win->vk_mesh_len >= UINT32_MAX) {
            vkDestroyBuffer(win->vk_dev, ibuf, NULL);
            vkFreeMemory(win->vk_dev, imem, NULL);
            vkDestroyBuffer(win->vk_dev, vbuf, NULL);
            vkFreeMemory(win->vk_dev, vmem, NULL);
            return 0u;
        }
        if (win->vk_mesh_len == win->vk_mesh_cap) {
            if (win->vk_mesh_cap > SIZE_MAX / 2u) {
                vkDestroyBuffer(win->vk_dev, ibuf, NULL);
                vkFreeMemory(win->vk_dev, imem, NULL);
                vkDestroyBuffer(win->vk_dev, vbuf, NULL);
                vkFreeMemory(win->vk_dev, vmem, NULL);
                return 0u;
            }
            size_t nc = win->vk_mesh_cap == 0u ? 16u : win->vk_mesh_cap * 2u;
            if (nc > SIZE_MAX / sizeof(FletchVkMeshSlot)) {
                vkDestroyBuffer(win->vk_dev, ibuf, NULL);
                vkFreeMemory(win->vk_dev, imem, NULL);
                vkDestroyBuffer(win->vk_dev, vbuf, NULL);
                vkFreeMemory(win->vk_dev, vmem, NULL);
                return 0u;
            }
            FletchVkMeshSlot *nm = realloc(win->vk_meshes, nc * sizeof(FletchVkMeshSlot));
            if (nm == NULL) {
                vkDestroyBuffer(win->vk_dev, ibuf, NULL);
                vkFreeMemory(win->vk_dev, imem, NULL);
                vkDestroyBuffer(win->vk_dev, vbuf, NULL);
                vkFreeMemory(win->vk_dev, vmem, NULL);
                return 0u;
            }
            memset(nm + win->vk_mesh_cap, 0, (nc - win->vk_mesh_cap) * sizeof(FletchVkMeshSlot));
            win->vk_meshes = nm;
            win->vk_mesh_cap = nc;
        }
        slot = (uint32_t)win->vk_mesh_len++;
        win->vk_meshes[slot].gen = 1u;
    }
    FletchVkMeshSlot *ms = &win->vk_meshes[slot];
    if (ms->gen == 0u) ms->gen = 1u;
    ms->vbuf = vbuf;
    ms->vmem = vmem;
    ms->ibuf = ibuf;
    ms->imem = imem;
    ms->vbuf_cap = vbytes;
    ms->ibuf_cap = ibytes;
    ms->vert_count = (uint32_t)vert_count;
    ms->index_count = (uint32_t)index_count;
    ms->alive = 1u;
    return (uint64_t)slot | ((uint64_t)ms->gen << 32u);
#else
    (void)handle; (void)verts; (void)vert_count; (void)indices; (void)index_count;
    return 0u;
#endif
}

int32_t fletch_linux_mesh_update(
    uint64_t handle,
    uint32_t slot,
    uint32_t gen,
    const FletchLinuxVertex3D *verts,
    size_t vert_count,
    const uint32_t *indices,
    size_t index_count
) {
#if FLETCH_HAVE_VK_RENDER
    if (handle == 0u || gen == 0u || verts == NULL || indices == NULL) return 0;
    if (vert_count == 0u || vert_count > UINT32_MAX || index_count < 3u || index_count > UINT32_MAX || (index_count % 3u) != 0u) return 0;
    if (vert_count > SIZE_MAX / sizeof(FletchLinuxVertex3D) || index_count > SIZE_MAX / sizeof(uint32_t)) return 0;
    for (size_t i = 0u; i < index_count; i++) {
        if ((size_t)indices[i] >= vert_count) return 0;
    }
    FletchLinuxWindow *win = (FletchLinuxWindow *)(uintptr_t)handle;
    if (!win->vk_ready || win->vk_lost || slot >= win->vk_mesh_len) return 0;
    FletchVkMeshSlot *ms = &win->vk_meshes[slot];
    if (!ms->alive || ms->gen != gen) return 0;
    size_t vbytes = vert_count * sizeof(FletchLinuxVertex3D);
    size_t ibytes = index_count * sizeof(uint32_t);
    VkResult wr = vkDeviceWaitIdle(win->vk_dev);
    if (wr != VK_SUCCESS) {
        if (wr == VK_ERROR_DEVICE_LOST) { win->vk_ready = 0; win->vk_lost = 1; }
        return 0;
    }
    if (vbytes <= ms->vbuf_cap && ibytes <= ms->ibuf_cap && ms->vbuf != VK_NULL_HANDLE && ms->ibuf != VK_NULL_HANDLE) {
        void *ptr = NULL;
        if (vkMapMemory(win->vk_dev, ms->vmem, 0u, (VkDeviceSize)vbytes, 0u, &ptr) != VK_SUCCESS || ptr == NULL) return 0;
        memcpy(ptr, verts, vbytes);
        vkUnmapMemory(win->vk_dev, ms->vmem);
        ptr = NULL;
        if (vkMapMemory(win->vk_dev, ms->imem, 0u, (VkDeviceSize)ibytes, 0u, &ptr) != VK_SUCCESS || ptr == NULL) return 0;
        memcpy(ptr, indices, ibytes);
        vkUnmapMemory(win->vk_dev, ms->imem);
        ms->vert_count = (uint32_t)vert_count;
        ms->index_count = (uint32_t)index_count;
        return 1;
    }
    VkMemoryPropertyFlags mflags = VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT;
    VkBuffer vbuf = ms->vbuf, ibuf = ms->ibuf;
    VkDeviceMemory vmem = ms->vmem, imem = ms->imem;
    size_t vcap = ms->vbuf_cap, icap = ms->ibuf_cap;
    if (vbytes > vcap || vbuf == VK_NULL_HANDLE) {
        VkBuffer nvb = VK_NULL_HANDLE; VkDeviceMemory nvm = VK_NULL_HANDLE;
        if (!vk_create_buffer(win, (VkDeviceSize)vbytes, VK_BUFFER_USAGE_VERTEX_BUFFER_BIT, mflags, &nvb, &nvm)) return 0;
        vbuf = nvb; vmem = nvm; vcap = vbytes;
    }
    if (ibytes > icap || ibuf == VK_NULL_HANDLE) {
        VkBuffer nib = VK_NULL_HANDLE; VkDeviceMemory nim = VK_NULL_HANDLE;
        if (!vk_create_buffer(win, (VkDeviceSize)ibytes, VK_BUFFER_USAGE_INDEX_BUFFER_BIT, mflags, &nib, &nim)) {
            if (vbuf != ms->vbuf) { vkDestroyBuffer(win->vk_dev, vbuf, NULL); vkFreeMemory(win->vk_dev, vmem, NULL); }
            return 0;
        }
        ibuf = nib; imem = nim; icap = ibytes;
    }
    void *ptr = NULL;
    if (vkMapMemory(win->vk_dev, vmem, 0u, (VkDeviceSize)vbytes, 0u, &ptr) != VK_SUCCESS || ptr == NULL) {
        if (vbuf != ms->vbuf) { vkDestroyBuffer(win->vk_dev, vbuf, NULL); vkFreeMemory(win->vk_dev, vmem, NULL); }
        if (ibuf != ms->ibuf) { vkDestroyBuffer(win->vk_dev, ibuf, NULL); vkFreeMemory(win->vk_dev, imem, NULL); }
        return 0;
    }
    memcpy(ptr, verts, vbytes);
    vkUnmapMemory(win->vk_dev, vmem);
    ptr = NULL;
    if (vkMapMemory(win->vk_dev, imem, 0u, (VkDeviceSize)ibytes, 0u, &ptr) != VK_SUCCESS || ptr == NULL) {
        if (vbuf != ms->vbuf) { vkDestroyBuffer(win->vk_dev, vbuf, NULL); vkFreeMemory(win->vk_dev, vmem, NULL); }
        if (ibuf != ms->ibuf) { vkDestroyBuffer(win->vk_dev, ibuf, NULL); vkFreeMemory(win->vk_dev, imem, NULL); }
        return 0;
    }
    memcpy(ptr, indices, ibytes);
    vkUnmapMemory(win->vk_dev, imem);
    if (vbuf != ms->vbuf) {
        if (ms->vbuf != VK_NULL_HANDLE) vkDestroyBuffer(win->vk_dev, ms->vbuf, NULL);
        if (ms->vmem != VK_NULL_HANDLE) vkFreeMemory(win->vk_dev, ms->vmem, NULL);
    }
    if (ibuf != ms->ibuf) {
        if (ms->ibuf != VK_NULL_HANDLE) vkDestroyBuffer(win->vk_dev, ms->ibuf, NULL);
        if (ms->imem != VK_NULL_HANDLE) vkFreeMemory(win->vk_dev, ms->imem, NULL);
    }
    ms->vbuf = vbuf; ms->vmem = vmem; ms->vbuf_cap = vcap;
    ms->ibuf = ibuf; ms->imem = imem; ms->ibuf_cap = icap;
    ms->vert_count = (uint32_t)vert_count;
    ms->index_count = (uint32_t)index_count;
    return 1;
#else
    (void)handle; (void)slot; (void)gen; (void)verts; (void)vert_count; (void)indices; (void)index_count;
    return 0;
#endif
}

int32_t fletch_linux_mesh_destroy(uint64_t handle, uint32_t slot, uint32_t gen) {
#if FLETCH_HAVE_VK_RENDER
    if (handle == 0u || gen == 0u) return 0;
    FletchLinuxWindow *win = (FletchLinuxWindow *)(uintptr_t)handle;
    if (!win->vk_ready || win->vk_lost || slot >= win->vk_mesh_len) return 0;
    FletchVkMeshSlot *ms = &win->vk_meshes[slot];
    if (!ms->alive || ms->gen != gen) return 0;
    VkResult wr = vkDeviceWaitIdle(win->vk_dev);
    if (wr != VK_SUCCESS) {
        if (wr == VK_ERROR_DEVICE_LOST) {
            win->vk_ready = 0;
            win->vk_lost = 1;
        }
        return 0;
    }
    if (ms->ibuf != VK_NULL_HANDLE) { vkDestroyBuffer(win->vk_dev, ms->ibuf, NULL); ms->ibuf = VK_NULL_HANDLE; }
    if (ms->imem != VK_NULL_HANDLE) { vkFreeMemory(win->vk_dev, ms->imem, NULL); ms->imem = VK_NULL_HANDLE; }
    if (ms->vbuf != VK_NULL_HANDLE) { vkDestroyBuffer(win->vk_dev, ms->vbuf, NULL); ms->vbuf = VK_NULL_HANDLE; }
    if (ms->vmem != VK_NULL_HANDLE) { vkFreeMemory(win->vk_dev, ms->vmem, NULL); ms->vmem = VK_NULL_HANDLE; }
    ms->vert_count = 0u;
    ms->index_count = 0u;
    ms->vbuf_cap = 0u;
    ms->ibuf_cap = 0u;
    ms->alive = 0u;
    ms->gen = (ms->gen == 0xFFFFFFFFu) ? 1u : (ms->gen + 1u);
    if (win->vk_mesh_free_len == win->vk_mesh_free_cap) {
        if (win->vk_mesh_free_cap > SIZE_MAX / 2u) return 1;
        size_t nc = win->vk_mesh_free_cap == 0u ? 16u : win->vk_mesh_free_cap * 2u;
        if (nc > SIZE_MAX / sizeof(uint32_t)) return 1;
        uint32_t *nf = realloc(win->vk_mesh_free, nc * sizeof(uint32_t));
        if (nf == NULL) return 1;
        win->vk_mesh_free = nf;
        win->vk_mesh_free_cap = nc;
    }
    win->vk_mesh_free[win->vk_mesh_free_len++] = slot;
    return 1;
#else
    (void)handle; (void)slot; (void)gen;
    return 0;
#endif
}

int32_t fletch_linux_mesh_valid(uint64_t handle, uint32_t slot, uint32_t gen) {
#if FLETCH_HAVE_VK_RENDER
    if (handle == 0u || gen == 0u) return 0;
    FletchLinuxWindow *win = (FletchLinuxWindow *)(uintptr_t)handle;
    if (!win->vk_ready || win->vk_lost || slot >= win->vk_mesh_len) return 0;
    FletchVkMeshSlot *ms = &win->vk_meshes[slot];
    return (ms->alive && ms->gen == gen && ms->vbuf != VK_NULL_HANDLE && ms->ibuf != VK_NULL_HANDLE) ? 1 : 0;
#else
    (void)handle; (void)slot; (void)gen;
    return 0;
#endif
}

int32_t fletch_linux_submit_mesh_3d(
    uint64_t handle,
    uint32_t mesh_slot,
    uint32_t mesh_gen,
    uint32_t tex_slot,
    uint32_t tex_gen,
    const FletchLinuxInstance3D *instances,
    size_t instance_count,
    const FletchLinuxUniforms3D *uniforms
) {
#if FLETCH_HAVE_VK_RENDER
    if (handle == 0u || uniforms == NULL) return 0;
    FletchLinuxWindow *win = (FletchLinuxWindow *)(uintptr_t)handle;
    if (!win->vk_ready || win->vk_lost) return 0;
    if (instance_count == 0u) return 1;
    if (instances == NULL) return 0;
    if (mesh_gen == 0u || mesh_slot >= win->vk_mesh_len) return 1;
    FletchVkMeshSlot *ms = &win->vk_meshes[mesh_slot];
    if (!ms->alive || ms->gen != mesh_gen || ms->vbuf == VK_NULL_HANDLE || ms->ibuf == VK_NULL_HANDLE) return 1;
    FletchLinuxDrawCmd cmd = { 0u, ms->index_count, tex_slot, tex_gen };
    return vk_submit_common(win, 1, NULL, (size_t)ms->vert_count * sizeof(FletchLinuxVertex3D), NULL, ms->index_count, &cmd, 1u, instances, instance_count, uniforms, ms->vbuf, ms->ibuf);
#else
    (void)handle; (void)mesh_slot; (void)mesh_gen; (void)tex_slot; (void)tex_gen; (void)instances; (void)instance_count; (void)uniforms;
    return 0;
#endif
}

int32_t fletch_linux_has_swapchain(uint64_t handle) {
#if FLETCH_HAVE_VK_RENDER
    if (handle == 0u) return 0;
    return (((FletchLinuxWindow *)(uintptr_t)handle)->vk_swapchain != VK_NULL_HANDLE) ? 1 : 0;
#else
    (void)handle;
    return 0;
#endif
}

uint64_t fletch_linux_shader_create(uint64_t handle, const uint8_t *glsl_src, size_t glsl_len) {
#if FLETCH_HAVE_VK_RENDER
    if (handle == 0u || glsl_src == NULL || glsl_len == 0u || glsl_len >= 16u * 1024u * 1024u) return 0u;
    FletchLinuxWindow *win = (FletchLinuxWindow *)(uintptr_t)handle;
    if (!win->vk_ready || win->vk_sh_vs == VK_NULL_HANDLE) return 0u;
    char *zsrc = malloc(glsl_len + 1u);
    if (zsrc == NULL) return 0u;
    memcpy(zsrc, glsl_src, glsl_len);
    zsrc[glsl_len] = '\0';
    if (win->vk_shaderc == NULL) {
        win->vk_shaderc = shaderc_compiler_initialize();
    }
    if (win->vk_shaderc == NULL) { free(zsrc); return 0u; }
    VkShaderModule fs = vk_compile_glsl(win, win->vk_shaderc, zsrc, shaderc_glsl_fragment_shader);
    free(zsrc);
    if (fs == VK_NULL_HANDLE) return 0u;

    uint32_t slot = 0u;
    if (win->vk_sh_free_len > 0u) {
        slot = win->vk_sh_free[--win->vk_sh_free_len];
    } else {
        if (win->vk_sh_len == win->vk_sh_cap) {
            size_t nc = win->vk_sh_cap == 0u ? 8u : win->vk_sh_cap * 2u;
            FletchVkShaderSlot *ns = realloc(win->vk_shaders, nc * sizeof(FletchVkShaderSlot));
            if (ns == NULL) { vkDestroyShaderModule(win->vk_dev, fs, NULL); return 0u; }
            memset(ns + win->vk_sh_cap, 0, (nc - win->vk_sh_cap) * sizeof(FletchVkShaderSlot));
            win->vk_shaders = ns; win->vk_sh_cap = nc;
        }
        slot = (uint32_t)win->vk_sh_len++;
        win->vk_shaders[slot].gen = 1u;
    }
    FletchVkShaderSlot *ss = &win->vk_shaders[slot];
    int ok = 1;
    for (uint32_t b = 0u; b < 4u; b++) {
        ss->pipes[b] = vk_create_shader_pipe(win, fs, b, 0);
        if (ss->pipes[b] == VK_NULL_HANDLE) ok = 0;
        if (win->vk_rp_msaa_load != VK_NULL_HANDLE) {
            ss->pipes_msaa[b] = vk_create_shader_pipe(win, fs, b, 1);
            if (ss->pipes_msaa[b] == VK_NULL_HANDLE) ok = 0;
        }
        if (win->vk_rp_hdr_load != VK_NULL_HANDLE) {
            ss->pipes_hdr[b] = vk_create_shader_pipe_rp(win, fs, b, VK_SAMPLE_COUNT_1_BIT, win->vk_rp_hdr_load);
            if (ss->pipes_hdr[b] == VK_NULL_HANDLE) ok = 0;
        }
        if (win->vk_rp_hdr_msaa_load != VK_NULL_HANDLE) {
            ss->pipes_msaa_hdr[b] = vk_create_shader_pipe_rp(win, fs, b, win->vk_msaa_max, win->vk_rp_hdr_msaa_load);
            if (ss->pipes_msaa_hdr[b] == VK_NULL_HANDLE) ok = 0;
        }
    }
    vkDestroyShaderModule(win->vk_dev, fs, NULL);
    if (!ok) {
        for (uint32_t b = 0u; b < 4u; b++) {
            if (ss->pipes[b] != VK_NULL_HANDLE) { vkDestroyPipeline(win->vk_dev, ss->pipes[b], NULL); ss->pipes[b] = VK_NULL_HANDLE; }
            if (ss->pipes_msaa[b] != VK_NULL_HANDLE) { vkDestroyPipeline(win->vk_dev, ss->pipes_msaa[b], NULL); ss->pipes_msaa[b] = VK_NULL_HANDLE; }
            if (ss->pipes_hdr[b] != VK_NULL_HANDLE) { vkDestroyPipeline(win->vk_dev, ss->pipes_hdr[b], NULL); ss->pipes_hdr[b] = VK_NULL_HANDLE; }
            if (ss->pipes_msaa_hdr[b] != VK_NULL_HANDLE) { vkDestroyPipeline(win->vk_dev, ss->pipes_msaa_hdr[b], NULL); ss->pipes_msaa_hdr[b] = VK_NULL_HANDLE; }
        }
        if (win->vk_sh_free_len < win->vk_sh_free_cap) win->vk_sh_free[win->vk_sh_free_len++] = slot;
        return 0u;
    }
    ss->alive = 1u;
    return (uint64_t)slot | ((uint64_t)ss->gen << 32u);
#else
    (void)handle; (void)glsl_src; (void)glsl_len;
    return 0u;
#endif
}

int32_t fletch_linux_shader_destroy(uint64_t handle, uint32_t slot, uint32_t gen) {
#if FLETCH_HAVE_VK_RENDER
    if (handle == 0u || gen == 0u) return 0;
    FletchLinuxWindow *win = (FletchLinuxWindow *)(uintptr_t)handle;
    if (!win->vk_ready || slot >= win->vk_sh_len) return 0;
    FletchVkShaderSlot *ss = &win->vk_shaders[slot];
    if (!ss->alive || ss->gen != gen) return 0;
    if (vkDeviceWaitIdle(win->vk_dev) == VK_ERROR_DEVICE_LOST) {
        win->vk_ready = 0;
        win->vk_lost = 1;
    }
    for (uint32_t b = 0u; b < 4u; b++) {
        if (ss->pipes[b] != VK_NULL_HANDLE) { vkDestroyPipeline(win->vk_dev, ss->pipes[b], NULL); ss->pipes[b] = VK_NULL_HANDLE; }
        if (ss->pipes_msaa[b] != VK_NULL_HANDLE) { vkDestroyPipeline(win->vk_dev, ss->pipes_msaa[b], NULL); ss->pipes_msaa[b] = VK_NULL_HANDLE; }
        if (ss->pipes_hdr[b] != VK_NULL_HANDLE) { vkDestroyPipeline(win->vk_dev, ss->pipes_hdr[b], NULL); ss->pipes_hdr[b] = VK_NULL_HANDLE; }
        if (ss->pipes_msaa_hdr[b] != VK_NULL_HANDLE) { vkDestroyPipeline(win->vk_dev, ss->pipes_msaa_hdr[b], NULL); ss->pipes_msaa_hdr[b] = VK_NULL_HANDLE; }
    }
    ss->alive = 0u;
    ss->gen = (ss->gen == 0xFFFFFFFFu) ? 1u : ss->gen + 1u;
    if (win->vk_sh_free_len == win->vk_sh_free_cap) {
        size_t nc = win->vk_sh_free_cap == 0u ? 8u : win->vk_sh_free_cap * 2u;
        uint32_t *nf = realloc(win->vk_sh_free, nc * sizeof(uint32_t));
        if (nf != NULL) { win->vk_sh_free = nf; win->vk_sh_free_cap = nc; }
    }
    if (win->vk_sh_free_len < win->vk_sh_free_cap) win->vk_sh_free[win->vk_sh_free_len++] = slot;
    return win->vk_lost ? 0 : 1;
#else
    (void)handle; (void)slot; (void)gen;
    return 0;
#endif
}

int32_t fletch_linux_shader_draw_tex_depth(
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
) {
#if FLETCH_HAVE_VK_RENDER
    if (handle == 0u || gen == 0u || frame_bytes == NULL || frame_len < 32u) return 0;
    FletchLinuxWindow *win = (FletchLinuxWindow *)(uintptr_t)handle;
    if (!win->vk_ready || slot >= win->vk_sh_len) return 0;
    FletchVkShaderSlot *ss = &win->vk_shaders[slot];
    if (!ss->alive || ss->gen != gen) return 0;

    VkImage img = VK_NULL_HANDLE;
    VkImageLayout *layout = NULL;
    VkFramebuffer fb = VK_NULL_HANDLE;
    uint32_t aw = 0u, ah = 0u;
    int32_t *pend_clear = NULL;
    uint8_t *clr = NULL;
    vk_active_target(win, &img, &layout, &fb, &aw, &ah, &pend_clear, &clr);
    if (fb == VK_NULL_HANDLE || aw == 0u || ah == 0u) return 0;

    double scx = (win->vk_rt_depth == 0 && win->width > 0u) ? ((double)aw / (double)win->width) : 1.0;
    double scy = (win->vk_rt_depth == 0 && win->height > 0u) ? ((double)ah / (double)win->height) : 1.0;
    int64_t x0 = 0, y0 = 0, x1 = (int64_t)aw, y1 = (int64_t)ah;
    if (win->scissor_enabled) {
        int64_t sx0 = (int64_t)floor((double)win->scissor_x * scx);
        int64_t sy0 = (int64_t)floor((double)win->scissor_y * scy);
        int64_t sx1 = (int64_t)ceil(((double)win->scissor_x + (double)win->scissor_w) * scx);
        int64_t sy1 = (int64_t)ceil(((double)win->scissor_y + (double)win->scissor_h) * scy);
        if (sx0 > x0) x0 = sx0;
        if (sy0 > y0) y0 = sy0;
        if (sx1 < x1) x1 = sx1;
        if (sy1 < y1) y1 = sy1;
    }
    if (has_dst) {
        if (!isfinite(dst_x) || !isfinite(dst_y) || !isfinite(dst_w) || !isfinite(dst_h) || dst_w <= 0.0f || dst_h <= 0.0f) return 1;
        double clx = fmax(-1000000.0, fmin(1000000.0, (double)dst_x)) * scx;
        double cly = fmax(-1000000.0, fmin(1000000.0, (double)dst_y)) * scy;
        double clw = fmin(1000000.0, (double)dst_w) * scx;
        double clh = fmin(1000000.0, (double)dst_h) * scy;
        int64_t dx0 = (int64_t)clx;
        int64_t dy0 = (int64_t)cly;
        int64_t dx1 = (int64_t)(clx + clw + 0.5);
        int64_t dy1 = (int64_t)(cly + clh + 0.5);
        if (dx0 > x0) x0 = dx0;
        if (dy0 > y0) y0 = dy0;
        if (dx1 < x1) x1 = dx1;
        if (dy1 < y1) y1 = dy1;
    }
    if (x1 <= x0 || y1 <= y0) return 1;
    VkRect2D sc = { .offset = { .x = (int32_t)x0, .y = (int32_t)y0 }, .extent = { .width = (uint32_t)(x1 - x0), .height = (uint32_t)(y1 - y0) } };

    VkImageView src_view = win->vk_white.view;
    VkSampler src_samp = win->vk_samplers[0];
    FletchVkTexSlot *ts_slot = NULL;
    if (tex_gen != 0u && tex_slot < win->vk_tex_len) {
        FletchVkTexSlot *cand = &win->vk_tex[tex_slot];
        if (cand->alive && cand->gen == tex_gen && cand->view != VK_NULL_HANDLE && cand->image != img && !vk_is_active_rt_tex(win, tex_slot, tex_gen)) {
            src_view = cand->view;
            src_samp = vk_tex_sampler(win, cand);
            ts_slot = cand;
        }
    }
    VkImageView d_view = win->vk_dummy_shadow_view;
    FletchVkTexSlot *ds_slot = NULL;
    if (depth_gen != 0u && depth_slot < win->vk_tex_len) {
        FletchVkTexSlot *cand = &win->vk_tex[depth_slot];
        if (cand->alive && cand->gen == depth_gen && cand->is_depth && cand->view != VK_NULL_HANDLE && !vk_is_active_rt_tex(win, depth_slot, depth_gen)) {
            d_view = cand->view;
            ds_slot = cand;
        }
    }
    VkWriteDescriptorSet sh_upd[2];
    uint32_t sh_upd_n = 0u;
    VkDescriptorImageInfo sh_ii = {
        .sampler = src_samp,
        .imageView = src_view,
        .imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
    };
    if (win->bound_sh_view != src_view || win->bound_sh_samp != src_samp) {
        sh_upd[sh_upd_n++] = (VkWriteDescriptorSet){
            .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,
            .dstSet = win->vk_sh_desc,
            .dstBinding = 2u,
            .descriptorCount = 1u,
            .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,
            .pImageInfo = &sh_ii,
        };
        win->bound_sh_view = src_view;
        win->bound_sh_samp = src_samp;
    }
    VkDescriptorImageInfo sh_di = {
        .sampler = win->vk_shadow_sampler,
        .imageView = d_view,
        .imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
    };
    if (win->bound_sh_depth_view != d_view) {
        sh_upd[sh_upd_n++] = (VkWriteDescriptorSet){
            .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,
            .dstSet = win->vk_sh_desc,
            .dstBinding = 3u,
            .descriptorCount = 1u,
            .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,
            .pImageInfo = &sh_di,
        };
        win->bound_sh_depth_view = d_view;
    }
    if (sh_upd_n > 0u) vkUpdateDescriptorSets(win->vk_dev, sh_upd_n, sh_upd, 0u, NULL);

    uint8_t frame_copy[32];
    memcpy(frame_copy, frame_bytes, 32u);
    if (win->vk_rt_depth == 0) {
        float res_wh[2] = { (float)aw, (float)ah };
        memcpy(frame_copy, res_wh, sizeof(res_wh));
    }
    memcpy(win->vk_sh_frame_ptr, frame_copy, 32u);
    size_t copy_n = (params_bytes != NULL && params_len > 0u) ? (params_len < 4096u ? params_len : 4096u) : 0u;
    size_t clear_n = (copy_n + 255u) & ~(size_t)255u;
    if (clear_n == 0u) clear_n = 256u;
    if (clear_n > 4096u) clear_n = 4096u;
    memset(win->vk_sh_params_ptr, 0, clear_n);
    if (copy_n > 0u) {
        memcpy(win->vk_sh_params_ptr, params_bytes, copy_n);
    }

    VkCommandBuffer cb = vk_begin_once(win);
    if (cb == VK_NULL_HANDLE) return 0;
    int ts_transitioned = 0;
    if (ts_slot != NULL && ts_slot->layout != VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL) {
        vk_transition_image(cb, ts_slot->image, ts_slot->layout, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
        ts_transitioned = 1;
    }
    int ds_transitioned = 0;
    if (ds_slot != NULL && ds_slot->layout != VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL) {
        vk_transition_image_ex(cb, ds_slot->image, vk_depth_barrier_aspect(win), 0u, 1u,
            ds_slot->layout, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
        ds_transitioned = 1;
    }
    int is_hdr = vk_active_is_hdr(win);
    int do_clear = (*pend_clear || *layout == VK_IMAGE_LAYOUT_UNDEFINED);
    if (!do_clear) vk_transition_image(cb, img, *layout, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);
    vk_prepare_active_rt_depth(win, cb, do_clear);
    VkClearValue clears[2];
    clears[0].color.float32[0] = (float)clr[0] / 255.0f;
    clears[0].color.float32[1] = (float)clr[1] / 255.0f;
    clears[0].color.float32[2] = (float)clr[2] / 255.0f;
    clears[0].color.float32[3] = (float)clr[3] / 255.0f;
    clears[1].depthStencil.depth = 1.0f;
    clears[1].depthStencil.stencil = 0u;
    uint32_t bm = win->blend_mode < 4u ? win->blend_mode : 0u;
    VkPipeline pipe_ms = is_hdr ? ss->pipes_msaa_hdr[bm] : ss->pipes_msaa[bm];
    VkPipeline pipe_1x = is_hdr ? ss->pipes_hdr[bm] : ss->pipes[bm];
    int is_msaa = (vk_active_msaa(win) > 1u && pipe_ms != VK_NULL_HANDLE);
    VkRenderPass sh_rp = vk_active_rp(win, do_clear, is_msaa, is_hdr);
    VkRenderPassBeginInfo rpbi = {
        .sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO,
        .renderPass = sh_rp,
        .framebuffer = fb,
        .renderArea = { .offset = { 0, 0 }, .extent = { aw, ah } },
        .clearValueCount = do_clear ? 2u : 0u,
        .pClearValues = do_clear ? clears : NULL,
    };
    vkCmdBeginRenderPass(cb, &rpbi, VK_SUBPASS_CONTENTS_INLINE);
    vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, is_msaa ? pipe_ms : pipe_1x);
    VkViewport vp = { .x = 0.0f, .y = 0.0f, .width = (float)aw, .height = (float)ah, .minDepth = 0.0f, .maxDepth = 1.0f };
    vkCmdSetViewport(cb, 0u, 1u, &vp);
    vkCmdSetScissor(cb, 0u, 1u, &sc);
    vkCmdBindDescriptorSets(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, win->vk_sh_layout, 0u, 1u, &win->vk_sh_desc, 0u, NULL);
    vkCmdDraw(cb, 3u, 1u, 0u, 0u);
    vkCmdEndRenderPass(cb);
    int sub_ok = vk_end_once(win, cb);
    if (sub_ok != 0) {
        if (ts_transitioned && ts_slot != NULL) {
            ts_slot->layout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
        }
        if (ds_transitioned && ds_slot != NULL) {
            ds_slot->layout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
        }
        *layout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
        *pend_clear = 0;
        vk_mark_active_rt_depth_attached(win);
    }
    if (sub_ok <= 0) return 0;
    return 1;
#else
    (void)handle; (void)slot; (void)gen; (void)tex_slot; (void)tex_gen; (void)depth_slot; (void)depth_gen;
    (void)frame_bytes; (void)frame_len; (void)params_bytes; (void)params_len;
    (void)has_dst; (void)dst_x; (void)dst_y; (void)dst_w; (void)dst_h;
    return 0;
#endif
}

int32_t fletch_linux_shader_draw_tex(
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
) {
    return fletch_linux_shader_draw_tex_depth(
        handle, slot, gen, tex_slot, tex_gen, 0u, 0u, frame_bytes, frame_len, params_bytes, params_len,
        has_dst, dst_x, dst_y, dst_w, dst_h
    );
}

int32_t fletch_linux_shader_draw(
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
) {
    return fletch_linux_shader_draw_tex(
        handle, slot, gen, 0u, 0u, frame_bytes, frame_len, params_bytes, params_len,
        has_dst, dst_x, dst_y, dst_w, dst_h
    );
}

int32_t fletch_linux_end_frame(uint64_t handle) {
    if (handle == 0u) return 0;
    FletchLinuxWindow *win = (FletchLinuxWindow *)(uintptr_t)handle;
    win->frame_open = 0;
#if FLETCH_HAVE_VK_RENDER
    if (win->vk_lost) return 0;
    if (!vk_flush_main_clear(win)) return 0;
    if (win->vk_ready && win->vk_color_layout != VK_IMAGE_LAYOUT_UNDEFINED &&
        (win->vk_swapchain != VK_NULL_HANDLE || (win->vk_surface != VK_NULL_HANDLE && win->vk_sc_dirty))) {
        if (win->vk_sc_dirty || win->vk_swapchain == VK_NULL_HANDLE) {
            VkResult wr0 = vkDeviceWaitIdle(win->vk_dev);
            if (wr0 == VK_ERROR_DEVICE_LOST) {
                win->vk_ready = 0;
                win->vk_lost = 1;
                return 0;
            }
            int sc_rc = vk_create_swapchain(win);
            if (sc_rc <= 0) return sc_rc == 0 ? 1 : 0;
        }
        uint32_t img_idx = 0u;
        VkResult acq = vkAcquireNextImageKHR(win->vk_dev, win->vk_swapchain, UINT64_MAX, win->vk_sem_acq, VK_NULL_HANDLE, &img_idx);
        if (acq == VK_ERROR_OUT_OF_DATE_KHR) {
            win->vk_sc_dirty = 1;
            return 1;
        }
        if (acq == VK_ERROR_DEVICE_LOST) {
            win->vk_ready = 0;
            win->vk_lost = 1;
            return 0;
        }
        if (acq != VK_SUCCESS && acq != VK_SUBOPTIMAL_KHR) {
            win->vk_sc_dirty = 1;
            return 0;
        }
        int subopt = (acq == VK_SUBOPTIMAL_KHR);
        if ((acq == VK_SUCCESS || acq == VK_SUBOPTIMAL_KHR) && img_idx < win->vk_sc_count) {
            VkCommandBuffer cb = vk_begin_once(win);
            if (cb != VK_NULL_HANDLE) {
                vk_transition_image(cb, win->vk_color_img, win->vk_color_layout, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);
                vk_transition_image(cb, win->vk_sc_images[img_idx], VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
                VkImageBlit blit = {
                    .srcSubresource = { .aspectMask = VK_IMAGE_ASPECT_COLOR_BIT, .mipLevel = 0u, .baseArrayLayer = 0u, .layerCount = 1u },
                    .srcOffsets = { { 0, 0, 0 }, { (int32_t)win->vk_color_w, (int32_t)win->vk_color_h, 1 } },
                    .dstSubresource = { .aspectMask = VK_IMAGE_ASPECT_COLOR_BIT, .mipLevel = 0u, .baseArrayLayer = 0u, .layerCount = 1u },
                    .dstOffsets = { { 0, 0, 0 }, { (int32_t)win->vk_sc_extent.width, (int32_t)win->vk_sc_extent.height, 1 } },
                };
                VkFilter flt = (win->vk_color_w == win->vk_sc_extent.width && win->vk_color_h == win->vk_sc_extent.height) ? VK_FILTER_NEAREST : VK_FILTER_LINEAR;
                vkCmdBlitImage(cb, win->vk_color_img, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, win->vk_sc_images[img_idx], VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1u, &blit, flt);
                vk_transition_image(cb, win->vk_color_img, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);
                vk_transition_image(cb, win->vk_sc_images[img_idx], VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_PRESENT_SRC_KHR);
                if (vkEndCommandBuffer(cb) != VK_SUCCESS) {
                    if (vkDeviceWaitIdle(win->vk_dev) == VK_ERROR_DEVICE_LOST) {
                        win->vk_ready = 0;
                        win->vk_lost = 1;
                        return 0;
                    }
                    (void)vk_recreate_sc_semaphores(win);
                    win->vk_sc_dirty = 1;
                    return 0;
                }
                VkPipelineStageFlags wait_stage = VK_PIPELINE_STAGE_TRANSFER_BIT;
                VkSubmitInfo si = {
                    .sType = VK_STRUCTURE_TYPE_SUBMIT_INFO,
                    .waitSemaphoreCount = 1u,
                    .pWaitSemaphores = &win->vk_sem_acq,
                    .pWaitDstStageMask = &wait_stage,
                    .commandBufferCount = 1u,
                    .pCommandBuffers = &cb,
                    .signalSemaphoreCount = 1u,
                    .pSignalSemaphores = &win->vk_sem_done,
                };
                VkResult sub = VK_ERROR_UNKNOWN;
                VkResult wait_res = VK_SUCCESS;
                if (win->vk_once_fence != VK_NULL_HANDLE && vkResetFences(win->vk_dev, 1u, &win->vk_once_fence) == VK_SUCCESS) {
                    sub = vkQueueSubmit(win->vk_queue, 1u, &si, win->vk_once_fence);
                    if (sub == VK_SUCCESS) {
                        wait_res = vkWaitForFences(win->vk_dev, 1u, &win->vk_once_fence, VK_TRUE, UINT64_MAX);
                    }
                } else {
                    sub = vkQueueSubmit(win->vk_queue, 1u, &si, VK_NULL_HANDLE);
                    wait_res = vkQueueWaitIdle(win->vk_queue);
                }
                if (sub == VK_ERROR_DEVICE_LOST || wait_res == VK_ERROR_DEVICE_LOST) {
                    win->vk_ready = 0;
                    win->vk_lost = 1;
                    return 0;
                }
                if (sub != VK_SUCCESS || wait_res != VK_SUCCESS) {
                    if (vkDeviceWaitIdle(win->vk_dev) == VK_ERROR_DEVICE_LOST) {
                        win->vk_ready = 0;
                        win->vk_lost = 1;
                        return 0;
                    }
                    (void)vk_recreate_sc_semaphores(win);
                    win->vk_sc_dirty = 1;
                    return 0;
                }
                win->vk_color_layout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
                VkPresentInfoKHR pi = {
                    .sType = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR,
                    .waitSemaphoreCount = 1u,
                    .pWaitSemaphores = &win->vk_sem_done,
                    .swapchainCount = 1u,
                    .pSwapchains = &win->vk_swapchain,
                    .pImageIndices = &img_idx,
                };
                VkResult pres = vkQueuePresentKHR(win->vk_queue, &pi);
                if (pres == VK_ERROR_OUT_OF_DATE_KHR) {
                    if (vkDeviceWaitIdle(win->vk_dev) == VK_ERROR_DEVICE_LOST) {
                        win->vk_ready = 0;
                        win->vk_lost = 1;
                        return 0;
                    }
                    int sem_ok = vk_recreate_sc_semaphores(win);
                    win->vk_sc_dirty = 1;
                    return (!sem_ok || win->vk_lost) ? 0 : 1;
                }
                if (pres == VK_ERROR_DEVICE_LOST) {
                    win->vk_ready = 0;
                    win->vk_lost = 1;
                    return 0;
                }
                if (pres != VK_SUCCESS && pres != VK_SUBOPTIMAL_KHR) {
                    if (vkDeviceWaitIdle(win->vk_dev) == VK_ERROR_DEVICE_LOST) {
                        win->vk_ready = 0;
                        win->vk_lost = 1;
                        return 0;
                    }
                    (void)vk_recreate_sc_semaphores(win);
                    win->vk_sc_dirty = 1;
                    return 0;
                }
                if (pres == VK_SUBOPTIMAL_KHR || subopt) {
                    win->vk_sc_dirty = 1;
                }
            } else {
                if (vkDeviceWaitIdle(win->vk_dev) == VK_ERROR_DEVICE_LOST) {
                    win->vk_ready = 0;
                    win->vk_lost = 1;
                    return 0;
                }
                (void)vk_recreate_sc_semaphores(win);
                win->vk_sc_dirty = 1;
                return 0;
            }
        }
    }
#endif
    return 1;
}

#if FLETCH_HAVE_PULSE || FLETCH_HAVE_ALSA
static void *linux_audio_worker(void *arg) {
    FletchLinuxAudio *ac = (FletchLinuxAudio *)arg;
    float buf[512];
    struct timespec slp = { .tv_sec = 0, .tv_nsec = 2000000L };
#if FLETCH_HAVE_PULSE
    int pa_has_written = 0;
    uint32_t idle_ticks = 0u;
    uint32_t pa_nodata_streak = 0u;
    uint32_t last_lat_frames = 0u;
#endif
    for (;;) {
        (void)pthread_mutex_lock(&ac->mu);
        if (ac->stop_req) {
            (void)pthread_mutex_unlock(&ac->mu);
            break;
        }
        uint32_t take = ac->count_frames < 256u ? ac->count_frames : 256u;
        for (uint32_t i = 0u; i < take; i++) {
            uint32_t src = ac->read_pos * 2u;
            buf[i * 2u] = ac->ring[src];
            buf[i * 2u + 1u] = ac->ring[src + 1u];
            ac->read_pos = (ac->read_pos + 1u) % ac->cap_frames;
        }
        ac->count_frames -= take;
        (void)pthread_mutex_unlock(&ac->mu);
        if (take == 0u) {
#if FLETCH_HAVE_PULSE
            if (ac->pa != NULL && pa_has_written && last_lat_frames > 0u) {
                idle_ticks += 1u;
                if (idle_ticks >= 10u) {
                    idle_ticks = 0u;
                    int lat_err = 0;
                    pa_usec_t lat = pa_simple_get_latency(ac->pa, &lat_err);
                    if (lat == (pa_usec_t)-1 && lat_err != 0 && lat_err != PA_ERR_NODATA) {
                        (void)pthread_mutex_lock(&ac->mu);
                        ac->audio_live = 0;
                        ac->pa_latency_frames = 0u;
                        ac->count_frames = 0u;
                        ac->read_pos = 0u;
                        ac->write_pos = 0u;
                        (void)pthread_mutex_unlock(&ac->mu);
                        break;
                    }
                    if (lat != (pa_usec_t)-1) {
                        uint64_t lf = ((uint64_t)lat * (uint64_t)ac->sample_rate) / 1000000ULL;
                        uint32_t lat_frames = (lf > (uint64_t)UINT32_MAX) ? UINT32_MAX : (uint32_t)lf;
                        pa_nodata_streak = 0u;
                        last_lat_frames = lat_frames;
                        (void)pthread_mutex_lock(&ac->mu);
                        ac->pa_latency_frames = lat_frames;
                        (void)pthread_mutex_unlock(&ac->mu);
                    } else {
                        pa_nodata_streak += 1u;
                        if (pa_nodata_streak >= 25u) {
                            pa_nodata_streak = 0u;
                            last_lat_frames = 0u;
                            (void)pthread_mutex_lock(&ac->mu);
                            ac->pa_latency_frames = 0u;
                            (void)pthread_mutex_unlock(&ac->mu);
                        }
                    }
                }
            }
#endif
            (void)nanosleep(&slp, NULL);
            continue;
        }
#if FLETCH_HAVE_PULSE
        if (ac->pa != NULL) {
            int pa_err = 0;
            if (pa_simple_write(ac->pa, buf, (size_t)take * 2u * sizeof(float), &pa_err) < 0) {
                (void)pthread_mutex_lock(&ac->mu);
                ac->audio_live = 0;
                ac->pa_latency_frames = 0u;
                ac->count_frames = 0u;
                ac->read_pos = 0u;
                ac->write_pos = 0u;
                (void)pthread_mutex_unlock(&ac->mu);
                break;
            }
            pa_has_written = 1;
            idle_ticks = 0u;
            int lat_err = 0;
            pa_usec_t lat = pa_simple_get_latency(ac->pa, &lat_err);
            if (lat == (pa_usec_t)-1 && lat_err != 0 && lat_err != PA_ERR_NODATA) {
                (void)pthread_mutex_lock(&ac->mu);
                ac->audio_live = 0;
                ac->pa_latency_frames = 0u;
                ac->count_frames = 0u;
                ac->read_pos = 0u;
                ac->write_pos = 0u;
                (void)pthread_mutex_unlock(&ac->mu);
                break;
            }
            if (lat != (pa_usec_t)-1) {
                pa_nodata_streak = 0u;
                uint64_t lf = ((uint64_t)lat * (uint64_t)ac->sample_rate) / 1000000ULL;
                uint32_t lat_frames = (lf > (uint64_t)UINT32_MAX) ? UINT32_MAX : (uint32_t)lf;
                last_lat_frames = lat_frames;
                (void)pthread_mutex_lock(&ac->mu);
                ac->pa_latency_frames = lat_frames;
                (void)pthread_mutex_unlock(&ac->mu);
            } else {
                if (pa_nodata_streak < 25u) pa_nodata_streak += 1u;
                if (pa_nodata_streak >= 25u) {
                    last_lat_frames = 0u;
                    (void)pthread_mutex_lock(&ac->mu);
                    ac->pa_latency_frames = 0u;
                    (void)pthread_mutex_unlock(&ac->mu);
                }
            }
            continue;
        }
#endif
#if FLETCH_HAVE_ALSA
        if (ac->alsa != NULL) {
            uint32_t off = 0u;
            int fatal = 0;
            while (off < take) {
                (void)pthread_mutex_lock(&ac->mu);
                int stop = ac->stop_req;
                (void)pthread_mutex_unlock(&ac->mu);
                if (stop) break;
                snd_pcm_sframes_t written = snd_pcm_writei(ac->alsa, buf + (size_t)off * 2u, (snd_pcm_uframes_t)(take - off));
                if (written == -EINTR) {
                    continue;
                }
                if (written == 0) {
                    (void)nanosleep(&slp, NULL);
                    continue;
                }
                if (written == -EPIPE) {
                    if (snd_pcm_prepare(ac->alsa) < 0) {
                        fatal = 1;
                        break;
                    }
                    continue;
                }
                if (written == -ESTRPIPE) {
                    int r = snd_pcm_resume(ac->alsa);
                    if (r == -EAGAIN) {
                        (void)nanosleep(&slp, NULL);
                        continue;
                    }
                    if (r < 0 && snd_pcm_prepare(ac->alsa) < 0) {
                        fatal = 1;
                        break;
                    }
                    continue;
                }
                if (written == -EAGAIN) {
                    (void)nanosleep(&slp, NULL);
                    continue;
                }
                if (written <= 0) {
                    fatal = 1;
                    break;
                }
                off += (uint32_t)written;
            }
            if (fatal) {
                (void)pthread_mutex_lock(&ac->mu);
                ac->audio_live = 0;
                ac->pa_latency_frames = 0u;
                ac->count_frames = 0u;
                ac->read_pos = 0u;
                ac->write_pos = 0u;
                (void)pthread_mutex_unlock(&ac->mu);
                break;
            }
        }
#endif
    }
    return NULL;
}
#endif

uint64_t fletch_linux_audio_create(uint32_t sample_rate, int32_t headless_null) {
    uint32_t sr = (sample_rate == 0u) ? 48000u : sample_rate;
    FletchLinuxAudio *ac = calloc(1u, sizeof(FletchLinuxAudio));
    if (ac == NULL) {
        return 0u;
    }
    if (pthread_mutex_init(&ac->mu, NULL) != 0) {
        free(ac);
        return 0u;
    }
    ac->sample_rate = sr;
    ac->headless = headless_null;
    ac->cap_frames = sr;
    ac->ring = calloc((size_t)ac->cap_frames * 2u, sizeof(float));
    if (ac->ring == NULL) {
        (void)pthread_mutex_destroy(&ac->mu);
        free(ac);
        return 0u;
    }

    if (!headless_null) {
#if FLETCH_HAVE_PULSE
        pa_sample_spec spec = {
            .format = PA_SAMPLE_FLOAT32LE,
            .rate = sr,
            .channels = 2,
        };
        int pa_err = 0;
        uint32_t target_bytes = (sr * 2u * (uint32_t)sizeof(float)) / 20u;
        target_bytes &= ~7u;
        if (target_bytes < 1024u) target_bytes = 1024u;
        pa_buffer_attr attr = {
            .maxlength = target_bytes * 2u,
            .tlength = target_bytes,
            .prebuf = (uint32_t)-1,
            .minreq = (uint32_t)-1,
            .fragsize = (uint32_t)-1,
        };
        ac->pa = pa_simple_new(NULL, "fletch", PA_STREAM_PLAYBACK, NULL, "audio", &spec, NULL, &attr, &pa_err);
        if (ac->pa != NULL) {
            ac->audio_live = 1;
        }
#endif
#if FLETCH_HAVE_ALSA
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
#if FLETCH_HAVE_PULSE || FLETCH_HAVE_ALSA
        if (ac->audio_live) {
            if (pthread_create(&ac->worker, NULL, linux_audio_worker, ac) == 0) {
                ac->worker_started = 1;
                ac->had_live = 1;
            } else {
#if FLETCH_HAVE_PULSE
                if (ac->pa != NULL) {
                    pa_simple_free(ac->pa);
                    ac->pa = NULL;
                }
#endif
#if FLETCH_HAVE_ALSA
                if (ac->alsa != NULL) {
                    snd_pcm_close(ac->alsa);
                    ac->alsa = NULL;
                }
#endif
                ac->audio_live = 0;
            }
        }
#endif
    }
    return (uint64_t)(uintptr_t)ac;
}

void fletch_linux_audio_destroy(uint64_t handle) {
    if (handle == 0u) {
        return;
    }
    FletchLinuxAudio *ac = (FletchLinuxAudio *)(uintptr_t)handle;
    (void)pthread_mutex_lock(&ac->mu);
    ac->stop_req = 1;
    (void)pthread_mutex_unlock(&ac->mu);
    if (ac->worker_started) {
        (void)pthread_join(ac->worker, NULL);
        ac->worker_started = 0;
    }
#if FLETCH_HAVE_PULSE
    if (ac->pa != NULL) {
        pa_simple_free(ac->pa);
        ac->pa = NULL;
    }
#endif
#if FLETCH_HAVE_ALSA
    if (ac->alsa != NULL) {
        snd_pcm_close(ac->alsa);
        ac->alsa = NULL;
    }
#endif
    ac->audio_live = 0;
    (void)pthread_mutex_destroy(&ac->mu);
    free(ac->ring);
    ac->ring = NULL;
    free(ac);
}

uint32_t fletch_linux_audio_push(uint64_t handle, const float *pcm, size_t sample_count) {
    if (handle == 0u || pcm == NULL || sample_count < 2u) {
        return 0u;
    }
    FletchLinuxAudio *ac = (FletchLinuxAudio *)(uintptr_t)handle;
    size_t req_sz = sample_count / 2u;
    uint32_t req = (req_sz > (size_t)UINT32_MAX) ? UINT32_MAX : (uint32_t)req_sz;
    // Always stage into the ring buffer so queued_frames() is exact and live Pulse/ALSA never blocks render (H01).
    (void)pthread_mutex_lock(&ac->mu);
    if (!ac->headless && ac->had_live && !ac->audio_live) {
        (void)pthread_mutex_unlock(&ac->mu);
        return 0u;
    }
    uint32_t space = ac->cap_frames - ac->count_frames;
    uint32_t take = (req < space) ? req : space;
    for (uint32_t i = 0u; i < take; i++) {
        uint32_t dst = ac->write_pos * 2u;
        ac->ring[dst] = pcm[i * 2u];
        ac->ring[dst + 1u] = pcm[i * 2u + 1u];
        ac->write_pos = (ac->write_pos + 1u) % ac->cap_frames;
    }
    ac->count_frames += take;
    (void)pthread_mutex_unlock(&ac->mu);
    return take;
}

uint32_t fletch_linux_audio_pull_test(uint64_t handle, float *out_pcm, size_t sample_count) {
    if (handle == 0u || out_pcm == NULL || sample_count < 2u) return 0u;
    FletchLinuxAudio *ac = (FletchLinuxAudio *)(uintptr_t)handle;
    size_t req_sz = sample_count / 2u;
    uint32_t frames = (req_sz > (size_t)UINT32_MAX) ? UINT32_MAX : (uint32_t)req_sz;
    (void)pthread_mutex_lock(&ac->mu);
    uint32_t avail = ac->count_frames;
    uint32_t take = (frames < avail) ? frames : avail;
    for (uint32_t i = 0u; i < take; i++) {
        uint32_t src = ac->read_pos * 2u;
        out_pcm[i * 2u] = ac->ring[src];
        out_pcm[i * 2u + 1u] = ac->ring[src + 1u];
        ac->read_pos = (ac->read_pos + 1u) % ac->cap_frames;
    }
    ac->count_frames -= take;
    (void)pthread_mutex_unlock(&ac->mu);
    if (take < frames) {
        memset(out_pcm + (size_t)take * 2u, 0, (size_t)(frames - take) * 2u * sizeof(float));
    }
    return take;
}

uint32_t fletch_linux_audio_queued_frames(uint64_t handle) {
    if (handle == 0u) return 0u;
    FletchLinuxAudio *ac = (FletchLinuxAudio *)(uintptr_t)handle;
    (void)pthread_mutex_lock(&ac->mu);
    if (!ac->headless && ac->had_live && !ac->audio_live) {
        (void)pthread_mutex_unlock(&ac->mu);
        return 0u;
    }
    uint64_t q = (uint64_t)ac->count_frames + (uint64_t)ac->pa_latency_frames;
    (void)pthread_mutex_unlock(&ac->mu);
    return (q > (uint64_t)UINT32_MAX) ? UINT32_MAX : (uint32_t)q;
}

int32_t fletch_linux_audio_is_live(uint64_t handle) {
    if (handle == 0u) return 0;
    FletchLinuxAudio *ac = (FletchLinuxAudio *)(uintptr_t)handle;
    (void)pthread_mutex_lock(&ac->mu);
    int32_t live = ac->audio_live;
    (void)pthread_mutex_unlock(&ac->mu);
    return live;
}

int32_t fletch_linux_has_wayland(void) { return FLETCH_HAVE_WAYLAND; }
int32_t fletch_linux_has_x11(void) { return FLETCH_HAVE_X11; }
int32_t fletch_linux_has_vulkan(void) { return FLETCH_HAVE_VULKAN; }
int32_t fletch_linux_has_pulse(void) { return FLETCH_HAVE_PULSE; }
int32_t fletch_linux_has_alsa(void) { return FLETCH_HAVE_ALSA; }

uint32_t fletch_linux_window_backend(uint64_t handle) {
    if (handle == 0u) return FLETCH_BACKEND_HEADLESS;
    return ((FletchLinuxWindow *)(uintptr_t)handle)->backend;
}

uint32_t fletch_linux_vulkan_devices(uint64_t handle) {
    if (handle == 0u) return 0u;
    return ((FletchLinuxWindow *)(uintptr_t)handle)->vk_device_count;
}

#if FLETCH_HAVE_JOYSTICK && FLETCH_HAVE_FF_RUMBLE
static int linux_open_evdev_for_js(size_t js_idx) {
    char dirpath[64];
    (void)snprintf(dirpath, sizeof(dirpath), "/sys/class/input/js%zu/device", js_idx);
    DIR *dir = opendir(dirpath);
    if (dir == NULL) return -1;
    int found_fd = -1;
    struct dirent *ent;
    while ((ent = readdir(dir)) != NULL) {
        if (strncmp(ent->d_name, "event", 5u) != 0) continue;
        char evpath[96];
        (void)snprintf(evpath, sizeof(evpath), "/dev/input/%s", ent->d_name);
        int fd = open(evpath, O_RDWR | O_NONBLOCK);
        if (fd < 0) continue;
        unsigned long ff_bits[(FF_MAX / (sizeof(unsigned long) * 8u)) + 1u];
        memset(ff_bits, 0, sizeof(ff_bits));
        if (ioctl(fd, EVIOCGBIT(EV_FF, sizeof(ff_bits)), ff_bits) >= 0) {
            size_t bit_w = (size_t)FF_RUMBLE / (sizeof(unsigned long) * 8u);
            size_t bit_b = (size_t)FF_RUMBLE % (sizeof(unsigned long) * 8u);
            if ((ff_bits[bit_w] & (1UL << bit_b)) != 0UL) {
                found_fd = fd;
                break;
            }
        }
        (void)close(fd);
    }
    closedir(dir);
    return found_fd;
}
#endif

int32_t fletch_linux_set_gamepad_vibration(uint64_t handle, uint32_t pad, float left_motor, float right_motor, float duration_sec) {
#if FLETCH_HAVE_JOYSTICK && FLETCH_HAVE_FF_RUMBLE
    if (handle == 0u || pad >= 4u) return 0;
    FletchLinuxWindow *win = (FletchLinuxWindow *)(uintptr_t)handle;
    size_t i = (size_t)pad;
    if (win->js_fds[i] < 0) return 0;
    float lm = isfinite(left_motor) ? (left_motor < 0.0f ? 0.0f : (left_motor > 1.0f ? 1.0f : left_motor)) : 0.0f;
    float rm = isfinite(right_motor) ? (right_motor < 0.0f ? 0.0f : (right_motor > 1.0f ? 1.0f : right_motor)) : 0.0f;
    float dur = isfinite(duration_sec) ? (duration_sec < 0.0f ? 0.0f : (duration_sec > 60.0f ? 60.0f : duration_sec)) : 0.0f;
    if ((dur <= 0.0f || (lm == 0.0f && rm == 0.0f)) && win->js_ev_fds[i] < 0) {
        win->js_ff_active[i] = 0u;
        win->js_ff_end_ns[i] = 0u;
        return 1;
    }
    if (win->js_ev_fds[i] < 0) {
        win->js_ev_fds[i] = linux_open_evdev_for_js(i);
    }
    if (win->js_ev_fds[i] < 0) return 0;
    if (dur <= 0.0f || (lm == 0.0f && rm == 0.0f)) {
        if (win->js_ff_id[i] >= 0) {
            struct input_event stop_ev;
            memset(&stop_ev, 0, sizeof(stop_ev));
            stop_ev.type = EV_FF;
            stop_ev.code = (uint16_t)win->js_ff_id[i];
            stop_ev.value = 0;
            ssize_t wr = write(win->js_ev_fds[i], &stop_ev, sizeof(stop_ev));
            (void)wr;
        }
        win->js_ff_active[i] = 0u;
        win->js_ff_end_ns[i] = 0u;
        return 1;
    }
    struct ff_effect eff;
    memset(&eff, 0, sizeof(eff));
    eff.type = FF_RUMBLE;
    eff.id = (int16_t)win->js_ff_id[i];
    eff.u.rumble.strong_magnitude = (uint16_t)(lm * 65535.0f + 0.5f);
    eff.u.rumble.weak_magnitude = (uint16_t)(rm * 65535.0f + 0.5f);
    uint32_t dur_ms = (uint32_t)(dur * 1000.0f + 0.5f);
    if (dur_ms == 0u) dur_ms = 1u;
    if (dur_ms > 60000u) dur_ms = 60000u;
    eff.replay.length = (uint16_t)dur_ms;
    eff.replay.delay = 0u;
    if (ioctl(win->js_ev_fds[i], EVIOCSFF, &eff) < 0) {
        return 0;
    }
    win->js_ff_id[i] = (int)eff.id;
    struct input_event play_ev;
    memset(&play_ev, 0, sizeof(play_ev));
    play_ev.type = EV_FF;
    play_ev.code = (uint16_t)eff.id;
    play_ev.value = 1;
    if (write(win->js_ev_fds[i], &play_ev, sizeof(play_ev)) != (ssize_t)sizeof(play_ev)) {
        struct input_event stop_ev;
        memset(&stop_ev, 0, sizeof(stop_ev));
        stop_ev.type = EV_FF;
        stop_ev.code = (uint16_t)eff.id;
        stop_ev.value = 0;
        ssize_t wr = write(win->js_ev_fds[i], &stop_ev, sizeof(stop_ev));
        (void)wr;
        win->js_ff_active[i] = 0u;
        win->js_ff_end_ns[i] = 0u;
        return 0;
    }
    win->js_ff_active[i] = 1u;
    win->js_ff_end_ns[i] = fletch_linux_now_ns() + (uint64_t)((double)dur * 1000000000.0);
    return 1;
#else
    (void)handle; (void)pad; (void)left_motor; (void)right_motor; (void)duration_sec;
    return 0;
#endif
}

uint32_t fletch_linux_poll_gamepads(uint64_t handle, FletchLinuxGamepad *out_pads, size_t cap) {
    if (handle == 0u || out_pads == NULL || cap == 0u) {
        return 0u;
    }
    size_t max_pads = cap < 4u ? cap : 4u;
    memset(out_pads, 0, max_pads * sizeof(FletchLinuxGamepad));
#if FLETCH_HAVE_JOYSTICK
    FletchLinuxWindow *win = (FletchLinuxWindow *)(uintptr_t)handle;
    uint32_t count = 0u;
    for (size_t i = 0u; i < max_pads; i++) {
        if (win->js_fds[i] < 0) {
            char path[32];
            (void)snprintf(path, sizeof(path), "/dev/input/js%zu", i);
            int fd = open(path, O_RDONLY | O_NONBLOCK);
            if (fd >= 0) {
                win->js_fds[i] = fd;
                memset(&win->js_state[i], 0, sizeof(FletchLinuxGamepad));
                win->js_state[i].connected = 1u;
                char namebuf[64];
                memset(namebuf, 0, sizeof(namebuf));
                if (ioctl(fd, JSIOCGNAME(63), namebuf) >= 0) {
                    memcpy(win->js_state[i].name, namebuf, 63u);
                }
                uint8_t naxes = 0u, nbtns = 0u;
                win->js_axes_count[i] = 0u;
                win->js_btn_count[i] = 0u;
                if (ioctl(fd, JSIOCGAXES, &naxes) >= 0 && naxes > 0u) {
                    uint8_t tmp_ax[256];
                    memset(tmp_ax, 0xFF, sizeof(tmp_ax));
                    if (ioctl(fd, JSIOCGAXMAP, tmp_ax) >= 0) {
                        uint8_t cap_a = naxes < 64u ? naxes : 64u;
                        memcpy(win->js_axmap[i], tmp_ax, cap_a);
                        win->js_axes_count[i] = cap_a;
                    }
                }
                if (ioctl(fd, JSIOCGBUTTONS, &nbtns) >= 0 && nbtns > 0u) {
                    uint16_t tmp_bn[512];
                    memset(tmp_bn, 0, sizeof(tmp_bn));
                    if (ioctl(fd, JSIOCGBTNMAP, tmp_bn) >= 0) {
                        uint8_t cap_b = nbtns < 128u ? nbtns : 128u;
                        memcpy(win->js_btnmap[i], tmp_bn, (size_t)cap_b * sizeof(uint16_t));
                        win->js_btn_count[i] = cap_b;
                    }
                }
            }
        }
        if (win->js_fds[i] >= 0) {
            struct js_event ev;
            errno = 0;
            ssize_t n = 0;
            while ((n = read(win->js_fds[i], &ev, sizeof(ev))) == (ssize_t)sizeof(ev)) {
                uint8_t t = ev.type & (uint8_t)~JS_EVENT_INIT;
                if (t == JS_EVENT_BUTTON) {
                    int b_idx = -1;
                    if (ev.number < win->js_btn_count[i]) {
                        uint16_t code = win->js_btnmap[i][ev.number];
                        switch (code) {
                            case 0x130u: b_idx = 0; break;  /* BTN_SOUTH / A */
                            case 0x131u: b_idx = 1; break;  /* BTN_EAST / B */
                            case 0x133u: b_idx = 2; break;  /* BTN_NORTH / X on xpad */
                            case 0x134u: b_idx = 3; break;  /* BTN_WEST / Y on xpad */
                            case 0x136u: b_idx = 4; break;  /* BTN_TL */
                            case 0x137u: b_idx = 5; break;  /* BTN_TR */
                            case 0x13au: b_idx = 6; break;  /* BTN_SELECT */
                            case 0x13bu: b_idx = 7; break;  /* BTN_START */
                            case 0x13cu: b_idx = 8; break;  /* BTN_MODE */
                            case 0x13du: b_idx = 9; break;  /* BTN_THUMBL */
                            case 0x13eu: b_idx = 10; break; /* BTN_THUMBR */
                            case 0x220u: b_idx = 11; break; /* BTN_DPAD_UP */
                            case 0x223u: b_idx = 12; break; /* BTN_DPAD_RIGHT */
                            case 0x221u: b_idx = 13; break; /* BTN_DPAD_DOWN */
                            case 0x222u: b_idx = 14; break; /* BTN_DPAD_LEFT */
                            default: break;
                        }
                    } else if (ev.number < 16u) {
                        b_idx = (int)ev.number;
                    }
                    if (b_idx >= 0 && b_idx < 16) {
                        win->js_state[i].buttons[b_idx] = ev.value != 0 ? 1u : 0u;
                    }
                } else if (t == JS_EVENT_AXIS) {
                    uint8_t acode = (ev.number < win->js_axes_count[i]) ? win->js_axmap[i][ev.number] : 0xFFu;
                    if (acode == 0xFFu) {
                        /* Fallback standard xpad / Steam Deck joydev axis order */
                        static const uint8_t kXpadAxes[8] = { 0x00u, 0x01u, 0x02u, 0x03u, 0x04u, 0x05u, 0x10u, 0x11u };
                        if (ev.number < 8u) acode = kXpadAxes[ev.number];
                    }
                    float v = (float)ev.value / 32767.0f;
                    if (v < -1.0f) v = -1.0f;
                    if (v > 1.0f) v = 1.0f;
                    switch (acode) {
                        case 0x00u: win->js_state[i].axes[0] = v; break; /* ABS_X */
                        case 0x01u: win->js_state[i].axes[1] = v; break; /* ABS_Y */
                        case 0x03u: win->js_state[i].axes[2] = v; break; /* ABS_RX */
                        case 0x04u: win->js_state[i].axes[3] = v; break; /* ABS_RY */
                        case 0x02u: /* ABS_Z (LT) */
                        case 0x0au: /* ABS_BRAKE */ {
                            float tr = (v + 1.0f) * 0.5f;
                            if (tr < 0.0f) tr = 0.0f;
                            if (tr > 1.0f) tr = 1.0f;
                            win->js_state[i].axes[4] = tr;
                            break;
                        }
                        case 0x05u: /* ABS_RZ (RT) */
                        case 0x09u: /* ABS_GAS */ {
                            float tr = (v + 1.0f) * 0.5f;
                            if (tr < 0.0f) tr = 0.0f;
                            if (tr > 1.0f) tr = 1.0f;
                            win->js_state[i].axes[5] = tr;
                            break;
                        }
                        case 0x10u: /* ABS_HAT0X */
                            win->js_state[i].buttons[14] = (ev.value < -16384) ? 1u : 0u; /* DpadLeft */
                            win->js_state[i].buttons[12] = (ev.value >  16384) ? 1u : 0u; /* DpadRight */
                            break;
                        case 0x11u: /* ABS_HAT0Y */
                            win->js_state[i].buttons[11] = (ev.value < -16384) ? 1u : 0u; /* DpadUp */
                            win->js_state[i].buttons[13] = (ev.value >  16384) ? 1u : 0u; /* DpadDown */
                            break;
                        default: break;
                    }
                }
                errno = 0;
            }
            if (n < 0 && errno != EAGAIN && errno != EWOULDBLOCK) {
#if FLETCH_HAVE_FF_RUMBLE
                if (win->js_ev_fds[i] >= 0) {
                    if (win->js_ff_id[i] >= 0) {
                        (void)ioctl(win->js_ev_fds[i], EVIOCRMFF, win->js_ff_id[i]);
                        win->js_ff_id[i] = -1;
                    }
                    win->js_ff_active[i] = 0u;
                    win->js_ff_end_ns[i] = 0u;
                    (void)close(win->js_ev_fds[i]);
                    win->js_ev_fds[i] = -1;
                }
#endif
                (void)close(win->js_fds[i]);
                win->js_fds[i] = -1;
                win->js_state[i].connected = 0u;
            }
#if FLETCH_HAVE_FF_RUMBLE
            if (win->js_ff_active[i] && win->js_ev_fds[i] >= 0 && win->js_ff_id[i] >= 0) {
                uint64_t now_ns = fletch_linux_now_ns();
                if (now_ns >= win->js_ff_end_ns[i]) {
                    struct input_event stop_ev;
                    memset(&stop_ev, 0, sizeof(stop_ev));
                    stop_ev.type = EV_FF;
                    stop_ev.code = (uint16_t)win->js_ff_id[i];
                    stop_ev.value = 0;
                    ssize_t wr = write(win->js_ev_fds[i], &stop_ev, sizeof(stop_ev));
                    (void)wr;
                    win->js_ff_active[i] = 0u;
                    win->js_ff_end_ns[i] = 0u;
                }
            }
#endif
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

static pthread_mutex_t g_fletch_clip_mu = PTHREAD_MUTEX_INITIALIZER;
static uint8_t g_fletch_clip_buf[65536];
static size_t g_fletch_clip_len = 0u;

static int32_t fletch_linux_is_safe_url(const char *url) {
    if (url == NULL) return 0;
    size_t n = strnlen(url, 2049u);
    if (n == 0u || n > 2048u) return 0;
    for (size_t i = 0u; i < n; i++) {
        unsigned char b = (unsigned char)url[i];
        if (b <= 0x20u || b == 0x7Fu || b == '"' || b == '\'' || b == '`') return 0;
    }
    if (n > 7u && strncasecmp(url, "http://", 7u) == 0) return 1;
    if (n > 8u && strncasecmp(url, "https://", 8u) == 0) return 1;
    if (n > 7u && strncasecmp(url, "mailto:", 7u) == 0) return 1;
    return 0;
}

static int32_t fletch_linux_is_safe_app_name(const char *name) {
    if (name == NULL) return 0;
    size_t n = strnlen(name, 129u);
    if (n == 0u || n > 128u) return 0;
    if ((n == 1u && name[0] == '.') || (n == 2u && name[0] == '.' && name[1] == '.')) return 0;
    if (name[0] == ' ' || name[n - 1u] == ' ') return 0;
    for (size_t i = 0u; i < n; i++) {
        unsigned char b = (unsigned char)name[i];
        int ok = (b >= 'A' && b <= 'Z') || (b >= 'a' && b <= 'z') || (b >= '0' && b <= '9')
            || b == '.' || b == '_' || b == '-' || b == ' ';
        if (!ok) return 0;
    }
    return 1;
}

static int32_t fletch_linux_has_display(void) {
    const char *wl = getenv("WAYLAND_DISPLAY");
    const char *x11 = getenv("DISPLAY");
    return (wl != NULL && wl[0] != '\0') || (x11 != NULL && x11[0] != '\0');
}

static int32_t fletch_linux_run_capture(char *const argv[], uint8_t *out, size_t cap, int32_t *out_len) {
    *out_len = 0;
    int pfd[2];
    if (pipe(pfd) != 0) return 0;
    pid_t pid = fork();
    if (pid < 0) {
        (void)close(pfd[0]);
        (void)close(pfd[1]);
        return 0;
    }
    if (pid == 0) {
        (void)close(pfd[0]);
        (void)dup2(pfd[1], STDOUT_FILENO);
        (void)close(pfd[1]);
        int dn = open("/dev/null", O_WRONLY);
        if (dn >= 0) {
            (void)dup2(dn, STDERR_FILENO);
            (void)close(dn);
        }
        execvp(argv[0], argv);
        _exit(127);
    }
    (void)close(pfd[1]);
    size_t got = 0u;
    while (got < cap) {
        ssize_t n = read(pfd[0], out + got, cap - got);
        if (n > 0) {
            got += (size_t)n;
        } else if (n < 0 && errno == EINTR) {
            continue;
        } else {
            break;
        }
    }
    (void)close(pfd[0]);
    int status = 0;
    while (waitpid(pid, &status, 0) < 0 && errno == EINTR) {}
    if (!WIFEXITED(status) || WEXITSTATUS(status) != 0) return 0;
    *out_len = (got > (size_t)INT32_MAX) ? INT32_MAX : (int32_t)got;
    return 1;
}

static int32_t fletch_linux_run_stdin(char *const argv[], const uint8_t *data, size_t len) {
    int pfd[2];
    if (pipe(pfd) != 0) return 0;
    pid_t pid = fork();
    if (pid < 0) {
        (void)close(pfd[0]);
        (void)close(pfd[1]);
        return 0;
    }
    if (pid == 0) {
        (void)close(pfd[1]);
        if (pfd[0] != STDIN_FILENO) {
            (void)dup2(pfd[0], STDIN_FILENO);
            (void)close(pfd[0]);
        }
        int dn = open("/dev/null", O_WRONLY);
        if (dn >= 0) {
            if (dn != STDOUT_FILENO) (void)dup2(dn, STDOUT_FILENO);
            if (dn != STDERR_FILENO) (void)dup2(dn, STDERR_FILENO);
            if (dn != STDOUT_FILENO && dn != STDERR_FILENO) (void)close(dn);
        }
        execvp(argv[0], argv);
        _exit(127);
    }
    (void)close(pfd[0]);
    size_t sent = 0u;
    while (sent < len) {
        ssize_t n = write(pfd[1], data + sent, len - sent);
        if (n > 0) {
            sent += (size_t)n;
        } else if (n < 0 && errno == EINTR) {
            continue;
        } else {
            break;
        }
    }
    (void)close(pfd[1]);
    int status = 0;
    while (waitpid(pid, &status, 0) < 0 && errno == EINTR) {}
    return WIFEXITED(status) && WEXITSTATUS(status) == 0;
}

int32_t fletch_linux_clipboard_get(uint8_t *out_utf8, size_t cap) {
    if (out_utf8 == NULL || cap == 0u) return 0;
    if (fletch_linux_has_display()) {
        int32_t n = 0;
        const char *wl = getenv("WAYLAND_DISPLAY");
        if (wl != NULL && wl[0] != '\0') {
            char *argv[] = { (char *)"wl-paste", (char *)"--no-newline", NULL };
            if (fletch_linux_run_capture(argv, out_utf8, cap, &n)) return n;
        }
        char *xargv[] = { (char *)"xclip", (char *)"-selection", (char *)"clipboard", (char *)"-o", NULL };
        if (fletch_linux_run_capture(xargv, out_utf8, cap, &n)) return n;
        char *sargv[] = { (char *)"xsel", (char *)"--clipboard", (char *)"--output", NULL };
        if (fletch_linux_run_capture(sargv, out_utf8, cap, &n)) return n;
    }
    (void)pthread_mutex_lock(&g_fletch_clip_mu);
    size_t cp = g_fletch_clip_len < cap ? g_fletch_clip_len : cap;
    if (cp > 0u) memcpy(out_utf8, g_fletch_clip_buf, cp);
    (void)pthread_mutex_unlock(&g_fletch_clip_mu);
    return (int32_t)cp;
}

int32_t fletch_linux_clipboard_set(const uint8_t *utf8, size_t len) {
    const uint8_t *src = (utf8 != NULL) ? utf8 : (const uint8_t *)"";
    (void)pthread_mutex_lock(&g_fletch_clip_mu);
    size_t cp = len < sizeof(g_fletch_clip_buf) ? len : sizeof(g_fletch_clip_buf);
    if (cp > 0u) memcpy(g_fletch_clip_buf, src, cp);
    g_fletch_clip_len = cp;
    (void)pthread_mutex_unlock(&g_fletch_clip_mu);

    if (fletch_linux_has_display()) {
        const char *wl = getenv("WAYLAND_DISPLAY");
        if (wl != NULL && wl[0] != '\0') {
            char *argv[] = { (char *)"wl-copy", NULL };
            if (fletch_linux_run_stdin(argv, src, len)) return 1;
        }
        char *xargv[] = { (char *)"xclip", (char *)"-selection", (char *)"clipboard", NULL };
        if (fletch_linux_run_stdin(xargv, src, len)) return 1;
        char *sargv[] = { (char *)"xsel", (char *)"--clipboard", (char *)"--input", NULL };
        if (fletch_linux_run_stdin(sargv, src, len)) return 1;
    }
    return 1;
}

static int fletch_linux_hex_digit(uint8_t b) {
    if (b >= '0' && b <= '9') return (int)(b - '0');
    if (b >= 'a' && b <= 'f') return 10 + (int)(b - 'a');
    if (b >= 'A' && b <= 'F') return 10 + (int)(b - 'A');
    return -1;
}

int32_t fletch_linux_decode_uri_list(const uint8_t *in_bytes, size_t in_len, uint8_t *out_utf8, size_t cap) {
    if (in_bytes == NULL || out_utf8 == NULL || cap == 0u) return 0;
    size_t pos = 0u, wpos = 0u;
    while (pos < in_len && wpos < cap) {
        while (pos < in_len && (in_bytes[pos] == '\r' || in_bytes[pos] == '\n' || in_bytes[pos] == ' ' || in_bytes[pos] == '\t')) pos++;
        if (pos >= in_len) break;
        size_t lend = pos;
        while (lend < in_len && in_bytes[lend] != '\r' && in_bytes[lend] != '\n') lend++;
        if (in_bytes[pos] == '#') { pos = lend; continue; }
        size_t start = pos;
        if (lend - start >= 16u && strncasecmp((const char *)(in_bytes + start), "file://localhost", 16u) == 0) {
            start += 16u;
        } else if (lend - start >= 7u && strncasecmp((const char *)(in_bytes + start), "file://", 7u) == 0) {
            start += 7u;
        }
        if (wpos > 0u && wpos < cap) out_utf8[wpos++] = '\n';
        for (size_t i = start; i < lend && wpos < cap; i++) {
            if (in_bytes[i] == '%' && i + 2u < lend) {
                int h0 = fletch_linux_hex_digit(in_bytes[i + 1u]);
                int h1 = fletch_linux_hex_digit(in_bytes[i + 2u]);
                if (h0 >= 0 && h1 >= 0) {
                    uint8_t dec = (uint8_t)((h0 << 4) | h1);
                    if (dec != 0u) out_utf8[wpos++] = dec;
                    i += 2u;
                    continue;
                }
            }
            if (in_bytes[i] != 0u) out_utf8[wpos++] = in_bytes[i];
        }
        pos = lend;
    }
    return (wpos > (size_t)INT32_MAX) ? INT32_MAX : (int32_t)wpos;
}

int32_t fletch_linux_format_dialog_filter(int32_t kind, const char *filter_spec, uint8_t *out_utf8, size_t cap) {
    if (filter_spec == NULL || filter_spec[0] == '\0' || out_utf8 == NULL || cap == 0u) return 0;
    size_t wpos = 0u;
    const char *p = filter_spec;
    int wrote_any = 0;
    while (*p != '\0' && wpos + 8u < cap) {
        const char *semi = strchr(p, ';');
        size_t len = semi ? (size_t)(semi - p) : strlen(p);
        const char *bar = (const char *)memchr(p, '|', len);
        if (bar != NULL) {
            size_t nlen = (size_t)(bar - p);
            const char *exts = bar + 1;
            size_t elen = len - nlen - 1u;
            if (nlen > 0u && elen > 0u) {
                if (wrote_any) {
                    if (kind == 1) {
                        if (wpos + 2u >= cap) break;
                        out_utf8[wpos++] = ';'; out_utf8[wpos++] = ';';
                    } else {
                        out_utf8[wpos++] = '\n';
                    }
                }
                size_t nc = nlen < (cap - wpos - 4u) ? nlen : (cap - wpos - 4u);
                memcpy(out_utf8 + wpos, p, nc);
                wpos += nc;
                if (kind == 1) {
                    if (wpos + 2u < cap) { out_utf8[wpos++] = ' '; out_utf8[wpos++] = '('; }
                } else {
                    if (wpos + 3u < cap) { out_utf8[wpos++] = ' '; out_utf8[wpos++] = '|'; out_utf8[wpos++] = ' '; }
                }
                const char *ep = exts;
                const char *eend = exts + elen;
                int wrote_ext = 0;
                while (ep < eend && wpos + 4u < cap) {
                    const char *cm = (const char *)memchr(ep, ',', (size_t)(eend - ep));
                    size_t tok = cm ? (size_t)(cm - ep) : (size_t)(eend - ep);
                    if (tok > 0u) {
                        if (wrote_ext && wpos + 1u < cap) out_utf8[wpos++] = ' ';
                        if (ep[0] != '*' && wpos + 2u < cap) { out_utf8[wpos++] = '*'; out_utf8[wpos++] = '.'; }
                        size_t tc = tok < (cap - wpos - 1u) ? tok : (cap - wpos - 1u);
                        memcpy(out_utf8 + wpos, ep, tc);
                        wpos += tc;
                        wrote_ext = 1;
                    }
                    if (!cm) break;
                    ep = cm + 1;
                }
                if (kind == 1 && wpos + 1u < cap) out_utf8[wpos++] = ')';
                wrote_any = 1;
            }
        }
        if (!semi) break;
        p = semi + 1;
    }
    return (int32_t)wpos;
}

static int fletch_linux_exe_in_path(const char *name, char *out_path, size_t out_cap) {
    if (name == NULL || name[0] == '\0') return 0;
    const char *path_env = getenv("PATH");
    if (path_env == NULL || path_env[0] == '\0') return 0;
    char cand[2048];
    const char *p = path_env;
    while (*p != '\0') {
        const char *colon = strchr(p, ':');
        size_t len = colon ? (size_t)(colon - p) : strlen(p);
        if (len > 0u && len + strlen(name) + 2u < sizeof(cand)) {
            memcpy(cand, p, len);
            cand[len] = '/';
            strcpy(cand + len + 1u, name);
            if (access(cand, X_OK) == 0) {
                if (out_path != NULL && out_cap > 0u) {
                    size_t cl = strnlen(cand, sizeof(cand) - 1u);
                    if (cl >= out_cap) return 0;
                    memcpy(out_path, cand, cl + 1u);
                }
                return 1;
            }
        }
        if (!colon) break;
        p = colon + 1;
    }
    return 0;
}

typedef struct FletchDBusError { uint64_t _opaque[16]; } FletchDBusError;
typedef struct FletchDBusIter  { uint64_t _opaque[16]; } FletchDBusIter;
typedef struct FletchDBusApi {
    void *lib;
    int (*threads_init_default)(void);
    void (*error_init)(FletchDBusError *);
    int (*error_is_set)(const FletchDBusError *);
    void (*error_free)(FletchDBusError *);
    void *(*bus_get_private)(int, FletchDBusError *);
    void (*conn_set_exit_on_disconnect)(void *, int);
    void (*conn_close)(void *);
    void (*conn_unref)(void *);
    void (*bus_add_match)(void *, const char *, FletchDBusError *);
    void (*bus_remove_match)(void *, const char *, FletchDBusError *);
    void *(*msg_new_method_call)(const char *, const char *, const char *, const char *);
    void (*msg_unref)(void *);
    void (*iter_init_append)(void *, FletchDBusIter *);
    int (*iter_append_basic)(FletchDBusIter *, int, const void *);
    int (*iter_append_fixed_array)(FletchDBusIter *, int, const void *, int);
    int (*iter_open_container)(FletchDBusIter *, int, const char *, FletchDBusIter *);
    int (*iter_close_container)(FletchDBusIter *, FletchDBusIter *);
    void *(*conn_send_with_reply_and_block)(void *, void *, int, FletchDBusError *);
    int (*msg_get_args)(void *, FletchDBusError *, int, ...);
    int (*conn_read_write)(void *, int);
    void *(*conn_pop_message)(void *);
    int (*msg_is_signal)(void *, const char *, const char *);
    const char *(*msg_get_path)(void *);
    int (*iter_init)(void *, FletchDBusIter *);
    int (*iter_get_arg_type)(FletchDBusIter *);
    void (*iter_get_basic)(FletchDBusIter *, void *);
    int (*iter_next)(FletchDBusIter *);
    void (*iter_recurse)(FletchDBusIter *, FletchDBusIter *);
} FletchDBusApi;

static pthread_once_t g_dbus_once = PTHREAD_ONCE_INIT;
static FletchDBusApi g_dbus;
static int g_dbus_ok = 0;

static void fletch_load_dbus_once(void) {
    void *lib = dlopen("libdbus-1.so.3", RTLD_LAZY | RTLD_LOCAL);
    if (lib == NULL) return;
    FletchDBusApi a;
    memset(&a, 0, sizeof(a));
    a.lib = lib;
#define LOAD_DBUS(field, sym) do { \
    union { void *p; __typeof__(a.field) fn; } u_; \
    u_.p = dlsym(lib, sym); \
    a.field = u_.fn; \
    if (a.field == NULL) { (void)dlclose(lib); return; } \
} while (0)
    LOAD_DBUS(threads_init_default, "dbus_threads_init_default");
    LOAD_DBUS(error_init, "dbus_error_init");
    LOAD_DBUS(error_is_set, "dbus_error_is_set");
    LOAD_DBUS(error_free, "dbus_error_free");
    LOAD_DBUS(bus_get_private, "dbus_bus_get_private");
    LOAD_DBUS(conn_set_exit_on_disconnect, "dbus_connection_set_exit_on_disconnect");
    LOAD_DBUS(conn_close, "dbus_connection_close");
    LOAD_DBUS(conn_unref, "dbus_connection_unref");
    LOAD_DBUS(bus_add_match, "dbus_bus_add_match");
    LOAD_DBUS(bus_remove_match, "dbus_bus_remove_match");
    LOAD_DBUS(msg_new_method_call, "dbus_message_new_method_call");
    LOAD_DBUS(msg_unref, "dbus_message_unref");
    LOAD_DBUS(iter_init_append, "dbus_message_iter_init_append");
    LOAD_DBUS(iter_append_basic, "dbus_message_iter_append_basic");
    LOAD_DBUS(iter_append_fixed_array, "dbus_message_iter_append_fixed_array");
    LOAD_DBUS(iter_open_container, "dbus_message_iter_open_container");
    LOAD_DBUS(iter_close_container, "dbus_message_iter_close_container");
    LOAD_DBUS(conn_send_with_reply_and_block, "dbus_connection_send_with_reply_and_block");
    LOAD_DBUS(msg_get_args, "dbus_message_get_args");
    LOAD_DBUS(conn_read_write, "dbus_connection_read_write");
    LOAD_DBUS(conn_pop_message, "dbus_connection_pop_message");
    LOAD_DBUS(msg_is_signal, "dbus_message_is_signal");
    LOAD_DBUS(msg_get_path, "dbus_message_get_path");
    LOAD_DBUS(iter_init, "dbus_message_iter_init");
    LOAD_DBUS(iter_get_arg_type, "dbus_message_iter_get_arg_type");
    LOAD_DBUS(iter_get_basic, "dbus_message_iter_get_basic");
    LOAD_DBUS(iter_next, "dbus_message_iter_next");
    LOAD_DBUS(iter_recurse, "dbus_message_iter_recurse");
#undef LOAD_DBUS
    (void)a.threads_init_default();
    g_dbus = a;
    g_dbus_ok = 1;
}

/* DBus type ASCII codes per dbus-protocol.h */
#define FDBUS_TYPE_BYTE        ((int)'y')
#define FDBUS_TYPE_UINT32      ((int)'u')
#define FDBUS_TYPE_STRING      ((int)'s')
#define FDBUS_TYPE_OBJECT_PATH ((int)'o')
#define FDBUS_TYPE_ARRAY       ((int)'a')
#define FDBUS_TYPE_STRUCT      ((int)'r')
#define FDBUS_TYPE_VARIANT     ((int)'v')
#define FDBUS_TYPE_DICT_ENTRY  ((int)'e')
#define FDBUS_TYPE_INVALID     ((int)'\0')

static int32_t fletch_linux_try_portal_dialog(
    int32_t is_save,
    const char *title,
    const char *default_dir,
    const char *default_name,
    const char *filter_spec,
    uint8_t *out_utf8,
    size_t cap
) {
    (void)pthread_once(&g_dbus_once, fletch_load_dbus_once);
    if (!g_dbus_ok) return -1;
    FletchDBusError err;
    g_dbus.error_init(&err);
    void *conn = g_dbus.bus_get_private(0 /* DBUS_BUS_SESSION */, &err);
    if (conn == NULL || g_dbus.error_is_set(&err)) {
        g_dbus.error_free(&err);
        if (conn != NULL) { g_dbus.conn_close(conn); g_dbus.conn_unref(conn); }
        return -1;
    }
    g_dbus.conn_set_exit_on_disconnect(conn, 0);
    const char *match_rule = "type='signal',interface='org.freedesktop.portal.Request',member='Response'";
    int match_added = 0;
    const char *method = is_save ? "SaveFile" : "OpenFile";
    void *msg = g_dbus.msg_new_method_call(
        "org.freedesktop.portal.Desktop",
        "/org/freedesktop/portal/desktop",
        "org.freedesktop.portal.FileChooser",
        method
    );
    if (msg == NULL) { g_dbus.conn_close(conn); g_dbus.conn_unref(conn); return -1; }
    const char *parent = "";
    const char *ttl = (title != NULL && title[0] != '\0') ? title : (is_save ? "Save File" : "Open File");
    FletchDBusIter it, arr;
    g_dbus.iter_init_append(msg, &it);
    g_dbus.iter_append_basic(&it, FDBUS_TYPE_STRING, &parent);
    g_dbus.iter_append_basic(&it, FDBUS_TYPE_STRING, &ttl);
    g_dbus.iter_open_container(&it, FDBUS_TYPE_ARRAY, "{sv}", &arr);
    if (is_save && default_name != NULL && default_name[0] != '\0') {
        FletchDBusIter ent, val;
        const char *k = "current_name";
        g_dbus.iter_open_container(&arr, FDBUS_TYPE_DICT_ENTRY, NULL, &ent);
        g_dbus.iter_append_basic(&ent, FDBUS_TYPE_STRING, &k);
        g_dbus.iter_open_container(&ent, FDBUS_TYPE_VARIANT, "s", &val);
        g_dbus.iter_append_basic(&val, FDBUS_TYPE_STRING, &default_name);
        g_dbus.iter_close_container(&ent, &val);
        g_dbus.iter_close_container(&arr, &ent);
    }
    if (default_dir != NULL && default_dir[0] != '\0') {
        FletchDBusIter ent, val, bytes_arr;
        const char *k = "current_folder";
        const char *dir_ptr = default_dir;
        int dir_len = (int)strlen(default_dir) + 1; /* include trailing NUL per Portal spec */
        g_dbus.iter_open_container(&arr, FDBUS_TYPE_DICT_ENTRY, NULL, &ent);
        g_dbus.iter_append_basic(&ent, FDBUS_TYPE_STRING, &k);
        g_dbus.iter_open_container(&ent, FDBUS_TYPE_VARIANT, "ay", &val);
        g_dbus.iter_open_container(&val, FDBUS_TYPE_ARRAY, "y", &bytes_arr);
        g_dbus.iter_append_fixed_array(&bytes_arr, FDBUS_TYPE_BYTE, &dir_ptr, dir_len);
        g_dbus.iter_close_container(&val, &bytes_arr);
        g_dbus.iter_close_container(&ent, &val);
        g_dbus.iter_close_container(&arr, &ent);
    }
    if (filter_spec != NULL && filter_spec[0] != '\0') {
        int any_filter = 0;
        const char *fp_scan = filter_spec;
        while (*fp_scan != '\0') {
            const char *semi = strchr(fp_scan, ';');
            size_t gl = semi != NULL ? (size_t)(semi - fp_scan) : strlen(fp_scan);
            const char *bar = (const char *)memchr(fp_scan, '|', gl);
            if (bar != NULL && bar > fp_scan) {
                const char *ep = bar + 1;
                const char *eend = fp_scan + gl;
                while (ep < eend) {
                    const char *comma = (const char *)memchr(ep, ',', (size_t)(eend - ep));
                    const char *ts = ep;
                    const char *te = comma != NULL ? comma : eend;
                    while (ts < te && (*ts == ' ' || *ts == '\t')) ts++;
                    while (te > ts && (te[-1] == ' ' || te[-1] == '\t')) te--;
                    if (te > ts && (size_t)(te - ts) < 60u) { any_filter = 1; break; }
                    if (comma == NULL) break;
                    ep = comma + 1;
                }
                if (any_filter) break;
            }
            if (semi == NULL) break;
            fp_scan = semi + 1;
        }
        if (any_filter) {
            FletchDBusIter ent, val, farr;
            const char *k = "filters";
            g_dbus.iter_open_container(&arr, FDBUS_TYPE_DICT_ENTRY, NULL, &ent);
            g_dbus.iter_append_basic(&ent, FDBUS_TYPE_STRING, &k);
            g_dbus.iter_open_container(&ent, FDBUS_TYPE_VARIANT, "a(sa(us))", &val);
            g_dbus.iter_open_container(&val, FDBUS_TYPE_ARRAY, "(sa(us))", &farr);
            const char *fp = filter_spec;
            while (*fp != '\0') {
                const char *semi = strchr(fp, ';');
                size_t gl = semi != NULL ? (size_t)(semi - fp) : strlen(fp);
                const char *bar = (const char *)memchr(fp, '|', gl);
                if (bar != NULL && bar > fp) {
                    const char *ep = bar + 1;
                    const char *eend = fp + gl;
                    int has_pat = 0;
                    while (ep < eend) {
                        const char *comma = (const char *)memchr(ep, ',', (size_t)(eend - ep));
                        const char *ts = ep;
                        const char *te = comma != NULL ? comma : eend;
                        while (ts < te && (*ts == ' ' || *ts == '\t')) ts++;
                        while (te > ts && (te[-1] == ' ' || te[-1] == '\t')) te--;
                        if (te > ts && (size_t)(te - ts) < 60u) { has_pat = 1; break; }
                        if (comma == NULL) break;
                        ep = comma + 1;
                    }
                    if (has_pat) {
                        char lbl[128];
                        size_t ll = (size_t)(bar - fp);
                        if (ll > 127u) ll = 127u;
                        memcpy(lbl, fp, ll);
                        lbl[ll] = '\0';
                        const char *lbl_p = lbl;
                        FletchDBusIter fstruct, parr;
                        g_dbus.iter_open_container(&farr, FDBUS_TYPE_STRUCT, NULL, &fstruct);
                        g_dbus.iter_append_basic(&fstruct, FDBUS_TYPE_STRING, &lbl_p);
                        g_dbus.iter_open_container(&fstruct, FDBUS_TYPE_ARRAY, "(us)", &parr);
                        ep = bar + 1;
                        while (ep < eend) {
                            const char *comma = (const char *)memchr(ep, ',', (size_t)(eend - ep));
                            const char *ts = ep;
                            const char *te = comma != NULL ? comma : eend;
                            while (ts < te && (*ts == ' ' || *ts == '\t')) ts++;
                            while (te > ts && (te[-1] == ' ' || te[-1] == '\t')) te--;
                            size_t el = (size_t)(te - ts);
                            if (el > 0u && el < 60u) {
                                char pat[64];
                                if (ts[0] == '*') {
                                    memcpy(pat, ts, el);
                                    pat[el] = '\0';
                                } else if (ts[0] == '.') {
                                    pat[0] = '*';
                                    memcpy(pat + 1, ts, el);
                                    pat[1u + el] = '\0';
                                } else {
                                    pat[0] = '*'; pat[1] = '.';
                                    memcpy(pat + 2, ts, el);
                                    pat[2u + el] = '\0';
                                }
                                const char *pat_p = pat;
                                uint32_t kind_glob = 0u;
                                FletchDBusIter pstruct;
                                g_dbus.iter_open_container(&parr, FDBUS_TYPE_STRUCT, NULL, &pstruct);
                                g_dbus.iter_append_basic(&pstruct, FDBUS_TYPE_UINT32, &kind_glob);
                                g_dbus.iter_append_basic(&pstruct, FDBUS_TYPE_STRING, &pat_p);
                                g_dbus.iter_close_container(&parr, &pstruct);
                            }
                            if (comma == NULL) break;
                            ep = comma + 1;
                        }
                        g_dbus.iter_close_container(&fstruct, &parr);
                        g_dbus.iter_close_container(&farr, &fstruct);
                    }
                }
                if (semi == NULL) break;
                fp = semi + 1;
            }
            g_dbus.iter_close_container(&val, &farr);
            g_dbus.iter_close_container(&ent, &val);
            g_dbus.iter_close_container(&arr, &ent);
        }
    }
    g_dbus.iter_close_container(&it, &arr);
    g_dbus.bus_add_match(conn, match_rule, &err);
    if (g_dbus.error_is_set(&err)) {
        g_dbus.msg_unref(msg);
        g_dbus.error_free(&err);
        g_dbus.conn_close(conn);
        g_dbus.conn_unref(conn);
        return -1;
    }
    match_added = 1;
    void *reply = g_dbus.conn_send_with_reply_and_block(conn, msg, 5000, &err);
    g_dbus.msg_unref(msg);
    if (reply == NULL || g_dbus.error_is_set(&err)) {
        if (reply != NULL) g_dbus.msg_unref(reply);
        g_dbus.error_free(&err);
        if (match_added) g_dbus.bus_remove_match(conn, match_rule, NULL);
        g_dbus.conn_close(conn);
        g_dbus.conn_unref(conn);
        return -1;
    }
    const char *req_path = NULL;
    if (!g_dbus.msg_get_args(reply, &err, FDBUS_TYPE_OBJECT_PATH, &req_path, FDBUS_TYPE_INVALID) || req_path == NULL) {
        g_dbus.msg_unref(reply);
        g_dbus.error_free(&err);
        if (match_added) g_dbus.bus_remove_match(conn, match_rule, NULL);
        g_dbus.conn_close(conn);
        g_dbus.conn_unref(conn);
        return -1;
    }
    char expected_path[256];
    strncpy(expected_path, req_path, sizeof(expected_path) - 1u);
    expected_path[sizeof(expected_path) - 1u] = '\0';
    g_dbus.msg_unref(reply);
    int32_t out_len = 0;
    for (int wait_i = 0; wait_i < 6000; wait_i++) {
        (void)g_dbus.conn_read_write(conn, 50);
        void *sig = g_dbus.conn_pop_message(conn);
        if (sig == NULL) continue;
        if (g_dbus.msg_is_signal(sig, "org.freedesktop.portal.Request", "Response")) {
            const char *sp = g_dbus.msg_get_path(sig);
            if (sp != NULL && strcmp(sp, expected_path) == 0) {
                FletchDBusIter si, darr;
                uint32_t code = 1u;
                if (g_dbus.iter_init(sig, &si) && g_dbus.iter_get_arg_type(&si) == FDBUS_TYPE_UINT32) {
                    g_dbus.iter_get_basic(&si, &code);
                    if (code == 0u && g_dbus.iter_next(&si) && g_dbus.iter_get_arg_type(&si) == FDBUS_TYPE_ARRAY) {
                        g_dbus.iter_recurse(&si, &darr);
                        while (g_dbus.iter_get_arg_type(&darr) == FDBUS_TYPE_DICT_ENTRY) {
                            FletchDBusIter de, dv, uarr;
                            const char *dk = NULL;
                            g_dbus.iter_recurse(&darr, &de);
                            g_dbus.iter_get_basic(&de, &dk);
                            if (dk != NULL && strcmp(dk, "uris") == 0 && g_dbus.iter_next(&de) && g_dbus.iter_get_arg_type(&de) == FDBUS_TYPE_VARIANT) {
                                g_dbus.iter_recurse(&de, &dv);
                                if (g_dbus.iter_get_arg_type(&dv) == FDBUS_TYPE_ARRAY) {
                                    g_dbus.iter_recurse(&dv, &uarr);
                                    if (g_dbus.iter_get_arg_type(&uarr) == FDBUS_TYPE_STRING) {
                                        const char *uri = NULL;
                                        g_dbus.iter_get_basic(&uarr, &uri);
                                        if (uri != NULL) {
                                            out_len = fletch_linux_decode_uri_list((const uint8_t *)uri, strlen(uri), out_utf8, cap);
                                        }
                                    }
                                }
                            }
                            (void)g_dbus.iter_next(&darr);
                        }
                    }
                }
                g_dbus.msg_unref(sig);
                if (match_added) g_dbus.bus_remove_match(conn, match_rule, NULL);
                g_dbus.conn_close(conn);
                g_dbus.conn_unref(conn);
                return out_len;
            }
        }
        g_dbus.msg_unref(sig);
    }
    if (match_added) g_dbus.bus_remove_match(conn, match_rule, NULL);
    g_dbus.conn_close(conn);
    g_dbus.conn_unref(conn);
    return 0;
}

static pthread_mutex_t g_fletch_dlg_mu = PTHREAD_MUTEX_INITIALIZER;
static pid_t g_fletch_dlg_pid = -1;
static int g_fletch_dlg_fd = -1;
static int32_t g_fletch_dlg_status = 0; // 0=Idle, 1=Pending, 2=Ready, 3=Cancelled
static uint64_t g_fletch_dlg_gen = 0u;
static uint8_t g_fletch_dlg_buf[4096];
static size_t g_fletch_dlg_len = 0u;

static int fletch_linux_spawn_cli_dialog(
    int32_t is_save,
    const char *title,
    const char *default_dir,
    const char *default_name,
    const char *filter_spec,
    pid_t *out_pid,
    int *out_fd
) {
    const char *desktop = getenv("XDG_CURRENT_DESKTOP");
    const int is_kde = (desktop != NULL && (strstr(desktop, "KDE") != NULL || strstr(desktop, "kde") != NULL));
    char kpath[2048];
    char zpath[2048];
    char ypath[2048];
    kpath[0] = '\0';
    zpath[0] = '\0';
    ypath[0] = '\0';
    const int has_kdialog = fletch_linux_exe_in_path("kdialog", kpath, sizeof(kpath));
    const int has_zenity = fletch_linux_exe_in_path("zenity", zpath, sizeof(zpath));
    const int has_yad = fletch_linux_exe_in_path("yad", ypath, sizeof(ypath));
    if (!has_kdialog && !has_zenity && !has_yad) return 0;

    /* Format all argv strings strictly in parent before fork() for async-signal-safety. */
    char start_path[1024];
    start_path[0] = '\0';
    if (default_dir != NULL && default_dir[0] != '\0' && default_name != NULL && default_name[0] != '\0') {
        (void)snprintf(start_path, sizeof(start_path), "%s/%s", default_dir, default_name);
    } else if (default_dir != NULL && default_dir[0] != '\0') {
        (void)snprintf(start_path, sizeof(start_path), "%s/", default_dir);
    } else if (default_name != NULL && default_name[0] != '\0') {
        (void)snprintf(start_path, sizeof(start_path), "%s", default_name);
    }

    char kf[2048];
    int32_t kfl = 0;
    char *kargv[12];
    int use_kdialog = (has_kdialog && (is_kde || !has_zenity));
    if (use_kdialog) {
        kfl = fletch_linux_format_dialog_filter(1, filter_spec, (uint8_t *)kf, sizeof(kf) - 1u);
        kf[kfl > 0 ? kfl : 0] = '\0';
        int ka = 0;
        kargv[ka++] = (char *)"kdialog";
        kargv[ka++] = (char *)(is_save ? "--getsavefilename" : "--getopenfilename");
        kargv[ka++] = (char *)(start_path[0] != '\0' ? start_path : ".");
        if (kfl > 0) kargv[ka++] = kf;
        if (title != NULL && title[0] != '\0') {
            kargv[ka++] = (char *)"--title";
            kargv[ka++] = (char *)title;
        }
        kargv[ka] = NULL;
    }

    char zf[2048];
    char filt_args[8][300];
    char title_arg[256];
    char file_arg[1100];
    char *zargv[24];
    int use_zenity = (has_zenity || has_yad);
    if (use_zenity) {
        int32_t zfl = fletch_linux_format_dialog_filter(0, filter_spec, (uint8_t *)zf, sizeof(zf) - 1u);
        zf[zfl > 0 ? zfl : 0] = '\0';
        int za = 0;
        zargv[za++] = (char *)(has_zenity ? "zenity" : "yad");
        zargv[za++] = (char *)"--file-selection";
        if (is_save) {
            zargv[za++] = (char *)"--save";
            zargv[za++] = (char *)"--confirm-overwrite";
        }
        if (title != NULL && title[0] != '\0') {
            (void)snprintf(title_arg, sizeof(title_arg), "--title=%s", title);
            zargv[za++] = title_arg;
        }
        if (start_path[0] != '\0') {
            (void)snprintf(file_arg, sizeof(file_arg), "--filename=%s", start_path);
            zargv[za++] = file_arg;
        }
        int fc = 0;
        char *lp = zf;
        while (zfl > 0 && *lp != '\0' && fc < 8 && za < 22) {
            char *nl = strchr(lp, '\n');
            if (nl != NULL) *nl = '\0';
            if (lp[0] != '\0') {
                (void)snprintf(filt_args[fc], sizeof(filt_args[fc]), "--file-filter=%s", lp);
                zargv[za++] = filt_args[fc++];
            }
            if (nl == NULL) break;
            lp = nl + 1;
        }
        zargv[za] = NULL;
    }

    int pfd[2];
    if (pipe(pfd) != 0) return 0;
    pid_t pid = fork();
    if (pid < 0) {
        (void)close(pfd[0]);
        (void)close(pfd[1]);
        return 0;
    }
    if (pid == 0) {
        (void)close(pfd[0]);
        if (pfd[1] != STDOUT_FILENO) {
            (void)dup2(pfd[1], STDOUT_FILENO);
            (void)close(pfd[1]);
        }
        int dn = open("/dev/null", O_WRONLY);
        if (dn >= 0) {
            if (dn != STDERR_FILENO) {
                (void)dup2(dn, STDERR_FILENO);
                (void)close(dn);
            }
        }
        if (use_kdialog) execv(kpath, kargv);
        if (use_zenity) execv(has_zenity ? zpath : ypath, zargv);
        _exit(127);
    }
    (void)close(pfd[1]);
    int fl = fcntl(pfd[0], F_GETFL, 0);
    if (fl >= 0) (void)fcntl(pfd[0], F_SETFL, fl | O_NONBLOCK);
    *out_pid = pid;
    *out_fd = pfd[0];
    return 1;
}

typedef struct FletchLinuxPortalJob {
    int32_t is_save;
    uint64_t gen;
    char title[256];
    char default_dir[1024];
    char default_name[512];
    char filter_spec[1024];
} FletchLinuxPortalJob;

static void *fletch_linux_portal_thread(void *arg) {
    FletchLinuxPortalJob *job = (FletchLinuxPortalJob *)arg;
    uint8_t pbuf[4096];
    int32_t pn = fletch_linux_try_portal_dialog(
        job->is_save, job->title, job->default_dir, job->default_name, job->filter_spec, pbuf, sizeof(pbuf)
    );
    uint64_t gen = job->gen;
    if (pn < 0) {
        /* Portal unavailable/failed — fall back to kdialog/zenity/yad cleanly. */
        pid_t fpid = -1;
        int ffd = -1;
        int spawned = fletch_linux_spawn_cli_dialog(
            job->is_save, job->title, job->default_dir, job->default_name, job->filter_spec, &fpid, &ffd
        );
        free(job);
        (void)pthread_mutex_lock(&g_fletch_dlg_mu);
        if (g_fletch_dlg_gen == gen && g_fletch_dlg_status == 1) {
            if (spawned) {
                g_fletch_dlg_pid = fpid;
                g_fletch_dlg_fd = ffd;
                (void)pthread_mutex_unlock(&g_fletch_dlg_mu);
                return NULL;
            }
            g_fletch_dlg_len = 0u;
            g_fletch_dlg_status = 3;
        } else if (spawned) {
            (void)kill(fpid, SIGKILL);
            (void)waitpid(fpid, NULL, 0);
            (void)close(ffd);
        }
        (void)pthread_mutex_unlock(&g_fletch_dlg_mu);
        return NULL;
    }
    free(job);
    (void)pthread_mutex_lock(&g_fletch_dlg_mu);
    if (g_fletch_dlg_gen == gen && g_fletch_dlg_status == 1) {
        if (pn > 0) {
            size_t cp = (size_t)pn < sizeof(g_fletch_dlg_buf) ? (size_t)pn : sizeof(g_fletch_dlg_buf);
            memcpy(g_fletch_dlg_buf, pbuf, cp);
            g_fletch_dlg_len = cp;
            g_fletch_dlg_status = 2;
        } else {
            g_fletch_dlg_len = 0u;
            g_fletch_dlg_status = 3;
        }
    }
    (void)pthread_mutex_unlock(&g_fletch_dlg_mu);
    return NULL;
}

int32_t fletch_linux_file_dialog_begin(
    int32_t is_save,
    const char *title,
    const char *default_dir,
    const char *default_name,
    const char *filter_spec
) {
    if (!fletch_linux_has_display()) return 0;
    const int has_kdialog = fletch_linux_exe_in_path("kdialog", NULL, 0u);
    const int has_zenity = fletch_linux_exe_in_path("zenity", NULL, 0u);
    const int has_yad = fletch_linux_exe_in_path("yad", NULL, 0u);
    (void)pthread_mutex_lock(&g_fletch_dlg_mu);
    if (g_fletch_dlg_status == 1) {
        (void)pthread_mutex_unlock(&g_fletch_dlg_mu);
        return 0;
    }
    if (getenv("FLATPAK_ID") != NULL || (!has_kdialog && !has_zenity && !has_yad)) {
        FletchLinuxPortalJob *job = (FletchLinuxPortalJob *)calloc(1u, sizeof(FletchLinuxPortalJob));
        if (job != NULL) {
            uint64_t next_gen = g_fletch_dlg_gen + 1u;
            job->is_save = is_save;
            job->gen = next_gen;
            if (title != NULL) (void)snprintf(job->title, sizeof(job->title), "%s", title);
            if (default_dir != NULL) (void)snprintf(job->default_dir, sizeof(job->default_dir), "%s", default_dir);
            if (default_name != NULL) (void)snprintf(job->default_name, sizeof(job->default_name), "%s", default_name);
            if (filter_spec != NULL) (void)snprintf(job->filter_spec, sizeof(job->filter_spec), "%s", filter_spec);
            pthread_t th;
            pthread_attr_t attr;
            (void)pthread_attr_init(&attr);
            (void)pthread_attr_setdetachstate(&attr, PTHREAD_CREATE_DETACHED);
            if (pthread_create(&th, &attr, fletch_linux_portal_thread, job) == 0) {
                (void)pthread_attr_destroy(&attr);
                g_fletch_dlg_gen = next_gen;
                g_fletch_dlg_pid = -1;
                g_fletch_dlg_fd = -1;
                g_fletch_dlg_len = 0u;
                g_fletch_dlg_status = 1;
                (void)pthread_mutex_unlock(&g_fletch_dlg_mu);
                return 1;
            }
            (void)pthread_attr_destroy(&attr);
            free(job);
        }
    }
    pid_t pid = -1;
    int fd = -1;
    if (!fletch_linux_spawn_cli_dialog(is_save, title, default_dir, default_name, filter_spec, &pid, &fd)) {
        (void)pthread_mutex_unlock(&g_fletch_dlg_mu);
        return 0;
    }
    g_fletch_dlg_gen += 1u;
    g_fletch_dlg_pid = pid;
    g_fletch_dlg_fd = fd;
    g_fletch_dlg_len = 0u;
    g_fletch_dlg_status = 1;
    (void)pthread_mutex_unlock(&g_fletch_dlg_mu);
    return 1;
}

int32_t fletch_linux_file_dialog_poll(uint8_t *out_utf8, size_t cap, int32_t *out_status, size_t out_status_len) {
    (void)pthread_mutex_lock(&g_fletch_dlg_mu);
    if (g_fletch_dlg_status == 1 && g_fletch_dlg_fd >= 0 && g_fletch_dlg_pid > 0) {
        while (g_fletch_dlg_len < sizeof(g_fletch_dlg_buf)) {
            ssize_t r = read(g_fletch_dlg_fd, g_fletch_dlg_buf + g_fletch_dlg_len, sizeof(g_fletch_dlg_buf) - g_fletch_dlg_len);
            if (r > 0) { g_fletch_dlg_len += (size_t)r; }
            else break;
        }
        int status = 0;
        pid_t wp;
        do {
            wp = waitpid(g_fletch_dlg_pid, &status, WNOHANG);
        } while (wp < 0 && errno == EINTR);
        if (wp == g_fletch_dlg_pid) {
            while (g_fletch_dlg_len < sizeof(g_fletch_dlg_buf)) {
                ssize_t r = read(g_fletch_dlg_fd, g_fletch_dlg_buf + g_fletch_dlg_len, sizeof(g_fletch_dlg_buf) - g_fletch_dlg_len);
                if (r > 0) { g_fletch_dlg_len += (size_t)r; }
                else break;
            }
            (void)close(g_fletch_dlg_fd);
            g_fletch_dlg_fd = -1;
            g_fletch_dlg_pid = -1;
            while (g_fletch_dlg_len > 0u && (g_fletch_dlg_buf[g_fletch_dlg_len - 1u] == '\n' || g_fletch_dlg_buf[g_fletch_dlg_len - 1u] == '\r')) {
                g_fletch_dlg_len -= 1u;
            }
            g_fletch_dlg_status = (WIFEXITED(status) && WEXITSTATUS(status) == 0 && g_fletch_dlg_len > 0u) ? 2 : 3;
        } else if (wp < 0) {
            (void)close(g_fletch_dlg_fd);
            g_fletch_dlg_fd = -1;
            g_fletch_dlg_pid = -1;
            g_fletch_dlg_len = 0u;
            g_fletch_dlg_status = 3;
        }
    }
    int32_t st = g_fletch_dlg_status;
    int32_t wrote = 0;
    if (st == 2) {
        if (out_utf8 != NULL && g_fletch_dlg_len <= cap) {
            memcpy(out_utf8, g_fletch_dlg_buf, g_fletch_dlg_len);
            wrote = (int32_t)g_fletch_dlg_len;
        }
        g_fletch_dlg_status = 0;
        g_fletch_dlg_len = 0u;
    } else if (st == 3) {
        g_fletch_dlg_status = 0;
        g_fletch_dlg_len = 0u;
    }
    (void)pthread_mutex_unlock(&g_fletch_dlg_mu);
    if (out_status != NULL && out_status_len > 0u) *out_status = st;
    return wrote;
}

int32_t fletch_linux_file_dialog(
    int32_t is_save,
    const char *title,
    const char *default_dir,
    const char *default_name,
    const char *filter_spec,
    uint8_t *out_utf8,
    size_t cap
) {
    if (out_utf8 == NULL || cap == 0u || !fletch_linux_has_display()) return 0;
    if (!fletch_linux_file_dialog_begin(is_save, title, default_dir, default_name, filter_spec)) return 0;
    struct timespec ts = { .tv_sec = 0, .tv_nsec = 10000000L };
    for (int i = 0; i < 60000; i++) {
        int32_t st = 0;
        int32_t n = fletch_linux_file_dialog_poll(out_utf8, cap, &st, 1u);
        if (st == 2) return n;
        if (st != 1) return 0;
        (void)nanosleep(&ts, NULL);
    }
    (void)pthread_mutex_lock(&g_fletch_dlg_mu);
    (void)g_fletch_dlg_gen;
    if (g_fletch_dlg_status == 1) {
        if (g_fletch_dlg_pid > 0) {
            (void)kill(g_fletch_dlg_pid, SIGKILL);
            int st = 0;
            pid_t wp;
            do {
                wp = waitpid(g_fletch_dlg_pid, &st, 0);
            } while (wp < 0 && errno == EINTR);
        }
        if (g_fletch_dlg_fd >= 0) (void)close(g_fletch_dlg_fd);
        g_fletch_dlg_pid = -1;
        g_fletch_dlg_fd = -1;
        g_fletch_dlg_len = 0u;
        g_fletch_dlg_gen += 1u;
        g_fletch_dlg_status = 0;
    }
    (void)pthread_mutex_unlock(&g_fletch_dlg_mu);
    return 0;
}

void fletch_linux_set_mouse_cursor(uint64_t handle, uint32_t cursor_id) {
    if (handle == 0u) return;
    FletchLinuxWindow *win = (FletchLinuxWindow *)(uintptr_t)handle;
    uint32_t cid = cursor_id < 11u ? cursor_id : 0u;
    win->cursor_id = cid;
#if FLETCH_HAVE_WAYLAND
    if (win->backend == FLETCH_BACKEND_WAYLAND) {
        wl_apply_cursor(win);
        if (win->wl_display != NULL) (void)wl_display_flush(win->wl_display);
    }
#endif
#if FLETCH_HAVE_X11 && FLETCH_HAVE_X11_CURSORFONT
    if (win->backend == FLETCH_BACKEND_X11 && win->x11_display != NULL && !win->cursor_hidden) {
        if (!win->x11_cursors_loaded[cid]) {
            unsigned int shape = XC_left_ptr;
            switch (cid) {
                case 1u: shape = XC_hand2; break;
                case 2u: shape = XC_xterm; break;
                case 3u: shape = XC_crosshair; break;
                case 4u: shape = XC_sb_h_double_arrow; break;
                case 5u: shape = XC_sb_v_double_arrow; break;
                case 6u: shape = XC_top_right_corner; break;
                case 7u: shape = XC_top_left_corner; break;
                case 8u: shape = XC_hand1; break;
                case 9u: shape = XC_fleur; break;
                case 10u: shape = XC_X_cursor; break;
                default: shape = XC_left_ptr; break;
            }
            win->x11_cursors[cid] = XCreateFontCursor(win->x11_display, shape);
            win->x11_cursors_loaded[cid] = 1u;
        }
        XDefineCursor(win->x11_display, win->x11_window, win->x11_cursors[cid]);
        XFlush(win->x11_display);
    }
#endif
}

void fletch_linux_set_cursor_hidden(uint64_t handle, int32_t hidden) {
    if (handle == 0u) return;
    FletchLinuxWindow *win = (FletchLinuxWindow *)(uintptr_t)handle;
    win->cursor_hidden = hidden ? 1 : 0;
#if FLETCH_HAVE_WAYLAND
    if (win->backend == FLETCH_BACKEND_WAYLAND) {
        wl_apply_cursor(win);
        if (win->wl_display != NULL) (void)wl_display_flush(win->wl_display);
    }
#endif
#if FLETCH_HAVE_X11
    if (win->backend == FLETCH_BACKEND_X11 && win->x11_display != NULL) {
        if (win->cursor_hidden) {
            if (win->x11_blank_cursor == None) {
                char zero = 0;
                Pixmap pm = XCreateBitmapFromData(win->x11_display, win->x11_window, &zero, 1u, 1u);
                if (pm != None) {
                    XColor black;
                    memset(&black, 0, sizeof(black));
                    win->x11_blank_cursor = XCreatePixmapCursor(win->x11_display, pm, pm, &black, &black, 0u, 0u);
                    XFreePixmap(win->x11_display, pm);
                }
            }
            if (win->x11_blank_cursor != None) {
                XDefineCursor(win->x11_display, win->x11_window, win->x11_blank_cursor);
            }
        } else {
            XUndefineCursor(win->x11_display, win->x11_window);
            fletch_linux_set_mouse_cursor(handle, win->cursor_id);
        }
        XFlush(win->x11_display);
    }
#endif
}

void fletch_linux_set_cursor_locked(uint64_t handle, int32_t locked) {
    if (handle == 0u) return;
    FletchLinuxWindow *win = (FletchLinuxWindow *)(uintptr_t)handle;
    win->cursor_locked = locked ? 1 : 0;
#if FLETCH_HAVE_X11
    if (win->backend == FLETCH_BACKEND_X11 && win->x11_display != NULL) {
        if (win->cursor_locked) {
            (void)XGrabPointer(win->x11_display, win->x11_window, True,
                ButtonPressMask | ButtonReleaseMask | PointerMotionMask,
                GrabModeAsync, GrabModeAsync, win->x11_window, None, CurrentTime);
        } else {
            XUngrabPointer(win->x11_display, CurrentTime);
        }
        XFlush(win->x11_display);
    }
#endif
    fletch_linux_set_cursor_hidden(handle, win->cursor_locked);
}

void fletch_linux_set_title(uint64_t handle, const char *title) {
    if (handle == 0u || title == NULL) return;
    FletchLinuxWindow *win = (FletchLinuxWindow *)(uintptr_t)handle;
    (void)win;
#if FLETCH_HAVE_WAYLAND
    if (win->backend == FLETCH_BACKEND_WAYLAND && win->xdg_toplevel != NULL) {
        fletch_xdg_toplevel_set_title(win->xdg_toplevel, title);
        if (win->wl_display != NULL) (void)wl_display_flush(win->wl_display);
    }
#endif
#if FLETCH_HAVE_X11
    if (win->backend == FLETCH_BACKEND_X11 && win->x11_display != NULL) {
        XStoreName(win->x11_display, win->x11_window, title);
        XChangeProperty(win->x11_display, win->x11_window, win->x11_net_wm_name, win->x11_utf8_string, 8, PropModeReplace,
            (const unsigned char *)title, (int)strlen(title));
        XFlush(win->x11_display);
    }
#endif
}

void fletch_linux_set_size(uint64_t handle, uint32_t w, uint32_t h) {
    if (handle == 0u || w == 0u || h == 0u) return;
    FletchLinuxWindow *win = (FletchLinuxWindow *)(uintptr_t)handle;
    win->width = w;
    win->height = h;
#if FLETCH_HAVE_VK_RENDER
    win->vk_sc_dirty = 1;
#endif
#if FLETCH_HAVE_X11
    if (win->backend == FLETCH_BACKEND_X11 && win->x11_display != NULL) {
        XResizeWindow(win->x11_display, win->x11_window, w, h);
        XFlush(win->x11_display);
    }
#endif
}

void fletch_linux_toggle_fullscreen(uint64_t handle) {
    if (handle == 0u) return;
    FletchLinuxWindow *win = (FletchLinuxWindow *)(uintptr_t)handle;
    (void)win;
#if FLETCH_HAVE_WAYLAND
    if (win->backend == FLETCH_BACKEND_WAYLAND && win->xdg_toplevel != NULL) {
        if (win->is_fullscreen) {
            fletch_xdg_toplevel_unset_fullscreen(win->xdg_toplevel);
            win->is_fullscreen = 0;
        } else {
            fletch_xdg_toplevel_set_fullscreen(win->xdg_toplevel, NULL);
            win->is_fullscreen = 1;
        }
        if (win->wl_display != NULL) (void)wl_display_flush(win->wl_display);
        return;
    }
#endif
#if FLETCH_HAVE_X11
    if (win->backend == FLETCH_BACKEND_X11 && win->x11_display != NULL) {
        win->is_fullscreen = win->is_fullscreen ? 0 : 1;
        XEvent ev;
        memset(&ev, 0, sizeof(ev));
        ev.xclient.type = ClientMessage;
        ev.xclient.window = win->x11_window;
        ev.xclient.message_type = win->x11_net_wm_state;
        ev.xclient.format = 32;
        ev.xclient.data.l[0] = win->is_fullscreen ? 1L : 0L;
        ev.xclient.data.l[1] = (long)win->x11_net_wm_state_fullscreen;
        ev.xclient.data.l[2] = 0L;
        ev.xclient.data.l[3] = 1L;
        XSendEvent(win->x11_display, DefaultRootWindow(win->x11_display), False,
            SubstructureRedirectMask | SubstructureNotifyMask, &ev);
        XFlush(win->x11_display);
    }
#endif
}

float fletch_linux_backing_scale(uint64_t handle) {
    if (handle != 0u) {
        FletchLinuxWindow *win = (FletchLinuxWindow *)(uintptr_t)handle;
        if (win->backing_scale >= 0.5f && win->backing_scale <= 4.0f) {
            return win->backing_scale;
        }
#if FLETCH_HAVE_X11
        if (win->backend == FLETCH_BACKEND_X11 && win->x11_display != NULL) {
            char *rms = XResourceManagerString(win->x11_display);
            if (rms != NULL) {
                const char *dpi_p = strstr(rms, "Xft.dpi:");
                if (dpi_p != NULL) {
                    float dpi = strtof(dpi_p + 8, NULL);
                    if (dpi >= 48.0f && dpi <= 480.0f) {
                        float sc = dpi / 96.0f;
                        if (sc < 0.5f) sc = 0.5f;
                        if (sc > 4.0f) sc = 4.0f;
                        win->backing_scale = sc;
                        return sc;
                    }
                }
            }
        }
#endif
    }
    const char *gdk = getenv("GDK_SCALE");
    if (gdk != NULL && gdk[0] != '\0') {
        float sc = strtof(gdk, NULL);
        if (sc >= 0.5f && sc <= 4.0f) return sc;
    }
    const char *qt = getenv("QT_SCALE_FACTOR");
    if (qt != NULL && qt[0] != '\0') {
        float sc = strtof(qt, NULL);
        if (sc >= 0.5f && sc <= 4.0f) return sc;
    }
    return 1.0f;
}

int32_t fletch_linux_shell_open_url(const char *url) {
    if (!fletch_linux_is_safe_url(url)) return 0;
    if (!fletch_linux_has_display()) return 0;
    pid_t pid = fork();
    if (pid < 0) return 0;
    if (pid == 0) {
        pid_t gp = fork();
        if (gp == 0) {
            int dn = open("/dev/null", O_RDWR);
            if (dn >= 0) {
                (void)dup2(dn, STDIN_FILENO);
                (void)dup2(dn, STDOUT_FILENO);
                (void)dup2(dn, STDERR_FILENO);
                (void)close(dn);
            }
            char *argv[] = { (char *)"xdg-open", (char *)url, NULL };
            execvp(argv[0], argv);
            _exit(127);
        }
        _exit(0);
    }
    int status = 0;
    while (waitpid(pid, &status, 0) < 0 && errno == EINTR) {}
    return WIFEXITED(status) && WEXITSTATUS(status) == 0;
}

int32_t fletch_linux_app_data_dir(const char *app_name, uint8_t *out_utf8, size_t cap) {
    if (!fletch_linux_is_safe_app_name(app_name) || out_utf8 == NULL || cap == 0u) return 0;
    char full[4096];
    const char *xdg = getenv("XDG_DATA_HOME");
    int wrote = 0;
    if (xdg != NULL && xdg[0] == '/') {
        wrote = snprintf(full, sizeof(full), "%s/%s", xdg, app_name);
    } else {
        const char *home = getenv("HOME");
        if (home == NULL || home[0] == '\0') return 0;
        wrote = snprintf(full, sizeof(full), "%s/.local/share/%s", home, app_name);
    }
    if (wrote <= 0 || (size_t)wrote >= sizeof(full) || (size_t)wrote > cap) return 0;
    memcpy(out_utf8, full, (size_t)wrote);
    return (int32_t)wrote;
}

int32_t fletch_linux_poll_dropped_file(uint64_t handle, uint8_t *out_utf8, size_t cap) {
    if (handle == 0u || out_utf8 == NULL || cap == 0u) return 0;
    FletchLinuxWindow *win = (FletchLinuxWindow *)(uintptr_t)handle;
    if (win->drop_count == 0u) return 0;
    const char *p = win->drop_paths[win->drop_head];
    size_t len = strnlen(p, 1023u);
    size_t cp = len < cap ? len : cap;
    if (cp > 0u) memcpy(out_utf8, p, cp);
    win->drop_head = (win->drop_head + 1u) % 32u;
    win->drop_count -= 1u;
    return (int32_t)cp;
}

int32_t fletch_linux_get_ime_preedit(uint64_t handle, uint8_t *out_utf8, size_t cap, uint32_t *cursor_out, size_t cursor_out_len) {
    if (cursor_out != NULL && cursor_out_len > 0u) *cursor_out = 0u;
    if (handle == 0u || out_utf8 == NULL || cap == 0u) return 0;
    FletchLinuxWindow *win = (FletchLinuxWindow *)(uintptr_t)handle;
    size_t len = strnlen(win->ime_preedit, sizeof(win->ime_preedit) - 1u);
    if (len == 0u) return 0;
    size_t cp = linux_utf8_trunc_len(win->ime_preedit, len, cap);
    if (cp > 0u) memcpy(out_utf8, win->ime_preedit, cp);
    if (cursor_out != NULL && cursor_out_len > 0u) {
        *cursor_out = linux_utf8_snap_cursor(win->ime_preedit, cp, (size_t)win->ime_cursor);
    }
    return (int32_t)cp;
}

# Adversarial Review — M13 (`ff03505`)

Comprehensive 5-axis read-only audit conducted at commit `ff03505` across:
1. C/Objective-C FFI memory safety, atomics, UB, partial-init leaks, and resource lifetimes
2. Pure-Blood parsers and numeric safety (overflows, DoS/OOM, NaN/Inf, spec bugs)
3. Cross-backend visual parity and shader divergence (all 7 backends)
4. Performance, hot-path allocations, and Wasm32 binary bloat
5. API ergonomics, `service` contract consistency, test assertion strength, and CI gaps

> **Verdict on `cf67498` (macOS direct-to-Metal 2D fast path):** Intact. Both `Offscreen` and `Window` bypass `Shared.with_mutex(state)` on `begin_mode_2d`, `end_mode_2d`, `push_triangle`, `push_quad`, and `push_mesh`; `jonlib_mac_push_quad_2d` has zero locks and zero `@autoreleasepool` overhead.

---

## P0 — Build Failures, Crashes, UAF, Data Races, OOM, and Traps

| ID | Axis | Location | Finding | Status (M14) |
|---|---|---|---|---|
| F1 | FFI / API / CI | `pkg/jonlib_android/android/jonlib_android.c:353,2865-2871,4484-4557`, `.h` | Android NDK `jonlib_android_bind_window`/`handle_input_event` call undefined `push_event` (`linux_push_event` is guarded by Wayland/X11 `0`), aren't declared in `.h`, leave `want_surf=0` / swapchain uninitialized, and keep stale `VkSurfaceKHR` on rebind. Failed `ubuntu-24.04` CI under `ANDROID_NDK_LATEST_HOME`. | Fixed (M14.1) |
| F2 | FFI | `pkg/jonlib_ios/ios/jonlib_ios.m:768-804` | `JonlibIosCtx -dealloc` excluded under `#if !TARGET_OS_IPHONE`, leaking all C slot arrays and `__strong` GPU objects on iOS. | Fixed (M14.1) |
| F3 | FFI | `pkg/jonlib_win/win/jonlib_win.c:681,1158-1163` | `jonlib_win_destroy` releases D3D COM objects before `DestroyWindow`; synchronous `WM_SIZE` triggers UAF on freed `swap`/`ic`/`dev`. | Fixed (M14.1) |
| F4 | FFI | `pkg/jonlib_{win,linux,android}` audio ring buffers | Unsynchronized `ring`/`read_pos`/`write_pos`/`count_frames` across producer/consumer threads causes data races and `UINT32_MAX` underflow. | Fixed (M14.1) |
| F5 | FFI | `pkg/jonlib_{linux,android}` (`vkMapMemory` call sites) | Unchecked `vkMapMemory` return values lead to `memcpy(NULL, ...)` / `memset(NULL, ...)` SIGSEGV on failure. | Fixed (M14.2) |
| F6 | FFI | `pkg/jonlib_{linux,android}` resize vs `vk_color_w/h` | Resizing larger than creation updates `win->width/height` while `vk_color_img`/`vk_fb` stay old size -> extent violation & readback OOB. | Fixed (M14.2) |
| F7 | FFI / Parity | `pkg/jonlib_{mac,ios,linux,android}` `shader_draw_tex` + `pkg/jonlib/software.blood:1103,1133,1175` | Custom shaders / PostFx / `draw_text_sdf_gpu` inside an MSAA RT bind 1x pipelines against 4x targets (Metal/Vulkan abort) and write 1x `fb` on CPU (silently wiped on 2x resolve). | Fixed (M14.1 CPU + M14.2 GPU MSAA PSOs) |
| F8 | FFI | `pkg/jonlib_{mac,ios}` `shader_draw_tex` | Unchecked `params_len > 4096` crashes Metal `setFragmentBytes:length:atIndex:`. | Fixed (M14.1) |
| F9 | FFI | All C/Obj-C backends | Unchecked `x + w` / `y + h` (`u32` wrap), `w * h * 4` (`size_t` wrap), vertex/index/instance byte-count & `UINT` truncation, and `malloc(len + 1u)` wraparound. | Fixed (M14.1–M14.2) |
| F10 | FFI / Parity | `pkg/jonlib_ios/ios/jonlib_ios.m:1568,3538` | `CAMetalLayer.framebufferOnly = YES` breaks `jonlib_ios_window_readback`; `layoutSubviews` sets physical pixels while `apply_scissor_rect` still multiplies by `scale` (`scale^2` bug). | Fixed (M14.1) |
| F11 | Parity | `pkg/jonlib_mac/renderer.blood:351-376`, `jonlib_mac.m:1515,1590` | On Retina (`scale > 1`), `frame.resolution` uses logical points while `[[position]].xy` is physical pixels (`uv` spans `[0, 2]`). | Fixed (M14.1) |
| F12 | Parity / API | `pkg/jonlib_{linux,android}` `shader_draw_tex:4108/4114` | `cand->filter & 1u` demotes `TextureFilter.Trilinear` (`2u`) to `Point` (`0u`). | Fixed (M14.1) |
| F13 | Parity / Perf | `pkg/jonlib_mac/mac/jonlib_mac.m:2681-2691`, `jonlib_ios.m:2844-2854` | `clear_2d` inside `begin_texture_mode` rewinds `vbufOff` over already-encoded GPU vertex memory. | Fixed (M14.1) |
| F14 | Parser | `pkg/jonlib/qoa.blood:241,252,387` | Unbounded `total_frames * 2` preallocation (~34 GB) from tiny crafted `"qoaf"` header. | Fixed (M14.1) |
| F15 | Parser | `pkg/jonlib/ogg_vorbis.blood:1242` | `last_granule.to_u64() * 2u64` traps on checked `u64` overflow for granule `>= 0x4000000000000000`. | Fixed (M14.1) |
| F16 | Parser | `pkg/jonlib/ogg_vorbis.blood:445,498-513,590-611` | Vorbis Floor 1 lacks `x_list` uniqueness/range checks and `final_y` clamping; `render_point`/`render_line` overflow `i32` and trap. | Fixed (M14.1) |
| F17 | Parser | `pkg/jonlib/ttf.blood:347,704-709,832-837,1015,516,625` | `cmap` fmt 12 `u32` add trap; `build_raster_items` misses `is_finite(size_px)` and overflows `i32` spans; compound glyph lacks shared component/edge budget (up to `64^8`). | Fixed (M14.1) |
| F18 | Parser | `pkg/jonlib/text_layout.blood:198-305,364-455` | GSUB/GPOS offset-aliasing CPU DoS when entries are skipped (global step budget missing). | Fixed (M14.1) |
| F19 | Parser | `pkg/jonlib/model.blood:394,435,985` | GLB accessor checked `u64` underflow/overflow traps on hostile `byteOffset`/`byteStride`. | Fixed (M14.1) |
| F20 | Parity / API | `pkg/jonlib_web/runtime_web.blood` & `bridge.mjs` | `draw_shader_texture` ignores `_tex` (emits stub gradient); sub-rect `draw_postfx` squashes full FB; `unload_texture` fails to clear `tex_id_to_slot` / ignores `id.gen`; main-FB `clear()` leaves recorded batches; `flush_3d` uses window aspect instead of `active_size()`; `update_texture_rec`/`gen_texture_mipmaps`/sampler flags dropped; WebGL2 uses `blendFunc` instead of `blendFuncSeparate`. *(Shadows/IBL/instancing/RT/PostFx full WebGPU/WebGL2 upgrade lands in M15.)* | Partial (M14.2 fixes gen slots/clear/flush_3d/update_rec/sub-rect PostFX/sampler flags/blendFuncSeparate; full GPU upgrade in M15) |
| F21 | Perf / Bloat | `pkg/jonlib/shader_bridge.blood:76,367` | Unconditionally pulls `shader_cpu.blood` (43 KB source) into `nebula_drift_web-optz.wasm` (+29,267 B M12->M13 growth) even though `GpuCanvas` never calls `render_cpu_textured`. | Fixed (M14.1, `-27,221 B`) |
| F22 | Perf | `examples/nebula_drift_web/main.blood:83,153-160`, `runtime_web.blood:588-604,737-770` | Recreates `NebulaAssets` + `GpuCanvas` every frame, double-clones images, and clones all 9 vectors in `export_frame`. | Partial (M14.2 dropped zero-clone `export_frame` & redundant image clone; persistent assets in M15) |
| F23 | Perf | `pkg/jonlib_{linux,android}` (`vk_submit_common`, `vk_end_once`) & `pkg/jonlib_win` (`win_submit_common`) | Per-draw `VkBuffer`/`VkDeviceMemory` + `vkQueueWaitIdle` (Vulkan) and per-draw immutable `ID3D11Buffer` + SRV (D3D11). *(Addressed in M14 ring buffers / dynamic staging or tracked cleanly.)* | Partial (D3D11 dynamic staging fixed M14.2; Vulkan ring deferred) |
| F24 | CI / Tests | `ci/lsan_lavapipe.supp:3`, `.github/workflows/ci.yml:49-52` | Overbroad `leak:<unknown module>` masks real native leaks; NDK syntax check silently skipped when env var unset; 5 parity tests omit assertions on features in their titles (MSAA, mipmaps, PostFX on Android, `SDF_GLYPH_WGSL` on Metal, custom WGSL on iOS). | Fixed (M14.1) |
| F25 | Parity | `pkg/jonlib/render3d.blood:1368,2125` | CPU 3D rasterizer skips depth write when `a == 0`, while GPU backends write depth unconditionally. | Fixed (M14.1 native + M14.2 Web alpha discard) |

---

## P1 — High-Impact Lifetime, Spec, Numeric, Parity & Performance Findings

| ID | Axis | Location | Finding | Status (M14) |
|---|---|---|---|---|
| H1 | FFI | All 5 native backends | RT-backing texture lifetime: `tex_gen` unchecked in `active_target_texture`/`rt_end`; `rt_destroy` allowed on active `rtStack` entry; `tex_gen_mipmaps` destroys/replaces RT backing view (Vulkan UAF). | Fixed (M14.2) |
| H2 | FFI | `pkg/jonlib_{mac,ios}` `frameSem` | `end_frame` signals `frameSem` unconditionally even when `semAcquired == NO`, inflating semaphore past 3. | Fixed (M14.1) |
| H3 | FFI | `pkg/jonlib_ios/ios/jonlib_ios.m:816-866,1679-1682` | `_touchSlots` strongly retains `UITouch` -> retain cycle with `JonlibMetalView` / `UIWindow`. | Fixed (M14.1) |
| H4 | FFI | `pkg/jonlib_{win,linux,android}` error paths | Partial-init leaks on `tex_create`, `rt_create_msaa`, `shadow_begin`, `shader_create`, `jonlib_win_audio_create` (`CoInitializeEx`), and `wl_kb_keymap` `mmap` when `xkb_ctx == NULL`. | Fixed (M14.2) |
| H5 | FFI | `pkg/jonlib_{linux,android}` swapchain `end_frame` | `vkAcquireNextImageKHR` without matching submit leaves binary semaphore signaled; `vkQueuePresentKHR` runs even if `vkQueueSubmit` fails. | Fixed (M14.2) |
| H6 | FFI | `pkg/jonlib_{linux,android}` `tex_create`/`tex_destroy` | Recycled Vulkan texture slot keeps stale `mip_levels`, skipping `tex_gen_mipmaps`. | Fixed (M14.2) |
| H7 | API | `pkg/jonlib_{android,ios}` audio | `AAudio.h` included and unused on Android; neither mobile backend provides a `jonlib.Audio` layer. | Fixed (M14.2) |
| H8 | API | `pkg/jonlib_{linux,android,win}` `width()`/`height()`/`flush_3d` | Ignores `active_size()` inside `begin_texture_mode(rt)`. | Fixed (M14.1) |
| H9 | API | `pkg/jonlib_{linux,android,win}` `vk_active`/`d3d_active` false | `load_shader_wgsl` returns `.Ok` and RT/shader/skybox/instanced calls silently no-op. | Fixed (M14.2) |
| H10 | API / Tests | `pkg/jonlib_linux/jonlib_linux_tests.blood:243,375` | X11 and Wayland swapchain tests pass vacuously if backend falls back to headless/other. | Fixed (M14.1) |
| H11 | Parity | `pkg/jonlib_{linux,android}` `draw_skybox_3d`, `rt_end` | Skybox ignores scissor rect; `rt_end` resolves uninitialized MSAA RT if never cleared/drawn. | Fixed (M14.1 + M14.2) |
| H12 | Parity | `pkg/jonlib/textures.blood`, `jonlib_win.c:927-933`, GPU `update_texture*` | D3D11 sets `MaxLOD = FLOAT32_MAX` for `Point`/`Bilinear` (Metal/Vulkan cap to 0); GPU `update_texture*` leaves stale higher mips. | Partial (D3D11 MaxLOD Fixed M14.1) |
| H13 | Parity / Parser | `pkg/jonlib/shader_transpile.blood:401,471,718,797-810,850` | `static inline` leaves `inline` in GLSL 450; magic sentinel `0.0009765625` collides; `rewrite_msl_fn_args` mis-rewrites `if (fn(x)) {` and lacks recursion depth guard; `find_sf_defs` narrow window; missing `bool` UBO padding & matrix types. | Fixed (M14.1 core) |
| H14 | Parity / Parser | `pkg/jonlib/shader_cpu.blood:6,863-880,1024-1044,1180-1181` | Integer ops promote to `f32`, signed `>>` is logical, compound swizzle assign unshifted, `v.w` on vec2 dropped, per-pixel step budget multiplies by `w*h`, per-call `Vec`/string clone overhead. | Fixed (M14.1 core) |
| H15 | Parity | Metal/Vulkan vs D3D11 self-sample feedback | Metal/Vulkan substitute white `(1,1,1,1)` on self-sampling RT; D3D11 binds NULL SRV `(0,0,0,0)`. | Fixed (M14.2) |
| H16 | Parser | `pkg/jonlib/ogg_vorbis.blood:252,376,390-397` | Codebook trie node bomb (33M nodes) + post-EOF spin in `mults` loop. | Fixed (M14.1) |
| H17 | Parser | `pkg/jonlib/model.blood:748,801-855,1146,1354,1361,453-529` | DAG queue blowup (mark `queued` on push), duplicate mesh/image decode OOM, animated GLB drops parent `world_m`, `f64->f32` `Inf` leaks. | Fixed (M14.1) |
| H18 | Parser | `pkg/jonlib/mp3.blood:155-156,299,556,1164,1172` | `mode_extension` not gated on joint stereo; `count1` stale scalefactor (`np == 0` -> `<= 0`); MPEG-2.5 8 kHz mixed-block band mismatch. | Fixed (M14.1) |
| H19 | Parser | `pkg/jonlib/anim.blood:90-108,146,179-189,223-237` | Skinning accepts `NaN`/negative weights; looping `time_sec / duration` overflows to `Inf`/`NaN`; linear keyframe scan + O(N*depth) world matrix recompute. | Fixed (M14.1 safety) |
| H20 | Parser / Perf | `pkg/jonlib/text_layout.blood:548-553,630-635,687-709,794-835` | Bidi reverses digits in RTL and splits RTL phrases in LTR; O(N^2*(G+K)) wrap + per-word heap allocs + linear glyph/kern/ligature scans. | Fixed (M14.1) |
| H21 | Perf | `pkg/jonlib_mac/mac/jonlib_mac.m:1769,2131,2457,3147`, `jonlib_ios.m` | Per-draw instanced `MTLBuffer` alloc; mid-frame `waitUntilCompleted` in `sync_gpu_before_tex_mutate`/`begin_frame`; extra empty MSAA resolve pass in `rt_end`; `pack_uniforms` Vec allocs per shader draw. | Partial (`instBuf` ring fixed M14.2) |
| H22 | Perf | `pkg/jonlib/audio.blood:621-622`, `jonlib_{linux,android,win}` shader UBO | `reset_music_slot` allocates 40 KB `pcm_buf` even for WAV/OGG/MP3; Vulkan/D3D11 zero+upload full 4 KB params UBO on every shader draw. | Fixed (M14.1 Audio/Vulkan + M14.2 D3D11) |

---

## P2 — Secondary Traps, Edge Cases, Weak Tests & Copy-Paste Drift

- **FFI P2:** `mach_timebase_info` racy lazy init (`dispatch_once` + `denom == 0` guard); `jonlib_xdg_types[14]` static const init + trailing NULLs; `queue_live` lock & `sample_count / 2` clamp; signed `int32_t` overflow & float-to-int UB in scissor/dst rects; `vkBindImageMemory` result check + present-queue verification; `submit_batch` reading `ctx->pendingClear` instead of `active_*`; Win32 `WM_DESTROY` unconditional `PostQuitMessage(0)` & WASAPI `take == 0` guard; `wl_kb_keymap` NUL check; `jonlib_android.c` `#define` guard hygiene & `.deplibs` gating; `jonlib_linux.c` caching `shaderc_compiler_t`.
- **Parser/Numeric P2:** `spatial_audio.blood:82-83` (`dist_sq` overflow resets `dist` to `0.0` instead of `max_d`); `qoa.blood` `seek_frame` `fsize < expected` check; `ogg_vorbis.blood` `vorbis_float32_unpack` Inf clamp; `ttf.blood` `cmap_lookup_fmt4` table-end bound, `is_finite(spread_px)`, `render_sdf_glyph_image` `is_finite(scale)`; `text_layout.blood` Coverage Format 2 `startCoverageIndex`, `is_finite(letter_spacing)`, `Justify` tab/trim; `model.blood` `0e999`, `ensure_flat_normals` NaN, `to_u32()` truncation, sorted keyframe check; `shader_transpile.blood` `parse_u64_digits` overflow, `rewrite_tokens` quadratic concat, `emit_glsl_params` std140 padding; `mp3.blood` mid-stream sample-rate change rejection.
- **Tests/API P2:** Replace tautological `Ok||Err` in TTF/WAV/GSUB/GPOS property tests & assert postconditions on 2D/3D collision properties; test `text_layout` `Justify` & clipping, MP3 ID3/mono/MPEG-2/VBR, `shader_cpu` errors, spatial attenuation modes + occlusion PCM; align `WindowControl`/`OffscreenControl`/`AudioControl` naming across backends; tighten 350px parity tolerances where exact/tighter matches; fix copy-paste macOS/Linux identifiers in `jonlib_ios`/`jonlib_android`.

# Adversarial Review — M14.2 through M16

Date: 2026-12-25 (auditing commits `b8a4683..3f47432`)

Five parallel read-only audits covering:
1. Native FFI, GPU resource lifecycle, and ASan/UB safety
2. glTF 2.0 PBR/morph/skinning parser and numeric/bounds safety
3. Cross-backend shader and rendering parity (CPU, macOS Metal, iOS Metal, Linux Vulkan, Android Vulkan, Win32 D3D11, WebGPU, WebGL2)
4. Performance, zero-alloc proofs, and Wasm32 bloat
5. Public API ergonomics, test coverage, and 3-OS CI gaps

> **Baseline intact:** The `cf67498` zero-mutex direct-to-Metal 2D ring fast path in `pkg/jonlib_mac` is unregressed; `blend_morph_targets_into` and `cull_boxes` remain zero-alloc; `compute_tri_tbn` is hoisted outside the pixel loop.

---

## Verified Findings & Status

### P0 — Correctness, Memory Safety & DoS

| ID | Axis | Location | Finding | Status |
|---|---|---|---|---|
| **G01** | FFI/Win | `pkg/jonlib_win/win/jonlib_win.c:2378-2388` | `jonlib_win_shader_draw_tex` zeroes only `clear_n` bytes of stack `params_buf[4096]` before `UpdateSubresource(..., NULL, ...)` reads all 4,096 B into `cb_sh_params` | **Fixed (M17A)** |
| **G02** | FFI/Vk | `pkg/jonlib_linux/linux/jonlib_linux.c`, `pkg/jonlib_android/android/jonlib_android.c` | Destroyed/regenerated `VkImageView`s remain bound in `vk_env_desc` bindings `4..6` (and `vk_sh_desc` binding `2`) until the next PBR draw | **Fixed (M17A)** |
| **G03** | API/Parity | `pkg/jonlib/render3d.blood:260-266`, all 6 GPU backends | `PbrMaterialMaps.flags_u32` checks `!is_none()` instead of texture liveness; stale handles read `BLANK` (normal `(-1,-1,-1)`, `ao=0`) on CPU vs white (normal `(+1,+1,+1)`, `ao=1`) on GPU | **Fixed (M17A)** |
| **G04** | Parser | `pkg/jonlib/model.blood:584-621, 876-895, 1018-1042, 1366-1386, 1483-1591, 1669-1696` | Unbounded fallback parts/verts, morph delta arrays (pre-check after alloc), duplicate image decode/upload, and animation sample counts allow memory blowup DoS | **Fixed (M17A)** |
| **G05** | Parser/Spec | `pkg/jonlib/model.blood:537-539`, `pkg/jonlib/render3d.blood:2283-2288`, all GPU shaders | Separate `occlusionTexture` is ignored and `metallicRoughnessTexture.r` is unconditionally read as AO (corrupts MR-only glTFs with `R=0`) | **Fixed (M17A: `use_mr_ao` flag bit `8u32` + `occlusionTexture.index` match)** |
| **G06** | Perf/Web | `pkg/jonlib_web/web/bridge.mjs:938-957, 1093-1102, 2631-2652, 3010-3020` | Per-frame GPU `createTexture`/`destroy`, `makeTexEntries` bind-group churn, RT FBO/texture rebuild, and `pbrBgCache` recreation | **Fixed (M17A: persistent `texCache`, `rtCache`, integer-keyed `pbrBgCache`)** |
| **G07** | Perf/Vk | `pkg/jonlib_linux/linux/jonlib_linux.c`, `pkg/jonlib_android/android/jonlib_android.c` | Unconditional `vkUpdateDescriptorSets` on PBR bindings `4..6` every 3D batch; per-batch `vkCreateBuffer`/`vkQueueWaitIdle` | **Fixed (M18: persistent growable VB/IB/instance buffers + cached `bound_inst_buf` + cached `vk_shaderc`)** |
| **G08** | Perf/Web | `examples/nebula_drift_web/main.blood:148-167`, `pkg/jonlib_web/runtime_web.blood` | `nebula_web_frame` rebuilds `GpuCanvas` + `NebulaAssets` every tick; Wasm links unused `glsl450`/`hlsl50` emitters and CPU rasterizer | Partial (M19: lazy shader codegen cut `nebula_drift_web-optz.wasm` by `-226,605 B` / `-31.5%` to `491,639 B`; persistent `GpuCanvas`/`NebulaAssets` deferred due to flat caller-owned `caps: []` ABI) |
| **G09** | CI | `.github/workflows/ci.yml:53-56` | Android NDK C23 syntax check silently skips when `ANDROID_NDK_LATEST_HOME` / `ANDROID_NDK_HOME` are unset | **Fixed (M17A: explicit error + `exit 1` when unset)** |

### P1 — Parity, Validation, Parser & Numeric Hardening

| ID | Axis | Location | Finding | Status |
|---|---|---|---|---|
| **G10** | Parity/Web | `pkg/jonlib_web/runtime_web.blood:908-914, 1375` | Frame-global `last_occ_strength` leaks across draws and ignores reset to `PbrMaterialMaps.default()` | **Fixed (M17A: per-draw `l3_cone[2]` across all 7 backends)** |
| **G11** | Parity/FFI | `pkg/jonlib_web/runtime_web.blood:208-213, 454-459`, `bridge.mjs` | `& 255u32` silently truncates/aliases PBR texture slots and `target_rt` `>= 256`; missing bounds checks on WASM-exported counts/offsets/`rtSlot`/`uniformIdx`/`firstIndex`/`firstInstance` | **Fixed (M17A: 10-bit PBR + `stage_texture_at` reuse + `bridge.mjs` bounds checks)** |
| **G12** | Parity/Web | `pkg/jonlib_web/runtime_web.blood:634-642, 822-880, 958-981, 1012-1042` | `clear()` leaves stale RT/main buffers; `draw_skybox_3d` clobbers `ibl_skybox` and ignores `active_rt_id`; `flush_3d`/`draw_mesh_instanced_3d` mutate state before checking `camera == .None` | **Fixed (M17A)** |
| **G13** | Parity/Web | `pkg/jonlib_web/runtime_web.blood`, `bridge.mjs` | WebGPU/WebGL2 `emit3d` ignore blend mode, scissor, and texture filter/wrap | **Fixed (M17A: 2-bit 3D blend + albedo sampler flags)** |
| **G14** | FFI | `pkg/jonlib_mac/mac/jonlib_mac.m:2297-2314`, `pkg/jonlib_ios/ios/jonlib_ios.m:2466-2481` | `shader_create` unconditionally requires 4× MSAA even when unsupported | **Fixed (M17A)** |
| **G15** | FFI/Vk | `pkg/jonlib_linux/linux/jonlib_linux.c:2180, 4326, 4479`, `jonlib_android.c` | `vk_create_shader_pipe` hardcodes `VK_SAMPLE_COUNT_4_BIT` instead of `win->vk_msaa_max`; unchecked RT stack access in `shader_draw_tex` | **Fixed (M17A)** |
| **G16** | FFI | All 6 GPU backends | Missing self-sample feedback guards on active RT backing texture when bound as 3D/2D albedo or PBR maps (`texture(2..4)`/`t3..t5`/bindings `4..6`/`pf.srcTexSlot`) | **Fixed (M17A)** |
| **G17** | FFI | `jonlib_win.c:1416`, `jonlib_linux.c:3461`, `jonlib_android.c:3505` | Missing `s->rt_owned` guard in `tex_update` / `tex_update_rec` | **Fixed (M17A)** |
| **G18** | FFI | `jonlib_linux.c:4021,4044,4273`, `jonlib_android.c:4065,4088,4317`, `jonlib_win.c:2036,2054,2218` | Unchecked `vert_count * sizeof(...)` before bounds check (9 sites) | **Fixed (M17A)** |
| **G19** | Parser | `pkg/jonlib/model.blood:853-856, 1353-1356, 1460-1470, 1511-1580, 549-553, 876-895` | Wrapping `.to_u32()`, optional `bufferView`/`target.node` defaulting to `0`, ignored `accessor.sparse`, `CUBICSPLINE` treated as `LINEAR`, `emissiveTexture` forcing `WHITE`/`1.0`, `images[]` index shift on missing `bufferView`, `skins[0].joints` index shift | **Fixed (M17A)** |
| **G20** | Anim/Math | `pkg/jonlib/anim.blood:201`, `frustum.blood:10-19`, `render3d.blood:44-56, 2095-2179, 2426` | `evaluate_skeleton_pose` overwrites `local_mats` on `.Weights`; `Frustum3D` NaN plane bypass; `Camera3D.projection_matrix` NaN/Inf/fovy clamps; `compute_tri_tbn`/`apply_normal_map`/`eval_light_pbr` NaN/Inf guards + `normal_scale` clamp | **Fixed (M17A)** |
| **G21** | Perf/CPU | `pkg/jonlib/render3d.blood:1865-1920, 2428-2434` | `clip_env_poly_plane` allocates 3 heap `Vec`s per triangle (`EnvClipVert`/`EnvScreenVert` lack `@derive(Copy)`) | **Fixed (M17A: stack `[EnvClipVert; 6]`)** |
| **G22** | Perf/API | `pkg/jonlib/model.blood:1085-1144`, native `set_material_maps_3d`, `end_mode_3d` | `draw_model_culled` recomputes O(V) bbox every frame; `draw_model_ex` unconditionally flushes material/PBR; `end_mode_3d` leaks `pbr_maps`/`material` across frames | **Fixed (M17A)** |
| **G23** | Perf/Web | `pkg/jonlib_web/web/bridge.mjs` | Per-draw `Float32Array`/`Uint8Array` views, duplicate `writeBuffer(ub2)` at `:927`, `device.destroy()` leak at `:2408`, uninitialized `shadowTex` when `sd3.length === 0`, missing `try/finally` in `playMusicSlice` | **Fixed (M17A)** |
| **G24** | Perf/GPU | All 6 GPU shaders | `dfdx`/`dfdy` computed unconditionally even when `(pbr_flags & 1) == 0`; vertex lighting computed even when `pbr_flags != 0` | **Fixed (M17A: gated derivatives + skipped VS lights; Chrome 159 Dawn uniformity verified)** |
| **G25** | Tests/CI | GPU test suites, `verify.mjs`, `ci.yml` | M16 Linux/Win tests use solid 8×8 maps (don't verify UV gradients/PBR-on vs off); iOS/Android lack M16 PBR parity tests; `verify.mjs` lacks PBR/blend/scissor/skybox checks; missing `Frustum3D` ortho, morph edge cases, and `draw_model_culled` pixel assertions; `ios-arm64` staticlib unlinked in CI; incomplete PostFX preset parity on Win/Android/iOS | **Fixed (M17A)** |

### P2 — Minor Hardening & Tracked Follow-Ups

- **G26:** Signed `int32_t` scissor overflow & float-to-`int32_t` UB in Linux/Android/Win/Mac/iOS (`int64_t` clamp + `isfinite`). *(Fixed M17A)*
- **G27:** PBR map samplers previously inherited albedo sampler (Metal/D3D11/Web) or `samplers[0]` (Vulkan). *(Fixed M20B across all 6 GPU backends: Metal/iOS `sampler(1..3)`, Vulkan `bound_pbr_*_samp`, D3D11 `s2..s4`, WebGPU `bglTex3` bindings `5..7`, WebGL2 `glSamplers[0..3]`)*
- **G28:** Non-PBR vertex HDR clamping aligned across all 6 GPU backends to match CPU `use_env` (clamp iff both shadows and IBL are off; unclamped when IBL or shadows are enabled). *(Fixed M17A)*
- **G29:** `JointNode` (`~112B`) cloned per frame at `anim.blood:149` -> borrow `view JointNode`; `blend_morph_targets_into` / `evaluate_morph_weights` / `find_keyframe_span` finiteness & `% kcount` guards; `Frustum3D` empty-box / negative-sphere-radius checks; `normalTexture.scale` negative range alignment; node self/2-cycle guard. *(Fixed M17A)*
- **G30:** Persistent Vulkan VB/IB/instance staging ring buffer, cached `win->vk_shaderc` reuse, and mip-level regeneration after `tex_update` on mipmapped textures. *(Fixed M18 across CPU, Metal macOS/iOS including `MTLStorageModePrivate` staging, Vulkan Linux/Android, and D3D11)*

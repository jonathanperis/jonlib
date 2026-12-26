# Adversarial Review #19 — M59–M62 (`f2e9cf3..ae0c0c7`)

4-axis read-only adversarial audit covering Round-2 Studio parity items `R2-01..R2-15` across pure-Blood core rendering/Shader3D/audio/codecs, UI/input/platform, all 5 native C/Obj-C backends, and Wasm32/`bridge.mjs`/CI/release readiness.

- **Commit range:** `f2e9cf3..ae0c0c7` (`M59`, `M60`, `M61`, `M62`)
- **Total unique findings:** **47** (`11 P0`, `22 P1`, `14 P2`) — 2 cross-axis duplicates merged (`emit_hlsl50_3d` duplicate helpers, WebGL2 `f3d_screen_uv` inverted `u_flip_y`).
- **Remediation split:**
  - **M63A (done, verified):** Axis 1 (Core Rendering/Shader3D/Audio/Codecs) + Axis 2 (UI/Input/Platform).
  - **M63B (done, verifying):** Axis 3 (Native Shims) + Axis 4 (Wasm32/`bridge.mjs`) + regression tests + finish gate — **47/47 Resolved**.

---

## Axis 1 — Core Rendering, Shader3D, Audio & Codecs (15 findings)

| ID | Sev | Location | Defect | Status |
|---|---|---|---|---|
| A1-01 | P0 | `pkg/fletch/shader3d.blood:1463-1471,1797-1798,1926-1927` | Duplicate user helper definitions emitted in single-module HLSL 5.0 and WGSL (`X3003` / `createShaderModule` failure) | Resolved |
| A1-02 | P0 | `pkg/fletch/shader3d.blood:1214,1231,1259,1260` | Invalid HLSL 5.0 single-scalar vector constructors (`float2(0.0)`, `float3(0.0)`, `float4(1.0)`) in vertex-stage stubs | Resolved |
| A1-03 | P0 | `pkg/fletch/shader3d.blood:371,378-380,1385-1416,2835-2854` | MSL `C3dParams` `vec3*` 16B layout mismatch/overflow (>=272B) and illegal `bool` field in `struct Params` | Resolved |
| A1-04 | P1 | `pkg/fletch/shader3d.blood:1982` | Inverted `u_flip_y < 0.0` check in WebGL2 `f3d_screen_uv()` flips Y upside down on both RTs and main canvas | Resolved |
| A1-05 | P1 | `pkg/fletch/shader3d.blood:1592,1643,1817,1943,1982` | `screen_uv()` divides by `1x1` dummy depth texture when no scene depth texture is bound *(viewport passed via `ext3d.extra_meta.zw` in M63B)* | Resolved |
| A1-06 | P1 | `pkg/fletch/shader3d.blood:2468-2478` | CPU `Shader3D` evaluator runs unary builtin fallback before user helper lookup (skips 1-arg helpers) and omits `atan2` | Resolved |
| A1-07 | P1 | `pkg/fletch/shader3d.blood:1554,1695,1786,1914,2034,2213` | `sample_sky_ibl` clamps `ibl_strength` up to `>= 1.0` and CPU ignores `has_ibl` | Resolved |
| A1-08 | P1 | `pkg/fletch/audio.blood:1156-1164,1557,1561-1595,1601-1607` | QOA loop-point wrap desyncs by up to 5119 samples and stack-local `q_xf_rem` drops loop crossfade state across callbacks | Resolved |
| A1-09 | P1 | `pkg/fletch/audio.blood:1165-1170,1515-1518,1614-1617` | `crossfade_music` clicks when target track is already playing; timed `stop_on_fade_end` does not rewind stream | Resolved |
| A1-10 | P1 | `pkg/fletch/ktx2.blood:410-416` | `load_texture_ktx2_bytes` CPU fallback uploads `.Rgba8Srgb`/`.Bc3Srgb` as Linear | Resolved |
| A1-11 | P1 | `pkg/fletch/model.blood:498,569-572` | `EXT_meshopt_compression` defaults missing `bufferView.byteStride` to `ext.byteStride` | Resolved |
| A1-12 | P2 | `pkg/fletch/shader3d.blood:1393,1411` | Generated pad names `_p0`/`_pt0` in `s3d_emit_params_struct` collide with user fields | Resolved |
| A1-13 | P2 | `pkg/fletch/meshopt.blood:588,961-964` | `0xFE 0x00` wrongly resets `next = 0`; `meshopt_decode_filter_exp` clamps `e < -126` | Resolved |
| A1-14 | P2 | `pkg/fletch/render3d.blood:1158-1198`, `pkg/fletch/model.blood:660,694` | `eval_pbr_ggx_fog_batch` misses sRGB-to-linear decode; `parse_glb_material` stores linear factors as sRGB bytes for GGX/SSS | Resolved |
| A1-15 | P2 | `pkg/fletch/textures.blood:696-709`, `pkg/fletch/postfx.blood:650` | `TextureSlotMap.sample_nearest` uses bilinear for `.Srgb`; `.Ssr` WGSL `normalize` lacks zero-length guard | Resolved |

## Axis 2 — UI, Input & Platform (11 findings)

| ID | Sev | Location | Defect | Status |
|---|---|---|---|---|
| A2-01 | P0 | `pkg/fletch/ui.blood:1071,1073,1091-1092,1221,1240-1241,1283`, `pkg/fletch/ui_studio.blood:778,780,888-889,977,1052,1074-1075,1083,1118` | Non-boundary persisted `cursor_byte`/`anchor_byte` triggers `utf8_boundary` trap | Resolved |
| A2-02 | P0 | `pkg/fletch/ui_studio.blood:890,950-959,973-988` | Stale `vlines` byte spans after paste in `multiline_edit_core` trap on same-frame Up/Down | Resolved |
| A2-03 | P0 | `pkg/fletch/ui_studio.blood:1060-1063`, `pkg/fletch/ui.blood:1395-1406` | Checked `u32` overflow on `id + 100000u32` in `multiline_edit_core` and focus-border overpaint | Resolved |
| A2-04 | P1 | `pkg/fletch/ui_studio.blood:191-249,499-520` | Deferred popup flip/clamp desync breaks hit-testing, scrolling, click-blocking, and uses hardcoded `- 20` | Resolved |
| A2-05 | P1 | `pkg/fletch/ui.blood:402-406,688-697`, `pkg/fletch/ui_studio.blood:204,234-241,447,475-482` | Open popups miss prev-frame click blocking of earlier widgets; modal-blocked popups steal modal clicks | Resolved |
| A2-06 | P1 | `pkg/fletch/ui_studio.blood:848-858,900-905,915-920,973-988` | Word-wrap `Up` navigation traps caret permanently below shorter soft-wrapped lines | Resolved |
| A2-07 | P1 | `pkg/fletch/ui.blood:1141-1150,1159-1166,1280-1281`, `pkg/fletch/ui_studio.blood:935-944,1114` | Single-line paste allows raw `\r`/`\n`; unfocused clipboard reads; missing `'v'/'V'` fallback | Resolved |
| A2-08 | P1 | `pkg/fletch/platform.blood:20-23`, `pkg/fletch/core.blood:785-787,1150-1152`, `pkg/fletch/ui.blood:485-514,1200,1336`, `pkg/fletch/ui_studio.blood:1027` | `AltGr` (`Ctrl+Alt`) misclassified as `primary_shortcut()` | Resolved |
| A2-09 | P2 | `pkg/fletch/ui_studio.blood:616-641,662,739-747` | `ui_color_picker` `hex_editing` gets stuck active when clicking earlier widgets; re-clicking `hex_r` wipes typed edits | Resolved |
| A2-10 | P2 | `pkg/fletch/ui.blood:1066-1075,1282-1292`, `pkg/fletch/ui_studio.blood:772-782,1117-1128` | `*_replace_range` blocks deletions when `text.len() > max_bytes`; Cut mutates post-draw | Resolved |
| A2-11 | P2 | `pkg/fletch/ui_studio.blood:236-241,477-482,1218,1265,1271` | Multi-frame popup backdrop-dismiss leaks `mouse_released` into `ui_virtual_list` and `ui_outline_row` | Resolved |

## Axis 3 — Native Backends Cross-OS (14 unique findings; `emit_hlsl50_3d` dupes tracked under A1-01)

| ID | Sev | Location | Defect | Status |
|---|---|---|---|---|
| A3-01 | P0 | `pkg/fletch_linux/linux/fletch_linux.c:3105-3106,3168-3169` | Undeclared `is_3d`/`cull_mode` in `vk_create_depth_resolve_pipe` and `vk_create_shader_pipe_rp` | Resolved |
| A3-02 | P0 | `pkg/fletch_android/android/fletch_android.c:3044-3045,3107-3108` | Same undeclared `is_3d`/`cull_mode` in Android Vulkan shim (`FLETCH_HAVE_VK_RENDER=1`) | Resolved |
| A3-03 | P0 | `pkg/fletch_win/win/fletch_win.c:3265` | Non-existent `ID3D11Blob` type (must be `ID3DBlob`) | Resolved |
| A3-04 | P1 | `pkg/fletch_win/win/fletch_win.c:3521,3532,3611-3629` | `fletch_win_mesh_update` calls `UpdateSubresource` on `D3D11_USAGE_IMMUTABLE` buffers | Resolved |
| A3-05 | P1 | `pkg/fletch_{mac,ios,linux,android,win}/...` | Unvalidated `mip_count > max_mips(w, h)` causes Metal exception / Vulkan validation error | Resolved |
| A3-06 | P1 | `pkg/fletch_{mac,linux,win}/*_ffi.blood` vs `.c`/`.m` | Slice ABI arity mismatch on `file_dialog_poll` (`out_status`) and `get_ime_preedit` (`cursor_out`) | Resolved |
| A3-07 | P1 | `pkg/fletch_win/win/fletch_win.c:4313-4335,4364-4371` | Uninitialized stack `wchar_t` buffers on failed `MultiByteToWideChar` and missing `CoInitializeEx` in dialog thread | Resolved |
| A3-08 | P1 | `pkg/fletch_linux/linux/fletch_linux.c:4789-4809,8198-8199,8331,8407-8461`, `pkg/fletch_linux/package.blood:18-29` | Xdnd `XFree` leak; `waitpid` `EINTR` false Ready/zombie; timeout wedge; `DBusError` reuse & post-`fork` libdbus; missing `optional=dbus-1` | Resolved |
| A3-09 | P2 | `pkg/fletch_{mac,ios,win}/*/*.h` | Missing C header prototypes for `*_tex_create_srgb`, `*_tex_set_anisotropy`, `*_set_render_state_3d`, `*_mesh_update` | Resolved |
| A3-10 | P2 | `pkg/fletch_win/win/fletch_win.c:2049-2053` | `fletch_win_supports_compressed_texture` reports BC7 without `CheckFormatSupport` | Resolved |
| A3-11 | P2 | `pkg/fletch_linux/linux/fletch_linux.c:4351-4359`, `pkg/fletch_android/android/fletch_android.c:4291-4299` | Stale `vk_env_desc` bindings `8` (`aux3`) and `9` (`sdepth`) after custom 3D draws | Resolved |
| A3-12 | P2 | `pkg/fletch_win/win/fletch_win.c:3610-3639`, `pkg/fletch_mac/mac/fletch_mac.m:4965-4978`, `pkg/fletch_ios/ios/fletch_ios.m:5003-5016` | Torn mesh slot on partial allocation failure in `*_mesh_update` | Resolved |
| A3-13 | P2 | `pkg/fletch_linux/window_linux.blood:914-924`, `pkg/fletch_android/window_android.blood:912-922` | Software fallback of `load_texture_compressed` drops sRGB for `.Rgba8Srgb`/`.Bc3Srgb` | Resolved |
| A3-14 | P2 | `pkg/fletch_mac/mac/fletch_mac.m:5669-5672` | Obj-C temporaries allocated outside `@autoreleasepool` in `fletch_mac_file_dialog_begin` | Resolved |

## Axis 4 — Wasm32, `bridge.mjs`, CI & Release Readiness (11 unique findings; WebGL2 `f3d_screen_uv` tracked under A1-04)

| ID | Sev | Location | Defect | Status |
|---|---|---|---|---|
| A4-01 | P0 | `pkg/fletch_web/web/bridge.mjs:4198-4246` | WebGPU shadow pass group-0 bind-group mismatch after custom 3D shader draw (`lastCasc = casc` skips rebind) | Resolved |
| A4-02 | P0 | `pkg/fletch_web/web/bridge.mjs:4970-5000,5137-5189` | WebGL2 shadow pass custom 3D shader runs full FS and causes `shadowTex` feedback loop on `TEXTURE1` | Resolved |
| A4-03 | P0 | `pkg/fletch_web/web/bridge.mjs:5065-5073,5274-5278,5452-5518` | WebGL2 `rtDepthTexMap` populated before RT allocation/reallocation (Frame-1 miss + use-after-delete); WebGPU `rtMap` scan | Resolved |
| A4-04 | P1 | `pkg/fletch_web/runtime_web.blood:2865,2890` | `emit_retained_mesh_draw_c3d` uses stale `id.index_count` after in-place `update_mesh_gpu` | Resolved |
| A4-05 | P1 | `pkg/fletch_web/runtime_web.blood:2440-2450` | `WebGpuRecorder.clear_gpu` frees `pending_retire_meshes` still referenced by surviving `shadow_d3`/RT draws | Resolved |
| A4-06 | P1 | `pkg/fletch_web/runtime_web.blood:1212-1221,1974,3120,3153,3834,3868,4555-4648,4717,4751` | `GpuCanvas.clear` omits `s3d.clear_draws()`; `c3d_tex_refs` leaks on partial clears / shadow resets / `!has_stream_valid` | Resolved |
| A4-07 | P1 | `pkg/fletch_web/runtime_web.blood:722-742,3343-3346,4078-4081,5057-5060` | Mid-frame `unload_texture` of drawn compressed texture drops descriptor and leaks `gpu_slot`; block alignment check | Resolved |
| A4-08 | P2 | `pkg/fletch_web/web/bridge.mjs:1943,1945,1965,1970,2836,2838,2859,2864` | WebGPU & WebGL2 HDR IBL clamps `eval_sky_rgb` to `1.0` instead of `hdr_max` | Resolved |
| A4-09 | P2 | `pkg/fletch_web/web/bridge.mjs:4054-4065,4117-4120,4544-4547,4576-4577,4609` | WebGPU `c3dShBgCache`/`c3dTexBgCache` invalidation gaps and `seen.add` before alignment guard | Resolved |
| A4-10 | P2 | `pkg/fletch_web/web/bridge.mjs:5353-5356,5580,5621` | WebGL2 omits `bindSampler(5, null)`, leaks `glAnisoSamplers` in `dispose()`, omits `TEXTURE_MAX_LEVEL` on compressed mips | Resolved |
| A4-11 | P2 | `pkg/fletch_web/runtime_web.blood:416-429,1354-1391` | `reset_frame` omits `render_state_3d` reset; `pack_tex_upload_slot` drops sRGB/aniso on mid-frame-unloaded textures | Resolved |

# Adversarial Review #3 (M17B–M19) & M20A/M20B Remediation

Audit date: `2026-12-25` (base commit `6f6dfa3`). Five read-only audit passes covered:
1. Spatial & simulation algorithms (`bvh.blood`, `tilemap.blood`, `particles.blood`, `render3d.blood`, `core.blood`)
2. UI, replay, tween & shader (`ui.blood`, `replay.blood`, `tween.blood`, `shader_bridge.blood`, `text.blood`, `nebula_core`)
3. FFI, GPU & WebAudio lifecycle (`jonlib_linux.c`, `jonlib_android.c`, `jonlib_mac.m`, `jonlib_ios.m`, `jonlib_win.c`, `audio_worklet.js`, `bridge.mjs`, `index.html`, `verify_browser.mjs`)
4. Performance, samplers & Wasm32 (`runtime_web.blood`, `web_exports.blood`, `G27`, benchmarks, `--prove`)
5. Cross-backend tests, parity & CI/docs (`.github/workflows/ci.yml`, `ARCHITECTURE.md`, `README.md`, `BENCHMARKS.md`)

All findings below were verified against source and remediated across **M20A (`4cf8fb8`)** and **M20B**.

## M20A — Pure-Blood Core Remediation (`4cf8fb8`)

| Area | Root Defect | Fix |
|---|---|---|
| `core.blood` | `FrameClock.step` accepted negative/NaN `dt` | Guarded `!dt.is_finite() \|\| dt < 0.0f32` |
| `render3d.blood` | `draw_billboard_3d` collapsed when view dir collinear with `cam.up` | Zero-forward guard + `Vec3.Y`/`Vec3.X` fallback |
| `bvh.blood` | `f32` centroid overflow, slab zero-dir NaN, `1/S^3` scale miss & NaN phantom hits in Möller–Trumbore | Overflow-safe centroid average, `f64` slabs & Möller–Trumbore with negated positive guards, normalized `unit_dir` in `raycast_transformed` |
| `tilemap.blood` | `i32` overflow, `f32` seam sticking (`>32768px`), thin-rect ghosting, multi-tile tunneling/embedding, duplicate heap entries & `u32` overflow in A*, `i64` saturation on `1e20` coords | `f64`/`i64` half-open `[min, max)` `rect_hits_solid`, swept column/row `move_and_slide` with outer-bound & zero-size guards, indexed zero-duplicate binary min-heap `GridAStar` (`u64` costs, `ASTAR_MAX_CELLS = 16777216u64`), `TileMap2D.draw` guards |
| `particles.blood` | Non-monotonic lerp, NaN/Inf `size_start`/`size_end`, unbounded `drag` | Convex lerp, finiteness checks, `drag` clamped `[0, 1]`, cull `!(new_age < life)` or non-finite state |
| `replay.blood` | Dropped frames silent, double gamepad deadzone, sticky release/delta on EOF, Frame-0 jump, lost `connected` on release | Flag bits (`CLOSE`, `GP_CONNECTED`, `GP_POST_DZ`), `dropped_frames`, finite clamping, `gamepad_deadzone = 0.0f32` on `POST_DZ`, EOF `begin_frame()`, Frame-0 `mouse_prev = mouse_pos` |
| `ui.blood` | Stepper sub-ID collision, `id=0` click, missing nested scroll intersection clip, `utf8_boundary` trap in `textbox_visible_tail`, `i32` overflow on huge widget bounds | `active_sub`/`hot_sub`, `clip_stack: [Rect; 8]`, `clamp_i64_to_i32` across widgets, run-sliced UTF-8-safe `textbox_visible_tail`, `f64` slider math + release-frame update |
| `text.blood` | `i32` overflow in `Batcher.push_text` / `draw_text` at huge coordinates | Promoted `cx`, `cy`, `scale`, `px`, `py`, `rw` arithmetic to `i64` |
| `tween.blood` | `O(N)`/`f32` drift on large-dt `Loop`/`PingPong`, explicit-Euler spring explosion under high damping | Exact `O(1)` `f64` `Loop`/`PingPong`, L-stable 1-step implicit backward Euler springs, span-by-span capped `spline_length_3d` |
| `shader_bridge.blood` | Lazy emitters returned generic `"missing emitted"` error; `set_param_value` ignored scalar kind/count mismatch | Fallible `emit_msl_source`/`emit_glsl450_source`/`emit_hlsl50_source` propagating `pkg/shader` errors; strict `cur.k`/`cur.n` check; updated all 5 native GPU shader loaders |
| Wasm32 trim | Dead `WebGpuRecorder.export_to`, `Mixer` dragged into `jonlib_web_mix_sine_stereo`, `materials.find` in `nebula_core` | Removed dead code & replaced with direct stereo sine + inline PBR literal (`jonlib_web` `-11,963 B` to `198,987 B`, `nebula_drift_web` `-9,308 B` to `482,331 B`, `0` imports) |

## M20B — GPU/FFI, WebAudio, `G27`, Tests, Benchmarks, CI & Docs

| Priority | Area | Root Defect | Fix |
|---|---|---|---|
| **P0** | WebAudio | `createAudioStreamer` `start()`/`stop()`/`dispose()` races (Wasm UAF, ignored `stop()`, double node leak) | Monotonic `epoch`, `disposed`, coalesced `startPromise`/`loadPromise`, `stop(true)` on `dispose()` |
| **P0** | Vulkan (`linux`, `android`) | `SIZE_MAX / 4u / (size_t)w` executed before `w == 0u` check (`SIGFPE`) | Guard `rgba == NULL \|\| w == 0u \|\| h == 0u` at top of `vk_upload_tex_region` & `*_tex_update_rec` |
| **P0** | Vulkan (`android`) | `want_sc` disabled `VK_KHR_swapchain` when `vk_surface == VK_NULL_HANDLE` at init | Enable when `(win->vk_surface != VK_NULL_HANDLE \|\| JONLIB_HAVE_ANDROID_NDK) && vk_has_dev_ext(...)` |
| **P1** | WebAudio | `process()` always returned `true` (leaked thread/ring); wrong sample rate; silence deadlock on error; `index.html` ignored `startAudioStream()` return | `"stop"` returns `false`; mix at `Math.round(ctx.sampleRate)`; `try/catch` posts `"nack"`; `audioBusy` + boolean return guard in `index.html` |
| **P1** | WebGPU / WebGL2 | Albedo sampler flags read `& 3u32` instead of `(>> 1u32) & 3u32` (broke `Bilinear`/`Repeat`) | Added `pack_d3_tex_slot` shifting `(>> 1u32) & 3u32` |
| **P1** | All 6 GPU backends (`G27`) | PBR normal/MR/emissive maps shared albedo sampler (or `samplers[0]` on Vulkan) | Dedicated samplers: Metal/iOS `sampler(1..3)`, Vulkan `bound_pbr_*_samp` + `win->vk_samplers[sidx]`, D3D11 `s2..s4`, WebGPU `bglTex3` bindings `5..7` (string key), WebGL2 `glSamplers[0..3]` |
| **P1** | Vulkan (`linux`, `android`) | Missing `VK_IMAGE_USAGE_TRANSFER_SRC_BIT` on `tex_create`; unconditional `vkUpdateDescriptorSets` in `shader_draw_tex`; per-upload staging buffer & per-batch cmd-buf alloc/`vkQueueWaitIdle`; silent `has_inst=0` on inst buf failure | Added `TRANSFER_SRC_BIT`, dirty-checked `bound_sh_view`/`bound_sh_samp`, persistent growable `vk_stg_buf`, reusable `vk_once_cb` + `vk_once_fence` (including swapchain present without `vkFreeCommandBuffers`), return `0` on `vk_dyn_inst_buf` failure |
| **P1** | Metal (`mac`, `ios`) | Unchecked `cb`/`blit` nil and `cb.status` on texture upload & mipgen | Checked `cb == nil`, `blit == nil`, and `cb.status == MTLCommandBufferStatusCompleted` |
| **P1** | D3D11 (`win`) | Stale `mip_levels` on texture destroy / MSAA RT slot reuse | Reset `s->mip_levels = 0u` in `win_tex_destroy_internal`, set `ts->mip_levels = 1u` in `jonlib_win_rt_create_msaa` |
| **P1** | Web tests | `verify_browser.mjs` fixed 250ms wait, missing `__wasm_call_ctors`, hardcoded `--use-angle=metal`, no `need`/`nack`/`stop` or `mountNebulaWeb.startAudioStream` test | Platform-gated `--use-angle=metal`, polls `ready`, calls `__wasm_call_ctors?.()`, `onprocessorerror` + 5s ack timeout, tests `need`/`nack`/`stop` & `mountNebulaWeb.startAudioStream()` |
| **P1** | Cross-backend tests | Missing blue-channel mip check, `G27` distinct sampler check, `use_mr_ao: false`, stale-PBR fallback, iOS/Android 2D & mip checks, Android `sample_tex` WGSL, Linux/Android `>=256` instancing grow | Added targeted regression tests across `mac`, `ios`, `linux`, `android`, and `win` (dark-gray albedo ensures emissive Repeat isn't masked by diffuse saturation) |
| **P1** | Benchmarks & CI | 1-frame BunnyMark warmup charged ring reallocs; missing DCE sinks, 0 particle swap-removes, edge-stuck `move_and_slide`, N=1 replay, `1000.0` audio multiplier; CI `LVP_SO` `\|\| true`, skipped Linux `nebula_drift` ASan, no CI `--prove` | 3-frame ring warmup + 20-iter BunnyMark; warmups + sinks + swap-remove churn + 100k interior bounce + N=200 replay + exact `(mixed_frames / 48.0) / au_ms`; true kernel `--prove` table; strict `LVP_SO`, Linux `nebula_drift` ASan, and `--prove` steps in CI |

## Remaining Deferred Items (Tracked for M21+)

- **G08 Phase 2 (`nebula_drift_web`):** Replace `pkg/shader` CPU backdrop interpretation in `nebula_web_frame` with a persistent native WebGPU/WebGL2 backdrop or pure-Blood math helper to remove `pkg/shader` from the Wasm32 link graph and eliminate per-frame `GpuCanvas`/`NebulaAssets` rebuilds.
- **`jonlib_web` `gpu_rt_mode`:** Split `GpuPassCanvas` from the software fallback path so `gpu_rt_mode == true` stops allocating unused CPU `Image`/`Framebuffer` RT buffers and drops CPU rasterizer code from release Wasm32.

# Adversarial Review #4 (M20B–M23)

Date: `2026-12-25`
Scope: Independent 4-axis adversarial audit across **M20B–M23**: Physics2D & spatial kernels, Audio DSP/SFX & WebAudio, WebGPU/WebGL2 & `GpuPassCanvas`, and Native GPU/FFI/CI.

Summary: **54 concrete findings** (`6 P0`, `29 P1`, `19 P2`) — **54/54 resolved**. **M24A** resolves the live Linux CI break (`R01`) and all pure-Blood core findings (`R02`–`R23`, including `R02` audio NaN latch). **M24B** resolves WebGPU/WebGL2/`GpuPassCanvas`, WebAudio, and `nebula_drift_web` findings (`R24`–`R44`). **M24C** resolves native GPU/FFI/test/CI findings (`R45`–`R54`).

## Findings Matrix

| ID | Sev | Area | Location | Defect Summary | Status |
|---|---|---|---|---|---|
| R01 | **P0** | CI / macOS | `pkg/fletch_mac/fletch_mac_tests.blood:1169` | Missing `@target(os: "macos")` broke Linux CI on `f54e40a` (undefined `fletch_mac_*` symbols) | **Fixed (M24A)** |
| R02 | **P0** | Audio DSP | `pkg/fletch/audio.blood` | `std.f32.clamp(NaN, ...)` latched `LowPass`/`HighPass`/`Delay`/`Reverb`/`Chorus`/`SoftClip` state and escaped final output; `pitch = NaN` trapped non-looping voices | **Fixed (M24A)** |
| R03 | **P1** | Physics2D | `pkg/fletch/physics2d.blood:419-432` | `.Dynamic` accepted subnormal tiny mass (`inv_mass = +inf`) and `mass <= 0`/NaN/Inf (`inv_mass = 0` tunneling) | **Fixed (M24A)** |
| R04 | **P1** | Physics2D | `pkg/fletch/physics2d.blood:622,641` | Hardcoded `rest_thresh = 35 * dt` prevented resting under pixel gravity and killed zero-G elastic bounces | **Fixed (M24A)** |
| R05 | **P1** | Physics2D | `pkg/fletch/physics2d.blood:728-730,288-308` | `raycast` `sqrt(dx^2+dy^2)` overflow; `ray_circle_2d` `f32` cancellation/overflow at `|oc| >= 5000` | **Fixed (M24A)** |
| R06 | **P1** | Physics2D | `pkg/fletch/physics2d.blood:319-359` | `ray_box_2d` `1e-8` parallel cutoff caused false misses/phantom hits; NaN slabs failed open | **Fixed (M24A)** |
| R07 | **P1** | Physics2D | `pkg/fletch/physics2d.blood:780-799` | `debug_draw` truncated `f32` coords/extents via `.to_i32()`, hiding sub-pixel/meter-scale boxes | **Fixed (M24A)** |
| R08 | **P2** | Physics2D | `pkg/fletch/physics2d.blood:642-694` | `j_imp`/`corr_mag` overflowed for heavy bodies (`mass * vel_n > 3.4e38`) | **Fixed (M24A)** |
| R09 | **P2** | Physics2D | `pkg/fletch/physics2d.blood:518-550` | `apply_impulse`/`apply_force` lacked `.is_finite()` overflow guards; `step(<=0)` retained queued forces | **Fixed (M24A)** |
| R10 | **P2** | Physics2D | `pkg/fletch/physics2d.blood:186-194,230` | `collide_circle_circle` overflow at `r >= 1.84e19`; `collide_circle_box` `1e-6` containment epsilon | **Fixed (M24A)** |
| R11 | **P1** | TileMap | `pkg/fletch/tilemap.blood:234-291` | `f64 -> f32` snap rounding embedded fractional boxes into walls and froze perpendicular Y-slide | **Fixed (M24A)** |
| R12 | **P2** | TileMap | `pkg/fletch/tilemap.blood:465-475` | Mutated `pub width`/`height` on `GridAStar` could bypass M22 bounds guards | **Fixed (M24A)** |
| R13 | **P1** | BVH | `pkg/fletch/bvh.blood:383-394,271` | `raycast_transformed` `f32` `local_dir.length()` overflow/underflow & unscaled local `min_t = 1e-6` | **Fixed (M24A)** |
| R14 | **P2** | BVH | `pkg/fletch/bvh.blood:274-279,405-408` | Hit normal collapsed to zero on tiny/huge triangles before `f32` normalization | **Fixed (M24A)** |
| R15 | **P1** | Skinning | `pkg/fletch/anim.blood:252-294` | OOB joint index pulled vertex toward origin; missing `out_pos.is_finite()` guard | **Fixed (M24A)** |
| R16 | **P2** | Skinning | `pkg/fletch/anim.blood:277` | Normals skewed under non-uniform bone scale (needed upper-3×3 cofactor matrix) | **Fixed (M24A)** |
| R17 | **P1** | Audio DSP | `pkg/fletch/audio.blood:1233-1273` | Non-allpass Freeverb bug (+8.9 dB coloration) & unattenuated comb drive slamming `±4.0` clamp | **Fixed (M24A)** |
| R18 | **P1** | Audio DSP | `pkg/fletch/audio.blood:1282-1301` | `Chorus` fixed `base_d = 12 ms` flat-clamped for `depth_ms > 12 ms` | **Fixed (M24A)** |
| R19 | **P1** | Audio DSP | `pkg/fletch/audio.blood:483-490` | Multiple `.Delay`/`.Reverb`/`.Chorus` slots shared a single buffer and cross-corrupted state | **Fixed (M24A)** |
| R20 | **P1** | Audio DSP | `pkg/fletch/audio.blood:638-657` | Stale tail bleed when switching/re-arming `.Delay`/`.Reverb`/`.Chorus` | **Fixed (M24A)** |
| R21 | **P1** | Audio DSP | `pkg/fletch/audio.blood:374-376` | `Reverb` comb/allpass lengths and decay unscaled for sample rate | **Fixed (M24A)** |
| R22 | **P2** | Audio DSP | `pkg/fletch/audio.blood:499,1284,1318` | Unclamped low `Mixer.sample_rate`, single-subtract Chorus phase wrap, +3.5 dB wet/dry boost | **Fixed (M24A)** |
| R23 | **P1** | SFX | `pkg/fletch/sfx.blood:163-237` | ADSR skipped release / end click when `atk+dec+rel > dur`, sample-0 overshoot, unclamped NaN fallback | **Fixed (M24A)** |
| R24 | **P0** | WebAudio | `pkg/fletch_web/web/bridge.mjs:789-834,993-1030` | `playMusicSlice`/`playTestTone` Wasm UAF after `dispose()` | **Fixed (M24B)** |
| R25 | **P1** | WebAudio | `pkg/fletch_web/web/bridge.mjs:704-708` | Detached `run.finally(...)` caused `UnhandledPromiseRejection` | **Fixed (M24B)** |
| R26 | **P1** | WebAudio | `pkg/fletch_web/web/bridge.mjs:784,812` & `web_exports.blood:539` | `mountFletchWeb` audio stream reset sine phase every 4096-frame chunk | **Fixed (M24B)** |
| R27 | **P2** | WebAudio | `pkg/fletch_web/web/audio_worklet.js:18-25` | `MessagePort` + 128 KB buffers retained after `"stop"` | **Fixed (M24B)** |
| R28 | **P2** | WebAudio | `pkg/fletch_web/web/bridge.mjs:645-676` | `ensureModule` multi-context race + iOS `"interrupted"`/`"closed"` states | **Fixed (M24B)** |
| R29 | **P2** | WebAudio | `pkg/fletch_web/web/bridge.mjs:623-633` & `audio_worklet.js` | ~375 Hz `"need"`/`"nack"` spin loop on persistent render error | **Fixed (M24B)** |
| R30 | **P0** | Web / RT | `pkg/fletch_web/runtime_web.blood:968-987,1321-1343` | `unload_render_texture` left zombie `rt_descs` / un-clearable draws; `load_rt_gpu` lacked zero-dim guard | **Fixed (M24B)** |
| R31 | **P0** | Web / RT | `pkg/fletch_web/runtime_web.blood:910-966,1190-1202` | `clear_gpu`/`GpuCanvas.clear` leaked vertex/index/uniform pools when RTs/shadows active; `begin_shadow_pass_3d` leaked `shadow_d3` | **Fixed (M24B)** |
| R32 | **P1** | Web / Host | `pkg/fletch_web/web/bridge.mjs:823-836,906-1030,3172-3197` | Double-free `dispose()`, post-`onFrame` rAF UAF, scratch leak on init error | **Fixed (M24B)** |
| R33 | **P1** | Web / Tex | `pkg/fletch_web/runtime_web.blood:1284-1302,1837-1856` | `GpuPassCanvas.unload_texture` & filter/wrap setters skipped flush; `tex_uploads`/`tex_pixels` leaked | **Fixed (M24B)** |
| R34 | **P1** | Web / 3D | `pkg/fletch_web/runtime_web.blood:1306-1307,1861-1862` | `begin_blend_mode`/`end_blend_mode` omitted `batch3d` flush | **Fixed (M24B)** |
| R35 | **P1** | Textures | `pkg/fletch/textures.blood:62-156` & `runtime_web.blood` | `update_texture`/`update_texture_rec` on GPU RT placeholder dropped pixels & collided with `rt.tex_slot` | **Fixed (M24B)** |
| R36 | **P1** | WebGPU/GL2 | `pkg/fletch_web/web/bridge.mjs:2395-2435,2855-3101` | `pbrBgCache` raw-slot stale bind groups; `texCache`/`rtCache` never pruned | **Fixed (M24B)** |
| R37 | **P1** | WebGPU/GL2 | `pkg/fletch_web/web/bridge.mjs:2470-2928` & `runtime_web.blood` | Ghost shadows when `sd3.length === 0`; missing `map_size` `[32, 2048]` clamp | **Fixed (M24B)** |
| R38 | **P1** | Web / CI | `pkg/fletch_web/web/verify_browser.mjs:196-200` & `bridge.mjs` | Silent WebGPU->WebGL2 fallback could cause false-green `verify_browser.mjs` | **Fixed (M24B)** |
| R39 | **P1** | Web / Shader | `pkg/fletch_web/runtime_web.blood:1049-1097,1560-1571` | `draw_shader_quad_impl` invisible in `gpu_rt_mode`; CPU-RT `clear` left unflushed batch | **Fixed (M24B)** |
| R40 | **P2** | Nebula Web | `examples/nebula_drift_web/main.blood:197-235` | `nebula_web_mix_audio` unchecked `u32` `phase + 1` overflow & `sample_rate < 4` div-by-zero | **Fixed (M24B)** |
| R41 | **P2** | Web / Tex | `pkg/fletch_web/runtime_web.blood:502-535` & `bridge.mjs:2403,2860` | `stage_texture_at` trusted `pixels.len()`; `validTexDims` used `M15_MAX_TP` instead of `d.texBytes` | **Fixed (M24B)** |
| R42 | **P2** | Nebula Web | `pkg/fletch_web/web/bridge.mjs:942-960` | Stuck keys on window `blur`; gamepad hardcoded to `pads[0]` | **Fixed (M24B)** |
| R43 | **P2** | Nebula Web | `examples/nebula_core/game.blood:439-444,641-656` | Redundant 49 KB dummy backdrop allocation + copy every frame | **Fixed (M24B)** |
| R44 | **P2** | Web / RT | `pkg/fletch_web/runtime_web.blood:606-790,1224-1234` & `bridge.mjs` | RT 2D overlays always drew behind 3D; RT `draw_skybox_3d` cleared main skybox | **Fixed (M24B)** |
| R45 | **P0** | Vulkan | `pkg/fletch_android/android/fletch_android.c:2271`, `fletch_linux.c:2234` | Hardcoded `VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR` fails Android/Wayland drivers advertising only `INHERIT` | **Fixed (M24C)** |
| R46 | **P1** | Vulkan | `fletch_linux.c:1608-1622`, `fletch_android.c:1645-1659` | `vk_end_once` ignored `vkEndCommandBuffer`/`vkWaitForFences` & silently dropped work on `vkResetFences` failure | **Fixed (M24C)** |
| R47 | **P1** | Vulkan | `fletch_linux.c:2245-2254,4722-4787`, `fletch_android.c:2282-2291,4766-4835` | Swapchain partial-init leak, permanently signaled semaphores on error, `SUBOPTIMAL` handling | **Fixed (M24C)** |
| R48 | **P1** | Android | `pkg/fletch_android/android/fletch_android.c:5110-5142` | `bind_window` unguarded `vk_create_swapchain` & stale offscreen target dimensions | **Fixed (M24C)** |
| R49 | **P1** | Vulkan | `fletch_linux.c:2606-2698`, `fletch_android.c:2643-2737` | MSAA partial-init mismatch leaving `vk_rp_msaa_load` alive & unchecked MSAA pipeline handles | **Fixed (M24C)** |
| R50 | **P1** | Win/Vk | `fletch_win.c:1409-1431`, `fletch_linux.c:3571-3579`, `fletch_android.c:3615-3623` | D3D11 `tex_create` overflow guard missing; failed texture creation leaked slot on Win/Linux/Android | **Fixed (M24C)** |
| R51 | **P2** | Vulkan | `fletch_linux.c:4718`, `fletch_android.c:4760` | `end_frame` skipped empty `pending_clear` / presented stale frame | **Fixed (M24C)** |
| R52 | **P2** | Vulkan | `fletch_linux.c:3079-3156,4605`, `fletch_android.c:3116-3193,4649` | MSAA RT self-sampling compared image instead of `(tex_slot, tex_gen)` | **Fixed (M24C)** |
| R53 | **P2** | Metal/iOS | `fletch_mac.m:3591-3676`, `fletch_ios.m:3765-3850` | Offscreen `end_frame` ignored `cb.status`; `window_readback` crashed on `MTLStorageModePrivate` RT | **Fixed (M24C)** |
| R54 | **P2** | Tests / CI | `*_tests.blood` & `.github/workflows/ci.yml` | No-op 256-inst grow (fresh Offscreen), constant-color G27 `nm`/`mr`, untested `vk_stg_buf` grow & Win `mip_levels` reuse, swapchain `--asan`, Android NDK `-c`, JS `node --check` in CI | **Fixed (M24C)** |

# Jonlib Roadmap

## M0 — Clean Reboot & Pure Seed *(Done)*
- Archive Bend 2 codebase at git tag `archive/bend2`.
- Pin Blood `0.0.22` in `workspace.blood`.
- Lock zero-capability dependencies (`math`, `color`, `image`) with BLAKE3 hashes in `package.lock`.
- Seed `pkg/jonlib` (`core.blood`, `software.blood`, `jonlib_tests.blood`) and `examples/hello_frame`.
- Green gate: `blood check`, `blood lint pkg/ examples/`, `blood test`, `blood run hello_frame.main`.

## M1 — Pure-Blood 2D Engine & Golden Frames *(Done)*
- Complete `service Draw` / `service Input` / `service Time` contracts matching Raylib ergonomics cleanly.
- Zero-alloc immediate-mode 2D batcher (`batch.blood`) storing `@repr(C)` colored/textured vertices + indices (`@budget(max_heap_allocs: 0)` verified in tests).
- Full 2D shapes & collisions (`shapes.blood`): rects (rounded/lines), circles/rings/sectors, triangles, polygons, lines/strips, Bezier/splines, `check_collision_*`.
- `Camera2D` world ↔ screen transforms (`get_screen_to_world_2d`, `get_world_to_screen_2d`) applied in both batcher and software rasterizer.
- Texture slotmap (`@derive(Copy)` generational `TextureId`) + CPU blitting/tinting/src-dst rects backed by `pkg/image`.
- Embedded 8×8 ASCII bitmap font (`text.blood`) for instant debug HUDs and text rendering without external font files.
- Deterministic `Headless.Software` rendering tests verified with `pkg/image` `image.diff` (and optional golden PNG snapshots).

## M2 — macOS Native Window, Input & Metal Renderer (`pkg/jonlib_mac`) *(Done)*
- Thin Obj-C ARC shim (`AppKit` window + `CAMetalLayer` + keyboard/mouse/resize/HiDPI/VSync events), following Blood's `pkg/ui/mac/` `package.blood` pattern.
- Metal renderer consuming M1's exact `@repr(C)` vertex/index batcher buffers via `@derive(abi.Metal)`.
- `provide { jonlib_mac.MacSys, jonlib_mac.Window(...) }` driving `window_should_close()`, `begin_drawing()`, `end_drawing()`, `is_key_down()`, `is_key_pressed()`, mouse deltas, and FPS timing.
- `--asan` smoke test covering native shim lifetime & teardown.

## M3 — TrueType Fonts & Live Audio Output *(Done)*
- Pure-Blood TTF parser & 4×4 supersampled quadratic Bezier rasterizer (`ttf.blood`, `caps: []`) + deterministic shelf RGBA8 glyph atlas (`FontAtlas`, `load_font_from_ttf`, `measure_text_ttf`, `draw_text_ttf`).
- Pure-Blood zero-alloc multi-voice stereo audio mixer (`audio.blood`, `caps: []`) + generational `SoundId`, RIFF/WAVE decoder, `service Audio`, and `Headless.Audio` test layer.
- Thin CoreAudio `AudioQueue` output bridge in `pkg/jonlib_mac` (`audio_mac.blood`, composing on Blood's `pkg/audio` WAV codec) with `--asan` pull-callback & lifecycle coverage.

## M4 — Focused 3D Core & Real Mini-Game Proof *(Done)*
- Pure-Blood 3D core (`render3d.blood`, `caps: []`): `Camera3D` (`look_at_rh`, `perspective_rh_zo`, `orthographic_rh_zo`), `@repr(C)` `Vertex3D` (36B), procedural meshes (cube, plane, sphere), grid, billboard, directional Lambertian + ambient lighting, `Batcher3D`, and 3D collision helpers.
- ZO depth buffer + Sutherland-Hodgman near-plane clipping + perspective-correct rasterizer in `Headless.Software`, plus Metal 3D depth-tested pipeline & 3-slot staging ring buffers in `pkg/jonlib_mac` (`image.diff` parity & `--asan` verified).
- Playable 3D+2D mini-game proof (`examples/star_runner/`) with headless deterministic simulation tests, audio SFX triggers, and `@budget(max_heap_allocs: 0)` frame step verification.

## M5 — Portability (Linux & Wasm32) *(Done)*
- `pkg/jonlib_web`: freestanding zero-import Wasm32 `cdylib` (`caps: []`, `abi.Wgsl` vertex structs, 3D+2D+text RGBA8 export, stereo `f32` `Mixer` export, ASCII measure export) + zero-bundler browser host (`web/bridge.mjs`, `web/index.html`) verified live in Node `v26.13.1` (`--opt 3`: `38,177` B raw / `15,803` B gzip; `--opt z`: `31,583` B raw / `14,114` B gzip; `0` imports, `fnv1a=5837910777572736257`).
- `pkg/jonlib_linux`: Wayland/X11 + Vulkan probe + PulseAudio/ALSA backend (`caps: []`, `abi.C`/`abi.Wgsl` layouts, evdev keycode mapping, `__has_include` + ELF `.deplibs`-guarded C23 shim under `linux: Link` with graceful headless fallback) mirroring `Draw`/`Draw3D`/`Input`/`Time`/`Audio`, verified via GitHub Actions CI (`ubuntu-24.04` native + `--asan`, `macos-15`).
- Live macOS AppKit/Metal/CoreAudio verification completed for both `examples/hello_mac` and `examples/star_runner` (20-frame live smoke runs with `audio_live=true`, low-latency ring top-up, and `image.diff`/visual PNG inspection).

## Showcase Stress Suite (`examples/showcase/`) *(Done)*
- Added `color_from_hsv`, `Camera3D.screen_to_world_ray`, `get_screen_to_world_ray`, and `check_collision_ray_box` in pure `pkg/jonlib` (`caps: []`).
- Ported 20 high-stress Raylib samples from `archive/bend2` into a unified runnable + headless gallery covering throughput (`textures_bunnymark`), particles/starfield, recursion (Hilbert curve, fractal tree, kaleidoscope), 2D cameras/platformer/splines/raycast visibility lights, GPU texture churn (`textures_cellular_automata`), `composite`/`transforms`, 3D shapes/collisions/16×16 voxel maze/ray picking, pure-Blood TrueType atlas + typewriter text, 32-voice audio saturation, and zero-alloc 16-band DFT spectrum visualizer.
- Verified: `42/42` workspace tests, `7/7` `showcase` `--asan` tests (5,000 bunnies + 15-frame `MTLTexture` churn), `12/12` `step_bunnymark_hot` loop-proved (`--prove`), live 20-scene macOS smoke (`audio_live=true`), and zero-mutex direct-to-Metal 2D ring staging (`--release`, GPU-synced):
  - `50k` bunnies: `0.14 ms` step, `4.42 ms` per-quad, `3.24 ms` bulk (`308 fps`) vs. Raylib `v6.2` `4.49 ms` (`223 fps`).
  - `100k` bunnies: `0.28 ms` step, `7.91 ms` per-quad, `5.47 ms` bulk (`182 fps`) vs. Raylib `v6.2` `7.64 ms` (`131 fps`).
  - `250k` bunnies (1M verts): `0.74 ms` step, `16.17 ms` per-quad, `10.83 ms` bulk (`92 fps`) vs. Raylib `v6.2` `16.86 ms` (`59 fps`).

## M6 — Render Targets, Custom Shaders, 3D Camera & Input Polish *(Done)*
- Parity audit & focused positioning recorded in `docs/RAYLIB-PARITY-SPIKE.md`.
- Zero-cap Blood deps `shader` and `noise` locked in `pkg/jonlib` (`caps: []`).
- Offscreen `RenderTextureId` targets (nested/multi-pass 2D+3D), `BlendMode` (`Alpha`, `Additive`, `Multiply`, `Premultiplied`), and pixel-space `ScissorMode` in `Headless.Software` and Metal.
- In-place GPU texture updates (`update_texture`, `update_texture_rec`) and sampler state (`TextureFilter`, `TextureWrap`), preserving the zero-mutex direct-to-Metal 2D ring hot path.
- Custom WGSL shader bridge (`pkg/shader` -> `Headless.Software` CPU interpreter + `pkg/jonlib_mac` MSL 3.x `MTLRenderPipelineState` with `MTLMathModeSafe`).
- `camera.blood` (`CameraMode`: `Free`, `Orbital`, `FirstPerson`, `ThirdPerson`, `update_camera_pro`, `update_camera`, yaw/pitch/roll with gimbal clamp).
- High-ROI 2D shapes, 9-slice `NPatch`, 4 missing 2D collisions, `pkg/noise` procedural image generators, Unicode char input ring, key repeat, cursor hide/lock, fullscreen, title/size, and live screenshot readback.

## M7 — 3D Models (OBJ / glTF 2.0), Multi-Light PBR, Streaming Audio (QOA / FLAC / DSP) & Gamepads *(Done)*
- Zero-cap Blood deps `materials` and `flac` locked in `pkg/jonlib` (`caps: []`).
- Bounded 4-light `LightRig` (`Directional`, `Point`, `Spot`) + `Material3D` mapped from `pkg/materials.MatSpec`, matching between `Headless.Software` and Metal 3D shader (`400`-byte ABI-verified uniform block).
- Procedural 3D meshes (cylinder, cone, torus, heightmap), 3D lines/wires/ray helpers, and ray collisions (sphere, Möller–Trumbore triangle, mesh).
- Pure-Blood Wavefront `.obj` and binary glTF 2.0 `.glb` loader (`std.json` + `pkg/image` + `math`) with pure `std.Tape` fuzz coverage.
- Pure-Blood `QOA` encoder + zero-alloc streaming frame decoder, `FLAC` decoding via `pkg/flac`, `MusicStream`, live per-voice controls, and zero-alloc master DSP (`Gain`, `LowPass`, `HighPass`, `Delay`).
- Cross-platform gamepad input (`GameController` on macOS, `evdev` joystick on Linux) and showcase `studio_m7` scene verification.

## M8 — Cross-Platform Hardware GPU *(Done)*
- **Linux Vulkan (`pkg/jonlib_linux`):** Live Vulkan 1.0 + `shaderc` GLSL 450 2D/3D offscreen rasterizer (discrete/integrated/virtual/CPU Lavapipe device selection), 4-light `LightRig` + `Material3D` 400B UBO, nested `RenderTextureId` targets, `BlendMode`, dynamic scissor/viewport, texture slotmap with `update_rec` + 4 sampler combos, offscreen readback, and LIFO teardown (`@target(os: "linux")` `image.diff` parity tests against `Headless.Software`).
- **WebGPU & WebGL2 (`pkg/jonlib_web`):** Shared 400B `WebUniforms3D` + `WebDrawCmd` (16B) + `WebGpuFrameDesc` (48B) GPU command stream (`jonlib_web_build_gpu_scene`) keeping `caps: []` and `0` Wasm imports (`--opt z`: `69,276` B raw); browser host (`web/bridge.mjs`, `web/index.html`) supports WebGPU (WGSL 4-light PBR + `depth24plus`), WebGL2 (GLSL ES 3.00 4-light PBR + `DEPTH_TEST`), and Canvas2D fallback with keyboard/mouse/gamepad and WebAudio.
- **Windows (`pkg/jonlib_win`):** Native Win32 + D3D11 (auto `HARDWARE` -> `WARP` fallback) + HLSL 5.0 2D/3D multi-light PBR renderer + WASAPI audio bridge + XInput gamepad polling (`abi.C` + `abi.Hlsl` 20/36/16/16/400/16/108B layout checks and `@target(os: "windows")` `image.diff` parity + WASAPI/XInput smoke tests).
- **CI Matrix (`.github/workflows/ci.yml`):** Automated verification across `ubuntu-24.04` (Lavapipe Vulkan + ASan + Wasm32 `--opt z`), `macos-15` (Metal + ASan), and `windows-2022` (D3D11 WARP + WASAPI + XInput).

## M9 — Cross-Platform WGSL Shaders, Linux Swapchain, Live WebGPU & Nebula Drift *(Done)*
- **Pure-Blood WGSL -> GLSL 450 & HLSL 5.0 transpiler (`pkg/jonlib/shader_transpile.blood`, `caps: []`):** Extracts `Params` offsets/size from `sh.msl()`, emits `#version 450` (`std140`, `_s_*` helpers, `_as_*` bitcasts) and HLSL SM 5.0 (`cbuffer` explicit `_padK`, `((T)(x))` scalar/vector casts, `firstbithigh`), exposed via `glsl450_source`/`hlsl50_source`.
- **Linux custom WGSL shaders, swapchain & LSAN suppression (`pkg/jonlib_linux`, `ci/lsan_lavapipe.supp`):** Vulkan `Frame` (32B) + `Params` (4096B) UBO shader pipelines (`jonlib_linux_shader_{create,destroy,draw}`), Wayland/X11 `VkSurfaceKHR`/`VkSwapchainKHR` blit presentation with resize guard (`vk_color_w`/`vk_color_h`), `xvfb-run` swapchain CI test, and targeted Mesa Lavapipe LSAN suppression replacing `detect_leaks=0`.
- **Windows custom WGSL shaders (`pkg/jonlib_win`):** `D3DCompile` HLSL 5.0 shader slotmap (`jonlib_win_shader_{create,destroy,draw}`) with `CBFrame` (32B) + `CBParams` (4096B) and `@target(os: "windows")` parity tests.
- **Live Chrome 159 browser verification (`pkg/jonlib_web/web/verify_browser.mjs`):** Zero-dep Node v26 CDP verifier running WebGPU (`colorBuckets=607`), WebGL2 (`colorBuckets=597`), and Canvas2D (`colorBuckets=5`) against `--opt z` Wasm32 (`69,276` B, `0` imports) with zero console errors/warnings; fixed WebGPU `@group(0) @binding(0)` split and reserved keyword `smooth` -> `smoothness`.
- **Flagship 3D game (`examples/nebula_drift/`):** Swept-wing `.obj` starfighter, rolling simplex-noise canyon heightmap with Perlin texture, 4-light `LightRig` + `pkg/materials` brass rings, custom WGSL aurora/starfield shader, offscreen `RenderTexture2D` tactical PIP radar, `QOA` streaming loop + live `LowPass`/`Delay` DSP toggle, gamepad support, `100%` loop-proved `step_hot_bench` (`--prove`), `std.Tape` invariants, `9/307,200` px Metal-vs-Software parity (`640x480`), and clean live AppKit+Metal+CoreAudio smoke run (`audio_live=true`).
- **Second Gap Audit:** Grounded 5-target capability matrix, M5->M9 delta, and M10+ roadmap documented in [GAP-AUDIT-M9.md](GAP-AUDIT-M9.md).

## M10 — Interactive Wasm32 Runtime, Playable Web Game & WGSL Post-FX *(Done)*
- **Texture-sampling WGSL post-FX (`pkg/jonlib/postfx.blood`, `shader_bridge.blood`, `shader_transpile.blood`, `caps: []`):** 7 built-in `PostFxKind` presets (`Passthrough`, `Bloom`, `CrtScanline`, `ChromaticAberration`, `VignetteGrade`, `WaterRipple`, `EdgeDetect`) with exact CPU evaluators and `sample_tex(uv)` rewriting across MSL 3.x (`texture(0)`/`sampler(0)` threaded transitively through helper call graphs), GLSL 450 (`binding=2 sampler2D`), and HLSL 5.0 (`t0`/`s0`). Wired `draw_shader_texture` & `draw_postfx` across `Headless.Software`, Metal, Vulkan, D3D11, and `jonlib_web.GpuCanvas` (`image.diff` + `--asan` verified).
- **Reusable zero-import Wasm32 `GpuCanvas` (`pkg/jonlib_web/runtime_web.blood`, `caps: []`, `0` imports):** Multi-material 400B `WebUniforms3D` array, `WebDraw3DItem`/`WebDraw2DItem` (pre-3D backdrop vs. post-3D overlay ordering), dynamic RGBA8 `WebTexUpload`, `RenderTexture2D` color readback, and `WebInputPacket`, running `nebula_core.render_nebula_frame` unmodified inside Wasm32.
- **Playable browser game (`examples/nebula_core/` + `examples/nebula_drift_web/`):** Shared pure game core (`100%` `--prove` loop-proved) driving both native desktop/Metal/Vulkan/D3D11 and `0`-import freestanding Wasm32 (`--opt z`: `704,274` B, `0` imports, `216B` flat caller-owned state, `2382v3/4d3/4u3/676v2/3d2/3tex`, live stereo DSP audio).
- **Live Chrome 159 verification (`bridge.mjs`, `index.html`, `verify_browser.mjs`):** `mountNebulaWeb` renders WebGPU (256B-aligned `512B` dynamic uniform stride) and WebGL2 identically with real CDP keyboard input (`KeyD`, `KeyC` camera cycle, `KeyF` DSP toggle) and zero console errors/warnings.

## M11 — Modern 3D & Skeletal Animation *(Done)*
- **glTF 2.0 skeletal animation & skinning (`pkg/jonlib/anim.blood`, `model.blood`, `caps: []`):** Joint hierarchy, inverse bind matrices (`MAT4`), keyframed TRS channels, linear/step/slerp sampling, and zero-alloc CPU linear-blend skinning (`100%` `--prove` loop-proved `skin_mesh_hot_bench`, `@budget(max_heap_allocs: 0)` verified, pure `std.Tape` fuzzing).
- **Shadow maps, skybox IBL, GPU instancing, mipmaps & MSAA (`pkg/jonlib`, `jonlib_mac`, `jonlib_linux`, `jonlib_win`, `jonlib_web`):**
  - 3×3 PCF directional shadow maps (`ShadowConfig`, `EnvShadowUniforms` 144B, `begin_shadow_pass_3d`/`end_shadow_pass_3d`/`clear_shadow_map_3d`), with vertex-clamp parity when shadows are off.
  - Trig-free procedural `Skybox3D` + `Cubemap` + hemisphere/reflection IBL (`set_ibl_3d`, `draw_skybox_3d`).
  - Hardware GPU instancing (`Instance3D` 80B, `draw_mesh_instanced_3d`) via Metal buffer, Vulkan SSBO, D3D11 `StructuredBuffer`, and WebGPU/WebGL2 expansion.
  - Trilinear mipmaps (`TextureFilter.Trilinear`, `gen_texture_mipmaps`) and `4×` MSAA offscreen render targets (`load_render_texture_msaa`, `2×2` supersampled resolve in `Headless.Software`).
  - Cross-backend `image.diff` parity tests and ASan verification (`pkg/jonlib_mac` `16/16`, visual PNG parity verified).

## M12 — Desktop Polish, Typography/Audio Tail, Gestures & Mobile Foundations *(Done)*
- **Wayland `xdg-shell` + `xkbcommon` + `wl_touch` (`pkg/jonlib_linux`):** Self-contained `jonlib_xdg_shell.h` client protocol (no `wayland-scanner`), `xdg_wm_base`/`xdg_surface`/`xdg_toplevel` lifecycle, `mmap` `xkbcommon` UTF-32 `EV_CHAR`, `wl_touch` multi-touch, and headless `weston` CI smoke test in `.github/workflows/ci.yml`.
- **UTF-8, multi-page/SDF TrueType & `FontStack` (`pkg/jonlib/ttf.blood`, `caps: []`):** Strict `decode_utf8_next` (rejects overlongs, surrogates, `> U+10FFFF`), `build_font_atlas_paged`, Euclidean `build_font_atlas_sdf` + pure-Blood `render_sdf_glyph_image`/`draw_text_sdf` (flushed safely before temp texture unload) + GPU `SDF_GLYPH_WGSL` (GLSL/HLSL `_src_tex` verified), and `FontStack` fallback chain.
- **Pure-Blood Ogg Vorbis I decoder (`pkg/jonlib/ogg_vorbis.blood`, `caps: []`):** Ogg framing, exact Vorbis I `avail[33]`/`has_avail[33]` Huffman trees, Floor 1, Residue 0/1/2, channel coupling, `2n`-point radix-2 FFT IMDCT, overlap-add, `SoundClip.from_ogg_bytes`, `load_sound_ogg`, `load_music_ogg`; decodes real `ffmpeg` 4,520B 44.1 kHz stereo 440 Hz fixture (Goertzel `p440 > 10×p220`, `> 10×p880`) + `std.Tape` fuzz test.
- **Multi-touch & gestures (`pkg/jonlib/gestures.blood`, `core.blood`):** `MAX_TOUCH_POINTS` (10) across `InputState`/`service Input` and all 7 backends + pure-Blood `GestureDetector` (`Tap`, `DoubleTap`, `Hold`, `Drag`, `Swipe`, `Pinch`, `PinchZoom`) + `std.Tape` invariants.
- **Mobile foundations (`pkg/jonlib_ios`, `pkg/jonlib_android`):**
  - `pkg/jonlib_ios`: UIKit/`CAMetalLayer`/ARC-safe `touchSlots`/`GCController`/`AudioQueue` shim (`xcrun --sdk iphoneos clang -Wall -Wextra -Werror` clean, `ios-arm64` staticlib `439K` + `1.6K` header verified in CI, `--asan` `2/2`).
  - `pkg/jonlib_android`: `ANativeActivity`/`VK_KHR_android_surface`/`AAudio`/`AMotionEvent`/`AKeyEvent` shim (C23 `-Wall -Wextra -Werror` clean, `abi.C`/`abi.Wgsl` layouts + `AKEYCODE_*` mapping + Linux stub CI test).
- **Third Gap Audit:** Measured `44,651`-LOC / `89`-file / `96`-test workspace footprint, M9→M12 delta, 7-target capability matrix, and honest remaining boundaries in [GAP-AUDIT-M12.md](GAP-AUDIT-M12.md).

## M13 — CPU `sample_tex` WGSL, Full Mobile Encoders, MP3, 3D Spatial Audio & Text Layout *(Done)*
- **CPU `sample_tex(uv)` WGSL evaluator (`pkg/jonlib/shader_cpu.blood`, `shader_bridge.blood`, `software.blood`, `ttf.blood`, `caps: []`):** Bounded recursive-descent WGSL interpreter reusing `pkg/shader` lexer/value types with framebuffer-normalized `uv = pos.xy / frame.resolution` matching `WGSL_ENTRY`; fixes `SDF_GLYPH_WGSL` via `dst_rect: vec4f` and executes `Bloom`/`EdgeDetect`/custom `sample_tex` shaders on CPU (`image.diff` within 2 LSB vs. Metal `--asan`).
- **Full Mobile GPU Encoders (`pkg/jonlib_ios`, `pkg/jonlib_android`):**
  - `pkg/jonlib_ios`: Full Metal 2D/3D/4-light PBR/3×3 PCF shadows/skybox IBL/GPU instancing/mipmaps/4× MSAA/RT stack/blend/scissor/custom WGSL→MSL 3.x + `sample_tex` post-FX + offscreen readback + `AudioQueue` + `GCController` (`iphoneos`/`iphonesimulator`/`macosx` `-std=c23 -fobjc-arc -Wall -Wextra -Werror` clean, `--asan` `2/2`, `libjonlib_ios.a` `439K`, `libjonlib_ios_sim.a` `437K`, real ARM64 iOS Simulator link smoke `413K`).
  - `pkg/jonlib_android`: Full Vulkan 1.0/1.1 + `shaderc` GLSL 450 2D/3D/4-light PBR/shadows/IBL/instancing/MSAA/post-FX encoder with Android NDK `ANativeWindow`/`VK_KHR_android_surface`/`AInputEvent`/`AAudio` guards (`-std=c23 -Wall -Wextra -Werror -fsyntax-only` clean, stub test `1/1`, CI wired for Lavapipe `--asan` + optional NDK check).
- **Pure-Blood MP3 decoder (`pkg/jonlib/mp3_tables.blood`, `pkg/jonlib/mp3.blood`, `caps: []`):** MPEG-1/2/2.5 Layer III decoder with bit reservoir, ID3v1/v2 skipping, `AudioError.InvalidMp3`, `SoundClip.from_mp3_bytes`, `load_sound_mp3`, and `load_music_mp3` across all backends (decodes real `ffmpeg` `libmp3lame` 1,671B 44.1 kHz stereo 440 Hz fixture; Goertzel `p440 > 10×p220`, `> 10×p880`; `std.Tape` fuzz tested).
- **Pure-Blood 3D spatial audio (`pkg/jonlib/spatial_audio.blood`, `caps: []`):** `AttenuationModel` (`None`/`Linear`/`Inverse`/`Exponential`), `AudioListener3D`, `AudioSource3D`, equal-power stereo pan, Doppler pitch scaling, zero-alloc per-voice occlusion one-pole LPF, `set_listener_3d`/`play_sound_3d`/`update_voice_3d` across all desktop backends (`spatial_mix_hot_bench --prove` `1/1` `100.0%`, `@budget(max_heap_allocs: 0)` mix verified, `std.Tape` invariants).
- **Pure-Blood OpenType shaping & text layout (`pkg/jonlib/text_layout.blood`, `caps: []`):** `GSUB` Type 4 Format 1 ligature parser + greedy longest-match `apply_ligature_rules`, `GPOS` Type 2 Format 1 PairPos X-advance kerning parser, combining-mark clustering, lightweight visual bidi reordering + RTL bracket mirroring, word wrap, `Left`/`Center`/`Right`/`Justify` alignment, `measure_text_wrapped`, and `draw_text_boxed` (overflow-safe BE reads + `std.Tape` fuzz/invariants).
- **Verification:** `blood check` ok, `blood lint pkg/ examples/` 0 findings, `blood test` `88/88` passed (`17` cross-OS skipped), `--seeds 0:32 -k property:` `21/21` passed, `--asan` (`jonlib_mac` `17/17`, `jonlib_ios` `2/2`, `showcase` `7/7`, `nebula_drift` `1/1`), `--prove` (`skin_mesh_hot_bench` `5/5`, `spatial_mix_hot_bench` `1/1`), Wasm32 `--opt z` (`jonlib_web` `69,936` B / `0` imports, `nebula_drift_web` `734,785` B / `0` imports), Chrome 159 CDP `5/5` modes green (`webgpu=235`, `webgl2=258`, `canvas2d=197`, `nebula-webgpu=373`, `nebula-webgl2=394` center color buckets).

## M14 — Adversarial Hardening, Mobile Audio & Cross-Backend Safety *(Done)*
- Remediated P0/P1/P2 findings from [ADVERSARIAL-REVIEW-M13.md](ADVERSARIAL-REVIEW-M13.md) across pure Blood, Metal, iOS, Vulkan, Android, D3D11, Web, and CI while preserving the `cf67498` zero-mutex direct-to-Metal 2D ring fast path.
- **M14.1:** Decoupled `shader_cpu.blood` from `shader_bridge.blood` (cut `nebula_drift_web-optz.wasm` by `-27,221 B` to `707,564 B`), hardened QOA/Ogg/TTF/MP3/GLB/anim/text_layout/shader_transpile/shader_cpu/spatial_audio parsers and numerics, fixed Android NDK `push_event`/decls, iOS `-dealloc`/`framebufferOnly`/`layoutSubviews`/`_touchSlots`, Win32 teardown/`SRWLOCK`/`clip`, macOS/iOS Retina UV & `clear_2d` RT rewind, audio ring mutexes, `Trilinear` mask, alpha discard, and tightened `ci/lsan_lavapipe.supp`.
- **M14.2:** Fixed C23 `jonlib_xdg_types` qualifier, added 4× MSAA shader PSOs across Metal/iOS/Vulkan/Android, added `jonlib_ios.AudioOutput` + `jonlib_android.AudioOutput` (`AAudio` callback + ring buffer `pull_test`) + `jonlib_linux_audio_pull_test`, added `rt_owned` texture lifetime & active `rtStack` guards across all 5 native backends, `instBuf` persistent Metal ring, D3D11 persistent `D3D11_USAGE_DYNAMIC` staging buffers, Vulkan `vkMapMemory`/`vkBindImageMemory`/cached `shaderc_compiler_t`/partial-init/swapchain semaphore safety, `load_shader_wgsl` failure when GPU inactive, Web sampler flags/sub-rect PostFX/gen-checked slots/alpha discard/blendFuncSeparate, and tightened collision & parser property tests.

## M15 — Full WebGPU & WebGL2 Modern 3D & Post-FX Parity *(Done)*
- Extended `jonlib_web.GpuCanvas` (`pkg/jonlib_web/runtime_web.blood`, `caps: []`, `0` Wasm imports) with ABI-verified M15 GPU protocol structs (`WebEnvShadowUniforms` 144B, `WebSkyboxUniforms` 80B, `WebInstance3D` 80B, `WebDraw3DExItem` 32B, `WebDraw2DExItem` 32B with blend/scissor/`target_rt` flags, `WebPostFxCmd` 64B, `WebRtDesc` 32B, `WebM15ExtHeader` 64B), opt-in `FrameControl.enable_gpu_passes()` / `export_m15_ext(...)` preserving `nebula_drift_web` untouched, and staged instance-batch deduplication.
- Added `mountM15Web` (`?mode=m15`) in `pkg/jonlib_web/web/bridge.mjs` & `index.html` with full parity across **WebGPU** (WGSL, `depth32float` shadow pass + `textureLoad` 3×3 PCF, hemisphere/reflection IBL, fullscreen `less-equal` procedural skybox, `stepMode: "instance"` 80B hardware instancing, offscreen `rgba8unorm` GPU `RenderTexture2D` passes, 4 blend pipelines, clamped `setScissorRect`, and all 7 `PostFxKind` presets) and **WebGL2** (GLSL ES 3.00, `DEPTH_COMPONENT32F` shadow FBO, `vertexAttribDivisor` instancing with base-instance offset, Y-flipped offscreen FBOs, `gl.blendFuncSeparate`, Y-aware `gl.scissor`, and all 7 `PostFxKind` presets).
- Exported `jonlib_web_build_m15_scene` and extended `verify.mjs` + Chrome 159 CDP `verify_browser.mjs` (`7/7` cases passing with zero console/WebGPU/WebGL warnings; `m15-webgpu` and `m15-webgl2` both `centerColorBuckets=521`; visually inspected PNG parity; `jonlib_web-optz.wasm` `204,024` B / `0` imports, `nebula_drift_web-optz.wasm` `712,294` B / `0` imports).

## M16 — PBR Material Maps, glTF Morph Targets & Frustum Culling *(Done)*
- Extended `Material3D` with `PbrMaterialMaps` (56B, `@derive(Copy, Eq)`: `normal_map`, `metallic_roughness_map`, `emissive_map`, `normal_scale`, `occlusion_strength`) packed into unused `.w` lanes (`Uniforms3D.camera_pos[3]`, `mat_emissive[3]`, `EnvShadowUniforms.sky_ground[3]`) so `Material3D` (24B), `Vertex3D` (36B), `Uniforms3D` (400B), `EnvShadowUniforms` (144B), and `WebDraw3DExItem` (32B) stay unchanged and untextured vertex-lit draws keep their exact fast path.
- Implemented cotangent TBN + glTF MR/AO (`ao = 1 + (mr.r - 1) * occ`, `rough = clamp(mat.roughness * mr.g, 0.04, 1)`, `metal = clamp(mat.metallic * mr.b, 0, 1)`) + emissive map modulation across **all 7 backends**: `Headless.Software` (triangle edges), macOS Metal & iOS Metal (`dfdx`/`dfdy`), Linux Vulkan & Android Vulkan (`dFdx`/`dFdy`, bindings 4..6), Windows D3D11 (`ddx`/`ddy`, PS `t3..t5`), and WebGPU (`dpdx`/`dpdy`, 5-binding `bglTex3`) + WebGL2 (`dFdx`/`dFdy`, units 2..4).
- Parsed glTF 2.0 `normalTexture`/`metallicRoughnessTexture`/`occlusionTexture`/`emissiveTexture`, `primitives[].targets` morph targets (capped at 16/prim), mesh `weights`, and animation `weights` channels with zero-alloc `blend_morph_targets_into` (`@budget(max_heap_allocs: 0)`, `morph_mesh_hot_bench --prove` `6/6` `100.0%`).
- Added `pkg/jonlib/frustum.blood` (`Plane3D`, ZO `[0,1]` Gribb-Hartmann `Frustum3D`, `contains_point`, `intersects_sphere`, `intersects_box`, `cull_boxes`, `draw_model_culled`, `frustum_cull_hot_bench --prove` `4/4` `100.0%`, pure `std.Tape` property test).
- Verified: `blood check` ok, `blood lint pkg/ examples/` 0 findings, `blood test --skip-tag display` `94/94` (`18` cross-OS skipped), `--seeds 0:64 -k property:` `22/22`, `--asan` (`jonlib_mac` `18/18`, `jonlib_ios` `3/3`, `showcase` `7/7`, `nebula_drift` `1/1`), `hello_frame` `fnv1a=15634175750792909342`, Wasm32 `--opt z` (`jonlib_web` `206,315` B / `0` imports, `nebula_drift_web` `712,903` B / `0` imports), Chrome 159 CDP `7/7` (`m15-webgpu` `569` / `m15-webgl2` `571` buckets, visually inspected PBR torus parity), and iOS `iphoneos`/`iphonesimulator` staticlib link smoke (`439K`/`437K`/`430K`).

## M17 — Adversarial Audit (M14.2–M16) & Pure-Blood Engine Systems *(Next)*
- 5-axis adversarial review (`docs/ADVERSARIAL-REVIEW-M16.md`) covering FFI/lifecycle safety, glTF PBR/morph/skinning parsers, 7-backend shader parity, performance/Wasm32 size, and API/CI gaps, followed by P0/P1 remediation.
- Flat-array zero-alloc `Bvh3D` raycast acceleration (`pkg/jonlib/bvh.blood`, `--prove`, `std.Tape` parity vs. brute-force `check_collision_ray_mesh`).
- Fixed-capacity zero-alloc `ParticleEmitter2D`/`3D` (`pkg/jonlib/particles.blood`, `@budget(max_heap_allocs: 0)`, `--prove`).
- Deterministic binary `InputReplay` + `InputRecorder` + `Headless.Replay` (`pkg/jonlib/replay.blood`, verified on multi-frame `nebula_core` determinism + `std.Tape` fuzzing).

## M18 — Platform Runtime & Benchmark Polish *(Planned)*
- WebAudio `AudioWorklet` streaming output in `pkg/jonlib_web/web/bridge.mjs` with fallback verified in Chrome 159 CDP.
- Precompiled Android SPIR-V shader fallback (`pkg/jonlib_android/android/jonlib_android_spirv.h`) for zero-runtime-`shaderc` Android builds.
- `--release` benchmark suite & report (`docs/BENCHMARKS.md`) confirming `cf67498` 250k-bunny non-regression alongside 3D instancing, skinning, morphing, frustum culling, `Bvh3D`, and particle throughput.

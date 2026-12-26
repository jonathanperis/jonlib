# Fletch Architecture

Status: active — ground-up design for `fletch` on **Blood `0.0.22`**.

## 1. Thesis: Pure-Blood Core, Seven Hardware Targets

`fletch` keeps its entire simulation, rendering, physics, animation, terrain, text, and streaming audio core strictly pure (`caps: []`, zero FFI), uses typed effects (`service`/`layer`/`provide`) instead of ambient global state, pairs deterministic software rasterization and replays with thin native/Wasm32 bridges, and proves hot loops free of bounds checks statically. Its immediate-mode draw API was originally inspired by raylib.

Blood `0.0.22` already ships production-quality pure-Blood building blocks:
- **`math`** (`caps: []`, zero-alloc `@repr(C)` `Vec2/3/4`, `Mat4`, `Quat`, `Aabb`, `Ray`, right-handed GL `[-1,1]` & Metal/Vulkan/WGSL `[0,1]` projections).
- **`color`** (`caps: []`, color spaces & conversions).
- **`image`** (`caps: []`, pure-Blood PNG/JPEG/GIF/WebP/BMP/QOI/PPM decode/encode, 8 resamplers, SIMD `image.diff`).
- **`shader`** (`caps: []`, WGSL fragment parser, CPU interpreter, and MSL 3.x emitter).
- **`noise`** (`caps: []`, deterministic Perlin, Simplex, and Cellular noise).
- **`materials`** (`caps: []`, calibrated OpenPBR 1.0 `MatSpec` material catalog).
- **`flac`** (`caps: []`, RFC 9639 lossless FLAC encoder/decoder).
- **`abi`** (`@derive(abi.C, abi.Metal, abi.Wgsl, abi.Hlsl)`, backend-only layout verification).

*(Note: `pkg/fletch` and all 6 platform packages keep `caps: []` and `test_caps: []` with zero `pkg/audio`, `pkg/gpu`, or `pkg/objc` dependencies as of `v0.1.0-alpha.3` / M54; `pkg/fletch_web` also carries zero `ffi:`.)*

`fletch` fills the actual missing layer in Blood's ecosystem:
1. Immediate-mode 2D (+ focused 3D) drawing batcher & API.
2. Pure-Blood **software rasterizer** for deterministic headless `blood test` + `image.diff` golden frames.
3. Thin OS game-loop window, input (keyboard/mouse/gamepad), **Metal** (macOS first), and **CoreAudio** hardware bridges.

## 2. Blood Language Design Choices

| Classic C Engine Pattern | Fletch (Blood `0.0.22`) Pattern | Why |
|---|---|---|
| Global `CORE`, `RLGL`, `AUDIO` singletons | `service` + `layer` + `provide` (plus explicit structs `Framebuffer`, `Batcher`, `Mixer` underneath) | Blood has no mutable globals; static `service` dispatch keeps immediate-mode call ergonomics, auto-tears down resources LIFO, and enables `Headless.Software` tests |
| `Texture2D`, `Shader`, `Font`, `Sound` structs | `@derive(Copy)` generational IDs (`id: u32, gen: u32, width: u32, height: u32, ...`) backed by internal slotmap | Putting handles inside ordinary `Vec`, `Map`, and game state stays ergonomic (no forced `Vec.new_linear` everywhere); generation checks catch dangling reuse |
| `SetTraceLogCallback`, `AttachAudioStreamProcessor` | Blood `service` hooks (`TraceLog`, `AudioProcessor`) | Capturing closures are second-class in Blood `0.0.22` (Ownership Rule 15 unbuilt) |
| Polymorphic backend pointers | Tagged `enum` or static `service`/`layer` dispatch | Blood has no `dyn` trait objects or associated types |
| Unchecked release arithmetic | Checked default + `@overflow(wrap)` only on intentional hashes/wraps; `@budget(max_heap_allocs: 0)` on hot-loop test wrappers | Safety without sacrificing frame-loop performance |

## 3. Package & Capability Boundary

```text
pkg/
  fletch/          # pure Blood, caps: [], zero FFI
    core.blood     # Rgba, Rect/RectF, Camera2D, TextureId/RenderTextureId/ShaderId, Blend/Filter/Wrap, Gamepad, Input/Time/Draw
    batch.blood    # zero-alloc @repr(C) 20-byte Vertex2D & index/DrawCmd batcher
    shapes.blood   # Immediate-mode 2D primitives, gradients, ellipses & collision helpers
    text.blood     # embedded 8x8 ASCII bitmap font
    textures.blood # generational TextureSlotMap, in-place updates, filter/wrap, NPatch, pkg/noise generators
    shader_bridge.blood # pkg/shader WGSL -> CPU interpreter, MSL 3.x & GLSL 450/HLSL 5.0 uniform packing bridge
    shader_cpu.blood # bounded WGSL sample_tex(uv) CPU evaluator matching WGSL_ENTRY UV semantics
    shader_transpile.blood # pure-Blood WGSL/MSL -> GLSL 450 & HLSL SM 5.0 transpiler (caps: [])
    postfx.blood     # 7 built-in PostFxKind WGSL presets + CPU evaluators
    camera.blood     # rcamera-style CameraMode (Free/Orbital/FirstPerson/ThirdPerson) with gimbal clamp
    gestures.blood   # pure-Blood multi-touch GestureDetector (Tap/DoubleTap/Hold/Drag/Swipe/Pinch)
    ttf.blood        # pure-Blood TTF parser + strict UTF-8 + multi-page/SDF atlas + FontStack fallback
    text_layout.blood # OpenType GSUB/GPOS parsers, ligatures, combining marks, bidi reorder, wrap/align/justify
    qoa.blood        # pure-Blood QOA encoder & zero-alloc streaming frame decoder
    ogg_vorbis.blood # pure-Blood Ogg Vorbis I streaming decoder (Floor 1, Residue 0/1/2, FFT IMDCT)
    mp3_tables.blood # ISO/IEC 11172-3 & 13818-3 numeric tables for pure-Blood MP3 decoding
    mp3.blood        # pure-Blood MPEG-1/2/2.5 Layer III decoder with bit reservoir & ID3 skipping
    spatial_audio.blood # pure-Blood 3D attenuation, equal-power pan, Doppler, and occlusion LPF math
    sfx.blood        # deterministic 8-preset arcade SFX synthesizer (ADSR, sweep, vibrato, noise)
    audio.blood      # SoundSlotMap, WAV/QOA/FLAC/Ogg/MP3 decode, MusicStream, 3D spatial voices, zero-alloc master DSP (incl. Reverb/Chorus/SoftClip)
    render3d.blood   # Camera3D, 4-light LightRig, Material3D (pkg/materials), PbrMaterialMaps, shadows, IBL skybox, instancing, Draw3D
    frustum.blood    # ZO [0,1] Gribb-Hartmann Frustum3D, Plane3D, AABB/sphere culling, draw_model_culled helper
    bvh.blood        # flat iterative Bvh3D raycast acceleration, transformed raycasts, AABB queries (zero-alloc)
    particles.blood  # fixed-capacity swap-remove ParticleEmitter2D/3D with deterministic PRNG (zero-alloc)
    replay.blood     # binary FRPL InputReplay, InputRecorder, and Headless.Replay deterministic layer
    ui.blood         # zero-global immediate-mode UI (panel, button, checkbox, slider, stepper, textbox, scroll)
    tween.blood      # 27 easing curves, typed tweens, sub-stepped springs, Bezier & Catmull-Rom splines
    spatial.blood    # flat counting-sort CSR SpatialGrid2D broadphase and queries (zero-alloc)
    sprite_anim.blood # SpriteSheet, SpriteClip, SpriteAnimator, state machine, batch ticker
    scene.blood      # FixedStepLoop and generational TransformGraph3D hierarchy
    tilemap.blood    # camera-culled TileMap2D, swept move_and_slide, and zero-alloc generation-stamped GridAStar
    nav.blood        # FlowField2D multi-goal BFS, steering behaviors, and SpatialGrid2D boids
    terrain.blood    # TerrainField heightfields, f64 DDA raycast, chunk meshing, capsule collision, prop scatter
    character3d.blood # Capsule3D CharacterState3D controller over Bvh3D, TerrainField, or CollisionWorld3D
    ik.blood         # Two-bone analytic IK, pole-stabilized FABRIK 3D, and Aim IK
    trails.blood     # ring-buffered Trail2D and camera-facing RibbonTrail3D
    decal.blood      # chronological DecalPool3D with terrain-conforming and oriented wall decals
    lod.blood        # Garland-Heckbert QEM mesh simplification (simplify_mesh_3d)
    physics2d.blood  # zero-alloc fixed-capacity 2D rigid-body impulse physics (Circle/Box, sensors, layers, raycast, debug_draw)
    physics3d.blood  # zero-alloc 3D rigid-body physics (Sphere/OBB/Capsule/ConvexHull, SAP, joints, heightfield tumbling)
    ragdoll.blood    # articulated Ragdoll3D over PhysicsWorld3D + Skeleton/SkeletonPose
    gjk3d.blood      # ConvexHull3D Quickhull, exact f64 GJK+EPA, GJK-Raycast, and analytical capsule contacts
    collision_common.blood # Source-inspired SurfacePropTable, SURF_*, CONTENTS_*/MASK_*, CGROUP_*, CollisionFilter
    collision3d.blood # unified 7-shape 3D collision world (BVH+SAP, sensors, traces, mover, service Collision3D)
    collision2d.blood # unified 6-shape 2D collision world (Chain2D, TileGrid2D, bump mover, service Collision2D, Physics2D)
    world_synergy.blood # Physics3D.step_with_collision, Graph3D sync, Character3D, decals, particles, cloth, ragdoll, nav3d, tilemap
    nav3d.blood    # pure-Blood 3D convex NavMesh, area masks, zero-alloc A* + SSFA funnel, raycast, surface slide
    cloth.blood    # pure-Blood XPBD 3D cloth & rope (stretch/shear/bend, aero wind, 4 colliders + terrain drape + world step)
    model.blood      # pure-Blood Wavefront .obj & binary glTF 2.0 .glb loader (PBR maps, morph targets, weights)
    anim.blood       # glTF 2.0 skeletal animation, TRS/weights sampling, zero-alloc skinning & morph blending
    software.blood   # pure-Blood RGBA8 Framebuffer + ZO depth buffer + 2x2 MSAA RT resolve + Headless.Software
    fletch_tests.blood
  fletch_mac/      # AppKit/CAMetalLayer + Metal 2D/3D (400B PBR, shadows, IBL, instancing, MSAA, post-FX) + CoreAudio + GameController
    mac/fletch_mac.{h,m}
    mac_ffi.blood  # @derive(abi.C, abi.Metal) structs + MacSys extern service
    renderer.blood # Offscreen & Window layers (Draw + Draw3D + Input + Time + fletch.WindowControl)
    audio_mac.blood # CoreAudio AudioQueue layer (zero pkg/audio dep; pure-Blood decoder path)
    fletch_mac_tests.blood
  fletch_web/      # pure zero-ffi Wasm32 library (caps: [], test_caps: [], abi.Wgsl) + GpuCanvas/GpuPassCanvas + WebGPU/WebGL2/Canvas2D + WebAudio; demos live in examples/fletch_web_demo/
    web_exports.blood
    runtime_web.blood
    web/{audio_worklet.js,bridge.mjs,index.html,verify.mjs,verify_browser.mjs}
    fletch_web_tests.blood
  fletch_linux/    # Wayland xdg-shell/X11 + live Vulkan 1.0/shaderc 2D/3D (persistent dynamic VB/IB/inst buffers + cached shaderc) + custom WGSL + shadows/IBL/MSAA + Pulse/ALSA + evdev (caps: [], abi.C/abi.Wgsl)
    linux/{fletch_linux.h,fletch_xdg_shell.h,fletch_linux.c}
    linux_ffi.blood
    window_linux.blood
    audio_linux.blood
    fletch_linux_tests.blood
  fletch_win/      # Win32 + D3D11 (WARP fallback) HLSL 5.0 2D/3D + custom WGSL + shadows/IBL/MSAA + WASAPI + XInput (caps: [], abi.C/abi.Hlsl)
    win/fletch_win.{h,c}
    win_ffi.blood
    window_win.blood
    audio_win.blood
    fletch_win_tests.blood
  fletch_ios/      # UIKit + CAMetalLayer + full Metal 2D/3D/PBR/shadows/IBL/MSAA/post-FX + GCController + AudioQueue
    ios/fletch_ios.{h,m}
    ios_ffi.blood
    root.blood
    window_ios.blood
    audio_ios.blood
    fletch_ios_tests.blood
  fletch_android/  # ANativeWindow/AInputEvent/AAudio + full Vulkan 1.0/1.1 + shaderc 2D/3D/PBR/shadows/IBL/MSAA/post-FX
    android/fletch_android.{h,c}
    android_ffi.blood
    root.blood
    window_android.blood
    audio_android.blood
    fletch_android_tests.blood
ci/
  lsan_lavapipe.supp # targeted Mesa Lavapipe init leak suppression for Linux --asan CI
examples/
  hello_frame/     # M0/M1 headless software demo
  hello_mac/       # M2/M3 interactive macOS Metal + CoreAudio demo
  star_runner/     # M4 playable 3D+2D+audio mini-game proof
  showcase/        # 21-scene stress suite including studio_m7 (GLB/OBJ/OpenPBR/WGSL/QOA/DSP/Gamepad)
  nebula_core/     # shared pure-Blood Nebula Drift sim/renderer (caps: [], 100% --prove loop-proved)
  nebula_drift/    # M9 flagship native 3D game
  nebula_drift_web/ # M10 playable zero-import Wasm32 web build of Nebula Drift
  terra_core/      # shared pure-Blood Terra Bot 3D sandbox core (caps: [], terrain/IK/physics/decals)
  terra_bot/       # native macOS Metal Terra Bot
  terra_bot_linux/ # native Linux Vulkan Terra Bot
  terra_bot_win/   # native Windows D3D11 Terra Bot
  fletch_web_demo/ # standalone Wasm32 demo exports split out of pkg/fletch_web (PKG-04)
  terra_bot_web/   # playable zero-import Wasm32 web build of Terra Bot
site/              # canonical Astro docs, benchmarks, and live Wasm32 demos (jonathanperis.dev/fletch/)
CHANGELOG.md       # SemVer release notes starting at v0.1.0-alpha.1 (latest: v0.1.0-alpha.3)
docs/
  BENCHMARKS.md    # M20B/M44A–M54 release benchmarks (Metal BunnyMark, 307.2k-tri GpuMeshId, 40 engine workloads, Wasm32 opt-z, 53/53 kernel --prove)
  ADVERSARIAL-REVIEW-M19.md # Review #3 (M17B–M19) findings and M20A/M20B remediation log
  ADVERSARIAL-REVIEW-M48.md # Review #16 (M46–M48) findings and M49A/M49B remediation log
  ADVERSARIAL-REVIEW-M50.md # Review #17 (M49–M50 + packaging) findings and M51 remediation log
```

**Rule:** `pkg/fletch` stays strictly `caps: []` with zero C/Obj-C FFI so unit tests, golden-frame tests, and Wasm32 software builds remain instant, deterministic, and portable. All OS/GPU/audio FFI lives in platform packages (`pkg/fletch_mac`, etc.) with minimal audited `ffi` blocks and `--asan` coverage.

## 4. Dual Rendering Architecture

- **Headless Software (`Headless.Software`):** Pure-Blood RGBA8 `Framebuffer` (compatible with `pkg/image` `png_encode` and SIMD `image.diff`). Runs everywhere in `blood test` without a window or GPU driver.
- **Native Hardware (`fletch_mac` / `fletch_linux` / `fletch_win` / `fletch_web` / `fletch_ios` / `fletch_android`):** All hardware GPU backends consume a universal **400-byte `Uniforms3D` PBR block** (`mvp_{x,y,z,w}`, `camera_pos` with `w = pbr_flags`, `ambient`, `mat_albedo`, `mat_pbr`, `mat_emissive` with `w = normal_scale`, 4× `Light3D` structs with `l3_cone[2] = occlusion_strength`), 20-byte `Vertex2D`, 36-byte `Vertex3D`, 16-byte `DrawCmd`, 144-byte `EnvShadowUniforms`, 80-byte `SkyboxUniforms`, and 80-byte `Instance3D`. All 7 backends implement identical `PbrMaterialMaps` shading (cotangent TBN + glTF MR/AO + emissive map) with **dedicated per-map samplers (`G27`, M20B)** when `pbr_flags != 0` while preserving the untextured vertex-lit fast path when `pbr_flags == 0`: Metal/iOS (`texture(2..4)` + `sampler(1..3)`), Vulkan (`set=1 binding=4..6` with dirty-tracked `bound_pbr_*_samp`), D3D11 (PS `t3..t5` + `s2..s4`, keeping VS `t2` for `g_insts`), WebGPU (`bglTex3` bindings `0..7` with string cache key), and WebGL2 (`TEXTURE2..4` + `glSamplers[0..3]`). `fletch_mac` compiles Obj-C ARC + Metal (`@derive(abi.Metal)`), `fletch_linux` runs Vulkan 1.0 + `shaderc` GLSL 450 (Lavapipe fallback in headless CI) with persistent staging/dynamic buffers, reusable `vk_once_cb` + `VkFence`, and Wayland/X11 `VkSurfaceKHR`/`VkSwapchainKHR` blit presentation, `fletch_win` runs D3D11 + HLSL 5.0 (WARP fallback in headless CI) + WASAPI + XInput, and `fletch_web` emits zero-import Wasm32 command streams (including M15 opt-in `export_m15_ext` with shadow passes, skybox/IBL, instancing, GPU offscreen RTs, blend/scissor, and 7 `PostFxKind` presets) rendered by WebGPU, WebGL2, or Canvas2D in the browser (verified in live Chrome 159 via `verify_browser.mjs`). Custom `pkg/shader` WGSL fragment shaders run across CPU (`Headless.Software`), Metal (MSL 3.x), Vulkan (`shader_transpile.blood` -> GLSL 450 + `shaderc`), and D3D11 (`shader_transpile.blood` -> HLSL 5.0 + `D3DCompile`).

## 5. Toolchain & Pre-Alpha Risk Policy

- `workspace.blood` pins `toolchain: "0.0.22"` — upgrade only intentionally at milestone boundaries via `blood toolchain use` + `blood pkg update`.
- Wasm32 release builds (`--opt 3`/`--opt z`) use ThinLTO with matching LLVM/LLD major versions (`clang 23` + `lld 23`, producing `198,672` B raw for `fletch_web_demo`, `177,578` B raw for playable `nebula_drift_web`, and `398,320` B raw for playable `terra_bot_web` at `--opt z` with zero imports; see [BENCHMARKS.md](BENCHMARKS.md)).
- Documented ownership checker gaps remain in `0.x`: keep FFI wrappers thin and run `--asan` on native shims (`macos-15` runs 8 ASan suites — `fletch_mac`, `showcase`, `nebula_drift`, `nebula_core`, `terra_bot`, `terra_core`, `terra_bot_web`, and `fletch_ios`; `ubuntu-24.04` runs Lavapipe/Weston/X11 ASan for `fletch_linux`, `fletch_android`, `nebula_drift`, `nebula_core`, `terra_bot`, `terra_core`, and `terra_bot_web`, plus Android NDK C23 compile; `windows-2022` runs D3D11 WARP/WASAPI/XInput tests without ASan; all three OS jobs enforce `53/53` strict `--prove` kernels in `.github/workflows/ci.yml`).

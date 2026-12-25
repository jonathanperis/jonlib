# Jonlib

**Raylib's ergonomics, native to Blood.**

`jonlib` is a clean-slate reboot of Jonlib in **Blood `0.0.22`** (pinned in [workspace.blood](workspace.blood)). Instead of chasing a literal 500-symbol C Raylib 6.2 clone or fighting Bend 2's pure-functional constraints, `jonlib` builds the high-leverage game/graphics core *on top of* Blood's existing zero-alloc packages (`math`, `color`, `image`, `shader`, `noise`, `materials`, `flac`, `audio`, and `abi`).

> The previous Bend 2 implementation is preserved intact at git tag **`archive/bend2`**.

## Quick Start

```sh
export PATH="$HOME/.blood/bin:$PATH"
blood check
blood test --skip-tag display
blood lint pkg/ examples/
blood run hello_frame.main
```

## Layout

- [workspace.blood](workspace.blood) — workspace root pinning Blood `0.0.22`
- [AGENTS.md](AGENTS.md) — rules, workflow, and Blood `0.0.22` idioms for contributors & agents
- [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md) — ground-up architecture specification
- [docs/ROADMAP.md](docs/ROADMAP.md) — milestones M0 → M31
- [docs/BENCHMARKS.md](docs/BENCHMARKS.md) — M20B/M27/M30B Apple M1 `--release` benchmarks (BunnyMark, engine subsystems, Wasm32 `--opt z`, 26/26 `100.0%` strict kernel `--prove`)
- [docs/ADVERSARIAL-REVIEW-M19.md](docs/ADVERSARIAL-REVIEW-M19.md) — third adversarial review (M17B–M19) & M20A/M20B remediation log
- [docs/ADVERSARIAL-REVIEW-M23.md](docs/ADVERSARIAL-REVIEW-M23.md) — fourth adversarial review (M20B–M23, `54/54` resolved across M24A–M24C)
- [docs/ADVERSARIAL-REVIEW-M25.md](docs/ADVERSARIAL-REVIEW-M25.md) — fifth adversarial review (M24–M25, `50/50` resolved across M26A–M26B)
- [docs/ADVERSARIAL-REVIEW-M27.md](docs/ADVERSARIAL-REVIEW-M27.md) — sixth adversarial review (M26B–M27, `48/48` resolved across M28A–M28B)
- [docs/ADVERSARIAL-REVIEW-M29.md](docs/ADVERSARIAL-REVIEW-M29.md) — seventh adversarial review (M28B–M29, `36/36` resolved across M30A–M30B)
- [docs/RAYLIB-PARITY-SPIKE.md](docs/RAYLIB-PARITY-SPIKE.md) — baseline Raylib `v6.2` parity audit & positioning strategy
- [docs/GAP-AUDIT-M9.md](docs/GAP-AUDIT-M9.md) / [docs/GAP-AUDIT-M12.md](docs/GAP-AUDIT-M12.md) — ecosystem gap audits
- [pkg/jonlib/](pkg/jonlib/) — strictly pure-Blood (`caps: []`, zero FFI) 2D/3D core: batchers, render targets, lazy multi-backend WGSL shader bridge (`pkg/shader`) + CPU `sample_tex(uv)` + `PostFxPass` + GLSL 450/HLSL 5.0 transpiler, `rcamera`, multi-touch `GestureDetector`, shapes, textures (`pkg/noise`, mipmaps), strict UTF-8 + multi-page/SDF TrueType fonts + `FontStack` + OpenType `GSUB`/`GPOS`/bidi/wrapped layout, `.obj`/`.glb` 3D models + glTF 2.0 skeletal animation/morph targets/skinning, 4-light `LightRig` + `pkg/materials` PBR + `PbrMaterialMaps` + 3×3 PCF shadows + skybox/IBL + GPU instancing + `Frustum3D`, flat iterative `Bvh3D`, zero-alloc `ParticleEmitter2D`/`3D`, binary `InputReplay`/`Headless.Replay`, immediate-mode `ui.blood`, easing/implicit-Euler springs/splines (`tween.blood`), camera-culled `TileMap2D` + indexed zero-duplicate `GridAStar`, `FlowField2D` + `SpatialGrid2D`-accelerated steering/flocking (`nav.blood`), `FixedStepLoop` + generational `TransformGraph3D` (`scene.blood`), zero-alloc `PhysicsWorld2D` (`physics2d.blood`: Distance/Spring joints + Minkowski `circle_cast`) + CSR `SpatialGrid2D` broadphase (`spatial.blood`), 2D `SpriteSheet`/`SpriteStateMachine` (`sprite_anim.blood`), 3D `Capsule3D`/`CharacterState3D` controller (`character3d.blood`), chunked DDA-raycast `TerrainField` (`terrain.blood`), 3D/2D `TwoBone`/`FABRIK`/`Aim` IK (`ik.blood`), zero-alloc `Trail2D`/`RibbonTrail3D` (`trails.blood`), `QOA`/`FLAC`/`Ogg Vorbis I`/`MP3`/`WAV` streaming audio + 3D spatial audio + procedural `sfx.blood` + zero-alloc DSP (`Reverb`/`Chorus`/`SoftClip`), and depth-buffered/4× MSAA software framebuffer
- [pkg/jonlib_mac/](pkg/jonlib_mac/) — macOS AppKit window, input, `GameController`, Metal 2D/3D renderer (400B PBR, dedicated per-map samplers, shadows, IBL, instancing, mipmaps + regen, 4× MSAA, post-FX, WGSL→MSL 3.x pipelines, 3-slot rings), and CoreAudio `AudioQueue` bridge
- [pkg/jonlib_web/](pkg/jonlib_web/) — freestanding zero-import Wasm32 `cdylib` (`abi.Wgsl`) + `GpuCanvas`/`GpuPassCanvas` (lazy `ShaderSlotMap`, in-place texture reuse, unified M15 WebGPU/WebGL2/Canvas2D + dedicated PBR samplers) + `AudioWorklet` streaming bridge (`verify_browser.mjs` Chrome 159 CDP verifier)
- [pkg/jonlib_linux/](pkg/jonlib_linux/) — Linux Wayland (`xdg-shell` + `xkbcommon` + `wl_touch`)/X11 + live Vulkan 1.0/`shaderc` 2D/3D (persistent dynamic/staging buffers, reusable `vk_once_cb` + `VkFence`, dedicated PBR samplers, mip regen, custom WGSL/post-FX, shadows/IBL/instancing/MSAA, `VkSwapchainKHR` blit) + Pulse/ALSA + `evdev` joystick backend
- [pkg/jonlib_win/](pkg/jonlib_win/) — Windows Win32 + D3D11 (WARP fallback) HLSL 5.0 2D/3D (dedicated PBR samplers `s2..s4`, mip regen, custom WGSL/post-FX via `D3DCompile`, shadows/IBL/instancing/MSAA) + WASAPI + XInput backend
- [pkg/jonlib_ios/](pkg/jonlib_ios/) — iOS UIKit + `CAMetalLayer` + full Metal 2D/3D/4-light PBR/dedicated samplers/shadows/IBL/instancing/mip regen/MSAA/post-FX + ARC touch slots + `GCController` + `AudioQueue` (`ios-arm64` & `ios-sim-arm64` staticlibs verified)
- [pkg/jonlib_android/](pkg/jonlib_android/) — Android `ANativeWindow`/`AInputEvent`/`AAudio` + full Vulkan 1.0/1.1 + `shaderc` GLSL 450 2D/3D/4-light PBR/dedicated samplers/shadows/IBL/instancing/mip regen/MSAA/post-FX encoder
- [examples/hello_frame/](examples/hello_frame/) — minimal runnable software-rendered frame demo
- [examples/hello_mac/](examples/hello_mac/) — interactive macOS Metal + CoreAudio window demo
- [examples/star_runner/](examples/star_runner/) — playable 3D+2D+audio mini-game proof
- [examples/showcase/](examples/showcase/) — 21-scene stress suite + BunnyMark & `JONLIB_BENCH_ENGINE=1` harnesses
- [examples/nebula_core/](examples/nebula_core/) — shared pure-Blood Nebula Drift simulation & renderer (`caps: []`, deterministic replay verified)
- [examples/nebula_drift/](examples/nebula_drift/) — flagship native 3D game
- [examples/nebula_drift_web/](examples/nebula_drift_web/) — playable zero-import Wasm32 web build of Nebula Drift
- [examples/terra_core/](examples/terra_core/) — pure-Blood 3D sandbox demo (`caps: []`, deterministic replay verified) composing `TerrainField`, `TransformGraph3D`, 4-leg two-bone IK, `FABRIK`/`Aim` IK, `FlowField2D`/boids, trails, dust particles, `512×512` PCF shadows, and spatial SFX
- [examples/terra_bot/](examples/terra_bot/) — cross-platform desktop harness & parity tests for Terra Bot

## Verified Snapshot (M31)

- **Tests & Sanitizer:** `159/159` workspace tests (`26` cross-OS skipped), `41/41` VM `std.Tape` properties at `--seeds 0:64`, `--asan` clean on `jonlib_mac` (`24/24`), `jonlib_ios` (`5/5`), `showcase` (`7/7`), `nebula_drift` (`1/1`), `terra_bot` (`1/1`), and `terra_core` (`2/2`); `54/54` Review #4, `50/50` Review #5, `48/48` Review #6, and `36/36` Review #7 findings resolved across M24A–M30B; `terra_bot` `640×480` Metal-vs-Software **`mismatched=20` / `307,200 px`**; `hello_frame` deterministic (`fnv1a=15634175750792909342`).
- **Metal 2D Throughput (Apple M1 `--release`, 3-slot warmed, M20B):** `250,000` bunnies (`1,000,000` verts/frame) in **`9.933 ms` (`100 fps` bulk)** and **`10.702 ms` (`per_quad`)** — `1.70×` faster than official Raylib `v6.2` (`16.86 ms` / `59 fps`).
- **Engine Subsystems (`--release`, M27–M30B) & Kernel Proofs (M30B):** `TerrainField.raycast` **`179 ns`/ray** (`0.358 ms`/2,000 warmed DDA rays), `solve_fabrik_3d` **`240 ns`/solve** (`2.398 ms`/10,000 warmed 4-bone solves), `ribbon3d_build_mesh_into` **`3.55 µs`/128-pt rebuild** (`3.547 ms`/1,000 warmed moving-cam rebuilds), `Bvh3D.raycast` **`20.7×–33.6×` speedup** vs. brute force (`2000/2000` hits), `PhysicsWorld2D` 512 bodies **`9.39×` speedup** via `SpatialGrid2D` (`2.943 ms` vs. `27.640 ms`, **`contacts=3529/3529` bit-for-bit parity**), `TransformGraph3D` **`35.1 ns`/node** (M27), `FlowField2D` **`59.4 µs`/64×64 rebuild** (M27), `step_sprite_animators` **`7.9 ns`/animator**, `CharacterState3D.step` `1.65 µs`/step, `Mixer` 8×3D+QOA **`518.8×` realtime** (`Reverb`+`Chorus`+`SoftClip` `242.4×`), `Frustum3D.cull_boxes` `0.069 ms`/10k boxes, `GridAStar` `0.169 ms`/64×64 diagonal search; **`26/26` heavy kernels `100.0%` loop-proved with strict anchored regex `0 checked`** (enforced across `linux`, `macos`, and `windows` CI).
- **Wasm32 `--release --opt z` (M30B):** `jonlib_web` **`196,249 B`** (`0` imports), playable `nebula_drift_web` **`174,351 B`** (`0` imports, `-75.7%` from M18, `stable30=ok`) — verified in Node `v26.13.1` and live Google Chrome 159 (strict-backend unified WebGPU/WebGL2 with execution-ordered RT passes, sequence-ordered 2D+PostFX emission, Canvas2D, and hardened `AudioWorklet` fallback).
- **Cross-Platform CI:** GitHub Actions verifies `macos-15` (Metal, CoreAudio, iOS `iphoneos`/`iphonesimulator` clang `-Wall -Wextra -Werror` + staticlib link smoke, strict `--prove`), `ubuntu-24.04` (Lavapipe Vulkan ASan for Linux/Android/`nebula_drift`/`nebula_core`, `--asan` X11/Weston Wayland swapchains, Android NDK C23 object compile, `node --check`, Wasm32 ThinLTO, strict `--prove`), and `windows-2022` (D3D11 WARP, WASAPI, XInput, `$PSNativeCommandUseErrorActionPreference = $true` + `$LASTEXITCODE` checks, strict 26-kernel `--prove`).

## License

See [LICENSE](LICENSE).

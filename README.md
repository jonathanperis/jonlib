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
- [docs/ROADMAP.md](docs/ROADMAP.md) — milestones M0 → M26
- [docs/BENCHMARKS.md](docs/BENCHMARKS.md) — M20B/M23/M24B/M25 Apple M1 `--release` benchmarks (BunnyMark, engine subsystems, Wasm32 `--opt z`, 10/10 `100.0%` kernel `--prove`)
- [docs/ADVERSARIAL-REVIEW-M19.md](docs/ADVERSARIAL-REVIEW-M19.md) — third adversarial review (M17B–M19) & M20A/M20B remediation log
- [docs/ADVERSARIAL-REVIEW-M23.md](docs/ADVERSARIAL-REVIEW-M23.md) — fourth adversarial review (M20B–M23, `54/54` resolved across M24A–M24C)
- [docs/RAYLIB-PARITY-SPIKE.md](docs/RAYLIB-PARITY-SPIKE.md) — baseline Raylib `v6.2` parity audit & positioning strategy
- [docs/GAP-AUDIT-M9.md](docs/GAP-AUDIT-M9.md) / [docs/GAP-AUDIT-M12.md](docs/GAP-AUDIT-M12.md) — ecosystem gap audits
- [pkg/jonlib/](pkg/jonlib/) — strictly pure-Blood (`caps: []`, zero FFI) 2D/3D core: batchers, render targets, lazy multi-backend WGSL shader bridge (`pkg/shader`) + CPU `sample_tex(uv)` + `PostFxPass` + GLSL 450/HLSL 5.0 transpiler, `rcamera`, multi-touch `GestureDetector`, shapes, textures (`pkg/noise`, mipmaps), strict UTF-8 + multi-page/SDF TrueType fonts + `FontStack` + OpenType `GSUB`/`GPOS`/bidi/wrapped layout, `.obj`/`.glb` 3D models + glTF 2.0 skeletal animation/morph targets/skinning, 4-light `LightRig` + `pkg/materials` PBR + `PbrMaterialMaps` + 3×3 PCF shadows + skybox/IBL + GPU instancing + `Frustum3D`, flat iterative `Bvh3D`, zero-alloc `ParticleEmitter2D`/`3D`, binary `InputReplay`/`Headless.Replay`, immediate-mode `ui.blood`, easing/implicit-Euler springs/splines (`tween.blood`), camera-culled `TileMap2D` + indexed zero-duplicate `GridAStar`, zero-alloc `PhysicsWorld2D` (`physics2d.blood`) + CSR `SpatialGrid2D` broadphase (`spatial.blood`), 2D `SpriteSheet`/`SpriteStateMachine` (`sprite_anim.blood`), 3D `Capsule3D`/`CharacterState3D` controller (`character3d.blood`), `QOA`/`FLAC`/`Ogg Vorbis I`/`MP3`/`WAV` streaming audio + 3D spatial audio + procedural `sfx.blood` + zero-alloc DSP (`Reverb`/`Chorus`/`SoftClip`), and depth-buffered/4× MSAA software framebuffer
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

## Verified Snapshot (M25)

- **Tests & Sanitizer:** `134/134` workspace tests (`22` cross-OS skipped), `33/33` VM `std.Tape` properties at `--seeds 0:64`, `--asan` clean on `jonlib_mac` (`22/22`), `jonlib_ios` (`5/5`), `showcase` (`7/7`), and `nebula_drift` (`1/1`); `54/54` Adversarial Review #4 findings resolved across M24A–M24D; `hello_frame` deterministic (`fnv1a=15634175750792909342`).
- **Metal 2D Throughput (Apple M1 `--release`, 3-slot warmed, M20B):** `250,000` bunnies (`1,000,000` verts/frame) in **`9.933 ms` (`100 fps` bulk)** and **`10.702 ms` (`per_quad`)** — `1.70×` faster than official Raylib `v6.2` (`16.86 ms` / `59 fps`).
- **Engine Subsystems (`--release`, M22–M25) & Kernel Proofs (M25):** `Bvh3D.raycast` **`24.45×–26.04×` speedup** vs. brute force (`2000/2000` hits), `PhysicsWorld2D` 512 bodies **`12.51×` speedup** via `SpatialGrid2D` (`2.411 ms` vs. `30.173 ms`), `step_sprite_animators` `13.0 ns`/animator (4,096×200), `CharacterState3D.step` `1.31 µs`/step (2,000 BVH steps), `Mixer` (`Reverb`+`Chorus`+`SoftClip`) **`377.5×` realtime** (8×3D+QOA `468.9×–469.1×`), `Frustum3D.cull_boxes` `0.065 ms`/10k boxes, `GridAStar` `0.161 ms`/64×64 diagonal search; **10/10** heavy kernels **`100.0%` loop-proved with `0 checked`** (`ParticleEmitter2D.update`, `skin_mesh_into`, `cull_boxes`, `blend_morph_targets_into`, `Bvh3D.raycast`, `GridAStar.find_path`, `PhysicsWorld2D.step`, `SpatialGrid2D.rebuild`, `SpatialGrid2D.query_pairs`, `step_sprite_animators`).
- **Wasm32 `--release --opt z` (M24B–M25):** `jonlib_web` **`194,328 B`** (`0` imports), playable `nebula_drift_web` **`172,222 B`** (`0` imports, `-76.0%` from M18, `1.142 ms/frame` at `640×480`, **0 bytes added** by M25) — verified in Node `v26.13.1` and live Google Chrome 159 (strict-backend unified WebGPU/WebGL2, Canvas2D, and `AudioWorklet`).
- **Cross-Platform CI:** GitHub Actions verifies `macos-15` (Metal, CoreAudio, iOS `iphoneos`/`iphonesimulator` clang `-Wall -Wextra -Werror` + staticlib link smoke, `--prove`), `ubuntu-24.04` (Lavapipe Vulkan ASan for Linux/Android/`nebula_drift`, `--asan` X11/Weston Wayland swapchains, Android NDK C23 object compile, `node --check`, Wasm32 ThinLTO, `--prove`), and `windows-2022` (D3D11 WARP, WASAPI, XInput).

## License

See [LICENSE](LICENSE).

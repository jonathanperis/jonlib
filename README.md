# Fletch

**A native 2D/3D game and graphics engine for Blood.**

`fletch` is a ground-up pure-core (`caps: []`) 2D/3D rendering, physics, animation, terrain, text, and streaming audio engine written in **Blood `0.0.22`** (pinned in [workspace.blood](workspace.blood)). Composing directly on Blood's zero-alloc packages (`math`, `color`, `image`, `shader`, `noise`, `materials`, `flac`, `audio`, and `abi`), it runs one shared simulation across 7 backends — Headless Software, macOS/iOS Metal, Linux/Android Vulkan, Windows D3D11, and zero-import Wasm32 WebGPU/WebGL2 — backed by 41 statically loop-proved zero-bounds-check kernels. *(Originally inspired by raylib's immediate-mode ergonomics.)*

**Docs & Live Wasm32 Demos (canonical source of truth):** [jonathanperis.dev/fletch](https://jonathanperis.dev/fletch/)

> The previous Bend 2 implementation is preserved intact at git tag **`archive/bend2`**.

## Quick Start

```sh
export PATH="$HOME/.blood/bin:$PATH"
blood pkg fetch
blood check
blood test --skip-tag display
blood lint pkg/ examples/
blood run hello_frame.main
```

## Layout

- [workspace.blood](workspace.blood) — workspace root pinning Blood `0.0.22`
- [AGENTS.md](AGENTS.md) — rules, workflow, and Blood `0.0.22` idioms for contributors & agents
- [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md) — ground-up architecture specification
- [docs/ROADMAP.md](docs/ROADMAP.md) — milestones M0 → M44A (M44B next)
- [docs/BENCHMARKS.md](docs/BENCHMARKS.md) — M20B/M44A Apple M1 `--release` benchmarks (BunnyMark, engine subsystems, Wasm32 `--opt z`, 41/41 strict kernel `--prove`)
- [docs/ADVERSARIAL-REVIEW-M19.md](docs/ADVERSARIAL-REVIEW-M19.md) — third adversarial review (M17B–M19) & M20A/M20B remediation log
- [docs/ADVERSARIAL-REVIEW-M23.md](docs/ADVERSARIAL-REVIEW-M23.md) — fourth adversarial review (M20B–M23, `54/54` resolved across M24A–M24C)
- [docs/ADVERSARIAL-REVIEW-M25.md](docs/ADVERSARIAL-REVIEW-M25.md) — fifth adversarial review (M24–M25, `50/50` resolved across M26A–M26B)
- [docs/ADVERSARIAL-REVIEW-M27.md](docs/ADVERSARIAL-REVIEW-M27.md) — sixth adversarial review (M26B–M27, `48/48` resolved across M28A–M28B)
- [docs/ADVERSARIAL-REVIEW-M29.md](docs/ADVERSARIAL-REVIEW-M29.md) — seventh adversarial review (M28B–M29, `36/36` resolved across M30A–M30B)
- [docs/ADVERSARIAL-REVIEW-M31.md](docs/ADVERSARIAL-REVIEW-M31.md) — eighth adversarial review (M30B–M31, `46/46` resolved across M32A–M33)
- [docs/ADVERSARIAL-REVIEW-M33.md](docs/ADVERSARIAL-REVIEW-M33.md) — ninth adversarial review (M32B–M33, `46/46` resolved across M34A–M34B)
- [docs/ADVERSARIAL-REVIEW-M35.md](docs/ADVERSARIAL-REVIEW-M35.md) — tenth adversarial review (M34B–M35, `37/37` resolved across M36A–M36B)
- [docs/ADVERSARIAL-REVIEW-M37.md](docs/ADVERSARIAL-REVIEW-M37.md) — eleventh adversarial review (M36B–M37, `36/36` resolved across M38A–M38B)
- [docs/ADVERSARIAL-REVIEW-M39.md](docs/ADVERSARIAL-REVIEW-M39.md) — twelfth adversarial review (M38B–M39, `39/39` resolved across M40A–M40B)
- [docs/ADVERSARIAL-REVIEW-M41.md](docs/ADVERSARIAL-REVIEW-M41.md) — thirteenth adversarial review (M40B–M41, `59/59` resolved across M42A–M42B)
- [docs/ADVERSARIAL-REVIEW-M43.md](docs/ADVERSARIAL-REVIEW-M43.md) — fourteenth adversarial review (M42B, M43 & Astro site, `44/54` resolved in M44A, `B01`–`B10` queued for M44B)
- [docs/RAYLIB-PARITY-SPIKE.md](docs/RAYLIB-PARITY-SPIKE.md) — historical early parity spike
- [docs/GAP-AUDIT-M9.md](docs/GAP-AUDIT-M9.md) / [docs/GAP-AUDIT-M12.md](docs/GAP-AUDIT-M12.md) — ecosystem gap audits
- [pkg/fletch/](pkg/fletch/) — strictly pure-Blood (`caps: []`, zero FFI) 2D/3D core: batchers, render targets, lazy multi-backend WGSL shader bridge (`pkg/shader`) + CPU `sample_tex(uv)` + `PostFxPass` + GLSL 450/HLSL 5.0 transpiler, `rcamera`, multi-touch `GestureDetector`, shapes, textures (`pkg/noise`, mipmaps), strict UTF-8 + multi-page/SDF TrueType fonts + `FontStack` + OpenType `GSUB`/`GPOS`/bidi/wrapped layout, `.obj`/`.glb` 3D models + glTF 2.0 skeletal animation/morph targets/skinning + `SkeletonPose`/`AnimBlender3D`/`apply_masked_layer_into` (`anim.blood`), 4-light `LightRig` + `pkg/materials` PBR + `PbrMaterialMaps` + 3×3 PCF shadows + skybox/IBL + GPU instancing + `Frustum3D`, flat iterative `Bvh3D`, zero-alloc `ParticleEmitter2D`/`3D`, binary `InputReplay`/`Headless.Replay`, immediate-mode `ui.blood`, easing/implicit-Euler springs/splines (`tween.blood`), camera-culled `TileMap2D` + indexed zero-duplicate `GridAStar`, `FlowField2D` + `SpatialGrid2D`-accelerated steering/flocking (`nav.blood`), pure-Blood 3D convex `NavMesh3D` + zero-alloc A* & SSFA funnel pathfinding (`nav3d.blood`), XPBD 3D cloth/rope with wind/colliders/terrain drape (`cloth.blood`), `FixedStepLoop` + generational `TransformGraph3D` (`scene.blood`), zero-alloc `PhysicsWorld2D` (`physics2d.blood`: Distance/Spring joints + Minkowski `circle_cast`) + CSR `SpatialGrid2D` broadphase (`spatial.blood`), zero-alloc 3D rigid-body `PhysicsWorld3D` (`physics3d.blood`: Sphere/OBB 15-axis SAT, SAP broadphase, heightfield tumbling, raycast/sphere_cast, coupled `Distance`/`Spring`/`BallSocket`/`Hinge` joints w/ motors & twist limits), Garland-Heckbert QEM mesh simplification & `LodGroup3D` hysteresis (`lod.blood`), articulated `Ragdoll3D` (`ragdoll.blood`), 2D `SpriteSheet`/`SpriteStateMachine` (`sprite_anim.blood`), 3D `Capsule3D`/`CharacterState3D` controller (`character3d.blood`: BVH + direct `step_on_terrain`), chunked DDA-raycast `TerrainField` + `collide_sphere`/`collide_capsule` + `gen_prop_scatter` (`terrain.blood`), chronological zero-alloc terrain-projected `Decal3D`/`DecalPool3D` (`decal.blood`), 3D/2D `TwoBone`/`FABRIK`/`Aim` IK (`ik.blood`), zero-alloc `Trail2D`/`RibbonTrail3D` (`trails.blood`), `QOA`/`FLAC`/`Ogg Vorbis I`/`MP3`/`WAV` streaming audio + 3D spatial audio + procedural `sfx.blood` + zero-alloc DSP (`Reverb`/`Chorus`/`SoftClip`), and depth-buffered/4× MSAA software framebuffer
- [pkg/fletch_mac/](pkg/fletch_mac/) — macOS AppKit window, input, `GameController`, Metal 2D/3D renderer (400B PBR, dedicated per-map samplers, shadows, IBL, instancing, mipmaps + regen, 4× MSAA, post-FX, WGSL→MSL 3.x pipelines, 3-slot rings), and CoreAudio `AudioQueue` bridge
- [pkg/fletch_web/](pkg/fletch_web/) — freestanding zero-import Wasm32 `cdylib` (`abi.Wgsl`) + `GpuCanvas`/`GpuPassCanvas` (lazy `ShaderSlotMap`, in-place texture reuse, unified M15 WebGPU/WebGL2/Canvas2D + dedicated PBR samplers) + `AudioWorklet` streaming bridge (`verify_browser.mjs` Chrome 159 CDP verifier)
- [pkg/fletch_linux/](pkg/fletch_linux/) — Linux Wayland (`xdg-shell` + `xkbcommon` + `wl_touch`)/X11 + live Vulkan 1.0/`shaderc` 2D/3D (persistent dynamic/staging buffers, reusable `vk_once_cb` + `VkFence`, dedicated PBR samplers, mip regen, custom WGSL/post-FX, shadows/IBL/instancing/MSAA, `VkSwapchainKHR` blit) + Pulse/ALSA + `evdev` joystick backend
- [pkg/fletch_win/](pkg/fletch_win/) — Windows Win32 + D3D11 (WARP fallback) HLSL 5.0 2D/3D (dedicated PBR samplers `s2..s4`, mip regen, custom WGSL/post-FX via `D3DCompile`, shadows/IBL/instancing/MSAA) + WASAPI + XInput backend
- [pkg/fletch_ios/](pkg/fletch_ios/) — iOS UIKit + `CAMetalLayer` + full Metal 2D/3D/4-light PBR/dedicated samplers/shadows/IBL/instancing/mip regen/MSAA/post-FX + ARC touch slots + `GCController` + `AudioQueue` (`ios-arm64` & `ios-sim-arm64` staticlibs verified)
- [pkg/fletch_android/](pkg/fletch_android/) — Android `ANativeWindow`/`AInputEvent`/`AAudio` + full Vulkan 1.0/1.1 + `shaderc` GLSL 450 2D/3D/4-light PBR/dedicated samplers/shadows/IBL/instancing/mip regen/MSAA/post-FX encoder
- [examples/hello_frame/](examples/hello_frame/) — minimal runnable software-rendered frame demo
- [examples/hello_mac/](examples/hello_mac/) — interactive macOS Metal + CoreAudio window demo
- [examples/star_runner/](examples/star_runner/) — playable 3D+2D+audio mini-game proof
- [examples/showcase/](examples/showcase/) — 21-scene stress suite + BunnyMark & `FLETCH_BENCH_ENGINE=1` harnesses
- [examples/nebula_core/](examples/nebula_core/) — shared pure-Blood Nebula Drift simulation & renderer (`caps: []`, deterministic replay verified)
- [examples/nebula_drift/](examples/nebula_drift/) — flagship 3D game (macOS live window + cross-OS offscreen parity tests)
- [examples/nebula_drift_web/](examples/nebula_drift_web/) — playable zero-import Wasm32 web build of Nebula Drift
- [examples/terra_core/](examples/terra_core/) — pure-Blood 3D sandbox demo (`caps: []`, deterministic replay verified) composing `TerrainField`, `TransformGraph3D`, 4-leg two-bone IK, `FABRIK`/`Aim` IK, `FlowField2D`/boids, `PhysicsWorld3D` crates/boulders + arena walls + tow spring/coupling rod joints, `DecalPool3D` footprints, `gen_prop_scatter`, trails, dust particles, `512×512` PCF shadows, and spatial SFX
- [examples/terra_bot/](examples/terra_bot/) — Terra Bot macOS live window runner + cross-OS offscreen parity tests
- [examples/terra_bot_linux/](examples/terra_bot_linux/) — Terra Bot Linux live window / Vulkan offscreen runner (`terra_bot_linux.main`)
- [examples/terra_bot_win/](examples/terra_bot_win/) — Terra Bot Windows live window / D3D11 offscreen runner (`terra_bot_win.main`)
- [examples/terra_bot_web/](examples/terra_bot_web/) — playable zero-import Wasm32 WebGPU/WebGL2 build of Terra Bot (`?mode=terra`)
- [site/](site/) — Astro marketing & canonical framework documentation site deployed to GitHub Pages (`.github/workflows/pages.yml`, `scripts/build-site-wasm.sh`)

## Verified Snapshot (M44A)

- **Tests & Sanitizer:** `185/185` workspace tests (`--skip-tag display`, `26` cross-OS skipped), `51/51` VM `std.Tape` properties at `--seeds 0:64`, `--asan` clean across `8/8` macOS suites (`fletch_mac` `25/25`, `fletch_ios` `6/6`, `showcase` `7/7`, `nebula_drift` `1/1`, `nebula_core` `-k 'deterministic'` `1/1`, `terra_bot` `1/1`, `terra_core` `-k 'M3'` `4/4`, `terra_bot_web` `1/1`); `54/54` Review #4, `50/50` Review #5, `48/48` Review #6, `36/36` Review #7, `46/46` Review #8, `46/46` Review #9, `37/37` Review #10, `36/36` Review #11, `39/39` Review #12, `59/59` Review #13 (`M42A`–`M42B`), and `44/54` Review #14 (`M44A`) resolved; `7/7` bare C23/ObjC-ARC `-std=c23 -Wall -Wextra -Werror -fsyntax-only` checks (incl. `iphoneos` + `iphonesimulator`) ok; `hello_frame` deterministic (`fnv1a=14484642444526898942`).
- **Metal 2D Throughput (Apple M1 `--release`, 3-slot warmed, M20B):** `250,000` bunnies (`1,000,000` verts/frame) in **`9.933 ms` (`100 fps` bulk)** and **`10.702 ms` (`per_quad`)** — `1.70×` faster than official Raylib `v6.2` (`16.86 ms` / `59 fps`).
- **Engine Subsystems (`--release`, M44A) & Kernel Proofs (M44A):** `NavMesh3D` (`NavQuery3D.find_path_into`, 32×32 terrain + 2 obstacles, `932` polys, 200 distinct routes + 3D ridge points) **`23.9 µs`/query** (`4.773 ms`/200, `200/200` reached, `nav3d_compute_poly_bounds` `11/0`), `Cloth3D` (16×16 XPBD, `256` particles, `1,378` constraints + wind + sphere + double-sided mesh) **`0.479 ms`/frame** (`47.925 ms`/100, `cloth_xpbd_predict` `10/0` + `cloth_xpbd_solve_constraints` `5/0` + `cloth_solve_one_constraint` `6/0`), `simplify_mesh_3d` (QEM LOD, two `2,304`-tri torus passes `-> 1,152` & `-> 576`, `N=20` warmed avg) **`5.002 ms`** (`lod_accumulate_quadrics` `19/0`), `Ragdoll3D` (`8×10`-limb humanoids = `80` limbs, `72` joints, 40-step touchdown warmup, physics-step only) **`0.508 ms`/step** (`50.782 ms`/100, `17,784` contacts), `PhysicsWorld3D.step` (SAP, 256 mixed spheres/OBBs + floor) **`2.50×` speedup** vs. brute force (`73.793 ms` vs. `184.305 ms`, **`contacts=55,648/55,648` bit-for-bit parity**, `35/0`+`41/0`+`72/0`), `PhysicsWorld3D` + joints (`64` bodies, 8×8-link mixed chains) **`123.0 µs`/step** (`12.298 ms`/100, `physics3d_solve_joints` `10/0` + `solve_single_joint_vel` `28/0` + `project_single_joint_pos` `18/0`), `PhysicsWorld3D.step_on_terrain` **`78.5 µs`/step** (`7.852 ms`/100×64 mixed bodies), `blend_skeleton_poses_into` **`5.29 µs`/64-bone blend** (`52.947 ms`/10,000, `17/0`), `CharacterState3D.step_on_terrain` **`1.72 µs`/step** (`43/0`), `gen_prop_scatter` **`51.2 µs`/128 props** (`8/0`), `decal_build_terrain_mesh_into` **`45.4 µs`/64 decals** (`76/0`), `TerrainField.raycast` **`337 ns`/ray**, `solve_fabrik_3d` **`243 ns`/solve** (`67/0`), `ribbon3d_build_mesh_into` **`3.52 µs`/128-pt rebuild** (`50/0`), `Bvh3D.raycast` **`22.50×` speedup** vs. brute force (`3.373 ms` vs. `75.870 ms`, `2000/2000` hits), `PhysicsWorld2D` 512 bodies **`9.26×` speedup** via `SpatialGrid2D` (`2.901 ms` vs. `26.851 ms`, **`contacts=3529/3529` bit-for-bit parity**), `TransformGraph3D` **`47.1 ns`/node** (`27/0`), `FlowField2D` **`60.5 µs`/64×64 rebuild** (`122/0`), `step_flock_2d` `187.9 µs`/tick (`22/0`), `step_sprite_animators` **`7.9 ns`/animator**, `Mixer` 8×3D+QOA **`508.5×` realtime** (`Reverb`+`Chorus`+`SoftClip` `249.3×`), `fletch.cull_boxes` `0.070 ms`/10k boxes, `GridAStar` `0.163 ms`/64×64 diagonal search; **`41/41` heavy kernels proved with strict anchored regex `0 checked`** (enforced across `linux`, `macos`, and `windows` CI).
- **Wasm32 `--release --opt z` (M43 verified):** `fletch_web` **`197,778 B`** (`0` imports, `+0 B`), playable `nebula_drift_web` **`177,418 B`** (`0` imports, `-75.3%` from M18, `stable30=ok`), and playable `terra_bot_web` **`348,354 B`** (`0` imports, `st=800 B`, `stable30=ok`) — verified in Node `v26.13.1` and live Google Chrome 159 (`10/10` strict-backend cases: `terra-webgpu` `582` / `terra-webgl2` `596` buckets w/ shadows ON + `toggleDiff` + `KeyR` reset, `nebulaStarted=true terraStarted=true` `AudioWorklet`).
- **Cross-Platform CI:** GitHub Actions verifies `macos-15` (Metal, CoreAudio, iOS `iphoneos`/`iphonesimulator` clang `-Wall -Wextra -Werror` + staticlib link smoke, `terra_bot.main` build + `TERRA_HEADLESS_PNG` parity run, `terra_core -k 'M3'` & `terra_bot_web` `--asan`, strict 40-kernel `--prove`), `ubuntu-24.04` (Lavapipe Vulkan ASan for Linux/Android/`nebula_drift`/`nebula_core`/`terra_bot`/`terra_core -k 'M3'`/`terra_bot_web`, `--asan` X11/Weston Wayland swapchains, Android NDK C23 object compile, `terra_bot_linux.main` build + `TERRA_HEADLESS_PNG` parity run, `node --check`, Wasm32 ThinLTO incl. `terra_bot_web`, strict 40-kernel `--prove`), and `windows-2022` (D3D11 WARP, WASAPI, XInput, `terra_bot_win.main` build + `TERRA_HEADLESS_PNG` parity run, `$PSNativeCommandUseErrorActionPreference = $true` + `$LASTEXITCODE` checks, strict 40-kernel `--prove`).

## License

See [LICENSE](LICENSE).

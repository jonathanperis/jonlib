# Fletch

**A native 2D/3D game and graphics engine for Blood.**

`fletch` is a ground-up pure-core (`caps: []`, `test_caps: []`) 2D/3D rendering, physics, animation, terrain, text, and streaming audio engine written in **Blood `0.0.22`** (pinned in [workspace.blood](workspace.blood)). Composing directly on Blood's zero-alloc packages (`math`, `color`, `image`, `shader`, `noise`, `materials`, and `flac`, with `abi` in hardware backends), it runs one shared simulation across 7 backends — Headless Software, macOS/iOS Metal, Linux/Android Vulkan, Windows D3D11, and zero-import Wasm32 WebGPU/WebGL2 — backed by 54 statically loop-proved zero-bounds-check kernels. *(Originally inspired by raylib's immediate-mode ergonomics.)*

**Docs & Live Wasm32 Demos (canonical source of truth):** [jonathanperis.dev/fletch](https://jonathanperis.dev/fletch/)

> The previous Bend 2 implementation is preserved intact at git tag **`archive/bend2`**.

## Add Fletch to Your Project (`v0.1.0-alpha.5`)

```sh
export PATH="$HOME/.blood/bin:$PATH"
blood pkg add github:jonathanperis/fletch@v0.1.0-alpha.5 --path pkg/fletch
blood pkg add github:jonathanperis/fletch@v0.1.0-alpha.5 --path pkg/fletch_mac --allow-ffi
blood pkg add math
blood pkg add image
blood pkg lock
blood pkg fetch
```

All 7 `pkg/*` packages declare `caps: []` and `test_caps: []`, and `pkg/fletch_web` requires zero `--allow-ffi`. Swap `--path pkg/fletch_mac` for `pkg/fletch_linux` or `pkg/fletch_win` on Linux/Windows; see [docs & backend notes](https://jonathanperis.dev/fletch/docs/backends/) for iOS, Android, and Wasm32.

## Quick Start (Workspace)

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
- [CHANGELOG.md](CHANGELOG.md) — SemVer release notes (`v0.1.0-alpha.1` → `v0.1.0-alpha.5`)
- [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md) — ground-up architecture specification
- [docs/ROADMAP.md](docs/ROADMAP.md) — milestones M0 → M56 (`v0.1.0-alpha.5`, M57–M59 planned)
- [docs/BENCHMARKS.md](docs/BENCHMARKS.md) — M20B/M44A–M56 Apple M1 `--release` benchmarks (BunnyMark, unbiased 307.2k-tri `GpuMeshId`, engine subsystems, Wasm32 `--opt z`, 54/54 strict kernel `--prove`)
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
- [docs/ADVERSARIAL-REVIEW-M43.md](docs/ADVERSARIAL-REVIEW-M43.md) — fourteenth adversarial review (M42B, M43 & Astro site, `54/54` resolved across M44A–M44B)
- [docs/ADVERSARIAL-REVIEW-M45.md](docs/ADVERSARIAL-REVIEW-M45.md) — fifteenth adversarial review (M45 `ConvexHull3D`/GJK+EPA/`PhysicsWorld3D`, `44/44` resolved in M46)
- [docs/ADVERSARIAL-REVIEW-M48.md](docs/ADVERSARIAL-REVIEW-M48.md) — sixteenth adversarial review (M47–M48 3D/2D collision & Astro analytics, `59/59` resolved across M49A–M49B)
- [docs/ADVERSARIAL-REVIEW-M50.md](docs/ADVERSARIAL-REVIEW-M50.md) — seventeenth adversarial review (M50 synergy & SemVer readiness, `55` findings resolved/documented in M51 / `v0.1.0-alpha.1`)
- [docs/ADVERSARIAL-REVIEW-M54.md](docs/ADVERSARIAL-REVIEW-M54.md) — eighteenth adversarial review (M53–M54 `fletch_web` split & `GpuMeshId`, `17/17` resolved in M55 / `v0.1.0-alpha.4`)
- [docs/RAYLIB-PARITY-SPIKE.md](docs/RAYLIB-PARITY-SPIKE.md) — historical early parity spike
- [docs/GAP-AUDIT-M9.md](docs/GAP-AUDIT-M9.md) / [docs/GAP-AUDIT-M12.md](docs/GAP-AUDIT-M12.md) — ecosystem gap audits
- [pkg/fletch/](pkg/fletch/) — strictly pure-Blood (`caps: []`, zero FFI) 2D/3D core: batchers, render targets, lazy multi-backend WGSL shader bridge (`pkg/shader`) + CPU `sample_tex(uv)` + `PostFxPass` + GLSL 450/HLSL 5.0 transpiler, `rcamera`, multi-touch `GestureDetector`, shapes, textures (`pkg/noise`, mipmaps), strict UTF-8 + multi-page/SDF TrueType fonts + `FontStack` + OpenType `GSUB`/`GPOS`/bidi/wrapped layout, `.obj`/`.glb` 3D models + glTF 2.0 skeletal animation/morph targets/skinning + `SkeletonPose`/`AnimBlender3D`/`apply_masked_layer_into` (`anim.blood`), 4-light `LightRig` + `pkg/materials` PBR + `PbrMaterialMaps` + 3×3 PCF shadows + skybox/IBL + GPU instancing + `Frustum3D`, flat iterative `Bvh3D`, zero-alloc `ParticleEmitter2D`/`3D`, binary `InputReplay`/`Headless.Replay`, immediate-mode `ui.blood`, easing/implicit-Euler springs/splines (`tween.blood`), camera-culled `TileMap2D` + indexed zero-duplicate `GridAStar`, `FlowField2D` + `SpatialGrid2D`-accelerated steering/flocking (`nav.blood`), pure-Blood 3D convex `NavMesh3D` + zero-alloc A* & SSFA funnel pathfinding (`nav3d.blood`), XPBD 3D cloth/rope with wind/colliders/terrain drape (`cloth.blood`), `FixedStepLoop` + generational `TransformGraph3D` (`scene.blood`), zero-alloc `PhysicsWorld2D` (`physics2d.blood`: Distance/Spring joints + Minkowski `circle_cast`) + CSR `SpatialGrid2D` broadphase (`spatial.blood`), zero-alloc 3D rigid-body `PhysicsWorld3D` (`physics3d.blood` + `gjk3d.blood`: Sphere/OBB/Capsule/ConvexHull, exact `f64` GJK+EPA & 15-axis SAT, analytical 2-contact Capsule–Capsule, SAP broadphase, heightfield tumbling, raycast/sphere_cast, coupled `Distance`/`Spring`/`BallSocket`/`Hinge` joints w/ motors & twist limits), Source-inspired embedded 3D/2D collision worlds & full synergy layer (`collision_common.blood`, `collision3d.blood`, `collision2d.blood`, `world_synergy.blood`: `SurfacePropTable`, `CONTENTS_*`/`MASK_*`/`CollisionFilter`, 3D 7 shapes incl. `TriMesh`/`Heightfield`/`Compound` + `service Collision3D`, 2D 6 shapes incl. rounded `ConvexPoly2D`/anti-ghost `Chain2D`/`TileGrid2D` + `bump` mover + `service Collision2D` + `PhysicsWorld2D.step_with_collision`, `PhysicsWorld3D.step_with_collision`, `TransformGraph3D` sync, `CharacterState3D.step_in_world`, surface-aware decals, world-colliding 2D/3D particles, `Cloth3D.step_in_world`, `Ragdoll3D` hitscan impulses, `NavMesh3D.from_collision_terrain`, `CollisionWorld2D.spawn_tilemap`, split static BVH + dynamic SAP, Begin/End sensors), Garland-Heckbert QEM mesh simplification & `LodGroup3D` hysteresis (`lod.blood`), articulated `Ragdoll3D` (`ragdoll.blood`), 2D `SpriteSheet`/`SpriteStateMachine` (`sprite_anim.blood`), 3D `Capsule3D`/`CharacterState3D` controller (`character3d.blood`: BVH + direct `step_on_terrain`), chunked DDA-raycast `TerrainField` + `collide_sphere`/`collide_capsule` + `gen_prop_scatter` (`terrain.blood`), chronological zero-alloc terrain-projected `Decal3D`/`DecalPool3D` (`decal.blood`), 3D/2D `TwoBone`/`FABRIK`/`Aim` IK (`ik.blood`), zero-alloc `Trail2D`/`RibbonTrail3D` (`trails.blood`), `QOA`/`FLAC`/`Ogg Vorbis I`/`MP3`/`WAV` streaming audio + 3D spatial audio + procedural `sfx.blood` + zero-alloc DSP (`Reverb`/`Chorus`/`SoftClip`), and depth-buffered/4× MSAA software framebuffer
- [pkg/fletch_mac/](pkg/fletch_mac/) — macOS AppKit window, input, `GameController`, Metal 2D/3D renderer (400B PBR, dedicated per-map samplers, shadows, IBL, instancing, mipmaps + regen, 4× MSAA, post-FX, WGSL→MSL 3.x pipelines, 3-slot rings), and CoreAudio `AudioQueue` bridge
- [pkg/fletch_web/](pkg/fletch_web/) — pure freestanding zero-import Wasm32 library (`caps: []`, `test_caps: []`, zero `ffi:`, `abi.Wgsl`) + `GpuCanvas`/`GpuPassCanvas` (lazy `ShaderSlotMap`, in-place texture reuse, unified M15 WebGPU/WebGL2/Canvas2D + dedicated PBR samplers) + `AudioWorklet` streaming bridge (`verify_browser.mjs` Chrome 159 CDP verifier)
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
- [examples/fletch_web_demo/](examples/fletch_web_demo/) — standalone Wasm32 demo exports (`fletch_web_demo.root`) split out of `pkg/fletch_web` (`PKG-04`)
- [examples/terra_bot_web/](examples/terra_bot_web/) — playable zero-import Wasm32 WebGPU/WebGL2 build of Terra Bot (`?mode=terra`)
- [site/](site/) — Astro marketing & canonical framework documentation site deployed to GitHub Pages (`.github/workflows/pages.yml`, `scripts/build-site-wasm.sh`)

## Verified Snapshot (M56 / `v0.1.0-alpha.5`)

- **Tests & Sanitizer:** `215/215` workspace tests (`--skip-tag display`, `32` cross-OS skipped), `57/57` VM `std.Tape` properties at `--seeds 0:64`, `--asan` clean across `8/8` macOS suites (`fletch_mac` `27/27`, `fletch_ios` `8/8`, `showcase` `7/7`, `nebula_drift` `1/1`, `nebula_core` `-k 'deterministic'` `1/1`, `terra_bot` `1/1`, `terra_core` `-k 'M3'` `4/4`, `terra_bot_web` `1/1`); `54/54` Review #4, `50/50` Review #5, `48/48` Review #6, `36/36` Review #7, `46/46` Review #8, `46/46` Review #9, `37/37` Review #10, `36/36` Review #11, `39/39` Review #12, `59/59` Review #13 (`M42A`–`M42B`), `54/54` Review #14 (`M44A`–`M44B`), `44/44` Review #15 (`M46`), `59/59` Review #16 (`M49A`–`M49B`), Review #17 (`M51` + `PKG-04` in `M53`, `PKG-07` deferred), and `17/17` Review #18 (`M55` / `v0.1.0-alpha.4`) resolved; `hello_frame` deterministic (`fnv1a=14484642444526898942`); `54/54` strict `--prove` kernels (`0 checked`, incl. `fletch.agx_tonemap_buffer` `18/0`); Wasm32 `--opt z` (`fletch_web` `260,752 B`, `nebula_drift_web` `181,158 B`, `terra_bot_web` `401,024 B`, `0` imports, `stable30=ok`); Chrome 159 CDP `14/14` (incl. HDR Diorama WebGPU & WebGL2).
- **Retained Static 3D Mesh (`gpumesh_307k`, Apple M1 Metal `--release`, 800×600, both paths 3-slot warmed):** `256,000` static + `51,200` shadow = **`307,200` tris/frame** in **`1.176 ms` (`850 fps`)** vs `1.367 ms` streaming `draw_mesh_instanced_3d` (`1.16×` faster, `stream_ck == ret_ck == 15187576802535352865`, `validate_gpu_mesh_indices` `3/0`).
- **Metal 2D Throughput (Apple M1 `--release`, 3-slot warmed, M20B):** `250,000` bunnies (`1,000,000` verts/frame) in **`9.933 ms` (`100 fps` bulk)** and **`10.702 ms` (`per_quad`)** — `1.70×` faster than official Raylib `v6.2` (`16.86 ms` / `59 fps`).
- **Engine Subsystems (`--release`, M44A–M51) & Kernel Proofs (M51):** `world_synergy_3d_64x100` (`PhysicsWorld3D.step_with_collision` on 64 staggered mixed dynamic bodies + 4 joints vs floor/close wood & ice pillars/ramp/adjacent ridged heightfield/live trigger crossings + `CharacterState3D.step_in_world` + `ParticleEmitter3D.update_in_world` + `Cloth3D.step_in_world` + `spawn_decal_from_trace3d`, 10-step warmup) **`0.978 ms`/frame** (`97.837 ms`/100, `body_c=10,474`, `world_c=5,859`, `sensor_ev=14`, `sink=869`, `world3d_count_body_contacts` `15/0`), `CollisionWorld2D` (`256` static mixed incl. `Chain2D`/`TileGrid2D` + `32` dynamic, `2,000` distinct multi-angle rays hitting `TileGrid2D` BVH vs brute + `500` `trace_hull` + `500` `move_and_slide`, warmed, parity asserted) **`28.02×` speedup** (`1.201 ms` vs. `33.653 ms`, `902/902` exact parity, `hull500=0.615 ms (482/500)`, `mover500=0.711 ms` = `1.42 µs`/step, `collision2d_bvh_ray_candidates` `16/0`, `collision2d_bvh_aabb_candidates` `16/0`, `collision2d_sap_pair_candidates` `9/0`), `CollisionWorld3D` (`256` rotated static + `32` dynamic, `2,000` distinct multi-angle rays BVH vs brute + `500` GJK-Raycast `trace_hull` + `200` `move_and_slide_capsule`, warmed, parity asserted) **`11.10×` speedup** (`1.971 ms` vs. `21.879 ms`, `655/655` exact hit parity, `hull500=3.043 ms (372/500)` — **`58.08×` faster** than M47, `mover200=1.519 ms` = `7.60 µs`/step, `collision3d_bvh_ray_candidates` `16/0`, `collision3d_bvh_aabb_candidates` `16/0`, `collision3d_sap_pair_candidates` `9/0`), `PhysicsWorld3D` staggered Sphere/Box/Capsule/ConvexHull (`128` dynamic bodies + floor, 35-step warmup, GJK+EPA + multi-point manifolds) **`1.300 ms`/step** (`129.953 ms`/100, `warm_contacts=2,804`, `31,784` contacts, `gjk3d_support_index` `4/0`, `convex_hull_world_aabb` `11/0`, `epa_find_closest_face` `5/0`, `epa_vis_has_edge` `3/0`), `NavMesh3D` (`NavQuery3D.find_path_into`, 32×32 terrain + 2 obstacles, `932` polys, 200 distinct routes + 3D ridge points) **`23.9 µs`/query** (`4.773 ms`/200, `200/200` reached, `nav3d_compute_poly_bounds` `11/0`), `Cloth3D` (16×16 XPBD, `256` particles, `1,378` constraints + wind + sphere + double-sided mesh) **`0.479 ms`/frame** (`47.925 ms`/100, `cloth_xpbd_predict` `10/0` + `cloth_xpbd_solve_constraints` `5/0` + `cloth_solve_one_constraint` `6/0`), `simplify_mesh_3d` (QEM LOD, two `2,304`-tri torus passes `-> 1,152` & `-> 576`, `N=20` warmed avg) **`5.002 ms`** (`lod_accumulate_quadrics` `19/0`), `Ragdoll3D` (`8×10`-limb humanoids = `80` limbs, `72` joints, 40-step touchdown warmup, physics-step only) **`0.508 ms`/step** (`50.782 ms`/100, `17,784` contacts), `PhysicsWorld3D.step` (SAP, 256 mixed spheres/OBBs + floor) **`1.93×` speedup** vs. brute force (`73.124 ms` vs. `141.057 ms`, **`contacts=55,648/55,648` bit-for-bit parity**, `35/0`+`43/0`+`72/0`), `PhysicsWorld3D` + joints (`64` bodies, 8×8-link mixed chains) **`123.0 µs`/step** (`12.298 ms`/100, `physics3d_solve_joints` `10/0` + `solve_single_joint_vel` `28/0` + `project_single_joint_pos` `18/0`), `PhysicsWorld3D.step_on_terrain` **`78.5 µs`/step** (`7.852 ms`/100×64 mixed bodies), `blend_skeleton_poses_into` **`5.29 µs`/64-bone blend** (`52.947 ms`/10,000, `17/0`), `CharacterState3D.step_on_terrain` **`1.72 µs`/step** (`43/0`), `gen_prop_scatter` **`51.2 µs`/128 props** (`8/0`), `decal_build_terrain_mesh_into` **`45.4 µs`/64 decals** (`76/0`), `TerrainField.raycast` **`337 ns`/ray**, `solve_fabrik_3d` **`243 ns`/solve** (`67/0`), `ribbon3d_build_mesh_into` **`3.52 µs`/128-pt rebuild** (`50/0`), `Bvh3D.raycast` **`22.50×` speedup** vs. brute force (`3.373 ms` vs. `75.870 ms`, `2000/2000` hits), `PhysicsWorld2D` 512 bodies **`9.26×` speedup** via `SpatialGrid2D` (`2.901 ms` vs. `26.851 ms`, **`contacts=3529/3529` bit-for-bit parity**), `TransformGraph3D` **`47.1 ns`/node** (`27/0`), `FlowField2D` **`60.5 µs`/64×64 rebuild** (`122/0`), `step_flock_2d` `187.9 µs`/tick (`22/0`), `step_sprite_animators` **`7.9 ns`/animator**, `Mixer` 8×3D+QOA **`508.5×` realtime** (`Reverb`+`Chorus`+`SoftClip` `249.3×`), `fletch.cull_boxes` `0.070 ms`/10k boxes, `GridAStar` `0.163 ms`/64×64 diagonal search; **`53/53` heavy kernels proved with strict anchored regex `0 checked`** (enforced across `linux`, `macos`, and `windows` CI).
- **Wasm32 `--release --opt z` (M55 verified):** `fletch_web` (`fletch_web_demo.root`) **`235,278 B`** (`0` imports, includes `fletch_web_build_gpumesh_frame`), playable `nebula_drift_web` **`179,388 B`** (`0` imports, `-75.0%` from M18, `stable30=ok`), and playable `terra_bot_web` **`400,419 B`** (`0` imports, `st=800 B`, `stable30=ok`) — verified in Node `v26.13.1` and live Google Chrome 159 (**`12/12` strict-backend cases**: incl. retained `GpuMeshId` WebGPU `82` / WebGL2 `82`, `terra-webgpu` `604` / `terra-webgl2` `591` buckets w/ shadows ON + `toggleDiff` + `KeyR` reset, `nebulaStarted=true terraStarted=true` `AudioWorklet`).
- **Cross-Platform CI:** GitHub Actions verifies `macos-15` (Metal, CoreAudio, iOS `iphoneos`/`iphonesimulator` clang `-Wall -Wextra -Werror` + staticlib link smoke, `terra_bot.main` build + `TERRA_HEADLESS_PNG` parity run, `terra_core -k 'M3'` & `terra_bot_web` `--asan`, strict 53-kernel `--prove`), `ubuntu-24.04` (Lavapipe Vulkan ASan for Linux/Android/`nebula_drift`/`nebula_core`/`terra_bot`/`terra_core -k 'M3'`/`terra_bot_web`, `--asan` X11/Weston Wayland swapchains, Android NDK C23 object compile, `terra_bot_linux.main` build + `TERRA_HEADLESS_PNG` parity run, `node --check`, Wasm32 ThinLTO incl. `terra_bot_web`, strict 53-kernel `--prove`), and `windows-2022` (D3D11 WARP, WASAPI, XInput, `terra_bot_win.main` build + `TERRA_HEADLESS_PNG` parity run, `$PSNativeCommandUseErrorActionPreference = $true` + `$LASTEXITCODE` checks, strict 53-kernel `--prove`).

## License

Fletch is dual-licensed under either of:

- [Apache License, Version 2.0](LICENSE-APACHE) (`Apache-2.0`)
- [MIT License](LICENSE-MIT) (`MIT`)

at your option (`MIT OR Apache-2.0`). See [LICENSE](LICENSE).

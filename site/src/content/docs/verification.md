---
title: Verification & Benchmarks
description: Canonical v0.1.0-beta.2 verification snapshot — 59/59 loop-proved kernels, 275 macOS / 254 Linux / 243 Windows tests, 63 VM properties, ASan suites, Wasm32 sizes, and Apple M1 benchmarks.
section: Platform & Proof
order: 8
---

Measured on **`2026-12-26` (`v0.1.0-beta.2`)** on Apple M1 (`arm64`, Darwin `27.3.0`), `ubuntu-24.04`, and `windows-2022` (`blood 0.0.22`). This page tracks the latest SemVer release alongside `.github/workflows/ci.yml`.

## Verification Summary (`v0.1.0-beta.2`)

| Gate | Result |
|---|---|
| `blood check` & `blood lint pkg/ examples/` | `ok: check`, `0` lint findings |
| `blood test --skip-tag display` | macOS **`275/275`** (`49` skipped), Linux **`254/254`** (`68` skipped), Windows **`243/243`** (`81` skipped), `0` failed, `0` refused |
| `blood test --seeds 0:64 -k property:` | **`63/63` passed** across Linux, macOS, and Windows (VM `std.Tape` shrinking fuzzers) |
| Standalone `--prove` kernels | **`59/59` at `0 checked`** (strict regex `'(^|[^0-9])0 checked([^0-9]|$)'` across Linux, macOS, Windows CI) |
| Native ASan suites | macOS **`64` tests** (`fletch_mac` `35`, `fletch_ios` `7`, `showcase` `14`, `nebula_drift` `1`, `nebula_core` `1`, `terra_bot` `1`, `terra_core` `4`, `terra_bot_web` `1`) + Linux Lavapipe/Xvfb/Weston **`42` tests** (`fletch_linux` `20`, `fletch_android` `12`, `nebula_drift` `1`, `nebula_core` `1`, `terra_bot` `1`, `terra_core` `4`, `terra_bot_web` `1`, X11 `1`, Wayland `1`) |
| Bare C23 / ObjC-ARC `-Wall -Wextra` | `5/5` syntax checks clean + `bridge.mjs` `--check` clean |
| Deterministic `hello_frame.main` | `128x96 RGBA8 draws=3 verts=760 png=1080B fnv1a=14484642444526898942` |
| Wasm32 `--release --opt z` | `fletch_web` `691,360 B` (`677,767 B` macOS `clang 23`), `nebula_drift_web` `194,702 B` (`190,392 B` macOS), `terra_bot_web` `420,881 B` (`410,341 B` macOS) — all **`0` imports**, `stable30=ok`, `helpers=ok` |
| Chrome 159 CDP (`verify_browser.mjs`, Metal Mac Mini) | **`16/16` strict-backend green** (`0` console/WebGPU/AudioWorklet errors, `15/15` PNGs visually verified: Modern GPU `215`/`209`, Retained `GpuMeshId` `25`/`25`, HDR Diorama `89`/`89`, Custom 3D GGX/CSM/WGSL `101`/`101`, Nebula `134`/`154`, Terra `293`/`314`, AudioWorklet `4096`) |

## Metal 2D Throughput — BunnyMark (`--release`, 3-slot warmed)

| Bunnies | Vertices | `step` | `per_quad` | `bulk` | `bulk` FPS | Raylib `v6.2` |
|---:|---:|---:|---:|---:|---:|---:|
| 50,000 | 200,000 | 0.138 ms | 2.733 ms | 2.199 ms | 454 | 4.49 ms (223 fps) |
| 100,000 | 400,000 | 0.299 ms | 4.664 ms | 4.048 ms | 247 | 7.64 ms (131 fps) |
| 250,000 | 1,000,000 | 0.832 ms | **10.702 ms** | **9.933 ms** | **100** | 16.86 ms (59 fps) |

## Pure-Blood Engine Subsystems (`FLETCH_BENCH_ENGINE=1` — 43 measured workloads across 39 sections)

All timed loops are warmed and include printed checksum sinks so LLVM cannot dead-code-eliminate work. The `Time` column reports the headline accelerated/primary phase; sub-phase timings (`hull500`, `mover`) appear in `Note`.

| Subsystem | Workload | Time | Note |
|---|---|---:|---|
| `Bvh3D.build_mesh` | 48×24 torus (`2,304` tris, `1,415` nodes) | 0.849 ms | flat iterative stack |
| `Bvh3D.raycast` | 2,000 rays vs 2,304-tri torus | **3.373 ms** | **22.50× speedup** vs `75.870 ms` |
| `fletch.cull_boxes` | 10,000 AABBs × 100 passes | **6.971 ms** | `0.070 ms`/10k pass |
| `ParticleEmitter2D.update` | 4,096 cap × 100 ticks | **1.214 ms** | `12.14 µs`/tick, zero alloc |
| `ParticleEmitter3D.update` | 4,096 cap × 100 ticks | **1.480 ms** | `14.80 µs`/tick, zero alloc |
| `skin_mesh_into` | 1,024 verts, 4-bone LBS × 200 | **16.231 ms** | `81.15 µs`/mesh |
| `blend_morph_targets_into` | 1,024 verts, 2 morphs × 200 | **2.042 ms** | `10.21 µs`/mesh |
| `Mixer.render_interleaved` | 8×3D voices + QOA, `48,128` frames | **1.972 ms** | **508.5× realtime** |
| `Mixer` (`Reverb`+`Chorus`+`SoftClip`) | 8-comb/4-AP + chorus + clip, `48,128` | **4.023 ms** | **249.3× realtime** |
| `InputReplay.to_bytes` | 1,000 frames (`44,020` B, N=200) | **0.012 ms** | `"FRPL"` v1 |
| `InputReplay.from_bytes` | 1,000 frames (`44,020` B, N=200) | **0.013 ms** | full bounds/NaN validation |
| `GridAStar.find_path` | 64×64 double-wall maze × 200 | **32.663 ms** | `0.163 ms`/search |
| `SpringVec3.step` + `ease` | 4,096 springs × 100 ticks | **8.850 ms** | `88.5 µs`/4,096 |
| `TileMap2D.move_and_slide` | 100,000 swept AABB moves | **1.773 ms** | `17.7 ns`/move |
| `PhysicsWorld2D.step` | 128 circles/boxes × 200 | **7.534 ms** | `37.7 µs`/step |
| `PhysicsWorld2D.step_broadphase` | 512 bodies × 100 (`SpatialGrid2D`) | **2.901 ms** | **9.26× speedup** (`3529/3529` parity) |
| `PhysicsWorld2D` + joints | 128 bodies + 128 joints × 200 | **7.864 ms** | `39.3 µs`/step |
| `step_sprite_animators` | 4,096 animators × 200 ticks | **6.465 ms** | `7.9 ns`/animator |
| `CharacterState3D.step` | 2,000 BVH capsule steps | **4.169 ms** | `2.08 µs`/step |
| `CharacterState3D.step_on_terrain` | 2,000 direct heightfield steps | **3.434 ms** | `1.72 µs`/step |
| `TransformGraph3D` | 4,096-node tree × 200 updates | **38.617 ms** | **`47.1 ns`/node** |
| `FlowField2D.build_from_goals` | 64×64 maze × 200 rebuilds | **12.106 ms** | **`60.5 µs`/rebuild** |
| `step_flock_2d` | 512 boids × 100 steps | **18.789 ms** | `187.9 µs`/tick |
| `TerrainField.raycast` | 64×64 (`8,192` tris) × 2,000 rays | **0.673 ms** | **`337 ns`/ray** |
| `solve_fabrik_3d` | 4-bone chain × 10,000 solves | **2.426 ms** | **`243 ns`/solve** |
| `ribbon3d_build_mesh_into` | 128-pt ribbon × 1,000 rebuilds | **3.521 ms** | **`3.52 µs`/rebuild** |
| `gen_prop_scatter` | 128 props × 500 rebuilds | **25.592 ms** | `51.2 µs`/rebuild |
| `decal_build_terrain_mesh_into` | 64 decals × 1,000 rebuilds | **45.351 ms** | `45.4 µs`/rebuild |
| `PhysicsWorld3D.step` (SAP) | 256 mixed bodies × 100 | **73.124 ms** | **1.93× speedup** (`55,648/55,648` parity) |
| `PhysicsWorld3D.step` (GJK+EPA) | 128 staggered Sphere/Box/Capsule/Hull + floor × 100 (35-step warmup) | **129.953 ms** | `1.300 ms`/step (`31,784` contacts) |
| `PhysicsWorld3D.step_on_terrain` | 64 mixed bodies × 100 | **7.852 ms** | `78.5 µs`/step |
| `PhysicsWorld3D` + joints | 64 bodies, 8×8-link chains × 100 | **12.298 ms** | `123.0 µs`/step |
| `blend_skeleton_poses_into` | 64-bone masked blend × 10,000 | **52.947 ms** | `5.29 µs`/blend |
| `simplify_mesh_3d` (QEM LOD) | 2,304 → 1,152 & → 576 (N=20 avg) | **5.002 ms** | exact 50%/25% targets |
| `Ragdoll3D` (`8×10` humanoids) | 80 limbs, 72 joints × 100 | **50.782 ms** | `0.508 ms`/step |
| `NavMesh3D` (`find_path_into`) | 32×32 terrain + obs (`932` polys) × 200 | **4.773 ms** | **`23.9 µs`/query** (`200/200` reached) |
| `Cloth3D` (XPBD + mesh) | 16×16 (`256` p, `1,378` c) × 100 | **47.925 ms** | `0.479 ms`/frame |
| `CollisionWorld3D` (mixed traces) | 256 rotated static + 32 dynamic (2k distinct rays, 500 distinct GJK-cast hulls, 200 movers) | **1.971 ms** | **11.10× speedup** (`655/655` parity, `hull500=3.043 ms` — **`58×` faster**, `7.60 µs`/mover) |
| `CollisionWorld2D` (mixed traces) | 256 static (incl. `Chain2D`/`TileGrid2D`) + 32 dyn (2k distinct rays, 500 distinct CA hulls, 500 movers) | **1.201 ms** | **28.02× speedup** (`902/902` parity, `hull500=0.615 ms`, `1.42 µs`/mover) |
| `world_synergy_3d_64x100` (unified world) | 64 staggered mixed dynamic bodies + 4 joints + mover + 3D particles + cloth + decals × 100 (10-step warmup) | **97.837 ms** | **`0.978 ms`/frame** (`body_c=10,474`, `world_c=5,859`, `sensor_ev=14`, `sink=869`) |
| `agx_tonemap_256x256_50` (CPU fallback) | 256×256 linear HDR `RGBA` → `RGBA8` AgX × 50 | **442.282 ms** | `8.85 ms`/frame CPU fallback (GPU runs in hardware shader) |
| `pbr_ggx_fog_4096_100` (CPU GGX + fog) | 4,096 verts × 100 (`GGX` + clearcoat + wrap-SSS + fog) | **20.432 ms** | `204.3 µs`/pass (`eval_pbr_ggx_fog_batch` `12/0` proved) |
| `ui_studio_virtual_list_100k_1000` (Studio UI) | 100k-row virtual range + `Rect` batch × 1,000 | **0.015 ms** | `14.8 ns`/pass (`built=25,000`, `ui_compute_virtual_row_rects` `5/0` proved) |

## Retained 3D GPU Meshes (`FLETCH_BENCH_GPUMESH=1`, Apple M1 Metal `--release`)

| Workload | Scene | `stream` | `retained` | FPS | Note |
|---|---|---:|---:|---:|---|
| `gpumesh_307k` | `256,000` static + `51,200` shadow = `307,200` tris/frame, `800×600` (both paths 3-slot warmed, parity asserted) | 1.367 ms | **1.176 ms** | **850** | **`1.16×` faster** (`stream_ck == ret_ck`) |

## All 59 Statically Proved Kernels (`0 checked`)

Blood's `--prove` pass is intraprocedural per function and runs standalone (never mixed with other flags):

```sh
blood profile fletch.nav3d_compute_poly_bounds --prove
blood profile fletch.cloth_xpbd_predict --prove
blood profile fletch.cloth_xpbd_solve_constraints --prove
blood profile fletch.cloth_solve_one_constraint --prove
blood profile fletch.gjk3d_support_index --prove
blood profile fletch.convex_hull_world_aabb --prove
blood profile fletch.epa_find_closest_face --prove
blood profile fletch.epa_vis_has_edge --prove
blood profile fletch.collision3d_bvh_ray_candidates --prove
blood profile fletch.collision3d_bvh_aabb_candidates --prove
blood profile fletch.collision3d_sap_pair_candidates --prove
blood profile fletch.collision2d_bvh_ray_candidates --prove
blood profile fletch.collision2d_bvh_aabb_candidates --prove
blood profile fletch.collision2d_sap_pair_candidates --prove
blood profile fletch.world3d_count_body_contacts --prove
blood profile fletch.validate_gpu_mesh_indices --prove
blood profile fletch.agx_tonemap_buffer --prove
blood profile fletch.eval_pbr_ggx_fog_batch --prove
blood profile fletch.ui_compute_virtual_row_rects --prove
blood profile fletch.meshopt_reconstruct_vertex_plane --prove
blood profile fletch.srgb_rgba8_to_linear_batch --prove
blood profile fletch.audio_apply_bus_gain_ramp_stereo --prove
```

Every kernel below is verified in `linux`, `macos`, and `windows` CI jobs against `'(^|[^0-9])0 checked([^0-9]|$)'`:

- **World & Nav (10):** `Bvh3D.raycast` (`36/0`), `GridAStar.find_path` (`36/0`), `FlowField2D.build_from_goals` (`122/0`), `step_flock_2d` (`22/0`), `terrain_build_grid_into` (`70/0`), `cull_terrain_chunks` (`5/0`), `terrain_collide_capsule_cells` (`43/0`), `gen_prop_scatter` (`8/0`), `decal_build_terrain_mesh_into` (`76/0`), `nav3d_compute_poly_bounds` (`11/0`).
- **Physics (17):** `PhysicsWorld2D.step` (`3/0`), `PhysicsWorld2D.step_broadphase` (`13/0`), `physics2d_integrate` (`11/0`), `physics2d_solve_and_correct` (`13/0`), `physics2d_narrowphase_brute` (`6/0`), `physics2d_solve_joints` (`17/0`), `physics3d_integrate` (`35/0`), `physics3d_sap_pairs` (`43/0`), `physics3d_solve_contacts` (`72/0`), `physics3d_solve_joints` (`10/0`), `solve_single_joint_vel` (`28/0`), `project_single_joint_pos` (`18/0`), `gjk3d_support_index` (`4/0`), `convex_hull_world_aabb` (`11/0`), `epa_find_closest_face` (`5/0`), `epa_vis_has_edge` (`3/0`), `world3d_count_body_contacts` (`15/0`).
- **Rendering & Anim (18):** `ParticleEmitter2D.update` (`9/0`), `skin_mesh_into` (`30/0`), `blend_morph_targets_into` (`12/0`), `cull_boxes` (`5/0`), `step_sprite_animators` (`5/0`), `TransformGraph3D.update_world_transforms` (`27/0`), `solve_fabrik_3d` (`67/0`), `trail2d_build_mesh_into` (`66/0`), `ribbon3d_build_mesh_into` (`50/0`), `blend_skeleton_poses_into` (`17/0`), `lod_accumulate_quadrics` (`19/0`), `validate_gpu_mesh_indices` (`3/0`), `agx_tonemap_buffer` (`18/0`), `eval_pbr_ggx_fog_batch` (`12/0`), `ui_compute_virtual_row_rects` (`5/0`), `meshopt_reconstruct_vertex_plane` (`8/0`), `srgb_rgba8_to_linear_batch` (`18/0`), `audio_apply_bus_gain_ramp_stereo` (`9/0`).
- **Cloth & Spatial (14):** `SpatialGrid2D.rebuild` (`58/0`), `SpatialGrid2D.query_pairs` (`36/0`), `SpatialGrid2D.query_active_pairs` (`40/0`), `SpatialGrid2D.query_aabb` (`25/0`), `SpatialGrid2D.query_radius` (`25/0`), `cloth_xpbd_predict` (`10/0`), `cloth_xpbd_solve_constraints` (`5/0`), `cloth_solve_one_constraint` (`6/0`), `collision3d_bvh_ray_candidates` (`16/0`), `collision3d_bvh_aabb_candidates` (`16/0`), `collision3d_sap_pair_candidates` (`9/0`), `collision2d_bvh_ray_candidates` (`16/0`), `collision2d_bvh_aabb_candidates` (`16/0`), `collision2d_sap_pair_candidates` (`9/0`).

## Reproduce Benchmarks Locally

```sh
blood build showcase.main --release -o /tmp/showcase_rel
FLETCH_BENCH_BUNNIES=250000 /tmp/showcase_rel
FLETCH_BENCH_ENGINE=1 /tmp/showcase_rel
FLETCH_BENCH_GPUMESH=1 /tmp/showcase_rel
rm -f /tmp/showcase_rel
```

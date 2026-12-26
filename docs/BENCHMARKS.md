# Fletch Benchmarks (Blood `0.0.22`)

Measured on `2026-12-25` (Section 1 at **M20B**, Sections 2 & 5 at **M44A–M58** — #36 `world_synergy_3d_64x100`, #41 `agx_tonemap_256x256_50`, #42 `pbr_ggx_fog_4096_100`, #43 `ui_studio_virtual_list_100k_1000`, unbiased `FLETCH_BENCH_GPUMESH=1`, Wasm32 re-check, Chrome 159 CDP `16/16`, and **`56/56`** proofs re-verified at **M58**; release LLVM `-O3`, ThinLTO where applicable).

## Environment

- **Machine:** Apple M1 (`arm64`, 8 cores, 16 GB RAM)
- **OS:** Darwin `27.3.0` (`xnu-13432.61.2~6/RELEASE_ARM64_T8103`)
- **Compiler:** `blood 0.0.22 (#609f4152, store vintage #97d9c993)`
- **GPU backend:** macOS Metal Offscreen (`800×600`, zero-mutex direct-to-Metal 2D ring staging fast path from `cf67498`, all 3 ring slots warmed prior to timing, 20 timed iterations per mode)

## 1. Metal 2D Throughput — BunnyMark (`--release`)

| Bunnies | Vertices | `step` (ms) | `per_quad` (ms) | `bulk` (ms) | `bulk` FPS | `cf67498` `per_quad` | `cf67498` `bulk` |
|---:|---:|---:|---:|---:|---:|---:|---:|
| 50,000 | 200,000 | 0.138 | 2.733 | 2.199 | 454 | — | — |
| 100,000 | 400,000 | 0.299 | 4.664 | 4.048 | 247 | — | — |
| 250,000 | 1,000,000 | 0.832 | **10.702** | **9.933** | **100** | 16.17 *(1-slot warmup)* | 10.83 *(1-slot warmup)* |

M18–M19 only warmed 1 of the 3 Metal ring slots, charging `per_quad` for 2 buffer-growth reallocations (~6.5 ms). Warming all 3 slots in M20B exposes the true zero-mutex throughput: **250,000 bunnies / 1M vertices in `9.933 ms` (`100 fps` bulk) and `10.702 ms` (`per_quad`)** — `1.70×` faster than official Raylib `v6.2` (`16.86 ms` / `59 fps`).

## 2. Pure-Blood CPU Engine Subsystems (`FLETCH_BENCH_ENGINE=1`, `--release`)

All timed loops include printed checksum sinks so LLVM cannot dead-code-eliminate work, with pre-timing warmups on BVH, particles, skin/morph, audio, physics (2D/3D/joints), terrain/IK/trails/scatter/decals, `blend_skeleton_poses_into`, QEM LOD (1 warm pass, `N=20` timed avg), `Ragdoll3D` (40-step touchdown warmup into ground contact), and #33 `physics3d_convex_capsule_128x100` (35-step touchdown warmup into staggered mixed-shape contact pile, `warm_contacts=2,804`). Particle emitters run `life_min=0.4 / life_max=1.2` with re-bursting to exercise swap-remove churn; `move_and_slide` bounces inside the 64×64 maze interior for `100,000` steps; `InputReplay` averages `200` encode/decode iterations.

| Subsystem | Workload | Time | Throughput / Note |
|---|---|---:|---|
| `Bvh3D.build_mesh` | 48×24 torus (`2,304` tris, `1,415` nodes) | 0.849 ms | Flat iterative stack, zero recursion |
| `Bvh3D.raycast` | 2,000 rays vs. 2,304-tri torus | **3.373 ms** | **22.50× speedup** vs. brute-force `75.870 ms` (`2000/2000` hits match, `warm=1,783`; `36/0` proved) |
| `fletch.cull_boxes` | 10,000 AABBs × 100 passes | **6.971 ms** | `0.070 ms` / 10k-box pass (`visible_sum=324,800`, `sink=35`) |
| `ParticleEmitter2D.update` | 4,096 cap × 100 ticks (active churn + swap-remove) | **1.214 ms** | `12.14 µs` / tick (`active=4096`, zero alloc) |
| `ParticleEmitter3D.update` | 4,096 cap × 100 ticks (active churn + swap-remove) | **1.480 ms** | `14.80 µs` / tick (`active=4096`, zero alloc) |
| `skin_mesh_into` | 1,024 verts, 4-bone LBS × 200 | **16.231 ms** | `81.15 µs` / mesh (per-joint cofactor `det < 0` + `normalize_or_zero` for mirrored bones; `30/0` proved) |
| `blend_morph_targets_into` | 1,024 verts, 2 morph targets × 200 | **2.042 ms** | `10.21 µs` / mesh (`sink=1,035`; `12/0` proved) |
| `Mixer.render_interleaved` | 8 spatial 3D voices + QOA streaming, `48,128` stereo frames | **1.972 ms** | **508.5× realtime** (`(48128/48)/1.9720`, `qoa_bytes=46,568`) |
| `InputReplay.to_bytes` | 1,000 frames (`44,020` B, N=200 avg) | **0.012 ms** | Little-endian `"FRPL"` v1 (`enc_sum=8,804,000`) |
| `InputReplay.from_bytes` | 1,000 frames (`44,020` B, N=200 avg) | **0.013 ms** | Full bounds/NaN/version validation (`dec_sum=200,000`) |
| `GridAStar.find_path` | 64×64 double-wall maze × 200 diagonal searches | **32.663 ms** | `0.163 ms` / search (`path_sum=15,800`, indexed binary heap; `36/0` proved) |
| `SpringVec3.step` + `ease` | 4,096 implicit-Euler springs × 100 ticks | **8.850 ms** | `88.5 µs` / 4,096 springs (`acc=11,857,648`) |
| `TileMap2D.move_and_slide` | 100,000 interior bouncing swept AABB moves | **1.773 ms** | `17.7 ns` / move (`hits=2,082`, `sink=43,415,280`) |
| `PhysicsWorld2D.step` | 128 dynamic circles & boxes × 200 steps | **7.534 ms** | `37.7 µs` / step (`28,528` contacts, zero alloc; `3/0` + factored helpers proved) |
| `Mixer` (`Reverb`+`Chorus`+`SoftClip`) | Freeverb 8-comb/4-AP + quadrature chorus + Padé clip, `48,128` frames | **4.023 ms** | **249.3× realtime** (zero alloc once armed, `sink=-1588`) |
| `PhysicsWorld2D.step_broadphase` | 512 dynamic circles & boxes × 100 steps | **2.901 ms** | **9.26× speedup** vs. `O(N²)` `26.851 ms` (`29.0 µs` / step; **`contacts=3529/3529` bit-for-bit parity** via `sort_contacts_within_body_a`; `13/0` proved) |
| `step_sprite_animators` | 4,096 animators × 200 ticks | **6.465 ms** | `32.3 µs` / 4,096 (`7.9 ns` / animator, intra-frame fast path; `5/0` proved) |
| `CharacterState3D.step` | 2,000 BVH-queried capsule steps | **4.169 ms** | `2.08 µs` / step (zero alloc direct `[u32; 64]` BVH traversal, `sink=77,244`) |
| `TransformGraph3D.update_world_transforms` | 4,096-node 4-ary tree × 200 root-dirty passes | **38.617 ms** | **`47.1 ns` / node** (`819,200` world matrices; `27/0` proved) |
| `FlowField2D.build_from_goals` | 64×64 double-wall maze × 200 rebuilds | **12.106 ms** | **`60.5 µs` / rebuild** (`797,600` reachable cells, `2.7×` faster than single A*; `122/0` proved) |
| `step_flock_2d` | 512 boids × 100 steps (`SpatialGrid2D` + `FlowField2D`) | **18.789 ms** | `187.9 µs` / tick (`467,504` interactions, zero alloc; `22/0` proved) |
| `PhysicsWorld2D` + joints | 128 bodies + 128 alternating distance/spring joints × 200 steps | **7.864 ms** | `39.3 µs` / step (`25,600` active steps, `physics2d_solve_joints` `17/0` proved) |
| `TerrainField.raycast` | 64×64 rolling heightfield (`8,192` tris) × 2,000 pre-built grazing DDA rays | **0.673 ms** | **`337 ns` / ray** (`2000/2000` hits, `sink=47,503`) |
| `solve_fabrik_3d` | 4-bone 3D chain × 10,000 warm-start tracking solves (coord sink) | **2.426 ms** | **`243 ns` / solve** (`10000/10000` reached, `sink=12,206`; `67/0` proved) |
| `ribbon3d_build_mesh_into` | 128-point camera-facing 3D ribbon × 1,000 rebuilds (aged taper + O(1) strided sink) | **3.521 ms** | **`3.52 µs` / rebuild** (`256,000` verts, `sink=3,682`; `50/0` proved) |
| `CharacterState3D.step_on_terrain` | 2,000 direct heightfield capsule steps (no BVH) | **3.434 ms** | **`1.72 µs` / step** (`sink=1,764`; `terrain_collide_capsule_cells` `43/0` proved) |
| `gen_prop_scatter` | 128 slope/spacing-filtered props × 500 rebuilds | **25.592 ms** | **`51.2 µs` / rebuild** (`64,000` placed, `sink=1,131`; `8/0` proved) |
| `decal_build_terrain_mesh_into` | 64 terrain-conforming 3×3 decals × 1,000 rebuilds | **45.351 ms** | **`45.4 µs` / rebuild** (`576,000` verts, `sink=2,702`; `76/0` proved) |
| `PhysicsWorld3D.step` (SAP) | 256 mixed spheres/OBBs + floor × 100 steps | **73.124 ms** | **1.93× speedup** vs. brute `141.057 ms` (`0.731 ms`/step; **`contacts=55648/55648` bit-for-bit parity**, `sink=507`; `35/0`+`43/0`+`72/0` proved) |
| `PhysicsWorld3D.step` (Capsule/Hull) | 128 staggered dynamic Sphere/Box/Capsule/ConvexHull (0.85 m spacing, tilts/vels) + floor × 100 steps | **129.953 ms** | **`1.300 ms` / step** (`warm_contacts=2,804`, `contacts=31,784`, `sink=625`; `gjk3d_support_index` `4/0`, `convex_hull_world_aabb` `11/0`, `epa_find_closest_face` `5/0`, `epa_vis_has_edge` `3/0` proved) |
| `PhysicsWorld3D.step_on_terrain` | 64 mixed spheres/OBBs tumbling on 64×64 heightfield × 100 | **7.852 ms** | **`78.5 µs` / step** (`contacts=4,343`, zero alloc, `sink=173`) |
| `PhysicsWorld3D` + joints | 64 bodies, 8 swinging 8-link mixed chains (`BallSocket`/`Hinge`/`Spring`/`Distance`, `64` joints) × 100 steps | **12.298 ms** | **`123.0 µs` / step** (`sink=215`; `physics3d_solve_joints` `10/0` + `solve_single_joint_vel` `28/0` + `project_single_joint_pos` `18/0` proved) |
| `blend_skeleton_poses_into` | 64-bone masked pose blend (varied antipodal quats + 10-lane sink) × 10,000 | **52.947 ms** | **`5.29 µs` / blend** (`82.7 ns`/bone, `sink=57,057`; `17/0` proved) |
| `simplify_mesh_3d` (QEM LOD) | Two `2,304`-tri torus passes (`-> 1,152` & `-> 576`), link-condition + dup-face guard + 13-neighbor weld + `f64` normals (`N=20` warmed avg) | **5.002 ms** | **Exact 50%/25% targets** (`tris=1152/576`, `sink=2,462`; `lod_accumulate_quadrics` `19/0` proved) |
| `Ragdoll3D` (`8×10` humanoids) | 8 articulated 10-limb humanoids (`80` limbs, `72` joints) + floor × 100 `PhysicsWorld3D.step` calls (40-step touchdown warmup; physics-step only) | **50.782 ms** | **`0.508 ms` / step** (`63.5 µs`/humanoid/step, `contacts=17,784`, `sink=406`) |
| `NavMesh3D` (`NavQuery3D.find_path_into`) | 32×32 rolling terrain + 2 central obstacle walls (`932` polys) × 200 distinct cross-map A* + SSFA funnel queries (3D ridge points) | **4.773 ms** | **`23.9 µs` / query** (`200/200` reached, `wp_sum=5,058`, `sink=14,003`; `nav3d_compute_poly_bounds` `11/0` proved) |
| `Cloth3D` (XPBD step + double-sided mesh) | 16×16 cloth patch (`256` particles, `1,378` constraints, wind + sphere collider + friction snapshot) × 100 frames + `build_mesh_into` | **47.925 ms** | **`0.479 ms` / frame** (`512` double-sided verts, `900` tris, `sink=526`; `cloth_xpbd_predict` `10/0` + `cloth_xpbd_solve_constraints` `5/0` + `cloth_solve_one_constraint` `6/0` proved) |
| `CollisionWorld3D` (`trace_ray`/`trace_hull`/mover) | 256 rotated static + 32 dynamic colliders (`2,000` distinct multi-angle rays BVH vs brute + `500` distinct capsule `trace_hull` + `200` `move_and_slide_capsule`, warmed, parity asserted) | **1.971 ms** | **11.10× speedup** vs. brute `21.879 ms` (`655/655` exact hit parity; `hull500=3.043 ms (372/500)` — **`58.08×` faster** than M47 `176.747 ms` via exact `f64` GJK-Raycast, `mover200=1.519 ms` = `7.60 µs`/step, `sink=4,013`; `collision3d_bvh_ray_candidates` `16/0`, `collision3d_bvh_aabb_candidates` `16/0`, `collision3d_sap_pair_candidates` `9/0` proved) |
| `CollisionWorld2D` (`trace_ray`/`trace_hull`/mover) | 256 static (Circle/OBB/Capsule/ConvexPoly + `Chain2D` + `TileGrid2D`) + 32 dynamic (`2,000` distinct multi-angle rays hitting `TileGrid2D` BVH vs brute + `500` distinct `trace_hull` + `500` `move_and_slide`, warmed, parity asserted) | **1.201 ms** | **28.02× speedup** vs. brute `33.653 ms` (`902/902` exact hit parity; `hull500=0.615 ms (482/500)`, `mover500=0.711 ms` = `1.42 µs`/step, `sink=6,377`; `collision2d_bvh_ray_candidates` `16/0`, `collision2d_bvh_aabb_candidates` `16/0`, `collision2d_sap_pair_candidates` `9/0` proved) |
| `world_synergy_3d_64x100` (M51 unified world) | 64 staggered mixed dynamic bodies + 4 joints (`step_with_collision` vs floor/close wood & ice pillars/ramp/adjacent ridged heightfield/live trigger crossings) + `CharacterState3D.step_in_world` + `ParticleEmitter3D.update_in_world` + `Cloth3D.step_in_world` + `spawn_decal_from_trace3d` × 100 (10-step warmup) | **97.837 ms** | **`0.978 ms` / frame** (`body_c=10,474`, `world_c=5,859`, `sensor_ev=14`, `sink=869`; `world3d_count_body_contacts` `15/0` proved) |
| `agx_tonemap_256x256_50` (M56 CPU fallback) | 256×256 linear HDR `RGBA` → `RGBA8` AgX filmic tonemapping (`log2` + 6-deg poly + 6× `pow`/px) × 50 frames | **442.282 ms** | **`8.85 ms` / frame** CPU fallback (`sink=8,450`; GPU runs in hardware shader; `agx_tonemap_buffer` `18/0` proved, `@budget(max_heap_allocs: 0)`) |
| `pbr_ggx_fog_4096_100` (M57 CPU GGX + fog) | 4,096 verts × 100 passes (`Cook-Torrance GGX` + clearcoat + wrap-SSS + distance/height fog) | **20.432 ms** | **`204.3 µs` / pass** (`sink=1,719`; `eval_pbr_ggx_fog_batch` `12/0` proved, `@budget(max_heap_allocs: 0)`) |
| `ui_studio_virtual_list_100k_1000` (M58 Studio UI) | 100,000-row virtual range + visible `Rect` batch (`25,000` rects built across `1,000` passes) | **0.015 ms** | **`14.8 ns` / pass** (`0.01475 ms`, `sink=520,000`; `ui_compute_virtual_row_rects` `5/0` proved, `@budget(max_heap_allocs: 0)`) |

### Retained 3D GPU Meshes (`FLETCH_BENCH_GPUMESH=1`, Apple M1 Metal `--release`)

| Workload | Scene | `stream` (ms) | `retained` (ms) | FPS | Speedup / Note |
|---|---|---:|---:|---:|---|
| `gpumesh_307k` (M55 unbiased) | `100×` `2,560`-tri torus static color + `20×` shadow pass (`256,000` static + `51,200` shadow = `307,200` tris/frame, `800×600`, both paths 3-slot warmed, 30 frames) | 1.367 ms | **1.176 ms** | **850** | **`1.16×` faster** (`stream_ck == ret_ck == 15187576802535352865`, `!last_frame_failed()`; `validate_gpu_mesh_indices` `3/0` proved) |

## 3. Wasm32 Release ThinLTO (`--release --opt z`)

| Artifact | Raw Size | Wasm Imports | Live Chrome 159 Audio / Render Check |
|---|---:|---:|---|
| `fletch_web-optz.wasm` | **691,360 B** *(`v0.1.0-beta.2` Linux `clang 18`; `677,767 B` macOS `clang 23`; full `GpuPassCanvas` + `R3-08` `Shader3D`, `0` imports)* | **0** | Strict backend (`v0.1.0-beta.2`, Metal Chrome 159): WebGPU `161`, WebGL2 `173`, Canvas2D `32`, Modern GPU WebGPU `215` / WebGL2 `209`, Retained `GpuMeshId` WebGPU `25` / WebGL2 `25`, HDR Diorama WebGPU `89` / WebGL2 `89`, **GGX/CSM/WGSL Diorama WebGPU `101` / WebGL2 `101`** (`ext3d=true csm=true c3d=2/3`) |
| `nebula_drift_web-optz.wasm` | **194,702 B** *(`v0.1.0-beta.2` Linux `clang 18`; `190,392 B` macOS `clang 23`; `GpuPassCanvasLite`, `-72.9%` from M18 `718,244 B`; `stable30=ok`)* | **0** | Strict backend (`v0.1.0-beta.2`, Metal Chrome 159): WebGPU `134`, WebGL2 `154`, `AudioWorklet` `4096` frames (`nebulaStarted=true`, `terraStarted=true`) |
| `terra_bot_web-optz.wasm` | **420,881 B** *(`v0.1.0-beta.2` Linux `clang 18`; `410,341 B` macOS `clang 23`; `GpuPassCanvasLite`, `st=800 B`, `stable30=ok`)* | **0** | Strict backend (`v0.1.0-beta.2`, Metal Chrome 159): WebGPU `293` (`toggleDiff=298316 reset=ok`), WebGL2 `314` (`toggleDiff=298093 reset=ok`) |

- *Historical reference (M24B Wasm32 frame timing, Node `v26.13.1`, 100 warmed frames at `640×480`, `GpuPassCanvas` + `export_m15_ext`):* `1.142 ms/frame` (`53,248 B` uploaded = `bg_tex` + `canyon_tex` only).

## 4. Static Loop & Bounds Proofs (`blood profile <fn> --prove`)

Blood's `--prove` pass is intraprocedural per function (`BirCfg`). Below are BOTH the outer driver harness proofs AND the real underlying engine kernel proofs verified at M69 / `v0.1.0-beta.2` (**`59/59` heavy kernels at `0 checked`**, strictly enforced across `linux`, `macos`, and `windows` CI via anchored regex `'(^|[^0-9])0 checked([^0-9]|$)'`).

### True Engine Kernels

| Kernel Function | Result | Checks |
|---|---|---:|
| `fletch.ParticleEmitter2D.update` | **`100.0%` loop-proved** | `9 proved, 0 checked` |
| `fletch.skin_mesh_into` | **`100.0%` loop-proved** | `30 proved, 0 checked` |
| `fletch.cull_boxes` | **`100.0%` loop-proved** | `5 proved, 0 checked` |
| `fletch.blend_morph_targets_into` | **`100.0%` loop-proved** | `12 proved, 0 checked` |
| `fletch.Bvh3D.raycast` | **`100.0%` loop-proved** | `36 proved, 0 checked` |
| `fletch.GridAStar.find_path` | **`100.0%` loop-proved** | `36 proved, 0 checked` |
| `fletch.PhysicsWorld2D.step` | **`100.0%` loop-proved** | `3 proved, 0 checked` |
| `fletch.PhysicsWorld2D.step_broadphase` | **`100.0%` loop-proved** | `13 proved, 0 checked` |
| `fletch.physics2d_integrate` | **`100.0%` loop-proved** | `11 proved, 0 checked` |
| `fletch.physics2d_solve_and_correct` | **`100.0%` loop-proved** | `13 proved, 0 checked` |
| `fletch.physics2d_narrowphase_brute` | **`100.0%` loop-proved** | `6 proved, 0 checked` |
| `fletch.SpatialGrid2D.rebuild` | **`100.0%` loop-proved** | `58 proved, 0 checked` |
| `fletch.SpatialGrid2D.query_pairs` | **`100.0%` loop-proved** | `36 proved, 0 checked` |
| `fletch.SpatialGrid2D.query_active_pairs` | **`100.0%` loop-proved** | `40 proved, 0 checked` |
| `fletch.SpatialGrid2D.query_aabb` | **`100.0%` loop-proved** *(M28A)* | `25 proved, 0 checked` |
| `fletch.SpatialGrid2D.query_radius` | **`100.0%` loop-proved** *(M28A)* | `25 proved, 0 checked` |
| `fletch.step_sprite_animators` | **`100.0%` loop-proved** | `5 proved, 0 checked` |
| `fletch.TransformGraph3D.update_world_transforms` | **`100.0%` loop-proved** *(M28A)* | `27 proved, 0 checked` |
| `fletch.FlowField2D.build_from_goals` | **`100.0%` loop-proved** *(M28A)* | `122 proved, 0 checked` |
| `fletch.step_flock_2d` | **`100.0%` loop-proved** *(M28A)* | `22 proved, 0 checked` |
| `fletch.physics2d_solve_joints` | **`100.0%` loop-proved** *(M28A)* | `17 proved, 0 checked` |
| `fletch.terrain_build_grid_into` | **`100.0%` loop-proved** *(M30A)* | `70 proved, 0 checked` |
| `fletch.cull_terrain_chunks` | **`100.0%` loop-proved** *(M30B CI)* | `5 proved, 0 checked` |
| `fletch.solve_fabrik_3d` | **`100.0%` loop-proved** *(M30A)* | `67 proved, 0 checked` |
| `fletch.trail2d_build_mesh_into` | **`100.0%` loop-proved** *(M30A)* | `66 proved, 0 checked` |
| `fletch.ribbon3d_build_mesh_into` | **`100.0%` loop-proved** *(M30A)* | `50 proved, 0 checked` |
| `fletch.terrain_collide_capsule_cells` | **`100.0%` loop-proved** *(M36A)* | `43 proved, 0 checked` |
| `fletch.gen_prop_scatter` | **`100.0%` loop-proved** *(M36A)* | `8 proved, 0 checked` |
| `fletch.decal_build_terrain_mesh_into` | **`100.0%` loop-proved** *(M36A)* | `76 proved, 0 checked` |
| `fletch.physics3d_integrate` | **`100.0%` loop-proved** *(M38A)* | `35 proved, 0 checked` |
| `fletch.physics3d_sap_pairs` | **`100.0%` loop-proved** *(M45)* | `43 proved, 0 checked` |
| `fletch.physics3d_solve_contacts` | **`100.0%` loop-proved** *(M38A)* | `72 proved, 0 checked` |
| `fletch.physics3d_solve_joints` | **`100.0%` loop-proved** *(M40A)* | `10 proved, 0 checked` |
| `fletch.solve_single_joint_vel` | **fully proved** *(M40A)* | `28 proved, 0 checked` |
| `fletch.project_single_joint_pos` | **fully proved** *(M40A)* | `18 proved, 0 checked` |
| `fletch.blend_skeleton_poses_into` | **`100.0%` loop-proved** *(M39)* | `17 proved, 0 checked` |
| `fletch.lod_accumulate_quadrics` | **`100.0%` loop-proved** *(M41)* | `19 proved, 0 checked` |
| `fletch.nav3d_compute_poly_bounds` | **`100.0%` loop-proved** *(M43)* | `11 proved, 0 checked` |
| `fletch.cloth_xpbd_predict` | **`100.0%` loop-proved** *(M44A)* | `10 proved, 0 checked` |
| `fletch.cloth_xpbd_solve_constraints` | **`100.0%` loop-proved** *(M44A)* | `5 proved, 0 checked` |
| `fletch.cloth_solve_one_constraint` | **fully proved** *(M44A)* | `6 proved, 0 checked` |
| `fletch.gjk3d_support_index` | **`100.0%` loop-proved** *(M46)* | `4 proved, 0 checked` |
| `fletch.convex_hull_world_aabb` | **`100.0%` loop-proved** *(M46, build-time + `query_aabb`)* | `11 proved, 0 checked` |
| `fletch.epa_find_closest_face` | **`100.0%` loop-proved** *(M46)* | `5 proved, 0 checked` |
| `fletch.epa_vis_has_edge` | **`100.0%` loop-proved** *(M46)* | `3 proved, 0 checked` |
| `fletch.collision3d_bvh_ray_candidates` | **`100.0%` loop-proved** *(M49A)* | `16 proved, 0 checked` |
| `fletch.collision3d_bvh_aabb_candidates` | **`100.0%` loop-proved** *(M49A)* | `16 proved, 0 checked` |
| `fletch.collision3d_sap_pair_candidates` | **`100.0%` loop-proved** *(M49A)* | `9 proved, 0 checked` |
| `fletch.collision2d_bvh_ray_candidates` | **`100.0%` loop-proved** *(M49B)* | `16 proved, 0 checked` |
| `fletch.collision2d_bvh_aabb_candidates` | **`100.0%` loop-proved** *(M49B)* | `16 proved, 0 checked` |
| `fletch.collision2d_sap_pair_candidates` | **`100.0%` loop-proved** *(M49B)* | `9 proved, 0 checked` |
| `fletch.world3d_count_body_contacts` | **`100.0%` loop-proved** *(M50)* | `15 proved, 0 checked` |
| `fletch.validate_gpu_mesh_indices` | **`100.0%` loop-proved** *(M54)* | `3 proved, 0 checked` |
| `fletch.agx_tonemap_buffer` | **`100.0%` loop-proved** *(M56)* | `18 proved, 0 checked` |
| `fletch.eval_pbr_ggx_fog_batch` | **`100.0%` loop-proved** *(M57)* | `12 proved, 0 checked` |
| `fletch.ui_compute_virtual_row_rects` | **`100.0%` loop-proved** *(M58)* | `5 proved, 0 checked` |
| `fletch.meshopt_reconstruct_vertex_plane` | **`100.0%` loop-proved** *(M59)* | `8 proved, 0 checked` |
| `fletch.srgb_rgba8_to_linear_batch` | **`100.0%` loop-proved** *(M60)* | `18 proved, 0 checked` |
| `fletch.audio_apply_bus_gain_ramp_stereo` | **`100.0%` loop-proved** *(M62)* | `9 proved, 0 checked` |
| `fletch.SpringVec3.step` | branch-free scalar | `0 proved, 0 checked` |
| `fletch.compute_spatial_params` | branch-free scalar | `0 proved, 0 checked` |

### Driver Harness Wrappers

| Entry Point | Result | Proved Checks |
|---|---|---:|
| `fletch.bvh_raycast_hot_bench` | `100.0%` loop-proved | `2 proved, 0 checked` |
| `fletch.particles_update_hot_bench` | `100.0%` loop-proved | `1 proved, 0 checked` |
| `fletch.skin_mesh_hot_bench` | `100.0%` loop-proved | `5 proved, 0 checked` |
| `fletch.spatial_mix_hot_bench` | `100.0%` loop-proved | `1 proved, 0 checked` |
| `fletch.morph_mesh_hot_bench` | `100.0%` loop-proved | `6 proved, 0 checked` |
| `fletch.frustum_cull_hot_bench` | `100.0%` loop-proved | `4 proved, 0 checked` |
| `fletch.tween_spring_hot_bench` | `100.0%` loop-proved | `1 proved, 0 checked` |
| `fletch.astar_hot_bench` | `100.0%` loop-proved | `2 proved, 0 checked` |

## Reproducible Commands

```bash
export PATH="$HOME/.blood/bin:/opt/homebrew/opt/llvm/bin:/opt/homebrew/opt/lld/bin:/opt/homebrew/bin:$PATH"
blood build showcase.main --release -o /tmp/showcase_rel
FLETCH_BENCH_BUNNIES=50000 /tmp/showcase_rel
FLETCH_BENCH_BUNNIES=100000 /tmp/showcase_rel
FLETCH_BENCH_BUNNIES=250000 /tmp/showcase_rel
FLETCH_BENCH_ENGINE=1 /tmp/showcase_rel
FLETCH_BENCH_GPUMESH=1 /tmp/showcase_rel

BLOOD_CC=clang BLOOD_WASM_LD=wasm-ld \
  blood build fletch_web_demo.root --target wasm32-unknown-unknown --emit cdylib --release --opt z -o /tmp/fletch_web-optz.wasm
BLOOD_CC=clang BLOOD_WASM_LD=wasm-ld \
  blood build nebula_drift_web.root --target wasm32-unknown-unknown --emit cdylib --release --opt z -o /tmp/nebula_drift_web-optz.wasm
BLOOD_CC=clang BLOOD_WASM_LD=wasm-ld \
  blood build terra_bot_web.root --target wasm32-unknown-unknown --emit cdylib --release --opt z -o /tmp/terra_bot_web-optz.wasm
node pkg/fletch_web/web/verify.mjs /tmp/fletch_web-optz.wasm --nebula /tmp/nebula_drift_web-optz.wasm --terra /tmp/terra_bot_web-optz.wasm
node pkg/fletch_web/web/verify_browser.mjs /tmp/fletch_web-optz.wasm --nebula /tmp/nebula_drift_web-optz.wasm --terra /tmp/terra_bot_web-optz.wasm /tmp

blood profile fletch.Bvh3D.raycast --prove
blood profile fletch.ParticleEmitter2D.update --prove
blood profile fletch.skin_mesh_into --prove
blood profile fletch.blend_morph_targets_into --prove
blood profile fletch.cull_boxes --prove
blood profile fletch.GridAStar.find_path --prove
blood profile fletch.PhysicsWorld2D.step --prove
blood profile fletch.PhysicsWorld2D.step_broadphase --prove
blood profile fletch.physics2d_integrate --prove
blood profile fletch.physics2d_solve_and_correct --prove
blood profile fletch.physics2d_narrowphase_brute --prove
blood profile fletch.SpatialGrid2D.rebuild --prove
blood profile fletch.SpatialGrid2D.query_pairs --prove
blood profile fletch.SpatialGrid2D.query_active_pairs --prove
blood profile fletch.SpatialGrid2D.query_aabb --prove
blood profile fletch.SpatialGrid2D.query_radius --prove
blood profile fletch.step_sprite_animators --prove
blood profile fletch.TransformGraph3D.update_world_transforms --prove
blood profile fletch.FlowField2D.build_from_goals --prove
blood profile fletch.step_flock_2d --prove
blood profile fletch.physics2d_solve_joints --prove
blood profile fletch.terrain_build_grid_into --prove
blood profile fletch.cull_terrain_chunks --prove
blood profile fletch.solve_fabrik_3d --prove
blood profile fletch.trail2d_build_mesh_into --prove
blood profile fletch.ribbon3d_build_mesh_into --prove
blood profile fletch.terrain_collide_capsule_cells --prove
blood profile fletch.gen_prop_scatter --prove
blood profile fletch.decal_build_terrain_mesh_into --prove
blood profile fletch.physics3d_integrate --prove
blood profile fletch.physics3d_sap_pairs --prove
blood profile fletch.physics3d_solve_contacts --prove
blood profile fletch.physics3d_solve_joints --prove
blood profile fletch.solve_single_joint_vel --prove
blood profile fletch.project_single_joint_pos --prove
blood profile fletch.blend_skeleton_poses_into --prove
blood profile fletch.lod_accumulate_quadrics --prove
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
```

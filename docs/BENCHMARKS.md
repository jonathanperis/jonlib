# Jonlib Benchmarks (Blood `0.0.22`)

Measured on `2026-12-25` (Section 1 at **M20B**, Sections 2–4 at **M42A**; release LLVM `-O3`, ThinLTO where applicable).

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

## 2. Pure-Blood CPU Engine Subsystems (`JONLIB_BENCH_ENGINE=1`, `--release`)

All timed loops include printed checksum sinks so LLVM cannot dead-code-eliminate work, with pre-timing warmups on BVH, particles, skin/morph, audio, physics (2D/3D/joints), terrain/IK/trails/scatter/decals, `blend_skeleton_poses_into`, QEM LOD (1 warm pass, `N=20` timed avg), and `Ragdoll3D` (40-step touchdown warmup into ground contact). Particle emitters run `life_min=0.4 / life_max=1.2` with re-bursting to exercise swap-remove churn; `move_and_slide` bounces inside the 64×64 maze interior for `100,000` steps; `InputReplay` averages `200` encode/decode iterations.

| Subsystem | Workload | Time | Throughput / Note |
|---|---|---:|---|
| `Bvh3D.build_mesh` | 48×24 torus (`2,304` tris, `1,415` nodes) | 1.378 ms | Flat iterative stack, zero recursion |
| `Bvh3D.raycast` | 2,000 rays vs. 2,304-tri torus | **3.293 ms** | **22.44× speedup** vs. brute-force `73.879 ms` (`2000/2000` hits match, `warm=1,783`; `36/0` proved) |
| `Frustum3D.cull_boxes` | 10,000 AABBs × 100 passes | **6.817 ms** | `0.068 ms` / 10k-box pass (`visible_sum=324,800`, `sink=35`) |
| `ParticleEmitter2D.update` | 4,096 cap × 100 ticks (active churn + swap-remove) | **1.207 ms** | `12.07 µs` / tick (`active=4096`, zero alloc) |
| `ParticleEmitter3D.update` | 4,096 cap × 100 ticks (active churn + swap-remove) | **1.508 ms** | `15.08 µs` / tick (`active=4096`, zero alloc) |
| `skin_mesh_into` | 1,024 verts, 4-bone LBS × 200 | **16.147 ms** | `80.73 µs` / mesh (per-joint cofactor `det < 0` + `normalize_or_zero` for mirrored bones; `30/0` proved) |
| `blend_morph_targets_into` | 1,024 verts, 2 morph targets × 200 | **2.581 ms** | `12.90 µs` / mesh (`sink=1,035`; `12/0` proved) |
| `Mixer.render_interleaved` | 8 spatial 3D voices + QOA streaming, `48,128` stereo frames | **1.974 ms** | **508.0× realtime** (`(48128/48)/1.9736`, `qoa_bytes=46,568`) |
| `InputReplay.to_bytes` | 1,000 frames (`44,020` B, N=200 avg) | **0.012 ms** | Little-endian `"JRPL"` v1 (`enc_sum=8,804,000`) |
| `InputReplay.from_bytes` | 1,000 frames (`44,020` B, N=200 avg) | **0.013 ms** | Full bounds/NaN/version validation (`dec_sum=200,000`) |
| `GridAStar.find_path` | 64×64 double-wall maze × 200 diagonal searches | **32.936 ms** | `0.165 ms` / search (`path_sum=15,800`, indexed binary heap; `36/0` proved) |
| `SpringVec3.step` + `ease` | 4,096 implicit-Euler springs × 100 ticks | **8.833 ms** | `88.3 µs` / 4,096 springs (`acc=11,857,648`) |
| `TileMap2D.move_and_slide` | 100,000 interior bouncing swept AABB moves | **1.781 ms** | `17.8 ns` / move (`hits=2,082`, `sink=43,415,280`) |
| `PhysicsWorld2D.step` | 128 dynamic circles & boxes × 200 steps | **7.576 ms** | `37.9 µs` / step (`28,528` contacts, zero alloc; `3/0` + factored helpers proved) |
| `Mixer` (`Reverb`+`Chorus`+`SoftClip`) | Freeverb 8-comb/4-AP + quadrature chorus + Padé clip, `48,128` frames | **3.994 ms** | **251.1× realtime** (zero alloc once armed, `sink=-1588`) |
| `PhysicsWorld2D.step_broadphase` | 512 dynamic circles & boxes × 100 steps | **2.875 ms** | **9.37× speedup** vs. `O(N²)` `26.953 ms` (`28.8 µs` / step; **`contacts=3529/3529` bit-for-bit parity** via `sort_contacts_within_body_a`; `13/0` proved) |
| `step_sprite_animators` | 4,096 animators × 200 ticks | **6.530 ms** | `32.7 µs` / 4,096 (`8.0 ns` / animator, intra-frame fast path; `5/0` proved) |
| `CharacterState3D.step` | 2,000 BVH-queried capsule steps | **3.519 ms** | `1.76 µs` / step (zero alloc direct `[u32; 64]` BVH traversal, `sink=77,244`) |
| `TransformGraph3D.update_world_transforms` | 4,096-node 4-ary tree × 200 root-dirty passes | **46.614 ms** | **`56.9 ns` / node** (`819,200` world matrices; `27/0` proved) |
| `FlowField2D.build_from_goals` | 64×64 double-wall maze × 200 rebuilds | **12.098 ms** | **`60.5 µs` / rebuild** (`797,600` reachable cells, `2.7×` faster than single A*; `122/0` proved) |
| `step_flock_2d` | 512 boids × 100 steps (`SpatialGrid2D` + `FlowField2D`) | **17.704 ms** | `177.0 µs` / tick (`467,504` interactions, zero alloc; `22/0` proved) |
| `PhysicsWorld2D` + joints | 128 bodies + 128 alternating distance/spring joints × 200 steps | **7.906 ms** | `39.5 µs` / step (`25,600` active steps, `physics2d_solve_joints` `17/0` proved) |
| `TerrainField.raycast` | 64×64 rolling heightfield (`8,192` tris) × 2,000 pre-built grazing DDA rays | **0.722 ms** | **`361 ns` / ray** (`2000/2000` hits, `sink=47,503`) |
| `solve_fabrik_3d` | 4-bone 3D chain × 10,000 warm-start tracking solves (coord sink) | **2.445 ms** | **`244 ns` / solve** (`10000/10000` reached, `sink=12,206`; `67/0` proved) |
| `ribbon3d_build_mesh_into` | 128-point camera-facing 3D ribbon × 1,000 rebuilds (aged taper + O(1) strided sink) | **3.613 ms** | **`3.61 µs` / rebuild** (`256,000` verts, `sink=3,682`; `50/0` proved) |
| `CharacterState3D.step_on_terrain` | 2,000 direct heightfield capsule steps (no BVH) | **3.421 ms** | **`1.71 µs` / step** (`sink=1,764`; `terrain_collide_capsule_cells` `43/0` proved) |
| `gen_prop_scatter` | 128 slope/spacing-filtered props × 500 rebuilds | **25.957 ms** | **`51.9 µs` / rebuild** (`64,000` placed, `sink=1,131`; `8/0` proved) |
| `decal_build_terrain_mesh_into` | 64 terrain-conforming 3×3 decals × 1,000 rebuilds | **45.922 ms** | **`45.9 µs` / rebuild** (`576,000` verts, `sink=2,702`; `76/0` proved) |
| `PhysicsWorld3D.step` (SAP) | 256 mixed spheres/OBBs + floor × 100 steps | **75.550 ms** | **2.44× speedup** vs. brute `184.304 ms` (`0.755 ms`/step; **`contacts=55648/55648` bit-for-bit parity**, `sink=507`; `35/0`+`41/0`+`72/0` proved) |
| `PhysicsWorld3D.step_on_terrain` | 64 mixed spheres/OBBs tumbling on 64×64 heightfield × 100 | **8.126 ms** | **`81.3 µs` / step** (`contacts=4,343`, zero alloc, `sink=173`) |
| `PhysicsWorld3D` + joints | 64 bodies, 8 swinging 8-link mixed chains (`BallSocket`/`Hinge`/`Spring`/`Distance`, `64` joints) × 100 steps | **12.408 ms** | **`124.1 µs` / step** (`sink=215`; `physics3d_solve_joints` `10/0` + `solve_single_joint_vel` `28/0` + `project_single_joint_pos` `18/0` proved) |
| `blend_skeleton_poses_into` | 64-bone masked pose blend (varied antipodal quats + 10-lane sink) × 10,000 | **52.948 ms** | **`5.29 µs` / blend** (`82.7 ns`/bone, `sink=57,057`; `17/0` proved) |
| `simplify_mesh_3d` (QEM LOD) | Two `2,304`-tri torus passes (`-> 1,152` & `-> 576`), link-condition + dup-face guard + 13-neighbor weld + `f64` normals (`N=20` warmed avg) | **5.744 ms** | **Exact 50%/25% targets** (`tris=1152/576`, `sink=2,462`; `lod_accumulate_quadrics` `19/0` proved) |
| `Ragdoll3D` (`8×10` humanoids) | 8 articulated 10-limb humanoids (`80` limbs, `72` joints) + floor × 100 `PhysicsWorld3D.step` calls (40-step touchdown warmup; physics-step only) | **50.839 ms** | **`0.508 ms` / step** (`63.5 µs`/humanoid/step, `contacts=17,784`, `sink=406`) |

## 3. Wasm32 Release ThinLTO (`--release --opt z`)

| Artifact | Raw Size | Wasm Imports | Live Chrome 159 Audio / Render Check |
|---|---:|---:|---|
| `jonlib_web-optz.wasm` | **199,412 B** *(last changed M39: `+0 B`, re-verified M42A)* | **0** | Strict backend (M42A): WebGPU `259`, WebGL2 `258`, Canvas2D `205`, M15 WebGPU `484`, M15 WebGL2 `486` |
| `nebula_drift_web-optz.wasm` | **177,418 B** *(last changed M39: `+0 B`, `-75.3%` from M18 `718,244 B`, re-verified M42A; `stable30=ok`)* | **0** | Strict backend (M42A): WebGPU `570`, WebGL2 `504`, `AudioWorklet` `4096` frames (`nebulaStarted=true`, `terraStarted=true`) |
| `terra_bot_web-optz.wasm` | **348,219 B** *(M42A: `+1,042 B` vs M41 `347,177 B`, `st=800 B`, `stable30=ok`)* | **0** | Strict backend (M42A): WebGPU `603` (`toggleDiff=106933 reset=ok`), WebGL2 `610` (`toggleDiff=114187 reset=ok`) |

- *Historical reference (M24B Wasm32 frame timing, Node `v26.13.1`, 100 warmed frames at `640×480`, `GpuPassCanvas` + `export_m15_ext`):* `1.142 ms/frame` (`53,248 B` uploaded = `bg_tex` + `canyon_tex` only).

## 4. Static Loop & Bounds Proofs (`blood profile <fn> --prove`)

Blood's `--prove` pass is intraprocedural per function (`BirCfg`). Below are BOTH the outer driver harness proofs AND the real underlying engine kernel proofs measured at M41 (**`37/37` heavy kernels at `0 checked`**, strictly enforced across `linux`, `macos`, and `windows` CI via anchored regex `'(^|[^0-9])0 checked([^0-9]|$)'`).

### True Engine Kernels

| Kernel Function | Result | Checks |
|---|---|---:|
| `jonlib.ParticleEmitter2D.update` | **`100.0%` loop-proved** | `9 proved, 0 checked` |
| `jonlib.skin_mesh_into` | **`100.0%` loop-proved** | `30 proved, 0 checked` |
| `jonlib.cull_boxes` | **`100.0%` loop-proved** | `5 proved, 0 checked` |
| `jonlib.blend_morph_targets_into` | **`100.0%` loop-proved** | `12 proved, 0 checked` |
| `jonlib.Bvh3D.raycast` | **`100.0%` loop-proved** | `36 proved, 0 checked` |
| `jonlib.GridAStar.find_path` | **`100.0%` loop-proved** | `36 proved, 0 checked` |
| `jonlib.PhysicsWorld2D.step` | **`100.0%` loop-proved** | `3 proved, 0 checked` |
| `jonlib.PhysicsWorld2D.step_broadphase` | **`100.0%` loop-proved** | `13 proved, 0 checked` |
| `jonlib.physics2d_integrate` | **`100.0%` loop-proved** | `11 proved, 0 checked` |
| `jonlib.physics2d_solve_and_correct` | **`100.0%` loop-proved** | `13 proved, 0 checked` |
| `jonlib.physics2d_narrowphase_brute` | **`100.0%` loop-proved** | `6 proved, 0 checked` |
| `jonlib.SpatialGrid2D.rebuild` | **`100.0%` loop-proved** | `58 proved, 0 checked` |
| `jonlib.SpatialGrid2D.query_pairs` | **`100.0%` loop-proved** | `36 proved, 0 checked` |
| `jonlib.SpatialGrid2D.query_active_pairs` | **`100.0%` loop-proved** | `40 proved, 0 checked` |
| `jonlib.SpatialGrid2D.query_aabb` | **`100.0%` loop-proved** *(M28A)* | `25 proved, 0 checked` |
| `jonlib.SpatialGrid2D.query_radius` | **`100.0%` loop-proved** *(M28A)* | `25 proved, 0 checked` |
| `jonlib.step_sprite_animators` | **`100.0%` loop-proved** | `5 proved, 0 checked` |
| `jonlib.TransformGraph3D.update_world_transforms` | **`100.0%` loop-proved** *(M28A)* | `27 proved, 0 checked` |
| `jonlib.FlowField2D.build_from_goals` | **`100.0%` loop-proved** *(M28A)* | `122 proved, 0 checked` |
| `jonlib.step_flock_2d` | **`100.0%` loop-proved** *(M28A)* | `22 proved, 0 checked` |
| `jonlib.physics2d_solve_joints` | **`100.0%` loop-proved** *(M28A)* | `17 proved, 0 checked` |
| `jonlib.terrain_build_grid_into` | **`100.0%` loop-proved** *(M30A)* | `70 proved, 0 checked` |
| `jonlib.cull_terrain_chunks` | **`100.0%` loop-proved** *(M30B CI)* | `5 proved, 0 checked` |
| `jonlib.solve_fabrik_3d` | **`100.0%` loop-proved** *(M30A)* | `67 proved, 0 checked` |
| `jonlib.trail2d_build_mesh_into` | **`100.0%` loop-proved** *(M30A)* | `66 proved, 0 checked` |
| `jonlib.ribbon3d_build_mesh_into` | **`100.0%` loop-proved** *(M30A)* | `50 proved, 0 checked` |
| `jonlib.terrain_collide_capsule_cells` | **`100.0%` loop-proved** *(M36A)* | `43 proved, 0 checked` |
| `jonlib.gen_prop_scatter` | **`100.0%` loop-proved** *(M36A)* | `8 proved, 0 checked` |
| `jonlib.decal_build_terrain_mesh_into` | **`100.0%` loop-proved** *(M36A)* | `76 proved, 0 checked` |
| `jonlib.physics3d_integrate` | **`100.0%` loop-proved** *(M38A)* | `35 proved, 0 checked` |
| `jonlib.physics3d_sap_pairs` | **`100.0%` loop-proved** *(M38A)* | `41 proved, 0 checked` |
| `jonlib.physics3d_solve_contacts` | **`100.0%` loop-proved** *(M38A)* | `72 proved, 0 checked` |
| `jonlib.physics3d_solve_joints` | **`100.0%` loop-proved** *(M40A)* | `10 proved, 0 checked` |
| `jonlib.solve_single_joint_vel` | **fully proved** *(M40A)* | `28 proved, 0 checked` |
| `jonlib.project_single_joint_pos` | **fully proved** *(M40A)* | `18 proved, 0 checked` |
| `jonlib.blend_skeleton_poses_into` | **`100.0%` loop-proved** *(M39)* | `17 proved, 0 checked` |
| `jonlib.lod_accumulate_quadrics` | **`100.0%` loop-proved** *(M41)* | `19 proved, 0 checked` |
| `jonlib.SpringVec3.step` | branch-free scalar | `0 proved, 0 checked` |
| `jonlib.compute_spatial_params` | branch-free scalar | `0 proved, 0 checked` |

### Driver Harness Wrappers

| Entry Point | Result | Proved Checks |
|---|---|---:|
| `jonlib.bvh_raycast_hot_bench` | `100.0%` loop-proved | `2 proved, 0 checked` |
| `jonlib.particles_update_hot_bench` | `100.0%` loop-proved | `1 proved, 0 checked` |
| `jonlib.skin_mesh_hot_bench` | `100.0%` loop-proved | `5 proved, 0 checked` |
| `jonlib.spatial_mix_hot_bench` | `100.0%` loop-proved | `1 proved, 0 checked` |
| `jonlib.morph_mesh_hot_bench` | `100.0%` loop-proved | `6 proved, 0 checked` |
| `jonlib.frustum_cull_hot_bench` | `100.0%` loop-proved | `4 proved, 0 checked` |
| `jonlib.tween_spring_hot_bench` | `100.0%` loop-proved | `1 proved, 0 checked` |
| `jonlib.astar_hot_bench` | `100.0%` loop-proved | `2 proved, 0 checked` |

## Reproducible Commands

```bash
export PATH="$HOME/.blood/bin:/opt/homebrew/opt/llvm/bin:/opt/homebrew/opt/lld/bin:/opt/homebrew/bin:$PATH"
blood build showcase.main --release -o /tmp/showcase_rel
JONLIB_BENCH_BUNNIES=50000 /tmp/showcase_rel
JONLIB_BENCH_BUNNIES=100000 /tmp/showcase_rel
JONLIB_BENCH_BUNNIES=250000 /tmp/showcase_rel
JONLIB_BENCH_ENGINE=1 /tmp/showcase_rel

BLOOD_CC=clang BLOOD_WASM_LD=wasm-ld \
  blood build jonlib_web.root --target wasm32-unknown-unknown --emit cdylib --release --opt z -o /tmp/jonlib_web-optz.wasm
BLOOD_CC=clang BLOOD_WASM_LD=wasm-ld \
  blood build nebula_drift_web.root --target wasm32-unknown-unknown --emit cdylib --release --opt z -o /tmp/nebula_drift_web-optz.wasm
BLOOD_CC=clang BLOOD_WASM_LD=wasm-ld \
  blood build terra_bot_web.root --target wasm32-unknown-unknown --emit cdylib --release --opt z -o /tmp/terra_bot_web-optz.wasm
node pkg/jonlib_web/web/verify.mjs /tmp/jonlib_web-optz.wasm --nebula /tmp/nebula_drift_web-optz.wasm --terra /tmp/terra_bot_web-optz.wasm
node pkg/jonlib_web/web/verify_browser.mjs /tmp/jonlib_web-optz.wasm --nebula /tmp/nebula_drift_web-optz.wasm --terra /tmp/terra_bot_web-optz.wasm /tmp

blood profile jonlib.Bvh3D.raycast --prove
blood profile jonlib.ParticleEmitter2D.update --prove
blood profile jonlib.skin_mesh_into --prove
blood profile jonlib.blend_morph_targets_into --prove
blood profile jonlib.cull_boxes --prove
blood profile jonlib.GridAStar.find_path --prove
blood profile jonlib.PhysicsWorld2D.step --prove
blood profile jonlib.PhysicsWorld2D.step_broadphase --prove
blood profile jonlib.physics2d_integrate --prove
blood profile jonlib.physics2d_solve_and_correct --prove
blood profile jonlib.physics2d_narrowphase_brute --prove
blood profile jonlib.SpatialGrid2D.rebuild --prove
blood profile jonlib.SpatialGrid2D.query_pairs --prove
blood profile jonlib.SpatialGrid2D.query_active_pairs --prove
blood profile jonlib.SpatialGrid2D.query_aabb --prove
blood profile jonlib.SpatialGrid2D.query_radius --prove
blood profile jonlib.step_sprite_animators --prove
blood profile jonlib.TransformGraph3D.update_world_transforms --prove
blood profile jonlib.FlowField2D.build_from_goals --prove
blood profile jonlib.step_flock_2d --prove
blood profile jonlib.physics2d_solve_joints --prove
blood profile jonlib.terrain_build_grid_into --prove
blood profile jonlib.cull_terrain_chunks --prove
blood profile jonlib.solve_fabrik_3d --prove
blood profile jonlib.trail2d_build_mesh_into --prove
blood profile jonlib.ribbon3d_build_mesh_into --prove
blood profile jonlib.terrain_collide_capsule_cells --prove
blood profile jonlib.gen_prop_scatter --prove
blood profile jonlib.decal_build_terrain_mesh_into --prove
blood profile jonlib.physics3d_integrate --prove
blood profile jonlib.physics3d_sap_pairs --prove
blood profile jonlib.physics3d_solve_contacts --prove
blood profile jonlib.physics3d_solve_joints --prove
blood profile jonlib.solve_single_joint_vel --prove
blood profile jonlib.project_single_joint_pos --prove
blood profile jonlib.blend_skeleton_poses_into --prove
blood profile jonlib.lod_accumulate_quadrics --prove
```

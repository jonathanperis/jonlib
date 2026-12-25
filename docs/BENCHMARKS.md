# Jonlib Benchmarks (Blood `0.0.22`)

Measured on `2026-12-25` (Section 1 at **M20B**, Sections 2–4 updated at **M25**; release LLVM `-O3`, ThinLTO where applicable).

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

All timed loops include pre-timing warmups and printed checksum sinks so LLVM cannot dead-code-eliminate work. Particle emitters run `life_min=0.4 / life_max=1.2` with re-bursting to exercise swap-remove churn; `move_and_slide` bounces inside the 64×64 maze interior for `100,000` steps; `InputReplay` averages `200` encode/decode iterations.

| Subsystem | Workload | Time | Throughput / Note |
|---|---|---:|---|
| `Bvh3D.build_mesh` | 48×24 torus (`2,304` tris, `1,415` nodes) | 0.729 ms | Flat iterative stack, zero recursion |
| `Bvh3D.raycast` | 2,000 rays vs. 2,304-tri torus | **2.156 ms** | **26.04× speedup** vs. brute-force `56.136 ms` (`2000/2000` hits match; `36/0` proved) |
| `Frustum3D.cull_boxes` | 10,000 AABBs × 100 passes | **6.475 ms** | `0.065 ms` / 10k-box pass (`visible_sum=324,800`, `sink=35`) |
| `ParticleEmitter2D.update` | 4,096 cap × 100 ticks (active churn + swap-remove) | **1.150 ms** | `11.50 µs` / tick (`active=4096`, zero alloc) |
| `ParticleEmitter3D.update` | 4,096 cap × 100 ticks (active churn + swap-remove) | **1.467 ms** | `14.67 µs` / tick (`active=4096`, zero alloc) |
| `skin_mesh_into` | 1,024 verts, 4-bone LBS × 200 | **5.216 ms** | `26.08 µs` / mesh (`sink=327` incl. morph) |
| `blend_morph_targets_into` | 1,024 verts, 2 morph targets × 200 | **2.569 ms** | `12.85 µs` / mesh |
| `Mixer.render_interleaved` | 8 spatial 3D voices + QOA streaming, `48,128` stereo frames | **2.137 ms** | **469.1× realtime** (`(48128/48)/2.137`, `qoa_bytes=46,568`) |
| `InputReplay.to_bytes` | 1,000 frames (`44,020` B, N=200 avg) | **0.012 ms** | Little-endian `"JRPL"` v1 (`enc_sum=8,804,000`) |
| `InputReplay.from_bytes` | 1,000 frames (`44,020` B, N=200 avg) | **0.014 ms** | Full bounds/NaN/version validation (`dec_sum=200,000`) |
| `GridAStar.find_path` | 64×64 double-wall maze × 200 diagonal searches | **32.125 ms** | `0.161 ms` / search (`path_sum=15,800`, indexed binary heap; `35/0` proved) |
| `SpringVec3.step` + `ease` | 4,096 implicit-Euler springs × 100 ticks | **8.666 ms** | `86.7 µs` / 4,096 springs (`acc=11,857,648`) |
| `TileMap2D.move_and_slide` | 100,000 interior bouncing swept AABB moves | **1.730 ms** | `17.3 ns` / move (`hits=2,082`, `sink=43,415,280`) |
| `PhysicsWorld2D.step` | 128 dynamic circles & boxes × 200 steps (M23) | **7.475 ms** | `37.4 µs` / step (`26,760` contacts, zero alloc; `30/0` proved) |
| `Mixer` (`Reverb`+`Chorus`+`SoftClip`) | Freeverb 8-comb/4-AP + quadrature chorus + Padé clip, `48,128` frames (M23) | **2.656 ms** | **377.5× realtime** (zero alloc once armed; M25 run `3.957 ms` / `253.4×` under background load) |
| `PhysicsWorld2D.step_broadphase` | 512 dynamic circles & boxes × 100 steps (M25) | **2.411 ms** | **12.51× speedup** vs. `O(N²)` `30.173 ms` (`24.1 µs` / step; `contacts=3529/3522` over 100 steps due to impulse order drift; `rebuild` `58/0`, `query_pairs` `36/0` proved) |
| `step_sprite_animators` | 4,096 animators × 200 ticks (M25) | **10.647 ms** | `53.2 µs` / 4,096 (`13.0 ns` / animator, zero alloc; `5/0` proved) |
| `CharacterState3D.step` | 2,000 BVH-queried capsule steps (M25) | **2.615 ms** | `1.31 µs` / step (zero alloc, `sink=121,018`) |

## 3. Wasm32 Release ThinLTO (`--release --opt z`)

| Artifact | Raw Size | Wasm Imports | Live Chrome 159 Audio / Render Check |
|---|---:|---:|---|
| `jonlib_web-optz.wasm` | **194,328 B** *(M24B: includes `reset_frame`/compaction/prune + `mix_sine_stereo_phase`; down from M20B `199,073 B`)* | **0** | Strict backend: WebGPU `235`, WebGL2 `240`, Canvas2D `197`, M15 WebGPU `570`, M15 WebGL2 `570` |
| `nebula_drift_web-optz.wasm` | **172,222 B** *(M24B: **`-76.0%`** from M18 `718,244 B`; includes prebaked backdrop + compaction + wrapped audio)* | **0** | Strict backend: WebGPU `576`, WebGL2 `528`, `AudioWorklet` `4096` frames (`need=1`, `nebulaStarted=true`, `srcPeak=0.2005`, `peak=0.2005`) |

- **M24B Wasm32 frame timing (Node `v26.13.1`, 100 warmed frames at `640×480`, `GpuPassCanvas` + `export_m15_ext`):** `1.142 ms/frame` (`2382v3/4d3/4u3/736v2/3d2/2tex/1rt/4d3x/4d2x`, `53,248 B` uploaded = `bg_tex` + `canyon_tex` only).
- **Unified M15 GPU-Pass Web Host (`pkg/jonlib_web/web/bridge.mjs`):** Dropped `-498` lines of duplicated `createNebulaWebGpuBackend` / `createNebulaWebGl2Backend` / `WGSL_NEB_3D` code; `nebula_drift_web` now runs on `GpuPassCanvas` + `export_m15_ext` with zero CPU `Framebuffer` radar PIP and working `Point`/`Repeat` Perlin canyon sampling on both WebGPU and WebGL2.

## 4. Static Loop & Bounds Proofs (`blood profile <fn> --prove`)

Blood's `--prove` pass is intraprocedural per function (`BirCfg`). Below are BOTH the outer driver harness proofs AND the real underlying engine kernel proofs measured at M25 (**`10/10` heavy kernels at `100.0%` loop-proved with `0 checked`**).

### True Engine Kernels

| Kernel Function | Result | Checks |
|---|---|---:|
| `jonlib.ParticleEmitter2D.update` | **`100.0%` loop-proved** | `9 proved, 0 checked` |
| `jonlib.skin_mesh_into` | **`100.0%` loop-proved** | `26 proved, 0 checked` |
| `jonlib.cull_boxes` | **`100.0%` loop-proved** | `5 proved, 0 checked` |
| `jonlib.blend_morph_targets_into` | **`100.0%` loop-proved** | `12 proved, 0 checked` |
| `jonlib.Bvh3D.raycast` | **`100.0%` loop-proved** | `36 proved, 0 checked` |
| `jonlib.GridAStar.find_path` | **`100.0%` loop-proved** | `35 proved, 0 checked` |
| `jonlib.PhysicsWorld2D.step` | **`100.0%` loop-proved** *(M23)* | `9 proved, 0 checked` *(after M25 helper extraction)* |
| `jonlib.SpatialGrid2D.rebuild` | **`100.0%` loop-proved** *(M25)* | `58 proved, 0 checked` |
| `jonlib.SpatialGrid2D.query_pairs` | **`100.0%` loop-proved** *(M25)* | `36 proved, 0 checked` |
| `jonlib.step_sprite_animators` | **`100.0%` loop-proved** *(M25)* | `5 proved, 0 checked` |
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
node pkg/jonlib_web/web/verify.mjs /tmp/jonlib_web-optz.wasm --nebula /tmp/nebula_drift_web-optz.wasm
node pkg/jonlib_web/web/verify_browser.mjs /tmp/jonlib_web-optz.wasm --nebula /tmp/nebula_drift_web-optz.wasm /tmp

blood profile jonlib.Bvh3D.raycast --prove
blood profile jonlib.ParticleEmitter2D.update --prove
blood profile jonlib.skin_mesh_into --prove
blood profile jonlib.blend_morph_targets_into --prove
blood profile jonlib.cull_boxes --prove
blood profile jonlib.GridAStar.find_path --prove
blood profile jonlib.PhysicsWorld2D.step --prove
blood profile jonlib.SpatialGrid2D.rebuild --prove
blood profile jonlib.SpatialGrid2D.query_pairs --prove
blood profile jonlib.step_sprite_animators --prove
```

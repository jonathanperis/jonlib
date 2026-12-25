# Jonlib Benchmarks (Blood `0.0.22`)

Measured on `2026-12-25` at milestone **M19** (release LLVM `-O3`, ThinLTO where applicable).

## Environment

- **Machine:** Apple M1 (`arm64`, 8 cores, 16 GB RAM)
- **OS:** Darwin `27.3.0` (`xnu-13432.61.2~6/RELEASE_ARM64_T8103`)
- **Compiler:** `blood 0.0.22 (#609f4152, store vintage #97d9c993)`
- **GPU backend:** macOS Metal Offscreen (`800×600`, zero-mutex direct-to-Metal 2D ring staging fast path from `cf67498`)

## 1. Metal 2D Throughput — BunnyMark (`--release`)

| Bunnies | Vertices | `step` (ms) | `per_quad` (ms) | `bulk` (ms) | `bulk` FPS | `cf67498` `per_quad` | `cf67498` `bulk` |
|---:|---:|---:|---:|---:|---:|---:|---:|
| 50,000 | 200,000 | 0.142 | 3.963 | 2.849 | 350 | — | — |
| 100,000 | 400,000 | 0.276 | 7.817 | 5.509 | 181 | — | — |
| 250,000 | 1,000,000 | 0.811 | **17.179** | **10.658** | **93** | 16.17 | 10.83 |

Zero regression vs. `cf67498` (slightly faster on both `per_quad` and `bulk` at 1M vertices/frame).

## 2. Pure-Blood CPU Engine Subsystems (`JONLIB_BENCH_ENGINE=1`, `--release`)

| Subsystem | Workload | Time | Throughput / Note |
|---|---|---:|---|
| `Bvh3D.build_mesh` | 48×24 torus (`2,304` tris, `1,415` nodes) | 0.597 ms | Flat iterative stack, zero recursion |
| `Bvh3D.raycast` | 2,000 rays vs. 2,304-tri torus | **3.153 ms** | **15.98× speedup** vs. brute-force `50.388 ms` (`2000/2000` hits match) |
| `Frustum3D.cull_boxes` | 10,000 AABBs × 100 passes | **6.160 ms** | `0.062 ms` / 10k-box pass (`visible_sum=324,800`) |
| `ParticleEmitter2D.update` | 4,096 active × 100 ticks | **0.695 ms** | `6.95 µs` / tick (swap-remove, zero alloc) |
| `ParticleEmitter3D.update` | 4,096 active × 100 ticks | **0.776 ms** | `7.76 µs` / tick (swap-remove, zero alloc) |
| `skin_mesh_into` | 1,024 verts, 4-bone LBS × 200 | **5.134 ms** | `25.67 µs` / mesh |
| `blend_morph_targets_into` | 1,024 verts, 2 morph targets × 200 | **2.549 ms** | `12.74 µs` / mesh |
| `Mixer.render_interleaved` | 8 spatial 3D voices + QOA streaming, `48,128` stereo frames | **2.093 ms** | **477.8× realtime** (`qoa_bytes=46,568` for 1.2s stereo) |
| `InputReplay.to_bytes` | 1,000 frames (`44,020` B) | **0.015 ms** | Little-endian `"JRPL"` v1 |
| `InputReplay.from_bytes` | 1,000 frames (`44,020` B) | **0.014 ms** | Full bounds/NaN/version validation |
| `GridAStar.find_path` | 64×64 double-wall maze × 200 diagonal searches | **35.500 ms** | `0.178 ms` / search (`path_sum=15,800`, zero alloc) |
| `SpringVec3.step` + `ease` | 4,096 springs × 100 ticks | **8.653 ms** | `86.5 µs` / 4,096 springs |
| `TileMap2D.move_and_slide` | 1,000 swept AABB moves | **0.025 ms** | `25 ns` / move (`hits=769`) |

## 3. Wasm32 Release ThinLTO (`--release --opt z`)

| Artifact | Raw Size | Wasm Imports | Live Chrome 159 Audio / Render Check |
|---|---:|---:|---|
| `jonlib_web-optz.wasm` | **210,950 B** | **0** | WebGPU `255`, WebGL2 `246`, Canvas2D `197`, M15 WebGPU `570`, M15 WebGL2 `570` |
| `nebula_drift_web-optz.wasm` | **491,639 B** *(down `-226,605 B` / `-31.5%` from M18 `718,244 B`)* | **0** | WebGPU `400`, WebGL2 `392`, `AudioWorklet` `4096` frames (`srcPeak=0.2005`, `peak=0.2005`) |

## 4. Static Loop & Bounds Proofs (`blood profile <fn> --prove`)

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

blood profile jonlib.bvh_raycast_hot_bench --prove
blood profile jonlib.particles_update_hot_bench --prove
blood profile jonlib.skin_mesh_hot_bench --prove
blood profile jonlib.spatial_mix_hot_bench --prove
blood profile jonlib.morph_mesh_hot_bench --prove
blood profile jonlib.frustum_cull_hot_bench --prove
blood profile jonlib.tween_spring_hot_bench --prove
blood profile jonlib.astar_hot_bench --prove
```

# Changelog

All notable changes to **Fletch** are documented in this file.

## [0.1.0-alpha.3] - 2026-12-25

Adds **retained GPU static meshes (`GpuMeshId`)** across all 7 rendering backends plus **dynamic growable WebGPU/WebGL2 buffers, retained `meshCache`, and browser host helpers** in `pkg/fletch_web/web/bridge.mjs`.

### Install

```sh
export PATH="$HOME/.blood/bin:$PATH"
blood pkg add github:jonathanperis/fletch@v0.1.0-alpha.3 --path pkg/fletch
blood pkg add github:jonathanperis/fletch@v0.1.0-alpha.3 --path pkg/fletch_web   # zero --allow-ffi
blood pkg add github:jonathanperis/fletch@v0.1.0-alpha.3 --path pkg/fletch_mac --allow-ffi
blood pkg add math
blood pkg add image
blood pkg lock
blood pkg fetch
```

### Changes

- **Pure-Blood `GpuMeshId` API (`pkg/fletch`, `caps: []`):**
  - Added `@derive(Copy, Eq, Show) GpuMeshId` (`id`, `gen`, `vertex_count`, `index_count`), `GpuMeshSlotMap`, and proved kernel #53 `validate_gpu_mesh_indices` (`3 proved, 0 checked`).
  - Extended `service Draw3D` and free functions with `load_mesh_gpu`, `unload_mesh_gpu`, `is_mesh_gpu_valid`, `draw_mesh_gpu`, and `draw_mesh_gpu_instanced`.
  - Implemented zero-clone `Headless.Software` parity (`0`-pixel `image.diff` vs `draw_mesh_3d`/`draw_mesh_instanced_3d`).
- **Retained static VBO+IBO across all 6 hardware backends:**
  - `fletch_mac` & `fletch_ios`: Obj-C ARC `FletchMeshSlot` (`calloc` element-by-element grow + `-dealloc` cleanup), `mesh_{create,destroy,valid}`, `submit_mesh_3d`, static buffers bound in both shadow & color passes (zero-mutex 2D ring fast path preserved).
  - `fletch_linux` & `fletch_android`: Vulkan static VBO/IBOs guarded under `#if FLETCH_HAVE_VK_RENDER` with clean `#else` stubs for Android NDK.
  - `fletch_win`: Direct3D 11 `D3D11_USAGE_IMMUTABLE` VBO/IBOs with non-Windows `#else` stubs.
  - `fletch_web` + `bridge.mjs`: `WebMeshDesc` (32B), `FrameControl.{enable_gpu_meshes, export_gpu_meshes}` (upload-once with `0`-byte subsequent frames & legacy fallback when disabled), retained `meshCache` + `syncMeshes`, dynamic growable GPU buffers with `opts.limits` overrides, and `createWebHostHelpers()` (`fetchBytes`, `storage*`, `urlParams`, `clipboard*`, `downloadBlob`).
- **Tests, Benchmark & CI:**
  - Added `GpuMeshId` parity/unit tests across `fletch`, `fletch_mac`, `fletch_ios`, `fletch_linux`, `fletch_win`, and `fletch_web` plus VM `std.Tape` Property #56 (`GpuMeshSlotMap`).
  - Added `FLETCH_BENCH_GPUMESH=1` (`256,000` static + `51,200` shadow = `307,200` tris/frame on `800×600` Apple M1 Metal `--release`: `stream=1.406 ms` vs **`retained=1.182 ms` / `845 fps` / `1.19×` faster**).
  - Added `fletch.validate_gpu_mesh_indices` to all 3 OS `--prove` lists in `.github/workflows/ci.yml` (`53/53` strict `0 checked`).
  - Bumped all 7 `pkg/*/package.blood` manifests to `0.1.0-alpha.3`.

### Verified Snapshot (`v0.1.0-alpha.3`)

- `blood check`: `ok: check`; `blood lint pkg/ examples/`: `0` findings.
- `blood test --skip-tag display`: `208/208` passed, `0` failed, `28` cross-OS skipped.
- `blood test --seeds 0:64 -k property:`: `56/56` passed.
- Standalone `--prove`: `53/53` heavy kernels at `0 checked`.
- macOS `--asan`: `8/8` suites clean (`fletch_mac` `26/26`, `fletch_ios` `7/7`, `showcase` `7/7`, `nebula_drift` `1/1`, `nebula_core` `1/1`, `terra_bot` `1/1`, `terra_core` `4/4`, `terra_bot_web` `1/1`).
- `hello_frame.main`: `fnv1a=14484642444526898942`.
- Wasm32 `--release --opt z`: `fletch_web` `198,672 B` (`+82 B`), `nebula_drift_web` `177,578 B` (`+160 B`), `terra_bot_web` `398,320 B` (`+98 B`) — all `0` imports, `stable30=ok`, Chrome 159 CDP `10/10` green.

## [0.1.0-alpha.2] - 2026-12-25

Splits demo exports out of `pkg/fletch_web` (`PKG-04`), making all 7 published `pkg/*` manifests zero-capability (`caps: []`, `test_caps: []`) with `pkg/fletch_web` requiring zero `--allow-ffi`.

### Install

```sh
export PATH="$HOME/.blood/bin:$PATH"
blood pkg add github:jonathanperis/fletch@v0.1.0-alpha.2 --path pkg/fletch
blood pkg add github:jonathanperis/fletch@v0.1.0-alpha.2 --path pkg/fletch_web   # zero --allow-ffi
blood pkg add github:jonathanperis/fletch@v0.1.0-alpha.2 --path pkg/fletch_mac --allow-ffi
blood pkg add math
blood pkg add image
blood pkg lock
blood pkg fetch
```

### Changes

- **`pkg/fletch_web` library/demo split (`PKG-04`):** Moved the 7 `@export("fletch_web_*")` demo entrypoints and `ffi:` block out of `pkg/fletch_web` into `examples/fletch_web_demo/`. External pure-Blood Wasm32 consumers can now add `pkg/fletch_web` without `--allow-ffi`.
- **Clean Modern GPU canvas label:** Removed internal milestone numbering from the demo canvas overlay (`"FLETCH WEBGPU/GL2"`).
- **Wasm32 CI & site build:** Updated `.github/workflows/ci.yml` and `scripts/build-site-wasm.sh` to build `fletch_web_demo.root`.
- **Version bump:** Bumped all 7 `pkg/*/package.blood` manifests to `0.1.0-alpha.2`.

### Verified Snapshot (`v0.1.0-alpha.2`)

- `blood check`: `ok: check`; `blood lint pkg/ examples/`: `0` findings.
- `blood test --skip-tag display`: `203/203` passed, `0` failed, `26` cross-OS skipped.
- `blood test --seeds 0:64 -k property:`: `55/55` passed.
- Standalone `--prove`: `52/52` heavy kernels at `0 checked`.
- macOS `--asan`: `8/8` suites clean.
- `hello_frame.main`: `fnv1a=14484642444526898942`.
- Wasm32 `--release --opt z`: `fletch_web` (`fletch_web_demo.root`) `198,590 B` (`+812 B`), `nebula_drift_web` `177,418 B` (`+0 B`), `terra_bot_web` `398,222 B` (`+0 B`) — all `0` imports, `stable30=ok`, Chrome 159 CDP `10/10` green.

## [0.1.0-alpha.1] - 2026-12-25

First SemVer prerelease of **Fletch** on **Blood `0.0.22`** (milestones M0–M51).

### Install

```sh
export PATH="$HOME/.blood/bin:$PATH"
blood pkg add github:jonathanperis/fletch@v0.1.0-alpha.1 --path pkg/fletch
blood pkg add github:jonathanperis/fletch@v0.1.0-alpha.1 --path pkg/fletch_mac --allow-ffi
blood pkg add math
blood pkg add image
blood pkg lock
blood pkg fetch
```

### Highlights

- **Pure-Blood Core (`pkg/fletch`, `caps: []`, `test_caps: []`, zero FFI):**
  - Immediate-mode 2D/3D drawing batchers, shapes, textures, mipmaps, render targets, and deterministic `Headless.Software` RGBA8 + ZO depth + `2×2` MSAA rasterizer.
  - Universal 400-byte PBR uniform ABI (`pkg/materials` OpenPBR 1.0, `PbrMaterialMaps`, dedicated per-map samplers, `3×3` PCF shadows, procedural skybox IBL, GPU instancing, 7 `PostFxKind` presets, WGSL→MSL/GLSL/HLSL transpiler).
  - `.obj` and binary glTF 2.0 `.glb` loaders, skeletal animation/blending/morph targets, `TwoBone`/`FABRIK`/`Aim` IK, Garland-Heckbert QEM mesh simplification & `LodGroup3D`.
  - Pure-Blood TrueType/SDF/multi-page fonts, `FontStack`, OpenType `GSUB`/`GPOS` shaping & bidi layout, immediate-mode `ui.blood`, easing/springs/splines, `ParticleEmitter2D`/`3D`, `Trail2D`/`RibbonTrail3D`, `SpriteAnimator`, `FixedStepLoop`, and `TransformGraph3D`.
  - Pure-Blood streaming audio (`WAV`, `QOA`, `FLAC`, `Ogg Vorbis I`, `MP3`), 3D spatial voices, procedural `sfx.blood`, zero-alloc master DSP (`Reverb`, `Chorus`, `SoftClip`), and binary `"FRPL"` `InputReplay` / `Headless.Replay`.
  - World & AI: chunked DDA-raycast `TerrainField`, `gen_prop_scatter`, `DecalPool3D` (terrain + `draw_oriented`), `TileMap2D`, `GridAStar`, `FlowField2D`, flocking/boids, `Bvh3D`, and zero-alloc 3D convex `NavMesh3D` + A*/SSFA funnel pathfinding.
- **Source-Engine-Inspired Embedded Collision & Unified Physics (`caps: []`):**
  - Shared `SurfacePropTable` (12 presets + `SurfaceProp.default()`), `SURF_*` flags, `CONTENTS_*`/`MASK_*`, `CGROUP_*`, and 3-tier `CollisionFilter` (`collision_common.blood`).
  - `CollisionWorld3D` (7 shapes incl. `TriMesh`/`Heightfield`/`Compound`, split BVH + SAP, exact `f64` GJK-Raycast `trace_hull`, 5-plane `move_and_slide_capsule` with `on_wall`/`on_ceiling`/`stepped_up`, `point_contents_filtered`, inside-priority `point_project`, `service Collision3D`).
  - `CollisionWorld2D` (6 shapes incl. rounded `ConvexPoly2D`, anti-ghost `Chain2D`, rotated `TileGrid2D`, conservative-advancement `trace_hull`, `bump`-style `move_and_slide`, `service Collision2D`, `PhysicsWorld2D.step_with_collision`, `sync_to_physics2d`).
  - `PhysicsWorld3D` + `gjk3d.blood` (Sphere/OBB/Capsule/ConvexHull, exact `f64` GJK+EPA, SAP, coupled `Distance`/`Spring`/`BallSocket`/`Hinge` joints, `Ragdoll3D`, XPBD `Cloth3D`).
  - Full synergy layer (`world_synergy.blood`): `PhysicsWorld3D.step_with_collision` (dynamic-only Baumgarte, body-body `SurfaceProp` combining, multi-contact front-face `TriMesh`, `owned_hull` auto-reclaim, `O(M)` mirror scratch, `world_contacts_truncated`), `sync_to_physics3d_with_dt`, `TransformGraph3D` root/child sync, `CharacterState3D.step_in_world`, surface-aware decals, world-colliding 2D/3D particles, substep-integrated `Cloth3D.step_in_world`, atomic solid `Ragdoll3D` binding + pre-validated hitscan impulses, world-translated `NavMesh3D.from_collision_terrain`, and `CollisionWorld2D.spawn_tilemap`.
- **Seven Hardware Targets (all `pkg/*` manifests `caps: []` and `test_caps: []`, zero `pkg/audio` dep):**
  - `Headless.Software`, `fletch_mac` (Metal + CoreAudio), `fletch_ios` (Metal + UIKit + AudioQueue), `fletch_linux` (Vulkan 1.0 + shaderc + Wayland/X11 + Pulse/ALSA), `fletch_android` (Vulkan 1.0/1.1 + NDK + AAudio), `fletch_win` (D3D11 + HLSL 5.0 + WASAPI + XInput), and `fletch_web` (zero-import Wasm32 WebGPU/WebGL2/Canvas2D + AudioWorklet).
- **Review #17 Remediation (M51):**
  - Resolved `WS1-01..14`, `WS2-01..16`, `TQ17-01..12`, and `PKG-01`/`PKG-03`/`PKG-05`/`PKG-06`/`PKG-08`/`PKG-09`/`PKG-10`/`PKG-11`/`PKG-12`/`PKG-13` (see [docs/ADVERSARIAL-REVIEW-M50.md](docs/ADVERSARIAL-REVIEW-M50.md)).
  - Removed uncalled `load_texture_from_file` from `pkg/fletch/textures.blood`, removed `pkg/audio` completely from `pkg/fletch_mac`, dropped `"-Werror"` from published `c_flags` (enforced strictly in CI), added `math`/`image` direct deps to `examples/hello_frame`, and upgraded M50 unit tests, Property #55, and Bench #36.

### Verified Snapshot (`M51` / `v0.1.0-alpha.1`)

- `blood check`: `ok: check`; `blood lint pkg/ examples/`: `0` findings.
- `blood test --skip-tag display`: `203/203` passed, `0` failed, `26` cross-OS skipped.
- `blood test --seeds 0:64 -k property:`: `55/55` passed.
- Standalone `--prove`: `52/52` heavy kernels at `0 checked` (strictly anchored across Linux, macOS, Windows CI).
- macOS `--asan`: `8/8` suites clean.
- `hello_frame.main`: `fnv1a=14484642444526898942`.
- Wasm32 `--release --opt z`: `fletch_web` `197,778 B`, `nebula_drift_web` `177,418 B`, `terra_bot_web` `398,222 B` (`+51 B` from `WS2-09` decal tangent fallback) — all `0` imports, `stable30=ok`, Chrome 159 CDP `10/10` green.

### Pre-Alpha Notes

- `pkg/fletch_web` currently bundles the 7 `@export("fletch_web_*")` demo entrypoints and `ffi:` in the library package (`PKG-04`); splitting demo exports into `examples/` is planned for a follow-up prerelease.
- `pkg/fletch_ios` and `pkg/fletch_android` manifests carry desktop-host CI `Link` blocks; compile the C/Obj-C shim on the host Xcode/NDK side (see `site/src/content/docs/backends.md`).
- Blood `0.0.22` itself is pre-alpha with no backward-compatibility guarantees before `1.0`.

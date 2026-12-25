# Adversarial Review #17 — M50 Source-Engine Synergy & SemVer `v0.1.0-alpha.1` Readiness

**Reviewed commit:** `bc79a2b` (M50)
**Date:** 2026-12-25
**Scope:** 4-axis read-only audit covering:
1. **Axis 1 (`WS1-01`–`WS1-14`):** `PhysicsWorld3D` ↔ `CollisionWorld3D` unification (`world_synergy.blood`, `collision3d.blood`, `physics3d.blood`, `terrain.blood`)
2. **Axis 2 (`WS2-01`–`WS2-16`):** Cross-subsystem bridges & `cloth.blood` (`scene`, `character3d`, `decal`, `particles`, `ragdoll`, `nav3d`, `collision2d`)
3. **Axis 3 (`TQ17-01`–`TQ17-12`):** M50 tests, Property #55, Bench #36, CI `--prove` parity, docs & Astro site
4. **Axis 4 (`PKG-01`–`PKG-13`):** SemVer `v0.1.0-alpha.1` packaging, FFI manifests, `caps: []` hygiene & external consumer readiness

**Summary:** 55 findings total (`4` P0, `32` P1, `19` P2). Cross-axis overlaps:
- `WS1-01` ↔ `PKG-09` (`.ConvexHull` mirror `cw.hulls` leak / `shape()` getter)
- `WS1-10` ↔ `WS2-15` (`sync_from_physics3d` stale `motion` after `set_body_kind`)
- `TQ17-09` ↔ `PKG-13` (`site/src/content/docs/getting-started.md:78` `"FLETCH M48"` -> `"FLETCH M1"`)

---

## Verified Clean Baseline (No Defect Found)
- Normal signs across all 16 primitive pairs + `Compound` + `TriMesh` + `Heightfield` (`W -> B`).
- Separate `pw.hulls` vs `cw.hulls` pool indexing (zero cross-pool ID confusion).
- Mirrored-body dedup in `try_push_world_slot_3d`, `dt <= 0` / non-finite handling in `step_with_collision`.
- `.github/workflows/ci.yml` exact 52/52 `--prove` kernel parity across `linux`, `macos`, `windows` with anchored regex `'(^|[^0-9])0 checked([^0-9]|$)'`.
- All 7 `pkg/*/package.blood` manifests declare uniform `version: "0.1.0"` and `workspace.blood` pins `toolchain: "0.0.22"`.
- All 303 `extern service` symbols across the 5 native backends match `ffi.symbols` prefix globs and C/Obj-C definitions; zero `pub` declarations in `*_tests.blood`.

---

## Axis 1 — `PhysicsWorld3D` ↔ `CollisionWorld3D` Unification (`WS1-01` – `WS1-14`)

| ID | Sev | Location | Finding | Resolution (M51) |
|---|---|---|---|---|
| `WS1-01` | P1 | `world_synergy.blood:236-261,300-309`; `collision3d.blood:837-859,1257-1267` | Unrecoverable `cw.hulls` leak on `.ConvexHull` body mirror reap / despawn / `clear` *(overlaps `PKG-09`)* | Add `owned_hull: bool` on `ColSlot3D`, set `true` only when `spawn_from_body3d` clones a hull, auto-`unregister_hull` on reap/`despawn`/`clear` |
| `WS1-02` | P1 | `world_synergy.blood:586-639` | `TriMesh` narrowphase emits at most 1 contact across whole mesh (wobble, concave-corner tunneling, back-face EPA push-through) | Collect up to 16 triangle hits, orient normals / front-face gate, keep up to 2 crease clusters, reduce coplanar hits to 4 spread contacts |
| `WS1-03` | P1 | `collision3d.blood:797,831-832`; `world_synergy.blood:1142-1175` | `world_contacts_scratch` cap (`min(cw.max_colliders * 4, 1024)`) drops floor contacts silently for higher-slot bodies | Scale `max_wc = clamp(max(cw.max_colliders * 4, pw.contacts_buf.len()), 64, 32768)` and expose `world_contacts_truncated: bool` on `Physics3DWorldStats` |
| `WS1-04` | P1 | `world_synergy.blood:867,913` | `physics3d_solve_unified` ignores mirrored `SurfaceProp` overrides on body-body contacts and uses `min` vs `max` restitution | Resolve effective `(fric, rest)` from mirrored `cw` collider's `SurfaceProp` when mirrored; apply `surface_combine_friction` / `surface_combine_restitution` uniformly |
| `WS1-05` | P1 | `world_synergy.blood:97-109,1086-1097,1117-1128` | Body-body `CollisionFilter` gating skipped when only one body is mirrored; `derive_filter_from_body3d` re-enables `layer == 0` and tags dynamic `layer = 1` as `CONTENTS_SOLID` | Enforce `can_detect`/`can_solve` whenever either body is mirrored; map `layer == 0` -> `contents: 0, CFLAG_DISABLED`, dynamic `layer == 1` -> `CONTENTS_MOVEABLE` / `MASK_SOLID` |
| `WS1-06` | P1 | `world_synergy.blood:206-215,1086-1166` | `O(P*M)` / `O(B^2*M)` `find_body_mirror_slot` scan; secondary sensor attached to `owner_body` can shadow solid mirror | Populate `cw.body_mirror_scratch: Vec<u32>` in one `O(M)` pass, preferring non-sensor non-disabled colliders over attached sensors |
| `WS1-07` | P1 | `world_synergy.blood:660-776` | `Heightfield` narrowphase regressions: `dv(vw.x, gy, vw.z)` steep-slope torque spike, `ny` `0.05` clamp inflation, missing box bottom-center / hull face centroids / capsule interior probes / `hh == 0` dedup, missing `dv_is_finite` | Align with `physics3d.blood:emit_terrain_contacts`: orthogonal contact point `vw + gn * pen`, reject `gn.y <= 1e-4`, add bottom-center / face-centroid / multi-probe capsule sampling with `hh <= 1e-4` dedup, check `dv_is_finite` |
| `WS1-08` | P1 | `world_synergy.blood:173` | `push_world_contact_3d` rejects `pen <= 0.0f32`, dropping flush `pen == 0.0f32` resting manifold corners | Reject `pen < 0.0f32` so flush resting support corners remain active while Baumgarte skips `pen <= 0.005` |
| `WS1-09` | P1 | `world_synergy.blood:56-68,850,1014-1025` | Static/kinematic `body_counts` crush body-body Baumgarte push-out; `world3d_count_body_contacts` over-counts skipped/self/`gen == 0` contacts | Dynamic-only `denom_cnt` in body-body Baumgarte; gate both increments in `world3d_count_body_contacts` on `gen != 0 && ia != ib` (keeping `0 checked`) |
| `WS1-10` | P2 | `world_synergy.blood:294-327` | `sync_from_physics3d` does not propagate `set_body_kind` motion changes *(overlaps `WS2-15`)* | Sync `cw.slots[i].motion = motion_from_body3d_kind(pw.bodies[bi].kind)` and dirty both `static_dirty` and `dyn_dirty` on transition |
| `WS1-11` | P2 | `world_synergy.blood:330-343,1070-1071` | `sync_to_physics3d` leaves kinematic velocity stale/zero and misreports `updated` | Zero stale `vel`/`ang_vel` in `sync_to_physics3d`, increment `updated` only on change, and add `sync_to_physics3d_with_dt` |
| `WS1-12` | P2 | `world_synergy.blood:1076,1099-1135,1190-1196` | Dead/inconsistent `sensor_n` accounting on `force_sensor = true` | Remove dead `sensor_n` local cleanly |
| `WS1-13` | P2 | `world_synergy.blood:895,912,948,960,1015,1033` | Friction impulse not unwound when `new_jn` drops to `0.0`; missing `is_finite` on `inv_mass` | Enter friction block when `new_jn > 0 || new_jt1 != 0 || new_jt2 != 0` (clamping targets to `0` when `new_jn == 0`); guard `std.f32.is_finite(inv_m)` |
| `WS1-14` | P2 | `world_synergy.blood:568-580,811-827,1174-1181` | Missing `dyn_entries` early break, missing `.Compound` per-part AABB reject, unused `prim_l`/`(mn_l, mx_l)` on `Heightfield` path | Add `if e.min_x > bmax.x { break }`, prune `.Compound` sub-parts via `subshape_world_aabb`, move `prim_l`/`(mn_l, mx_l)` inside `if is_trimesh` |

---

## Axis 2 — Cross-Subsystem Synergy & `cloth.blood` (`WS2-01` – `WS2-16`)

| ID | Sev | Location | Finding | Resolution (M51) |
|---|---|---|---|---|
| `WS2-01` | P0 | `world_synergy.blood:1776-1796`; `nav3d.blood:834-846` | `NavMesh3D.from_collision_terrain` omits `+ hf_pos` world translation on generated NavMesh | Add `NavMesh3D.translate(mut nav, offset) -> bool` (overflow-safe, recomputes bounds) and apply `hf_pos` before returning |
| `WS2-02` | P0 | `cloth.blood:919-935`; `collision3d.blood:1666-1669,3385-3507` | `Cloth3D.project_world_contacts` defeated by unsigned `dist^2` ranking without `inside` priority, missing `org.y` in `.Heightfield` (`point_project_slot` + `subshape_vs_heightfield`), and single-sided `.TriMesh` tunneling | Add `org.y.to_f64()` in both `.Heightfield` paths; prioritize `inside == true` in `point_project_slot`; orient thin `.TriMesh` normal toward `prev_pos` |
| `WS2-03` | P1 | `world_synergy.blood:1613-1694`; `cloth.blood:903-946` | `Cloth3D.step_in_world` runs `project_world_contacts` post-step (even at `dt <= 0`), stretches XPBD constraints, double-glues primitives with frame-rate-dependent `(1 - fric)`, collides with sensors | Early-return on `!is_finite(dt) || dt < 1e-6`, strip sensors (`with_sensors(false)`), integrate complex projection inside XPBD substeps with `cloth_apply_friction` + reprojection pass |
| `WS2-04` | P1 | `world_synergy.blood:1620-1626,1681-1685` | `extract_cloth_colliders_into` 64-collider truncation misses `has_complex = true`; `step_in_world` AABB pad misses fast cloth & `NaN` `particle_radius` | Set `has_complex = true` when `n >= 64`, sanitize `particle_radius`, expand pad with displacement/speed margin |
| `WS2-05` | P1 | `world_synergy.blood:1777-1794` | `NavMesh3D.from_collision_terrain` truncates at 128 overlapping colliders (starved by dynamic/sensors) and pads query AABB by only `1.0` | Scan `cw.slots` directly (no 128 cap), clamp `pad` to `[0.0, 1000.0]`, filter `slot_matches_qfilter` + `.Static` + `!is_sensor()` |
| `WS2-06` | P1 | `world_synergy.blood:1374-1383` | `CharacterState3D.step_in_world` `on_wall` (always `false` while grounded), `on_ceiling`, and `stepped_up` heuristics are systematically wrong | Expose explicit `on_wall`, `on_ceiling`, `stepped_up`, and `wall_surface` on `MoverResult3D` from `move_and_slide_capsule` |
| `WS2-07` | P1 | `world_synergy.blood:1296-1378` | `step_in_world` missing `max_wish = 200` clamp and finite guards on `start_c` / `end_base` / `mv.velocity` | Clamp horizontal `wish_vel` to `200.0f32` (overflow-safe), cap `r`/`h <= 1e4`, guard `start_c`/`end_base`/`mv.velocity` finiteness |
| `WS2-08` | P1 | `world_synergy.blood:1308-1399` | `step_in_world` `point_contents` self-pollution, sensor-hitting ray pre-probe, stale airborne `ground_surface`, unconsumed water `jump_buffer`, inverted water accel, undetectable solid `SURF_CLIMBABLE` walls | Add `point_contents_filtered`; short downward capsule `trace_hull` with `with_sensors(false)`; `SurfacePropId.DEFAULT` when airborne; fix water drag & clear `jump_buffer`; check `SURF_CLIMBABLE` on `mv.wall_surface` |
| `WS2-09` | P1 | `world_synergy.blood:1422-1447`; `decal.blood:222-254` | `spawn_decal_from_trace3d` feeds wall/ceiling hits into terrain-only `DecalPool3D` (`f_axis = 0` when `dn == (1,0,0)`) and lacks `start_solid`/zero-normal guards | Reject `start_solid` / `normal.length_sq() <= 1e-6f32`; fix parallel-to-`dn` tangent fallback in `decal_build_terrain_mesh_into`; add `DecalPool3D.draw_oriented` |
| `WS2-10` | P1 | `world_synergy.blood:1725-1750` | `Ragdoll3D.apply_trace_impulse` wakes kinematic ragdoll before validating `dir`, `tr.point`, `pw.is_alive`, or finite non-zero `imp` | Validate `tr.point.is_finite()`, `pw.is_alive(tr.body)`, `un.length_sq() > 0.25`, and finite non-zero `imp` BEFORE `activate_dynamic` |
| `WS2-11` | P1 | `world_synergy.blood:1702-1721` | `Ragdoll3D.bind_to_collision_world`: `CollisionFilter.hitbox()` drops ragdolls through floor; short `out_ids` skips limbs; shared `sub_group = 0` lets distinct ragdolls pass through each other | Strip `CFLAG_SENSOR` for solid solving, spawn all `r.limbs` (filling `out_ids` up to `out_ids.len()`), roll back on spawn failure, document unique `sub_group` per ragdoll |
| `WS2-12` | P1 | `world_synergy.blood:1205-1238` | `TransformGraph3D` sync reads stale world matrices, discards scale, flips reflections 180°, ignores dual `owner_body` authority | Take `mut graph` and call `update_world_transforms()`, skip colliders with live `owner_body`, reject negative-determinant reflections, reclaim `owned_hull` on reap |
| `WS2-13` | P2 | `world_synergy.blood:1450-1600` | `ParticleEmitter3D/2D.update_in_world`: `start_solid` tunneling, floor hover/jitter + fake `bounces`, `disp.length()` overflow, unguarded 2D `rot` | Handle `start_solid` (damp/push out), smaller velocity-scaled skin offset & bounce speed threshold, guard `is_finite(dlen)`, wrap/sanitize 2D `rot` |
| `WS2-14` | P2 | `world_synergy.blood:1606-1663` | Loose `quat_is_near_identity` (`3.62°`), missed inverted `-Y` upright capsules, `r <= 0.001` inflation to `0.35` | Tighten to `(x^2+y^2+z^2) < 1e-8`, check `abs(ay.y) > 0.9999`, route `radius <= 0.001` to `has_complex` |
| `WS2-15` | P2 | `world_synergy.blood:1241-1259,294-327` | `sync_to_graph3d` skips non-root nodes and unconditionally dirties static roots; stale `motion` after `set_body_kind` *(overlaps `WS1-10`)* | Skip unchanged transforms, convert child world `(pos, rot)` via parent orthonormal inverse, sync `motion` in `sync_from_physics3d` |
| `WS2-16` | P2 | `world_synergy.blood:1804-1829` | `CollisionWorld2D.spawn_tilemap` swallows non-finite `origin` and splits placement between `grid.origin` and collider `pos = ZERO` | Guard `!origin.is_finite()`, pass `Vec2.ZERO` to `TileGrid2D.from_tilemap`, store `pos: origin` on collider |

---

## Axis 3 — Tests, Property #55, Bench #36, CI, Docs & Site (`TQ17-01` – `TQ17-12`)

| ID | Sev | Location | Finding | Resolution (M51) |
|---|---|---|---|---|
| `TQ17-01` | P1 | `fletch_tests.blood:9176-9253` | Test #1: rubber never hits floor, compound pillar untouched, joint never hits floor, capsule/hull unasserted, `.End` sensor unasserted | Tighten heights/positions so rubber bounces > concrete, body lands on compound pillar, joint contacts floor, capsule/hull settle, and both `.Begin` & `.End` fire |
| `TQ17-02` | P1 | `fletch_tests.blood:9149-9328` | Test #2: `ch_walk` stops `0.383 m` short of stair step; cloth stays above rotated box with vacuous `y >= 0.0` | Start closer / step longer and assert `stepped_up` + `pos.y > 0.20`; lower cloth over sphere + rotated box + heightfield (`org.y != 0`) and assert non-penetration |
| `TQ17-03` | P1 | `fletch_tests.blood:9176-9378` | Zero coverage for `spawn_from_body3d_with_hull`, `sync_to_physics3d`, `sync_to_graph3d`, `world_contact_at`, `.TriMesh`/`.Compound`/unowned kinematic physics collision, `on_climbable`, `jumped`, `Cloth3D.aabb`, `apply_trace_impulse(..., false)`, and Test #3 §4 omits `PhysicsWorld2D.step_with_collision` | Add targeted non-vacuous tests for every listed API and branch |
| `TQ17-04` | P1 | `fletch_tests.blood:9380-9415` | Property #55 claims particle & cloth synergy while calling neither; `p.y > -0.5` allows `0.85 m` tunneling | Add `ParticleEmitter3D.update_in_world`, `Cloth3D.step_in_world`, and multi-step `CharacterState3D.step_in_world`; tighten `p.y > 0.10f32` and bound all outputs |
| `TQ17-05` | P1 | `examples/showcase/bench_engine.blood:3-82,1388` | Bench #36: `sensor_ev=0`, `body_c=40`, untouched pillars, buried heightfield, missing cloth/decals, incomplete sinks | Upgrade to staggered multi-layer pile (`body_c >> 1000`), live trigger boundary crossings (`sensor_ev > 0`), non-buried heightfield + touched pillars, cloth + decals, full pos/rot/vel/cloth/decal/bounce sinks |
| `TQ17-06` | P1 | `site/src/layouts/BaseLayout.astro:16` | Hardcodes `51 statically proved kernels` in `<meta>` description | Interpolate `SITE_META.proofCount` and `SITE_META.bloodVersion` |
| `TQ17-07` | P2 | `docs/BENCHMARKS.md:73-75` | Stale `M48` labels and `609`/`611` Terra bucket counts in Section 3 | Sync Section 3 to latest verified run |
| `TQ17-08` | P2 | `site/src/data/fletch.ts:184-208,243` | Stale `barPct` denominators (`187.15` vs `141.06`, `32.66` vs `75.87`) and cryptic `'10,057 wc'` | Normalize `barPct` to tab ceilings and replace `'10,057 wc'` with a clear label |
| `TQ17-09` | P2 | `site/src/content/docs/getting-started.md:78` | Stale `"FLETCH M48"` in `hello_frame` excerpt *(overlaps `PKG-13`)* | Fix to `"FLETCH M1"` matching `examples/hello_frame/main.blood:55` |
| `TQ17-10` | P2 | `docs/ARCHITECTURE.md`; `README.md:41-42` | Stale M22/M23 inventory/sizes/proof counts in `ARCHITECTURE.md`; missing `ADVERSARIAL-REVIEW-M48.md` link in `README.md` | Sync `ARCHITECTURE.md` module tree, `52/52` proofs, Wasm32 sizes, and add Review #16/#17 links in `README.md` |
| `TQ17-11` | P2 | `site/src/content/docs/{world-ai,simulation,verification}.md` | Minor M50 synergy doc omissions and bench #36 reporting inconsistency | Sync M50/M51 APIs and re-measured Bench #36 metrics across all docs |
| `TQ17-12` | P2 | `site/public/llms.txt:15`; `site/src/data/fletch.ts:564` | Minor doc title & `DOCS_NAV[3].shortDesc` drift | Align title to `Simulation & Physics` and mention `world_synergy` / unified `step_with_collision` |

---

## Axis 4 — SemVer `v0.1.0-alpha.1` & External Consumption (`PKG-01` – `PKG-13`)

| ID | Sev | Location | Finding | Resolution (M51) |
|---|---|---|---|---|
| `PKG-01` | P0 | `pkg/fletch/package.blood:4`; `textures.blood:635-639` | Uncalled `pub fn load_texture_from_file` calls `std.sys.Fs.read` inside `caps: []` package | Remove `load_texture_from_file` (`load_texture_bytes` is the pure API) |
| `PKG-02` | P0 | All 6 backend `package.blood` manifests | Bare `Dep { name: "fletch" }` untested for third-party `.Git` sub-path installs | Live consumer smoke test in `/tmp/fletch_consumer_smoke` (`blood pkg add github:jonathanperis/fletch@<SHA> --path pkg/fletch` and `pkg/fletch_mac --allow-ffi`) BEFORE tagging `v0.1.0-alpha.1` |
| `PKG-03` | P1 | `pkg/fletch_mac/package.blood:4,11`; `audio_mac.blood:4-16` | `pkg/fletch_mac` pulls `caps: [.Fs]` and `pkg/audio` solely for 2 test-only WAV helpers | Completely removed `pkg/audio` from `fletch_mac` (self-contained PCM16 WAV test helper + `fletch.SoundClip.from_wav_bytes`), set `caps: []` / `test_caps: []`, dropped `caps: [.Fs]` from 5 example manifests, relocked (`8` verified deps) |
| `PKG-04` | P1 | `pkg/fletch_web/package.blood:4,13`; `web_exports.blood` | `pkg/fletch_web` bundles 7 `@export("fletch_web_*")` demo exports & `ffi:` in the library package | **Resolved in M53 (`v0.1.0-alpha.2`):** split the 7 `@export("fletch_web_*")` demo entrypoints and `ffi:` into `examples/fletch_web_demo/`; `pkg/fletch_web` is now pure (`caps: []`, `test_caps: []`, zero `ffi:`) |
| `PKG-05` | P1 | `pkg/fletch_{mac,ios,linux,android}/package.blood` | Published `c_flags` include `"-Werror"` (breaks downstream on newer SDKs/compilers) | Drop `"-Werror"` from all 4 published manifests (keep `-Werror` strictly in CI) |
| `PKG-06` | P1 | `pkg/fletch_{ios,android}/package.blood`; `fletch_android.c:2-4` | Mobile manifests only define desktop CI `Link` blocks; stale `// Linux backend shim` header comment | Fix `fletch_android.c` comment; document Xcode/NDK host-side shim compile & link flags in `site/src/content/docs/backends.md` |
| `PKG-07` | P1 | All 7 `pkg/*/package.blood` | Missing `batches` (`marks: [.Test, .Leaf]`) isolating `*_tests.blood` | **Deferred (documented post-`0.1.0-alpha.1`):** keep manifest layout minimal until verified cleanly against Blood `0.0.22` external sub-path consumers |
| `PKG-08` | P1 | `README.md`, `site/`, missing `CHANGELOG.md` | Zero external consumer install docs (`blood pkg add`) and no `CHANGELOG.md` | Add `CHANGELOG.md` + **"Add Fletch to Your Project"** install snippets across `README.md`, `getting-started.md`, `backends.md`, `index.astro`, `llms.txt` |
| `PKG-09` | P1 | `world_synergy.blood:223-260`; `collision3d.blood:1297-1333` | Cloned `.ConvexHull` leak + no `shape()` getter *(overlaps `WS1-01`)* | Auto-reclaim via `owned_hull` + add `shape()` getter on both `CollisionWorld3D` and `CollisionWorld2D` |
| `PKG-10` | P2 | `pkg/fletch_{mac,ios,linux,android,win}/package.blood` | Stale `test_caps: [.Stdio]` across all 5 native backend manifests | Set `test_caps: []` across all 5 native backend manifests (all 7 `pkg/*` packages are now `caps: []` and `test_caps: []`) |
| `PKG-11` | P2 | `spatial_audio.blood:124` (+ internal broadphase/solver symbols) | Dead `pub fn spatial_mix_hot_bench` leaked into public API | Privatize `spatial_mix_hot_bench`; internal BVH/SAP/solver kernel visibility tracked for `0.2.0` API freeze |
| `PKG-12` | P2 | `collision2d.blood`, `collision3d.blood`, `collision_common.blood` | Public mutable `CollisionWorld2D.surfaces`, missing `is_sensor_truncated()`, `WorldContact3D.body_id()`, `is_*_valid`, `sync_to_physics2d`, `SurfaceProp.default()` | Implement all listed encapsulation & symmetry helpers *(note: `WorldContact2D` struct refactor deferred to avoid breaking existing tuple callers in `0.1.0-alpha.1`)* |
| `PKG-13` | P2 | `examples/hello_frame/package.blood`; `site/src/content/docs/{architecture,getting-started}.md` | Missing `math`/`image` direct deps in `hello_frame`; `architecture.md` lists `audio`/`objc`/`abi` on `pkg/fletch`; `"FLETCH M48"` *(overlaps `TQ17-09`)* | Add `math`/`image` deps to `hello_frame`, fix `architecture.md` deps (remove `objc`), fix `"FLETCH M1"` |

---

*Status: Resolved & Verified in M51 (`v0.1.0-alpha.1`). `PKG-04` was resolved in M53 (`v0.1.0-alpha.2`); `PKG-07` remains documented and deferred post-`0.1.0-alpha.2`; `PKG-02` is verified via the live external consumer smoke test.*

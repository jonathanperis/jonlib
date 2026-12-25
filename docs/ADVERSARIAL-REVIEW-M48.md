# Adversarial Review #16 — M47–M48 (Collision Engine, Tests, CI & Astro Site)

**Date:** `2026-12-25`
**Scope:** M47 (`75af101` — `collision_common.blood`, `collision3d.blood`) and M48 (`aab8f56` — `collision2d.blood`, `PhysicsWorld2D.step_with_collision`, tests, Properties #53–#54, Benches #34–#35, CI, docs & Astro site).
**Method:** 4 parallel read-only adversarial audit subagents (`CollisionCommon & 3D Core`, `Collision3D Queries & Mover`, `Collision2D & Physics2D Unification`, `M47–M48 Tests, Bench, CI & Astro Site`).
**Total deduplicated findings:** **`59`** (`18 P0`, `32 P1`, `9 P2`).

## Summary Matrix

| Group | Target Scope | Count | P0 | P1 | P2 | Remediation Milestone |
|---|---|---:|---:|---:|---:|---|
| Group A (`C3-01`–`C3-14`) | `collision_common.blood` & `collision3d.blood` core/broadphase/narrowphase | 14 | 9 | 4 | 1 | M49A `[Resolved]` |
| Group B (`C3-15`–`C3-25`) | `collision3d.blood` queries, swept `trace_hull`, mover & `service Collision3D` | 11 | 0 | 9 | 2 | M49A `[Resolved]` |
| Group C (`C2-01`–`C2-21`) | `collision2d.blood` & `PhysicsWorld2D.step_with_collision` | 21 | 8 | 10 | 3 | M49B `[Resolved]` |
| Group D (`TQ-01`–`TQ-13`) | Tests, Properties #53–#54, Benches #34–#35, CI & Astro docs/Analytics | 13 | 1 | 9 | 3 | M49B `[Resolved]` |

Exact totals: **`18 P0` + `32 P1` + `9 P2` = `59` findings**.

---

## Group A — `collision_common.blood` & `collision3d.blood` Core / Broadphase / Narrowphase (`14`)

- **`C3-01` `[P0]` `[Resolved in M49A]`** (`collision3d.blood`): Inverted contact normals (`B -> A` instead of `A -> B`) for both `Sphere vs Box` and `Box vs Sphere` in `subshape_subshape_contact`.
- **`C3-02` `[P0]` `[Resolved in M49A]`** (`collision3d.blood`): Missing `dyn_dirty` flag causes newly spawned `.Dynamic`/`.Kinematic` colliders to be invisible to BVH-accelerated queries (`trace_ray`, `trace_hull`, `overlap_aabb_into`).
- **`C3-03` `[P0]` `[Resolved in M49A]`** (`collision3d.blood`): `col_ray_aabb_hit` + `safe_inv_axis` (`±1e30`) falsely cull axis-aligned rays grazing any AABB max face or flat AABBs (`trace_ray` != `trace_ray_brute`).
- **`C3-04` `[P0]` `[Resolved in M49A]`** (`collision3d.blood`, `gjk3d.blood`): `trace_hull` / `sweep_subshape_vs_slot` 80× perf collapse (`hull500 = 176.7 ms`) & high-speed tunneling due to missing Minkowski-expanded ray-slab BVH pruning, no `best_frac` shrinking, pre-AABB narrowphase, and 32-step marching instead of exact `f64` GJK-Raycast (`gjk_cast_prims_f64`) + analytical pairs.
- **`C3-05` `[P0]` `[Resolved in M49A]`** (`collision3d.blood`): `sync_and_detect_events` drops Dynamic/Kinematic sensor pairs & emits spurious `.End` events when non-sensor overlaps saturate `pair_scratch`; ignores `CFLAG_SENSOR_EVENTS` and includes disabled colliders in `dyn_entries`/Pass 3.
- **`C3-06` `[P0]` `[Resolved in M49A]`** (`collision3d.blood`): `subshape_vs_trimesh` heap-allocates `Vec<u32>` per call, caps at 32 triangles, discards `lq` for `Capsule`, and approximates `Box`/`ConvexHull` as an average-extent sphere.
- **`C3-07` `[P0]` `[Resolved in M49A]`** (`collision3d.blood`): `Heightfield` colliders silently ignore `slot.rot` across AABB, narrowphase, raycast, `point_contents`, and `point_project`.
- **`C3-08` `[P0]` `[Resolved in M49A]`** (`collision3d.blood`): `subshape_vs_heightfield` samples `Box`/`ConvexHull` only at vertices using vertical `Δy` (missing peaks/ridges and mis-scaling slope depth), caps `Capsule` sampling at 6 spheres, and drops radii `< 0.001`.
- **`C3-09` `[P0]` `[Resolved in M49A]`** (`collision3d.blood`): `unregister_hull` ignores live `CompoundShape3D` references (dangling `ConvexHullId` inside live compounds); `unregister_*` pins dead payload buffers until slot reuse.
- **`C3-10` `[P1]` `[Resolved in M49A]`** (`collision3d.blood`): `subshape_subshape_contact` returns `buf[0]` blindly for `Box-vs-Box` and `Capsule-vs-Capsule` instead of deepest contact (`penetration == 0` possible on grazing clipped corners).
- **`C3-11` `[P1]` `[Resolved in M49A]`** (`collision3d.blood`): `register_compound` fails to validate `pub CompoundShape3D.parts` finiteness/dims/normalized `local_rot`; `register_trimesh` omits finite/non-empty bounds check.
- **`C3-12` `[P1]` `[Resolved in M49A]`** (`collision3d.blood`): Public BVH kernels lack `right > ni` cycle check, `sp + 2 <= 64` guard, and `NaN`/inverted query AABB rejection.
- **`C3-13` `[P1]` `[Resolved in M49A]`** (`collision_common.blood`, `collision3d.blood`): `surface_combine_friction` turns `(-2) * (-2)` positive; `surface_combine_restitution` passes `NaN`/`+Inf`/out-of-range values; non-reciprocal `CollisionFilter` preset masks (`debris`/`prop`/`trigger`/`water`/`hitbox`/`player`/`npc`); `SurfacePropTable.register` aliases overflow to `DEFAULT` and compound propagation overloads `0` instead of `SurfacePropId.INHERIT`.
- **`C3-14` `[P2]` `[Resolved in M49A]`** (`collision3d.blood`): Unused `build_order` allocation, write-only `max_colliders`, missing `CollisionWorld3D.clear()`, and `±1e30` BVH build sentinels / midpoint overflow.

## Group B — `collision3d.blood` Queries, Swept Traces, Mover & `service Collision3D` (`11`)

- **`C3-15` `[P1]` `[Resolved in M49A]`** (`collision3d.blood`): Miss results in `trace_ray`/`trace_ray_brute`/`trace_hull` snap `end_pos` to `Vec3.ZERO` / `distance = 0.0`; `all_solid` is broken; `TraceResult3D` omits `user_tag` and deterministic slot-index tie-breaking.
- **`C3-16` `[P1]` `[Resolved in M49A]`** (`collision3d.blood`, `gjk3d.blood`): Analytical `.Sphere` sweep (`sphere_cast_vs_subshape_f64` / `gjk_sphere_cast_hull_f64`) sticks at `t == 0` when starting tangent/near and moving away.
- **`C3-17` `[P1]` `[Resolved in M49A]`** (`collision3d.blood`): `ray_vs_slot` omits `Heightfield` underground `start_solid` and backface flip; `TriMesh` skips `t < 1e-6`, returns unflipped backface normals, and calls `f32` `Mat4.try_inverse`; `Compound` lacks `best_t == 0` early exit; `slot_matches_qfilter` ignores positive `ignore_sub_group`.
- **`C3-18` `[P1]` `[Resolved in M49A]`** (`collision3d.blood`): Missing input validation on `SubShape3D`, `start + delta`, `half_height`, `max_slope_deg`, and `step_height` across `trace_hull`, `overlap_shape_into`, `collide_mover_into`, and `move_and_slide_capsule`.
- **`C3-19` `[P1]` `[Resolved in M49A]`** (`collision3d.blood`): `move_and_slide_capsule` triggers stair step-up on ceilings, climbs 81° cliffs via blanket `normal.y > 0.15` lip clause, launches upward on steep walls, oscillates in acute corners/ceiling pinches, uses blind `0.01m` `start_solid` push, and runs `-0.06m` ground probe while jumping up.
- **`C3-20` `[P1]` `[Resolved in M49A]`** (`collision3d.blood`): `point_project` returns out-of-bounds phantom hits and non-Euclidean distance on `Heightfield`, skips `TriMesh`, risks `+Inf` / opposite-face projection on `ConvexHull` `inside` branch, mishandles `Compound` `inside`, and lacks BVH pruning.
- **`C3-21` `[P1]` `[Resolved in M49A]`** (`collision3d.blood`): `point_contents` AABB early-out rejects all underground points below `Heightfield.min_h`, drops `Compound` part surfaces, fails to prioritize `CONTENTS_SOLID`, and skips BVH.
- **`C3-22` `[P1]` `[Resolved in M49A]`** (`collision3d.blood`): `collide_mover_into` tests only endpoint `pos + delta` (tunneling) and skips BVH; `solve_mover_planes` ignores `offset`, `NaN`/degenerate normals, and acute creases.
- **`C3-23` `[P1]` `[Resolved in M49A]`** (`collision3d.blood`): `trace_ray_all_into` and `overlap_shape_into` bypass static BVH (and `trace_ray_all_into` skips per-slot AABB culling and dynamic `cur_max` tightening).
- **`C3-24` `[P1]` `[Resolved in M49A]`** (`collision3d.blood`): `service Collision3D` / `fletch.Collision3D.Control` omit resource registries, `set_filter`/`set_surface`, `trace_ray_all_into`, `overlap_*_into`, `user_tag`, `position`, `rotation`, `is_alive`, and `debug_draw`.
- **`C3-25` `[P2]` `[Resolved in M49A]`** (`collision3d.blood`): `debug_draw` renders OBBs/Capsules/Hulls/Compounds/TriMeshes/Heightfields as crude AABB cubes (and renders disabled colliders); `sweep_subshape_vs_slot` hardcodes `tri_index: 0`.

## Group C — `collision2d.blood` & `PhysicsWorld2D.step_with_collision` (`21`)

- **`C2-01` `[P0]` `[Resolved in M49B]`**: `PhysicsWorld2D.step_with_collision` misses all `.Kinematic` and unowned `.Dynamic` colliders in `cw`.
- **`C2-02` `[P0]` `[Resolved in M49B]`**: `PhysicsWorld2D.step_with_collision` double-collides mirrored static/kinematic `PhysicsWorld2D` bodies.
- **`C2-03` `[P0]` `[Resolved in M49B]`**: `PhysicsWorld2D.step_with_collision` ignores `CFLAG_ONE_WAY` platforms.
- **`C2-04` `[P0]` `[Resolved in M49B]`**: `trace_hull` tunnels through `Chain2D` and thin walls (non-Circle marching & small/fast Circles).
- **`C2-05` `[P0]` `[Resolved in M49B]`**: Circle `trace_hull` analytical path reports bogus `start_solid` when starting tangent (`sdist == 0`).
- **`C2-06` `[P0]` `[Resolved in M49B]`**: `closest_convex_dist_2d` crossing segment-segment branch emits diagonal garbage normal.
- **`C2-07` `[P0]` `[Resolved in M49B]`**: `Chain2D` anti-ghost filter inverts `one_sided` seams and fails endpoint check on Capsules / rounded `ConvexPoly2D`.
- **`C2-08` `[P0]` `[Resolved in M49B]`**: `col2d_ray_aabb_hit` misses grazing axis-aligned rays; `ray_tilegrid_2d_f64` sign mismatch returns `t = -1e30` for tiny negative `dir`.
- **`C2-09` `[P1]` `[Resolved in M49B]`**: `MoveResponse2D.Cross` reports only the first collider instead of all crossed colliders.
- **`C2-10` `[P1]` `[Resolved in M49B]`**: `CFLAG_ONE_WAY` fails on horizontal ramp movement, rotated platforms, 1-ULP `start_solid`, and Y-up worlds.
- **`C2-11` `[P1]` `[Resolved in M49B]`**: Missing `unregister_{poly,chain,tilegrid}`, `clear`, accessors, `QueryFilter2D.with_*`, and `Collision2D.Control` resource registration.
- **`C2-12` `[P1]` `[Resolved in M49B]`**: `sync_from_physics2d` leaks zombie colliders after `pw.remove_body`.
- **`C2-13` `[P1]` `[Resolved in M49B]`**: `step_with_collision` ignores `b.layer` and linked `cw` collider `CollisionFilter`.
- **`C2-14` `[P1]` `[Resolved in M49B]`**: `step_with_collision` / `sync_and_detect_events` can allocate mid-step or drop sensor pairs on `pair_scratch` overflow; stale `sensor_events` on `dt <= 0`.
- **`C2-15` `[P1]` `[Resolved in M49B]`**: `collide_convex_tilegrid` drops fully-interior solid hits and retains stale `pen` on redirected normals.
- **`C2-16` `[P1]` `[Resolved in M49B]`**: `trace_ray_all_into` truncates in slot order instead of retaining nearest `K` hits.
- **`C2-17` `[P1]` `[Resolved in M49B]`**: `TileGrid2D` `point_project` scans all `W * H` tiles and projects interior points to internal seams.
- **`C2-18` `[P1]` `[Resolved in M49B]`**: `move_and_slide_into` re-grounds during upward jumps, overrides `restitution == 0` to `0.8` in `.Bounce`, overflows `hit_count > hits_out.len()`, oscillates in acute corners, and silently clamps `dt` to `0.1`.
- **`C2-19` `[P1]` `[Resolved in M49B]`**: `ConvexPoly2D.from_points` misses non-adjacent near-duplicates; `register_*` accept malformed public structs (incl. OOB-panicking `TileGrid2D`).
- **`C2-20` `[P2]` `[Resolved in M49B]`**: Broadphase/narrowphase perf traps (brute scans in `overlap_shape_into`/`point_contents`/`point_project`/`trace_ray_all_into`, $O(N^2)$ SAP/sensor dedup, unculled `Chain2D`, duplicate sync).
- **`C2-21` `[P2]` `[Resolved in M49B]`**: Numerical guards, deterministic slot tie-breaking, `set_transform` AABB finiteness, `TileGrid2D` rotation handling, and `step_with_collision` solver finiteness checks.

## Group D — Tests, Properties #53–#54, Benches #34–#35, CI & Astro Docs (`13`)

- **`TQ-01` `[P0]` `[Resolved in M49B]`** (`site/src/components/Analytics.astro`): `<script is:inline define:vars>` wraps `function gtag()` in an IIFE without assigning `window.gtag`, silently dropping 100% of custom GA4 click events; regex also accepts `G-XXXXXXXXXX`.
- **`TQ-02` `[P1]` `[Resolved in M49B]`** (`fletch_tests.blood`): `collision3d_queries_zero_alloc` ran on 4 plain boxes and missed empty-air sub-calls (hiding `subshape_vs_trimesh` heap alloc).
- **`TQ-03` `[P1]` `[Resolved in M49B]`** (`fletch_tests.blood`): M48 `step_with_collision` test omits `TileGrid2D`, `.Kinematic` colliders, `.Box` bodies, and simultaneous body-vs-body + body-vs-world solving.
- **`TQ-04` `[P1]` `[Resolved in M49B]`** (`fletch_tests.blood`): Missing 3D rotations, non-Circle 2D sweeps, `Chain2D.closed_loop`/two-sided/backface, `ConvexPoly2D.from_points`, `TileGrid2D` anti-snag, `collide_pair`, and `collide_mover_into` tests.
- **`TQ-05` `[P1]` `[Resolved in M49B]`** (`fletch_tests.blood`): Both SAP kernels (`dyn_count >= 2`) never executed in M47/M48 sensor tests or Properties #53–#54.
- **`TQ-06` `[P1]` `[Resolved in M49B]`** (`fletch_tests.blood`): Missing `CFLAG_DISABLED`, `ignore_sub_group`, `ignore_body`, successful `unregister_*`, and collider handle-reuse coverage.
- **`TQ-07` `[P1]` `[Resolved in M49B]`** (`fletch_tests.blood`): Properties #53–#54 omit overlap parity, rotations/complex shapes, dynamic collider parity, and full ray/sweep/mover invariants.
- **`TQ-08` `[P1]` `[Resolved in M49B]`** (`examples/showcase/bench_engine.blood`): Bench #34 & #35 repeat 100 rays / 25 hulls 20×, #35 rays miss `TileGrid2D`, #34 lacks rotations, missing parity assertions, warmups, and full sinks.
- **`TQ-09` `[P1]` `[Resolved in M49B]`** (`site/package.json`): Astro `5.18.2` `glob-loader` incremental `Duplicate id` warning fixed by `astro build --force`.
- **`TQ-10` `[P1]` `[Resolved in M49B]`** (`docs/BENCHMARKS.md`, `site/src/content/docs/{verification,simulation}.md`): Qualify `Time` column clearly, list `hull500=176.747 ms` (before M49A speedup!) and update to measured M49 timings + warmup notes.
- **`TQ-11` `[P2]` `[Resolved in M49B]`** (`site/src/content/docs/simulation.md`, `site/src/data/fletch.ts`): Sync stale `2.54×` SAP speedup, `barPct: 39.1`, and `physics3d.blood:1083` -> `1115`.
- **`TQ-12` `[P2]` `[Resolved in M49B]`** (`.github/workflows/pages.yml`): Trigger Astro site build check on `pull_request` (deploy gated on `main` push).
- **`TQ-13` `[P2]` `[Resolved in M49B]`** (`docs/ROADMAP.md`, `fletch_tests.blood`): Remove numeric GA4 property ID from `ROADMAP.md:325`; exercise remaining `Collision3D`/`Collision2D` effect-layer methods and `trace_ray_all_into` truncation check.

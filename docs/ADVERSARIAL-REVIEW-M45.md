# Adversarial Review #15 — M45 (`ConvexHull3D`, GJK+EPA, `PhysicsWorld3D`, Tests, Wasm32 & Docs)

**Commit reviewed:** `26a8dfd` (M45)  
**Date:** `2026-12-25`  
**Method:** 4 parallel read-only adversarial audits across `pkg/fletch/gjk3d.blood` (builder & narrowphase/casts), `pkg/fletch/physics3d.blood` / `pkg/fletch/ragdoll.blood`, and tests/benchmarks/Wasm32/CI/docs.  
**Total findings:** **`44`** (`9 P0`, `25 P1`, `10 P2`).  
**Remediation status:** **`44/44` resolved (M46)**.

> **M46 Verification Summary:** `blood check` ok, `blood lint pkg/ examples/` `0` findings, `189/189` tests (`--skip-tag display`, `26` skipped), `52/52` VM `std.Tape` properties (`--seeds 0:64`), **`45/45` strict `--prove` kernels (`0 checked`)** (`gjk3d_support_index` `4/0`, `convex_hull_world_aabb` `11/0`, `epa_find_closest_face` `5/0`, `epa_vis_has_edge` `3/0`), `FLETCH_BENCH_ENGINE=1` (`physics3d_256x100` `contacts=55648/55648`, #33 `physics3d_convex_capsule_128x100` `129.953 ms` / `warm_contacts=2,804` / `contacts=31,784`), `8/8` macOS ASan suites, `hello_frame` `fnv1a=14484642444526898942`, Wasm32 `--release --opt z` (`fletch_web` `197,778 B` `+0 B`, `nebula_drift_web` `177,418 B` `+0 B`, `terra_bot_web` `398,171 B`, `0` imports, `stable30=ok`), Chrome 159 CDP `10/10` (`terra-webgpu` `614` / `terra-webgl2` `607`). On `T05`: deduplicated `GjkVec`/`gv_*` onto `P3DVec`/`dv_*` and factored pair dispatch; multi-point manifold clippers, capsule/hull terrain probes, and convexity-repaired EPA bring `terra_bot_web.wasm` to `398,171 B` with `0` imports.

---

## Axis 1 — `ConvexHull3D` Builder (`pkg/fletch/gjk3d.blood` L1–685)

| ID | Sev | Area | Summary | Status |
|---|---|---|---|---|
| `H01` | P0 | `from_points` | Positive visibility threshold (`> eps * 0.5`) + silent winding flip in `make_hull_face` breaks manifoldness on rotated prisms/cylinders (175/200 rotated 24-cylinders fail) | Queued (M46) |
| `H02` | P0 | `from_points` | Partial horizon commit (`added > 0`) + unscaled `lsq <= 1e-18` area threshold punches open holes in small hulls (`prism(1e-4, 1e-4, 16)`) | Queued (M46) |
| `H03` | P0 | `is_valid` / `duplicate` | Missing `face_offsets.len() == face_normals.len()`, caps, finiteness, and index checks allow OOB panics, false `t = 0` ray hits, and poisoned SAP bounds | Queued (M46) |
| `H04` | P1 | `from_points` | `inertia_unit_mass` / `out_offsets` cast to `f32` without finiteness check (`box_hull(1e20)` returns `+Inf` inertia, freezing rotation) | Queued (M46) |
| `H05` | P1 | `from_points` / `contains_local_point` | Unshifted mass-property integrals, origin-based `i_floor` & ignored `centroid`, `f32` plane-offset precision loss far from origin, and `bound_radius`-scaled containment `eps` | Queued (M46) |
| `H06` | P1 | `from_points` | `1e-7` vs `1e-6` threshold gap collapses thin boxes (`box_hull(1000, 0.001, 1000)`) to 4-vertex tetrahedra; unscaled `eps` degrades small hulls | Queued (M46) |
| `H07` | P1 | `from_points` | Expansion loop conflates skipped points with `MAX_CONVEX_HULL_VERTS`; `vol_sum <= 0` masked via `sgn`; inscribed truncation undocumented | Queued (M46) |
| `H08` | P2 | `convex_hull_world_aabb` | `f64 -> f32` cast can overflow to `±Inf` near `f32::MAX`; `rot` normalized 4× in `f32` via `gv_quat_axes` | Queued (M46) |
| `H09` | P2 | `gjk3d_support_index` | Non-finite `local_dir` returns index `0` even when `vertices[0]` is `NaN` | Queued (M46) |
| `H10` | P2 | `to_mesh` / `from_points` | `to_mesh` skips `is_valid()`/finiteness checks; `from_points` pushes new faces instead of reusing dead slots | Queued (M46) |

---

## Axis 2 — GJK+EPA Narrowphase & Swept Casts (`pkg/fletch/gjk3d.blood` L675–1699)

| ID | Sev | Area | Summary | Status |
|---|---|---|---|---|
| `G01` | P0 | `gjk_sphere_cast_hull_f64` | Planar `max_sep <= 1e-4` termination causes phantom hits in empty air near sharp hull edges/vertices | Queued (M46) |
| `G02` | P0 | `gjk_simplex_update` / `gjk_epa_prims` | Unnormalized `dir` vs `-1e-12`, missing duplicate/progress checks, scale-dependent thresholds, and missing `dot(ba, bo) >= 0` in `n == 2` cause false hits | Queued (M46) |
| `G03` | P0 | `expand_simplex_to_tet` / `make_epa_face` | Non-enclosing initial tet + `d = max(d, 0.0)` clamping causes shallow overlaps (`pen <= 1e-5`) to break early and return `MISS` | Queued (M46) |
| `G04` | P0 | `epa_solve` | `> 1e-9` visibility gap + silent winding flip + unrolled-back partial stitching corrupt polytope manifoldness | Queued (M46) |
| `G05` | P0 | `gjk_sphere_cast_hull_f64` | Non-conservative `max(max_sep * 0.5, 0.01)` step tunnels past grazing hits; 32-step cap causes false misses | Queued (M46) |
| `G06` | P1 | `gjk_simplex_update` | `n == 4` never falls through to `n == 3` Voronoi reduction, trapping simplex in `3 ↔ 4` ping-pong on curved shapes | Queued (M46) |
| `G07` | P1 | `gjk_collide_capsule_capsule_into` | `abs(par) > 0.995` parallel branch skips `closest_seg_seg_f64`, underestimating crossing penetration / emitting opposing normals | Queued (M46) |
| `G08` | P1 | analytical capsules | Missing `radius <= 0` and `is_finite(half_height)` guards allow negative-penetration hits and silent `NaN` swallowing | Queued (M46) |
| `G09` | P1 | GJK box/capsule wrappers | Missing `half_extents <= 0` and `is_finite(half_height)` guards invert box support or swallow `NaN` | Queued (M46) |
| `G10` | P1 | `epa_solve` | Unsound `pos_b - pos_a` `f_len < 4` fallback fabricates large sideways penetration; winner selection lacks triangle-projection check | Queued (M46) |
| `G11` | P1 | hull casts / `is_valid` | `NaN` inputs return `.Some((0.0, ...))` inside `f64` hull cast helpers; `face_offsets.len()` unchecked in `is_valid()` | Queued (M46) |
| `G12` | P2 | `epa_solve` | `free_cap` omits existing dead face slots; `h_len >= 128` truncates horizon silently | Queued (M46) |
| `G13` | P2 | analytical capsules | Coincident `capsule_sphere_contact_f64` defaults to `+Y` (axial); `closest_seg_seg_f64` `denom > 1e-18` unscaled | Queued (M46) |
| `G14` | P2 | hull casts | Non-unit `dir` breaks `max_dist`/`inside` normal inside helpers; `gjk_sphere_cast_hull_f64` round-trips `f64 -> f32 -> f64` per step | Queued (M46) |

---

## Axis 3 — `PhysicsWorld3D` M45 Integration (`pkg/fletch/physics3d.blood`, `ragdoll.blood`)

| ID | Sev | Area | Summary | Status |
|---|---|---|---|---|
| `P01` | P0 | `register_convex_hull` / `compute_mass_inertia` | `is_valid()` allows missing `face_offsets`, inverted AABBs, or `NaN` inertia into `PhysicsWorld3D` | Queued (M46) |
| `P02` | P1 | `sphere_cast` (`.ConvexHull`) | Inherits phantom edge/vertex hits and wrong normals/points from `gjk_sphere_cast_hull_f64` | Queued (M46) |
| `P03` | P1 | `sphere_cast` (`.Capsule`/`.Sphere`) | Initial overlap (`t == 0`) returns `-dir` normal and interior/far-side contact point | Queued (M46) |
| `P04` | P1 | `emit_pair_contacts` | Single-point GJK+EPA contacts produce tipping torque on off-center cubes and seesaw rocking on horizontal capsules | Queued (M46) |
| `P05` | P1 | `emit_terrain_contacts` (`.Capsule`) | `[bot, mid, top]` tie drops top endcap; blind gaps for `hh > r`; duplicate contacts when `hh == 0` | Queued (M46) |
| `P06` | P1 | `emit_terrain_contacts` (`.ConvexHull`) | Vertex-only probes tunnel over terrain ridges; unspread top-4 causes flat prisms to wobble | Queued (M46) |
| `P07` | P1 | `compute_mass_inertia` / `from_points` | `0.05 * bound_r2` floor bloats elongated hull axial inertia 30–40×; off-center COM mismatch | Queued (M46) |
| `P08` | P2 | `spawn` | Pops slot from `w.free_list` before rejecting invalid/stale `ConvexHullId` | Queued (M46) |
| `P09` | P2 | `body_world_aabb` / `query_aabb` | `f32` hull AABB rounds inward 1–2 ULPs (grazing SAP/brute risk); `query_aabb` uses bloated OBB proxy instead of `convex_hull_world_aabb` | Queued (M46) |
| `P10` | P2 | `debug_draw` (`.Capsule`) | Omits hemispherical endcap meridian arcs | Queued (M46) |

---

## Axis 4 — Tests, Benchmarks, Wasm32 & Docs

| ID | Sev | Area | Summary | Status |
|---|---|---|---|---|
| `T01` | P1 | `fletch_tests.blood` | Missing rotated shapes, 5 reversed pair orders, off-center hulls, `>64`-vert build, corner-grazing `sphere_cast`, and direct `convex_hull_world_aabb` test | Queued (M46) |
| `T02` | P1 | `fletch_tests.blood` | `@budget(max_heap_allocs: 0)` only ran pre-touchdown step 0 with 1 capsule/1 hull; no `step_on_terrain` budget wrapper | Queued (M46) |
| `T03` | P1 | `bench_engine.blood` #33 | 4-step warmup has 0 contacts; homogeneous shape columns; dead `* 0u64`; missing `rotation` sink | Queued (M46) |
| `T04` | P1 | Property #52 | Omits `step_on_terrain`, rotations, SAP-vs-brute pose parity, and 6 of 7 `gjk_collide_*` functions | Queued (M46) |
| `T05` | P1 | Wasm32 footprint | `terra_bot_web.wasm` `+31,595 B` (`+9.1%`); duplicate `GjkVec`/`gv_*` helpers, duplicated pair dispatch, and 14 `epa_solve` trap sites | Queued (M46) |
| `T06` | P1 | `fletch_tests.blood` | Missing `NaN`/`Inf`/negative-dimension tests across `ConvexHull3D.*`, `gjk_collide_*`, `Body3DDef`, and casts | Queued (M46) |
| `T07` | P1 | `fletch_tests.blood` | Missing hull slot reuse / stale handle post-reuse / `despawn`+`unregister` / `.ConvexHull` `set_body_kind` checks | Queued (M46) |
| `T08` | P1 | `fletch_tests.blood` | Ragdoll capsule test skips `sync_to_pose_into`/transitions/`.ConvexHull` limbs; `debug_draw` check vacuous for `.Capsule`/`.ConvexHull` | Queued (M46) |
| `T09` | P1 | Docs / `--prove` | `convex_hull_world_aabb` attributed to `step`/GJK+EPA despite being build-time only; EPA inner loops unproved | Queued (M46) |
| `T10` | P2 | Docs / Astro site | Stale `"FLETCH M43"` (`getting-started.md`), `"non-Copy SoA"` (`simulation.md`/`ROADMAP.md`), hardcoded home sizes (`index.astro`), bar normalization (`fletch.ts`), and `BENCHMARKS.md` warmup prose | Resolved (M46) |

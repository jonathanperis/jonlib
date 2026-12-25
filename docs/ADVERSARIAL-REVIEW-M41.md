# Adversarial Review #13 — M40B & M41 (`4f5b227`)

Four-axis read-only audit covering `pkg/jonlib/lod.blood` (QEM mesh simplification & `LodGroup3D`), `pkg/jonlib/ragdoll.blood` + `PhysicsWorld3D.set_body_kind`, M41 tests/properties/benchmarks/CI/docs, and M40B native fixes (`4dfb86d`) across `pkg/jonlib_{mac,ios,linux,android,win}`.

**Status:** `59/59` resolved across **M42A** (`L01`–`L15`, `G01`–`G14`, `T01`–`T18`, `47/59`) and **M42B** (`N01`–`N12`, `12/59`).

## Summary

| Domain | Scope | P0 | P1 | P2 | Total |
|---|---|---:|---:|---:|---:|
| **QEM LOD (`L*`)** | `pkg/jonlib/lod.blood` | 2 | 8 | 5 | 15 |
| **Ragdoll & Physics3D (`G*`)** | `pkg/jonlib/ragdoll.blood`, `pkg/jonlib/physics3d.blood` | 2 | 8 | 4 | 14 |
| **Tests, Bench, CI & Docs (`T*`)** | `jonlib_tests.blood`, `bench_engine.blood`, `ci.yml`, docs | 0 | 14 | 4 | 18 |
| **M40B Native & Audio (`N*`)** | `pkg/jonlib_{mac,ios,linux,android,win}` (`4dfb86d`) | 0 | 6 | 6 | 12 |
| **Total** | | **4** | **36** | **19** | **59** |

---

## 1. QEM Mesh Simplification & LOD (`L01`–`L15`) — *Resolved in M42A*

- **`L01` [P0]** `pkg/jonlib/lod.blood:728-751` (also `335`, `383`, `413`, `664`) — `guard < 1024u32` truncation + uncollected dead corners corrupt topology and tear meshes.
  - **Fix:** Remove the `1024` cap (bound only by `corner_next.len()` as a sanity guard on strictly acyclic corner lists), and unlink dead corners in-place via `prev` pointer during traversal in `check_collapse_flips`, `edge_has_live_tri`, and `collect_neighbors_into`.
- **`L02` [P0]** `pkg/jonlib/lod.blood:558-572, 598-603` (`203-206`) — Non-finite/unreferenced vertices hijack origin geometry at `(0, 0, 0)`, and `quantize_coord` without bbox-min shift clamps/empties off-origin meshes.
  - **Fix:** Track `referenced: Vec<bool>` from `valid_orig` and push only referenced finite vertices into `keys`; subtract `(min_x, min_y, min_z)` before multiplying by `inv_eps` in `quantize_coord`.
- **`L03` [P1]** `pkg/jonlib/lod.blood:322-371, 718-719` — Missing link-condition check allows non-manifold pinches and duplicate opposite-winding faces (e.g., collapsing a tetrahedron/3-ring tube).
  - **Fix:** Before committing `(ua, ub)`, verify every common live neighbor `w` belongs to a live triangle `(ua, ub, w)` and reject interior edges joining two boundary vertices.
- **`L04` [P1]** `pkg/jonlib/lod.blood:702-708, 725, 754-769` — `max_pushes` freezes collapsed vertices after `pos_ver[ua]` increments; `max_iters < max_pushes` aborts early on stale pops.
  - **Fix:** Scale `max_iters >= initial_edges + max_pushes` (or count accepted collapses) and break out cleanly when `pushes >= max_pushes` rather than leaving a half-updated vertex disconnected.
- **`L05` [P1]** `pkg/jonlib/lod.blood:652-679` — Boundary detection ignores non-manifold edges (`run >= 3`) and double-sided/duplicate undirected edges (`run == 2`).
  - **Fix:** Track directed half-edges alongside undirected keys; apply boundary/crease quadrics when `run != 2` or when both incident triangles share the same directed edge.
- **`L06` [P1]** `pkg/jonlib/lod.blood:203-206, 558-568` — Grid-quantized welding splits coincident seam vertices straddling half-integer cell boundaries.
  - **Fix:** After cell sorting, merge vertices in neighboring `+0/+1` cells within Euclidean distance `<= eps`.
- **`L07` [P1]** `pkg/jonlib/lod.blood:857-881` — `LodGroup3D.select_lod` upgrade hysteresis skips intermediate levels (`prev=2, frac=0.31 -> 2` instead of `1`), OOB `prev_lod` coerces to `0`, and non-monotonic thresholds shadow levels.
  - **Fix:** Step upward level-by-level from `prev` toward `cand` checking each upgrade threshold `min_screen_fraction * (1 + hyst)` (and symmetrically for downgrades); return `cand` directly if `prev_lod >= n`; validate/sort descending thresholds.
- **`L08` [P1]** `pkg/jonlib/lod.blood:898-916` — `generate_lod_chain` compounds error sequentially from `prev_mesh`, leaves `ratios` unsorted/unvalidated, computes `tgt` from raw `base_tris` in `f32` (floor `4.0`), and overwrites the last level's threshold to `0.0`.
  - **Fix:** Simplify every LOD from `lod0`, filter/dedup/sort `ratios` descending, compute `tgt` in `f64` from `lod0_tris` clamped to `[1, lod0_tris]`, and assign `0.0f32` directly on the last level.
- **`L09` [P1]** `pkg/jonlib/lod.blood:87-91, 101-124` — `Quadric4.optimal_pos` overflows `mid` before halving, loses scale invariance on small meshes (`scale = max(trace, 1.0)`), accepts negative `det`, uses absolute `+ 1e-6` in `max_r2`, and solves in unshifted world space.
  - **Fix:** Compute `mid_d = 0.5 * (p0_d + p1_d)` in `f64`, translate `Q` to local origin `mid_d`, normalize the 3×3 matrix by `trace` requiring `det > 1e-10`, and compute relative distance bounds without overflow.
- **`L10` [P1]** `pkg/jonlib/lod.blood:167, 355, 360, 457, 463, 792, 814` — Hard-coded absolute cutoffs break micro-scale meshes; `sqrt(ol2 * nl2)` overflows on huge triangles; `nx.to_f32()` overflows before normalization.
  - **Fix:** Use scale-relative degeneracy tolerances (`n_len_sq <= (|e1|^2 * |e2|^2) * 1e-12`), compute `sqrt(ol2) * sqrt(nl2)`, and accumulate/normalize normals in `f64` before casting to `f32`.
- **`L11` [P2]** `pkg/jonlib/lod.blood:175, 178-180, 700-701` — `max_error = NaN` silently disables the error cap; area-weighted cost scales as `L^4`; post-add quadric finiteness is unchecked.
  - **Fix:** Reject `NaN` `max_error` (return sanitized copy with 0 collapses), document area-weighted squared error units, and verify post-add `sum.is_finite()` before writing `out_q[i]` / `pos_q[ua]`.
- **`L12` [P2]** `pkg/jonlib/lod.blood:70, 220-224` — `eval` hides non-finite energy behind `1e30`; `qem_edge_less` breaks strict weak ordering on `NaN`.
  - **Fix:** Return `+Inf` on non-finite energy, skip collapsing non-finite-cost edges regardless of `max_error`, and order non-NaN `<` NaN explicitly in `qem_edge_less`.
- **`L13` [P2]** `pkg/jonlib/lod.blood:537-551, 773-817` — Per-`oi` normal recomputation seams smooth meshes on UV borders; early-return path retains degenerate/zero-area tris that the main path strips.
  - **Fix:** Accumulate normals per welded position for corners whose original normals agree within a crease angle, and align early-return degenerate filtering.
- **`L14` [P2]** `pkg/jonlib/lod.blood:281-313, 574-586` — Power-of-two Shell sort (`gap /= 2`) is `O(n^2)` worst case.
  - **Fix:** Switch to zero-alloc heapsort or Ciura/Knuth gap sequence.
- **`L15` [P2]** `pkg/jonlib/lod.blood:883-894` — `compute_mesh_bounding_radius` is origin-centered and clamps tiny meshes up to `0.5f32`.
  - **Fix:** Measure radius from the AABB center and keep actual positive `r` (fallback `0.5f32` only for empty/degenerate meshes).

---

## 2. Ragdoll3D & `PhysicsWorld3D.set_body_kind` (`G01`–`G14`) — *Resolved in M42A*

- **`G01` [P0]** `pkg/jonlib/ragdoll.blood:353-367` (+ `physics3d.blood:934-940`) — Kinematic double-integration produces `v, 0, v, 0` velocity oscillation and teleports bodies on momentum frames.
  - **Fix:** Store `prev_pose_pos`/`prev_pose_rot` + `has_prev_pose` + cached `pose_vel`/`pose_ang_vel` on `Ragdoll3D` (reset on spawn/`deactivate_kinematic`/teleport), zero velocity on first call or `safe_dt == 0.0`, and apply cached momentum inside `activate_dynamic` instead of letting `physics3d_integrate` integrate kinematic target positions a second time.
- **`G02` [P0]** `pkg/jonlib/ragdoll.blood:134, 148, 348-366, 429-478` — `local_offset` is ignored after spawn, and `sync_to_pose_into` mixes world-space body poses with root-local skeleton seeding.
  - **Fix:** Pass `root_pos: math.Vec3, root_rot: math.Quat` to `sync_to_pose_into`, seed `world_scratch` with `root_m` (transforming root-limb poses by `root_m^-1`), and unify `local_offset` semantics cleanly across spawn, kinematic drive, and sync (apply bone-local offset / inverse offset, or document and remove dead `r.local_offsets`).
- **`G03` [P1]** `pkg/jonlib/ragdoll.blood:77-108, 371-388` (+ `physics3d.blood:2238-2244`) — `activate_dynamic` re-zeros hinge `ref_a`/`ref_b` to the current animated pose, shifting knee/spine limits away from anatomical rest.
  - **Fix:** Capture bind-pose `ref_a`/`ref_b` at spawn and pass them via optional fields on `Joint3DDef`; early-return if `r.is_dynamic` is already `true`.
- **`G04` [P1]** `pkg/jonlib/ragdoll.blood:129, 151, 165-166, 341` — Silent early return when `skel.nodes.len() > max_node` and unbounded scratch allocation on bogus `bone_node`.
  - **Fix:** Validate/cap `bone_node` (e.g. `<= 4096u64`) and grow `scratch_local`/`scratch_world` lazily (or expose `set_kinematic_pose_into` returning `bool`).
- **`G05` [P1]** `pkg/jonlib/ragdoll.blood:302, 307, 317-325, 434` — Missing cycle detection and matrix/TRS finiteness guards in `compute_pose_world_mats_into` and `sync_to_pose_into`.
  - **Fix:** Port `visited: [i32; 32]` cycle breaking and `mat4_is_finite`/TRS finiteness guards from `anim.blood:710-750`.
- **`G06` [P1]** `pkg/jonlib/ragdoll.blood:442-477` — `sync_to_pose_into` breaks on non-topological parents (`p >= i`), child-before-parent limb order, unmapped intermediate bones, self-parenting, duplicate `bone_nodes`, and non-unit parent scale (`scales[ni] = Vec3.ONE`).
  - **Fix:** Seed `world_scratch` via cycle-guarded ancestor walks, write all valid physics limb transforms first (deduping & rejecting `p == ni`), propagate unmapped descendants before inverting parents, and preserve extracted local scale.
- **`G07` [P1]** `pkg/jonlib/ragdoll.blood:241-264` — `mat4_extract_unit_quat` mishandles mirrored (`det < 0`) and sheared matrices.
  - **Fix:** Extract signed axis scales (flipping one axis when `x.dot(y.cross(z)) < 0`) and Gram-Schmidt orthonormalize before converting to quaternion.
- **`G08` [P1]** `pkg/jonlib/ragdoll.blood:391-402` & `physics3d.blood:2523-2541` — `.Dynamic -> .Kinematic` leaves stale `vel`/`ang_vel`, causing limbs to fly apart and transfer phantom velocity after `deactivate_kinematic`.
  - **Fix:** Zero `vel` and `ang_vel` in `deactivate_kinematic` and in `set_body_kind` when transitioning to `.Kinematic`.
- **`G09` [P1]** `pkg/jonlib/physics3d.blood:2523-2541` (`59-79, 2427-2428`) — `set_body_kind(id, .Dynamic, m)` preserves `gravity_scale == 0.0` from `static_box`/`static_sphere`; `spawn` keeps ignored velocity on `.Static` bodies.
  - **Fix:** Reset `gravity_scale = 1.0f32` on `.Static -> .Dynamic` when `gravity_scale == 0.0f32`, and zero `vel`/`ang_vel` in `spawn` for `.Static` bodies.
- **`G10` [P1]** `pkg/jonlib/physics3d.blood:317-356, 2523-2541` — `set_body_kind(id, .Dynamic, mass)` silently replaces invalid (`<= 0`, `NaN`, `Inf`) `mass` with `1.0` and returns `true`.
  - **Fix:** Return `false` without mutating the body when `kind == .Dynamic && (!std.f32.is_finite(mass) || mass <= 0.0f32)`.
- **`G11` [P2]** `pkg/jonlib/ragdoll.blood:204-236` — Humanoid preset keeps mass fixed at `71 kg` across `scale in [0.2, 10.0]`, has knee/spine hinge sign vs `-Z`-forward `l`/`r` labels, places shoulder pivot `0.20s` below arm top, and sets unused limit values on `.BallSocket` joints.
  - **Fix:** Scale masses by `s * s * s` (clamped), align hinge axes/limits with facing convention, raise shoulder `local_anchor_child.y` toward the arm top (shifting `local_offset` down), and clear/document unused `.BallSocket` limit fields.
- **`G12` [P2]** `pkg/jonlib/ragdoll.blood:77-108, 134-169, 341-366, 371-388, 485-499` — Partial spawn/attach leaves `Body3DId.NONE`/`is_dynamic = true`, `f32` `v.length()` overflows to `Inf -> 0`, `set_kinematic_pose` lacks `!r.is_dynamic` and non-finite root guards, `despawn` leaves `joint_defs`, and parallel vecs are `pub`.
  - **Fix:** Guard `set_kinematic_pose` on `!r.is_dynamic`, skip non-finite roots, compute `vl` in `f64`, validate live slots/joint attachment counts, clear `joint_defs` on `despawn`, clear `is_dynamic`/`joints` when `!any_live`, and make parallel vecs `priv` with accessors (or keep read-only getters).
- **`G13` [P2]** `pkg/jonlib/physics3d.blood:1502, 1788, 2523-2541, 2843, 2915` — Preserving joints when both endpoints become non-dynamic wastes joint slots and forces `physics3d_solve_coupled`.
  - **Fix:** Gate `physics3d_solve_coupled` on active joints with at least one dynamic endpoint and document freeze/unfreeze behavior.
- **`G14` [P2]** `pkg/jonlib/ragdoll.blood:469, 477` — `sync_to_pose_into` increments `synced` even when `trs_active` is too short for a `has_matrix` node.
  - **Fix:** Increment `synced` only when `ni < ta_len || !skel.nodes[ni].has_matrix`.

---

## 3. Tests, Benchmarks, CI & Docs (`T01`–`T18`) — *Resolved in M42A*

- **`T01` [P1]** `README.md:62` vs `docs/BENCHMARKS.md:29-58` — 17 engine numbers in `README.md:62` are stale M40A measurements mixed beside 3 M41 numbers.
  - **Fix:** Sync all 17 numbers in `README.md:62` to match `docs/BENCHMARKS.md:29-58` (same release run).
- **`T02` [P1]** `docs/BENCHMARKS.md:153-188` — `## Reproducible Commands` omits `blood profile jonlib.lod_accumulate_quadrics --prove` (`36` vs `37`).
  - **Fix:** Append `blood profile jonlib.lod_accumulate_quadrics --prove`.
- **`T03` [P1]** `pkg/jonlib/jonlib_tests.blood:6446-6448` — Vacuous cube simplification assertion (`> 0 && <= cube.indices.len()`), no vertex/normal/bounds checks.
  - **Fix:** Assert actual reduction (`<= 8` tris or `< 12`), valid indices, finite unit normals, and bounds `[-0.51, 0.51]`.
- **`T04` [P1]** `pkg/jonlib/jonlib_tests.blood:6422-6467` — Zero coverage of open/boundary-edge meshes (`add_boundary_quadric` untested).
  - **Fix:** Add an open subdivided plane/heightmap simplification test verifying interior reduction and preserved outer perimeter.
- **`T05` [P1]** `pkg/jonlib/jonlib_tests.blood:6423-6441` — Torus test lacks watertight/welded-edge check, volume/bbox retention, UV `[0, 1]` check, `lod50` validation, and tight triangle bounds.
  - **Fix:** Validate `lod50` + `lod25`, verify welded-edge valence `== 2`, tight tri counts, bounding box/volume retention, and UVs in `[0, 1]`.
- **`T06` [P1]** `pkg/jonlib/jonlib_tests.blood:6450-6452` — `max_error` test misses coplanar `1e-6` collapse and monotonic `tri_0 >= tri_small >= tri_unbounded`.
  - **Fix:** Test flat grid at `1e-6` and monotonic torus triangle counts across `0.0`, small positive, and `-1.0`.
- **`T07` [P1]** `pkg/jonlib/jonlib_tests.blood:6468-6483` — `LodGroup3D` hysteresis tests only downgrade, missing upgrade hysteresis and degenerate inputs.
  - **Fix:** Test upgrade hysteresis (`frac=0.31` stays `1`, `0.33` upgrades to `0`), empty `levels`, invalid `radius`/`fovy`/`cam_pos`/`prev_lod`, and clamped `hysteresis`.
- **`T08` [P1]** `pkg/jonlib/jonlib_tests.blood:6485-6527` — Zero direct unit tests for `PhysicsWorld3D.set_body_kind`.
  - **Fix:** Add unit test covering `Dynamic <-> Static <-> Kinematic`, `gravity_scale` recovery, invalid/NaN/0 mass rejection, stale handles, and live joint continuity.
- **`T09` [P1]** `pkg/jonlib/jonlib_tests.blood:6496-6526` — Missing `Ragdoll3D` lifecycle/edge tests (`activate_dynamic(false)`, deactivate->reactivate, `set_kinematic_pose` with `w.step()` in between, `ang_vel`, non-unit/NaN `root_rot`, invalid `spawn_from_defs` joints, OOB `apply_limb_impulse`, double-`despawn`).
  - **Fix:** Add focused lifecycle/edge assertions exercising every transition and failure guard.
- **`T10` [P1]** `pkg/jonlib/jonlib_tests.blood:6508-6521` — Weak ragdoll floor/FK assertions (`pelvis_p.y < head_p0.y` true at spawn; `> -0.5` allows 0.5 m sink; no FK round-trip verification after `sync_to_pose_into`).
  - **Fix:** Record `pelvis_p0.y`, assert fall `>= 0.5 m` and floor `>= -0.05`, check all 10 limbs and joint anchor separation, and verify FK round-trip from synced `pose`.
- **`T11` [P1]** `pkg/jonlib/jonlib_tests.blood:6529-6561` — Property #48 allows empty output on clean seeds, omits unit-normal check, uses loose position bound, and fuzzes only closed toruses.
  - **Fix:** Assert `out.indices.len() > 0` and `verts <= base.verts` on clean seeds, check unit normals, tighten bound to `rx + ry + 0.5`, and include open grids.
- **`T12` [P1]** `pkg/jonlib/jonlib_tests.blood:6563-6603` — Property #49 zeroes `hysteresis`, fixes `prev_lod = 0`, checks only yaw with `start_dynamic = true`, and never bounds limb positions or joint separation.
  - **Fix:** Fuzz `hysteresis`, `prev_lod`, `d_near` across all LOD bands, pitch/roll/non-unit `root_rot`, and bound limb positions/joint distances.
- **`T13` [P1]** `examples/showcase/bench_engine.blood:797-808, 907` (+ `docs/BENCHMARKS.md:24, 60`) — Bench #29 is cold `N=1` with a weak `vertices[0]` sink (`sink=1`).
  - **Fix:** Warm up once, run `N=20` reporting ms/run, use a strided multi-field sink across both `lod50`/`lod25`, and note warmup in `BENCHMARKS.md:24`.
- **`T14` [P1]** `examples/showcase/bench_engine.blood:810-834, 908` (+ `docs/BENCHMARKS.md:61`) — Bench #30 sinks only `limbs[0]` positions (canceling to `sink=-1`), discards contacts, and warms 1 air step only.
  - **Fix:** Accumulate contact count + all 80 limb positions/rotations without cancellation, and note physics-step-only scope in `BENCHMARKS.md:61`.
- **`T15` [P2]** `docs/ROADMAP.md:264, 270, 276` — Historical M38–M40 entries say `7/7` ASan suites while M41 says `8/8` (all run the same 8 macOS `--asan` targets).
  - **Fix:** Clarify `8` suites on macOS (`7` non-display on Linux) or annotate `ROADMAP.md`.
- **`T16` [P2]** `docs/BENCHMARKS.md:67-69` — `jonlib_web`/`nebula_drift_web` rows retain `M39` tags while `README.md:63` attributes them to M41; `terra_bot_web` lists M40A features instead of `-345 B` delta.
  - **Fix:** Align tags clearly (`last changed M39`, re-verified M41; `terra_bot_web` `-345 B` vs M40A).
- **`T17` [P2]** `README.md:60`, `docs/ROADMAP.md:281` — Says `180/180` tests (`26` skipped) without mentioning `--skip-tag display` (28 total `@target` tests including 2 display-tagged).
  - **Fix:** Specify `180/180` tests (`--skip-tag display`, `26` cross-OS skipped).
- **`T18` [P2]** `pkg/jonlib/jonlib_tests.blood:6430-6482` — Untested `lod.blood` paths: `tri_count <= target_tris` sanitization copy, `target_tris == 0`, direct `Quadric4` math, and degenerate `generate_lod_chain`.
  - **Fix:** Add compact assertions covering each path.

---

## 4. M40B Native & Audio Fixes (`N01`–`N12`) — *Resolved in M42B*

- **`N01` [P1]** `pkg/jonlib_mac/renderer.blood:960-964`; `pkg/jonlib_ios/window_ios.blood:966-970`; `pkg/jonlib_linux/window_linux.blood:821-825`; `pkg/jonlib_android/window_android.blood:819-823`; `pkg/jonlib_win/window_win.blood:728-732` — `snapshot_image()` returns early on `ctx.frame_failed` without unwinding open RTs / `abort_frame` or clearing batches; Linux/Android/Win also skip clearing batches after `flush()` fails.
  - **Fix:** Clear batches and run `abort_frame`/RT-discard unwind on entry `if ctx.frame_failed`; clear batches on post-`flush()` failure on Linux/Android/Win.
- **`N02` [P1]** `pkg/jonlib_mac/renderer.blood:175-182` (`jonlib_mac.m:2756-2760`); `pkg/jonlib_ios/window_ios.blood:181-188` (`jonlib_ios.m:2930-2934`) — `Offscreen.clear()` after failure at `rt_depth == 0` with `frame_open == true` calls `begin_frame()` without `abort_frame()`, committing the partial failed `currentCmdBuf`.
  - **Fix:** Call `{Mac,Ios}Sys.abort_frame(ctx.handle)` before `clear_active(...)` when `ctx.frame_failed && ctx.offscreen && ctx.rt_depth == 0u32`.
- **`N03` [P1]** Missed post-`flush()` / post-`flush_3d()` `if ctx.frame_failed { return }` guards across all 5 backends: `draw_shader_impl` (`386/392/761/759/668`), `draw_shader_texture_impl` (`414/420/788/786/695`), `draw_mesh_instanced_3d` (`631/637/266/264/257`), `draw_skybox_3d` (`236/234/227` Linux/Android/Win), `begin_shadow_pass_3d` (`175/173` Linux/Android), and `begin_texture_mode` (`307/313/663/661/579`).
  - **Fix:** Add `if ctx.frame_failed { return }` immediately after `flush()` / `flush_3d()` at each site (resetting `shadow_active = false; shadow_failed = true; shadow_cfg.enabled = false` in Linux/Android `begin_shadow_pass_3d`).
- **`N04` [P1]** `pkg/jonlib_mac/renderer.blood:988-997`; `pkg/jonlib_ios/window_ios.blood:994-1003` — Non-offscreen `snapshot_image()` sets `frame_failed = true` on `window_readback() == 0` without calling `abort_frame()` or clearing `frame_open`.
  - **Fix:** Call `abort_frame(ctx.handle)` and clear `rt_depth = 0u32; frame_open = false` on readback failure.
- **`N05` [P1]** `pkg/jonlib_linux/linux/jonlib_linux.c:2284, 2326-2342, 2360`; `pkg/jonlib_android/android/jonlib_android.c:2314, 2356-2372, 2390, 5528-5531, 5552, 5558` — Remaining `VK_ERROR_DEVICE_LOST` gaps in `vk_recreate_sc_semaphores`, `vk_resize_main_target`, and `jonlib_android_bind_window` (returns `1` even after `vk_lost = 1`).
  - **Fix:** Latch `vk_ready = 0; vk_lost = 1;` on `VK_ERROR_DEVICE_LOST` in all 3 paths and return `0` from `jonlib_android_bind_window` when `win->vk_lost`.
- **`N06` [P1]** `pkg/jonlib_win/win/jonlib_win.c:1728-1732` — `jonlib_win_rt_end` returns `0` without decrementing `c->rt_depth` when `!c->d3d_ready && c->rt_depth > 0`, desynchronizing `c->rt_depth` from `target_stack`.
  - **Fix:** Check `if (c->rt_depth <= 0) return 0;` first, then `if (!c->d3d_ready) { jonlib_win_rt_pop_discard(handle); return 0; }`.
- **`N07` [P2]** `pkg/jonlib_mac/mac/jonlib_mac.m:2306, 2315-2318, 3705`; `pkg/jonlib_ios/ios/jonlib_ios.m:2473, 2482-2485, 3879` — `rt_end` and `end_frame` ignore `flush_2d` failure; `!okClear` in `rt_end` leaves stale `pendingClear`/`pendingDepthClear`.
  - **Fix:** Propagate `flush_2d` failure and clear `pendingClear`/`pendingDepthClear` on `!okClear` in `rt_end`.
- **`N08` [P2]** `pkg/jonlib_win/win/jonlib_win.c:901, 2121, 2350-2364` — `DXGI_ERROR_DEVICE_HUNG` (`0x887A0006L`) and `DXGI_ERROR_DRIVER_INTERNAL_ERROR` (`0x887A0020L`) do not clear `c->d3d_ready`, and `WM_SIZE`/`begin_frame` ignore device-lost HRESULTs.
  - **Fix:** Add `win_hr_device_lost(HRESULT)` covering `REMOVED`, `RESET`, `HUNG`, and `DRIVER_INTERNAL_ERROR` and apply in `end_frame`, `WM_SIZE`, and `begin_frame`.
- **`N09` [P2]** `pkg/jonlib_win/win/jonlib_win.c:2592-2611` — `win_wasapi_hr_fatal` treats transient `AUDCLNT_E_BUFFER_ERROR` (`0x88890018L`) as permanently fatal; 3 unused `AUDCLNT_E_*` `#define`s remain.
  - **Fix:** Exclude `AUDCLNT_E_BUFFER_ERROR` (with `#ifndef` fallback) and remove the 3 unused `#define`s.
- **`N10` [P2]** `pkg/jonlib_linux/window_linux.blood:7, 900-908, 1177`; `pkg/jonlib_android/window_android.blood:7, 898-905, 1174`; `pkg/jonlib_win/window_win.blood:7, 1054, 1368` — Internal guards read stale init-time `vk_active`/`d3d_active` instead of live getters; `WindowControl`/`AppControl` omit `vulkan_is_active()`.
  - **Fix:** Add `is_vk_live()`/`is_d3d_live()` internal checks and expose `vulkan_is_active()` on `WindowControl`/`AppControl`.
- **`N11` [P2]** `pkg/jonlib_linux/linux/jonlib_linux.c:5246-5267, 5287-5306` — Endless `PA_ERR_NODATA` freezes `pa_latency_frames` and polls indefinitely every 20 ms; `(pa_usec_t)-1` with `lat_err == 0` is silently ignored.
  - **Fix:** Zero `last_lat_frames`/`ac->pa_latency_frames` after a bounded consecutive `PA_ERR_NODATA` count while idle, and handle `lat_err == 0` on `(pa_usec_t)-1`.
- **`N12` [P2]** `pkg/jonlib_mac/renderer.blood:430`; `pkg/jonlib_ios/window_ios.blood:436`; `pkg/jonlib_linux/window_linux.blood:803`; `pkg/jonlib_android/window_android.blood:801`; `pkg/jonlib_win/window_win.blood:710` — `draw_postfx_impl` compiles/caches WGSL shaders even when `ctx.frame_failed` is already `true`.
  - **Fix:** Add `|| ctx.frame_failed` to the entry guard in all 5 files.

---

## Verified Clean

- `.github/workflows/ci.yml`: All 3 OS jobs (`linux`, `macos`, `windows`) list the exact same **37** unique `--prove` kernels with anchored regex `'(^|[^0-9])0 checked([^0-9]|$)'`.
- `Quadric4` algebraic formulas (`from_plane`, `add`, `scale`, `eval`, `qem_det3`), `pack_undir_edge`, heap push/pop indexing, `tri_normal_f64`, `add_boundary_quadric` perpendicular cross product, and `lod_projected_fraction` formula are correct.
- `quat_delta_omega` sign/double-cover, `Ragdoll3D.{despawn, is_alive, apply_limb_impulse}` stale-handle safety, and zero warm-start staleness across `set_body_kind`.
- Windows `#ifndef` HRESULT fallback hex values, Metal/iOS `rt_depth`/`frameSem` handling, Linux/Windows audio mutex and lock-free `audio_live` ordering, `was_live` un-wedging, and `last_frame_failed()` exposure on all 5 backends.

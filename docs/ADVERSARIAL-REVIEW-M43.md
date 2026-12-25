# Adversarial Review #14 — M42B, M43 & Astro Site (`docs/ADVERSARIAL-REVIEW-M43.md`)

Date: `2026-12-25`  
Scope: `pkg/fletch/nav3d.blood`, `pkg/fletch/cloth.blood`, M43 tests/properties/benchmarks, `.github/workflows/{ci,pages}.yml`, `scripts/build-site-wasm.sh`, `site/`, and M42B native backend remediation (`ac2f7bd`, `afc37a6`).  
Total findings: **54** (`7 P0`, `35 P1`, `12 P2`).

## Summary

| Axis | Scope | Total | P0 | P1 | P2 | Status |
|---|---|---:|---:|---:|---:|---|
| 1 | `pkg/fletch/nav3d.blood` (`N01`–`N16`) | 16 | 3 | 11 | 2 | Resolved (M44A) |
| 2 | `pkg/fletch/cloth.blood` (`C01`–`C15`) | 15 | 3 | 8 | 4 | Resolved (M44A) |
| 3 | Tests, Benchmarks, CI & Astro Site (`T01`–`T13`) | 13 | 1 | 8 | 4 | Resolved (M44A) |
| 4 | M42B Native Backends (`B01`–`B10`) | 10 | 0 | 8 | 2 | Resolved (M44B) |

---

## Axis 1 — `pkg/fletch/nav3d.blood` (`N01`–`N16`)

| ID | Sev | Location | Issue | Status |
|---|---|---|---|---|
| `N01` | P0 | `nav3d.blood:1290,1345-1363` | `nav3d_raycast` picked max exit `t` instead of minimum (Cyrus-Beck), causing bogus wall hits on corner-grazing unobstructed rays. | Resolved (M44A) |
| `N02` | P0 | `nav3d.blood:1285-1291,1429-1439` | `nav3d_move_along_surface` stalled (`t=0`) on diagonal walls due to `f32` normal rounding intersecting the wall edge at `t=0`. | Resolved (M44A) |
| `N03` | P0 | `nav3d.blood:1098-1151` | `nav3d_funnel_smooth` `max_steps = n_portals * 8 + 16` truncated curved corridors and clipped through walls. | Resolved (M44A) |
| `N04` | P1 | `nav3d.blood:350-355,397-432` | `nav3d_weld_vertices` degraded to $\Theta(N^2)$ slab scans and clamped quantization at `±1e9`. | Resolved (M44A) |
| `N05` | P1 | `nav3d.blood:830-850,875-878` | `nav3d_closest_on_poly` mixed vertical Y projection inside XZ vs 3D edge distance outside, missing sloped polygons. | Resolved (M44A) |
| `N06` | P1 | `nav3d.blood:1047-1152` | `nav3d_funnel_smooth` discarded 3D elevation/slope changes along straight XZ segments. | Resolved (M44A) |
| `N07` | P1 | `nav3d.blood:1033-1037,1107-1148` | Funnel skipped portal updates when matching `apex` in XZ, breaking multi-level stacks and already-set legs. | Resolved (M44A) |
| `N08` | P1 | `nav3d.blood:748-778` | `nav3d_poly_contains_xz` compared unnormalized cross-product area against raw `eps = 1e-4`. | Resolved (M44A) |
| `N09` | P1 | `nav3d.blood:1330-1414` | `nav3d_raycast` hard-capped steps at `512`, lacked cycle/monotonicity guards, and teleported to `closest_on_poly(target)` with floor normal on fallback. | Resolved (M44A) |
| `N10` | P1 | `nav3d.blood:1381,1424-1439` | `nav3d_move_along_surface` produced `NavPoint3D.NONE` on huge finite `target` (`0.0 * -inf = NaN`) or stale `start.poly`; `hit_p` used `f32` `lerp`. | Resolved (M44A) |
| `N11` | P1 | `nav3d.blood:696-700,786-811` | Merged terrain quads `[ia,id,ie,ib]` flipped fan diagonal (`a-e`) against `TerrainField` (`b-d`). | Resolved (M44A) |
| `N12` | P1 | `nav3d.blood:599-618,658-690` | `nav3d_tri_hits_any_box` used coarse triangle AABBs; `step_cells > 1` skipped interior cliffs/obstacles. | Resolved (M44A) |
| `N13` | P1 | `nav3d.blood:100-134,959-960` | `NavFilter3D` mapped `+Inf`/`NaN` costs to `0.01f32` (cheapest); `1e38f32` sentinel dropped large finite costs. | Resolved (M44A) |
| `N14` | P1 | `nav3d.blood:1179-1260` | Partial paths walked to `end_poly.center` (backward when isolated); center-to-center A* weights picked suboptimal corridors. | Resolved (M44A) |
| `N15` | P2 | `nav3d.blood:477-499,566-588` | Greedy index-order non-manifold edge linking; welded duplicate triangles kept in `from_triangles`. | Resolved (M44A) |
| `N16` | P2 | `nav3d.blood:806-810,859-885` | `find_nearest_poly` `f32` `length_sq` overflow/`1e38f32` sentinel, negative `extents` clamp, AABB slack mismatch, unclamped barycentric Y. | Resolved (M44A) |

---

## Axis 2 — `pkg/fletch/cloth.blood` (`C01`–`C15`)

| ID | Sev | Location | Issue | Status |
|---|---|---|---|---|
| `C01` | P0 | `cloth.blood:323` | Checked `u32` overflow trap in `Cloth3D.rope` when `segments == u32::MAX`. | Resolved (M44A) |
| `C02` | P0 | `cloth.blood:165-177,555-561` | XPBD `alpha_tilde`/`inv_dt2` overflow to `+Inf` poisoned `pos` & `lambdas` with `NaN`, freezing cloth. | Resolved (M44A) |
| `C03` | P0 | `cloth.blood:568,597` | `step_with_terrain` disabled terrain collision for `particle_radius < 0.001` and triggered `0.35m` fallback at `0.001`. | Resolved (M44A) |
| `C04` | P1 | `cloth.blood:532-542,565` | Explicit Euler aero drag exploded energy and could overflow `vel` after multiplying by `inv_mass`. | Resolved (M44A) |
| `C05` | P1 | `cloth.blood:454-470` | `.Capsule` ignored invalid `height`, mismatched `segment()` radius fallback, and ejected centerline particles along `+Y`. | Resolved (M44A) |
| `C06` | P1 | `cloth.blood:413-430,589-606` | `cloth_apply_friction` used substep-start `prev_pos`, pulling particles back inside earlier colliders. | Resolved (M44A) |
| `C07` | P1 | `cloth.blood:107-191` | Public XPBD kernels lacked finiteness/sign/overflow guards on `d_sq`, `inv_mass`, `rest_len`, and scalar args. | Resolved (M44A) |
| `C08` | P1 | `cloth.blood:204-256,323-351` | `grid`/`rope` allowed constraintless or non-finite cloths (`rope` checked total length instead of `step_l`). | Resolved (M44A) |
| `C09` | P1 | `cloth.blood:441-510,568` | Unbounded `p_rad`/collider radii overflowed squares; flat AABB fall-through at `p_rad == 0`; non-rounded Minkowski box expansion. | Resolved (M44A) |
| `C10` | P1 | `cloth.blood:246,677-681` | `build_mesh_into` `l2 > 1e-12` scaled as `spacing^4`, collapsing fine/large cloth normals to `Vec3.Z`. | Resolved (M44A) |
| `C11` | P1 | `cloth.blood:376-407,613-614` | `set_pinned_pos` mutated unpinned particles; `unpin` allowed `mass >= 1e12` disabling constraints. | Resolved (M44A) |
| `C12` | P2 | `cloth.blood:573-578` | `sim_time: f32` stalled at high FPS/substeps after ~68 min and wrapped at truncated `6283.185f32`. | Resolved (M44A) |
| `C13` | P2 | `cloth.blood:585-627` | Velocity clamp overflowed `v.length_sq()` wiping velocity; deep depenetration launched particles at `60 m/s`. | Resolved (M44A) |
| `C14` | P2 | `cloth.blood:149-190,518-543` | Forward-only Gauss-Seidel asymmetry, coincident particles stayed fused, ropes ignored wind/drag. | Resolved (M44A) |
| `C15` | P2 | `cloth.blood:702-717` | `debug_draw` hardcoded `0.04f32` pin sphere radius and omitted `is_finite()` guards. | Resolved (M44A) |

---

## Axis 3 — Tests, Benchmarks, CI & Astro Site (`T01`–`T13`)

| ID | Sev | Location | Issue | Status |
|---|---|---|---|---|
| `T01` | P0 | `site/src/components/DemoStage.astro:125-257` | Uncancelled async launch race across tab switches and `pagehide`. | Resolved (M44A) |
| `T02` | P1 | `site/src/components/DemoStage.astro:176-255` | Ignored `Promise<boolean>` from `startAudioStream`, omitted `onAudioStop`, lacked audio busy/epoch guard. | Resolved (M44A) |
| `T03` | P1 | `pkg/fletch/fletch_tests.blood:7253-7305` | Property #51 had duplicate `if/else` branches and never fuzzed `step_with_terrain`, invalid config/colliders, or mesh invariants. | Resolved (M44A) |
| `T04` | P1 | `pkg/fletch/fletch_tests.blood:6917-7177` | `Cloth3D` test left `.Capsule`/`.Aabb` unchecked, terrain drape vacuous, omitted `@budget` on `step_with_terrain` and single-sided mesh check. | Resolved (M44A) |
| `T05` | P1 | `pkg/fletch/fletch_tests.blood:6928-7251` | `NavMesh3D` test left `include_mask` avoidance unchecked and lacked `partial`/same-poly/undersized/sloped/`step_cells > 1` coverage. | Resolved (M44A) |
| `T06` | P1 | `site/astro.config.mjs`, `fletch.ts`, `BaseLayout.astro`, `llms.txt`, `README.md`, `AGENTS.md` | Hardcoded `jonathanperis.github.io/fletch` instead of live custom domain `jonathanperis.dev/fletch`. | Resolved (M44A) |
| `T07` | P1 | `.github/workflows/pages.yml`, `scripts/build-site-wasm.sh`, `site/package.json` | Unverified Wasm deploy, broad `build` permissions, LLVM 18/23 size drift, hardcoded `BLOOD_CC`/`BLOOD_WASM_LD`, missing `prebuild` guard. | Resolved (M44A) |
| `T08` | P1 | `examples/showcase/bench_engine.blood:922-936,1014` | Benchmark #32 left `cloth_mesh.indices` unread (DSE risk) and warmup `build_mesh_into` dead. | Resolved (M44A) |
| `T09` | P1 | `site/src/content/docs/*.md`, `fletch.ts`, `BENCHMARKS.md`, `README.md` | Inaccurate API names (`TraceLog`, `AudioProcessor`, `NPatch`, `ScissorMode`, `Frustum3D.cull_boxes`, `Swipe`/`Pinch`, `MusicStream`, `*Uniforms3D`), mip/MSAA overclaim on Web, Chrome CDP CI claim. | Resolved (M44A) |
| `T10` | P2 | `examples/showcase/bench_engine.blood:871-896` | Benchmark #31 repeated 25 routes 8× identically with unsunk warmup. | Resolved (M44A) |
| `T11` | P2 | `site/src/pages/index.astro`, `getting-started.md`, `README.md` | Doc snippets had unused bindings / missed `poll_events()` / missed `blood pkg fetch`. | Resolved (M44A) |
| `T12` | P2 | `DemoStage.astro`, `index.astro`, `global.css` | Tablists lacked WAI-ARIA `aria-controls`/tabpanel/arrow keys; missing `aria-live`, canvas `aria-label`, `:focus-visible`, stop focus restore. | Resolved (M44A) |
| `T13` | P2 | `index.astro`, `llms.txt`, `fletch.ts`, `verification.md`, `BENCHMARKS.md` | `32 workloads` vs 36-row table; Ragdoll/Cloth placed under `brute force`/`speedup` headers. | Resolved (M44A) |

---

## Axis 4 — M42B Native Backends (`B01`–`B10`)

| ID | Sev | Location | Issue | Status |
|---|---|---|---|---|
| `B01` | P1 | `fletch_{mac,ios}.m` | `end_frame` still committed partial failed `currentCmdBuf` on `!flushOk`/`!clearOk`; `!flushOk` leaked staged 2D ring verts. | Resolved (M44B) |
| `B02` | P1 | `fletch_{mac,ios}` Blood + C | Zero-mutex 2D ring fast path didn't check `frame_failed`, causing later state/tex calls to flush or call `sync_gpu_before_tex_mutate` on failed cmdbuf. | Resolved (M44B) |
| `B03` | P1 | `fletch_{mac,ios}` Blood + C | 6 C call sites still cast `(void)flush_2d(handle)`, ignoring failure in `submit_batch_3d_impl`, `draw_skybox_3d`, `window_readback`, `rt_begin`, `shader_draw_tex`, `shadow_begin`. | Resolved (M44B) |
| `B04` | P1 | `window_{linux,android,win}.blood` | Replacing `vk_active`/`d3d_active` with `is_*_live` stopped latching `frame_failed = true` on runtime device loss outside draw calls. | Resolved (M44B) |
| `B05` | P1 | all 5 native Blood backends | `end_shadow_pass_3d` didn't check `ctx.frame_failed` after `ctx.flush_3d()`. | Resolved (M44B) |
| `B06` | P1 | all 5 native backends + Metal/iOS `abort_frame` | `snapshot_image()` and `Offscreen` root `clear()` didn't reset shadow-pass state (`shadow_active`, `shadow_failed`, `shadow_cfg.enabled`). | Resolved (M44B) |
| `B07` | P1 | `fletch_{linux,android}.c` | `end_frame` `OUT_OF_DATE` discarded `vk_recreate_sc_semaphores` return; 5 `vkDeviceWaitIdle` calls ignored `VK_ERROR_DEVICE_LOST`. | Resolved (M44B) |
| `B08` | P1 | `fletch_win.c` | Non-swapchain and post-resize D3D11 calls (`Map`, `CreateBuffer`, offscreen `Flush` -> `GetDeviceRemovedReason`) never checked `win_hr_device_lost`. | Resolved (M44B) |
| `B09` | P2 | `fletch_linux.c:5300-5325` | Active PulseAudio write path wiped `pa_nodata_streak = 0u` before `pa_simple_get_latency`, preventing stale latency zeroing. | Resolved (M44B) |
| `B10` | P2 | `fletch_android.c:5526-5582` | `fletch_android_bind_window` ignored non-device-lost resize/swapchain failures and created surface even when `vk_lost == 1`. | Resolved (M44B) |

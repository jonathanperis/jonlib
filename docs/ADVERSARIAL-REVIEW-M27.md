# Adversarial Review #6 (M26B–M27)

Four-axis adversarial audit performed at `9d8fd3c` (**M27**) covering `scene.blood`, `nav.blood`, M27 `physics2d.blood` joints/`circle_cast`, and M26B native/web/CI changes (`653f26a`).

**Totals:** `48/48` findings resolved (`0` P0, `15` P1, `33` P2; `37` fixed in M28A, `11` fixed in M28B).

| ID | Sev | Area | Location | Summary | Status |
|---|---|---|---|---|---|
| S01 | P1 | Scene | `pkg/fletch/scene.blood:12,57` | `FixedStepLoop.total_steps` checked addition traps on `u64` overflow if mutated | Fixed in M28A |
| S02 | P2 | Scene | `pkg/fletch/scene.blood:42-43,46,51-54` | `advance` lacks upper clamps on mutated `pub` `fixed_dt`/`max_frame_dt`; invalid `raw_dt` leaves `NaN` accumulator | Fixed in M28A |
| S03 | P2 | Scene | `pkg/fletch/scene.blood:19,28` | `FixedStepLoop.new(hz < 4)` / `with_limits(..., NaN, ...)` can set `max_frame_dt < fixed_dt` | Fixed in M28A |
| S04 | P2 | Scene | `pkg/fletch/scene.blood:319,322-323` | Non-canonical `gen == 0` `new_parent` triggers spurious dirty cascade on already-root node | Fixed in M28A |
| S05 | P2 | Scene | `pkg/fletch/scene.blood:520-521` | `Mat4.mul` overflow silently falls back to `lm`, detaching child into root space | Fixed in M28A |
| S06 | P2 | Scene | `pkg/fletch/scene.blood:248-252,410` | `spawn` substitutes `IDENTITY` on non-finite `Transform3D` whereas `set_local` rejects with `false` | Fixed in M28A |
| S07 | P2 | Scene | `pkg/fletch/scene.blood:377-378` | `despawn_subtree` detaches root before checking `stack`/`visit_stamp` length guard | Fixed in M28A |
| S08 | P2 | Scene | `pkg/fletch/scene.blood:145-147,336` | `u32` `NodeId.gen` wraparound aliases stale handles after `2^32 - 1` slot retirements | Fixed in M28A |
| S09 | P2 | Scene | `pkg/fletch/scene.blood:495-545` | `dirty_any` triggers full-graph `O(N)` traversal even when one leaf is dirty | Fixed in M28A |
| S10 | P2 | Tests | `pkg/fletch/fletch_tests.blood:4565-4731` | Missing `scene.blood` edge-case tests (`with_limits`, `free_list`, scratch growth, full `Mat4` property check) | Fixed in M28A |
| N01 | P1 | Nav | `pkg/fletch/nav.blood:359-379,406,436` | `step_flock_2d` does not clamp `config.max_neighbors` to `ws.neigh` capacity (breaks zero-alloc) | Fixed in M28A |
| N02 | P1 | Nav | `pkg/fletch/nav.blood:49,53-57` | `FlowField2D.build_from_goals` returns `0u32` before clearing stale field on dim/len mismatch | Fixed in M28A |
| N03 | P1 | Nav | `pkg/fletch/nav.blood:400-405,453-462` | Disabled `align_radius <= 0` / `coh_radius <= 0` still activates at `dsq == 0.0` | Fixed in M28A |
| N04 | P1 | Nav | `pkg/fletch/nav.blood:258,273,292,306-328` | Steering helpers narrow `f64` deltas/predictions to `f32` too early, overflowing valid steers to `ZERO` | Fixed in M28A |
| N05 | P1 | Nav | `pkg/fletch/nav.blood:454-509` | `step_flock_2d` accumulates `ali`/`coh`/`fx`/`fy`/`vel` in `f32`, risking overflow/cancellation loss | Fixed in M28A |
| N06 | P2 | Nav | `pkg/fletch/nav.blood:304,322` | `pursue_2d`/`evade_2d` default invalid/`<= 0` `max_lookahead` to `1.0`s lead instead of `0.0`s | Fixed in M28A |
| N07 | P2 | Nav | `pkg/fletch/nav.blood:428-463` | `step_flock_2d` does not skip boids with `max_force <= 0`/`NaN`/`Inf` before querying grid | Fixed in M28A |
| N08 | P2 | Nav | `pkg/fletch/nav.blood:436-440` | `query_radius` self-match consumes 1 slot of `max_neighbors` (`max_neighbors: 1` can return `0`) | Fixed in M28A |
| N09 | P2 | Nav | `pkg/fletch/nav.blood:436-440` | `query_radius` truncates by cell-scan/overflow order instead of nearest neighbors | Fixed in M28A |
| N10 | P2 | Nav | `pkg/fletch/nav.blood:418-421,436` | Out-of-bounds/exact-boundary boids hit `overflow` `O(N^2)` cliff; tiny `cell_size` scans up to 65k cells | Fixed in M28A |
| N11 | P2 | Nav | `pkg/fletch/nav.blood:447-452` | Distinct stacked boids (`dsq <= 1e-8`) receive zero separation force and stay stacked | Fixed in M28A |
| N12 | P2 | Nav | `pkg/fletch/nav.blood:223-233,366-392,488` | `FlowField2D` lacks `origin` field so non-zero `FlockWorkspace2D` origin misaligns flow lookup | Fixed in M28A |
| N13 | P2 | Nav | `pkg/fletch/nav.blood:17-29` | `FlowField2D.new` silently returns `0x0` when `cols * rows > MAX_FLOW_CELLS` (undocumented) | Fixed in M28A |
| N14 | P2 | Nav | `pkg/fletch/nav.blood:397` | `step_flock_2d` silently freezes boids when `boids.len() > ws.acc.len()` or `> ws.grid.capacity()` | Fixed in M28A |
| N15 | P2 | Nav | `pkg/fletch/nav.blood:502` | Linear damping `clamp(1 - damp_k * dt, 0, 1)` zeroes velocity in one `dt=0.05` step vs `exp(-damp_k * dt)` | Fixed in M28A |
| P01 | P1 | Physics2D | `pkg/fletch/physics2d.blood:1294-1306` | Explicit spring impulse blows up / flips sign on stiff/light/damped joints (`dt=0.05` defaults violate Jury bound) | Fixed in M28A |
| P02 | P1 | Physics2D | `pkg/fletch/physics2d.blood:1069` | `ray_rounded_box_2d` computes corner centers in `f32`, causing overflow, seam holes, and phantom hits | Fixed in M28A |
| P03 | P1 | Physics2D | `pkg/fletch/physics2d.blood:1120` | `circle_cast` sums `br + radius` in `f32` when calling `ray_circle_2d`, overflowing to `+Inf` | Fixed in M28A |
| P04 | P1 | Physics2D | `pkg/fletch/physics2d.blood:1070-1071` | `best_t.to_f32()` narrowing before corner tests drops strictly closer corner hits near seams | Fixed in M28A |
| P05 | P2 | Physics2D | `pkg/fletch/physics2d.blood:1192-1198` | `add_joint` fallback `sqrt(dx^2+dy^2).to_f32()` can store `+Inf` `rest_length` without rejecting | Fixed in M28A |
| P06 | P2 | Physics2D | `pkg/fletch/physics2d.blood:577-588,1267-1320` | `remove_body` does not reap attached joints, leaking zombie slots until `MAX_PHYSICS2D_JOINTS` | Fixed in M28A |
| P07 | P2 | Physics2D | `pkg/fletch/physics2d.blood:468-470,1220,1261` | `jcap` is not stored or enforced; `add_joint` silently reallocates past initial capacity | Fixed in M28A |
| P08 | P2 | Physics2D | `pkg/fletch/physics2d.blood:1326` | Distance joint skips coincident bodies (`dist <= 1e-8`), leaving `rest_length > 0` stuck forever | Fixed in M28A |
| P09 | P2 | Physics2D | `pkg/fletch/physics2d.blood:1348` | Fixed `0.5f32` positional under-relaxation leaves residual error on single distance constraints | Fixed in M28A |
| P10 | P2 | Physics2D | `pkg/fletch/physics2d.blood:937-938,966-967` | `physics2d_solve_joints` runs after contacts with no follow-up pass, pulling bodies into static walls | Fixed in M28A |
| P11 | P2 | Physics2D | `pkg/fletch/physics2d.blood:1299-1306` | Per-body `nv.is_finite()` accepts one spring impulse update while dropping the other on overflow | Fixed in M28A |
| P12 | P2 | Physics2D | `pkg/fletch/physics2d.blood:1096-1098` | `circle_cast` delegates negative `radius` to `raycast` instead of returning `RayHit2D.MISS` | Fixed in M28A |
| X01 | P1 | Web | `pkg/fletch_web/runtime_web.blood:538-568,832-867` | Mid-frame `unload_render_texture` leaks RT `tex_slot` permanently when still sampled on main canvas | Fixed in M28B |
| X02 | P1 | Vulkan | `fletch_linux.c:3165,3343,4344,4635,4900,4968`; `fletch_android.c` | Six remaining Vulkan submit paths commit layouts/`pending_clear` before `vk_end_once`/submit succeeds | Fixed in M28B |
| X03 | P1 | CI | `.github/workflows/ci.yml:80,186` | Unanchored `grep -q '0 checked'` matches `10 checked`/`20 checked`, silently passing proof regressions | Fixed in M28B |
| X04 | P1 | Web | `pkg/fletch_web/web/bridge.mjs:2725-2777,3254-3273` | Hardcoded `2D -> PostFX -> 3D -> PostFX -> 2D` reorders interleaved PostFX/2D draws vs `Headless.Software` | Fixed in M28B |
| X05 | P1 | Vulkan | `fletch_linux.c:4939-4943`; `fletch_android.c:4982-4986` | `end_frame` returns `1` unconditionally on hard `vk_create_swapchain` errors (surface/device lost) | Fixed in M28B |
| X06 | P2 | Web | `pkg/fletch_web/web/bridge.mjs:651-662,731` | `onprocessorerror` and repeated `pushChunk` errors stop `AudioWorklet` without invoking `fallbackFn` | Fixed in M28B |
| X07 | P2 | Web | `pkg/fletch_web/web/bridge.mjs:3214-3259` | WebGL2/WebGPU RT pre-pass allows forward cross-RT sampling of prior-frame/uninit pixels | Fixed in M28B |
| X08 | P2 | Vulkan | `fletch_linux.c:4374`; `fletch_android.c:4417` | `begin_frame` ignores `vk_resize_main_target` failure, leaving `vk_color_w/h` stale | Fixed in M28B |
| X09 | P2 | Vulkan | `fletch_linux.c:4450-4465`; `fletch_android.c:4493-4508` | `shadow_begin` leaves dangling `vk_shadow_img` with `vk_shadow_fb == NULL` on framebuffer error | Fixed in M28B |
| X10 | P2 | Metal | `fletch_mac.m:1523,3683`; `fletch_ios.m:1624,3857` | `encode_empty_clear` returns `void`; MSAA `window_readback` can resolve uninitialized `msaaColorTex` | Fixed in M28B |
| X11 | P2 | CI | `.github/workflows/ci.yml:81-101,229-239` | Missing Linux `showcase --asan`, Windows `--prove`, and NDK full link note | Fixed in M28B |

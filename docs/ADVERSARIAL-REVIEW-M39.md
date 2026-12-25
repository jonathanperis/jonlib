# Adversarial Review #12 (M38B `808d3c7` & M39 `638d71e`)

Four-axis read-only audit covering `pkg/jonlib/physics3d.blood` (M39 3D joints & coupled solver), `pkg/jonlib/anim.blood` (`SkeletonPose`, `blend_skeleton_poses_into`, `compute_skin_matrices_into`, `AnimBlender3D`), `examples/terra_core/`, `examples/terra_bot_web/`, `pkg/jonlib_web/web/verify.mjs`, `examples/showcase/bench_engine.blood`, `pkg/jonlib/jonlib_tests.blood`, CI/docs, and M38B native audio/Vulkan/Metal/iOS/D3D11 changes.

**Summary:** `39` unique verified findings across 4 axes (**`2` P0**, **`20` P1**, **`17` P2**).
**Remediation Plan:** **M40A** resolved `J01`–`J10`, `A01`–`A08`, and `T01`–`T10` (`28/39`); **M40B** resolved `N01`–`N11` (`11/39`) — **`39/39` resolved**.

---

## Axis 1 — M39 `physics3d.blood` Joints & Coupled Solver (`J01`–`J10`)

| ID | Sev | Location | Summary | Status |
|---|---|---|---|---|
| `J01` | P1 | `physics3d.blood:1941-1945,1675-1679` | Degenerate `ref_b` bind reference breaks `Hinge` twist limits when `local_axis_a != local_axis_b` or bodies start tilted | Resolved (M40A) |
| `J02` | P1 | `physics3d.blood:1523-1550` | Explicit Euler `Spring` ignores effective mass/inertia and explodes under valid/default stiffness & damping | Resolved (M40A) |
| `J03` | P1 | `physics3d.blood:1476-1478,1711-1718,1772-1779` | Unclamped `dt` + `f64`-only finiteness guard narrows huge Baumgarte velocities to `f32::INFINITY` | Resolved (M40A) |
| `J04` | P1 | `physics3d.blood:1675-1704,1949-1950` | `Hinge` twist limits wrap wrong way across `±π` and locked hinges (`lo == hi`) fail to constrain velocity | Resolved (M40A) |
| `J05` | P1 | `physics3d.blood:2520-2523,2591-2594,1723-1780` | Uncoupled joint-then-contact solve mutates `pos` before contact solve and introduces 1-frame impact lag | Resolved (M40A) |
| `J06` | P2 | `physics3d.blood:1554,1569-1589,1749` | `Distance` breaks for `[L, L]`, skips exact boundary velocity, and stalls forever at `dist == 0` | Resolved (M40A) |
| `J07` | P2 | `physics3d.blood:1447,1648,1662` | Unnormalized determinant thresholds disable `Hinge` 2-DOF alignment and `BallSocket` coupling on heavy bodies | Resolved (M40A) |
| `J08` | P2 | `physics3d.blood:1888,1898,1976-1978,2085-2097` | `no_collide_joints` counts world-pinned joints (defeating O(1) skip) and `pair_blocked_by_joint` omits `gen` check | Resolved (M40A) |
| `J09` | P2 | `physics3d.blood:1509-1510,1517-1518` | `.Static` bodies with non-zero `vel`/`ang_vel` inject phantom velocity into joints | Resolved (M40A) |
| `J10` | P2 | `physics3d.blood:2950-2957` | `debug_draw` renders converged `BallSocket`/`Hinge` joints invisibly (`draw_line_3d` skips zero-length) | Resolved (M40A) |

## Axis 2 — M39 `anim.blood` Pose Blending & `AnimBlender3D` (`A01`–`A08`)

| ID | Sev | Location | Summary | Status |
|---|---|---|---|---|
| `A01` | P0 | `anim.blood:490-519,549-554,651-664` | `JointNode.has_matrix`/`local_matrix` bind transforms wiped to `Mat4.IDENTITY` across `SkeletonPose` pipeline | Resolved (M40A) |
| `A02` | P0 | `anim.blood:727-747` | `AnimBlender3D.crossfade_to` stalls infinitely on repeated per-frame calls and pops/self-blends on reversal/retarget | Resolved (M40A) |
| `A03` | P1 | `anim.blood:691,718,742` | `clip_idx.to_i32()` wraps `>= 0x8000_0000` negative, silently killing blends with half-mutated state | Resolved (M40A) |
| `A04` | P1 | `anim.blood:762-770,789-804` | `AnimBlender3D.evaluate_into` snaps masked bones (`bone_weights < 1`) to 100% `next_clip` on completion frame | Resolved (M40A) |
| `A05` | P2 | `anim.blood:713-715,752,761` | `AnimBlender3D.update` advances `blend_elapsed` with unscaled `dt` even at `speed == 0.0` (paused) | Resolved (M40A) |
| `A06` | P2 | `anim.blood:718,752,756-771` | `update` promotes OOB `next_clip` over valid clip; `is_blending`/`update` wedge on non-finite `pub` blend fields | Resolved (M40A) |
| `A07` | P2 | `anim.blood:567,573,623-624` | `math.Vec3.lerp` drops valid `.Step` keyframes on corrupt `i1`, overflows extreme opposite values, loses `w == 1` exactness | Resolved (M40A) |
| `A08` | P2 | `anim.blood:658-681,792-800` | `compute_skin_matrices_into` amplifies parent cycles 33× and leaks non-finite matrices; `evaluate_into` leaves stale tail | Resolved (M40A) |

## Axis 3 — M39 Integration, Benchmarks, Tests, CI & Docs (`T01`–`T10`)

| ID | Sev | Location | Summary | Status |
|---|---|---|---|---|
| `T01` | P1 | `terra_core/sim.blood:364-372,410-418,515,739-741,999-1004` | `walker_body` rotation & angular velocity never sync — `tow_joint` rear hitch permanently stuck in world `+Z` | Resolved (M40A) |
| `T02` | P1 | `terra_bot_web/main.blood:237-355,419-425`; `terra_web_tests.blood:96-120` | `unpack_state` omits derived pose sync — paused (`dt == 0`) frames teleport hull, legs, beacon, and laser to origin | Resolved (M40A) |
| `T03` | P1 | `terra_core/sim.blood:10,410-425,758-778` | Post-step `[-10.2, 10.2]` bounce clamp fights `tow_joint` (`11.49 > 10.2`) and breaks `link_joint` post-solver | Resolved (M40A) |
| `T04` | P1 | `jonlib_tests.blood:5997-6007,6016-6031,6045-6056` | M39 joints unit test has inverted hinge twist sign hidden by `abs()`, loose limit bounds, and vacuous rope checks | Resolved (M40A) |
| `T05` | P1 | `jonlib_tests.blood:6095-6158` | M39 anim unit test omits `compute_skin_matrices_into`, post-crossfade eval, `.x` sampling, and active slerp checks | Resolved (M40A) |
| `T06` | P1 | `jonlib_tests.blood:6200-6229` | Property #47 omits `AnimBlender3D` completely despite its test name | Resolved (M40A) |
| `T07` | P2 | `bench_engine.blood:743-765` | Bench #28 leaves `bo_s` unread (DSE hazard), sinks only 2/10 lanes, skips antipodal quats and warmup sink | Resolved (M40A) |
| `T08` | P2 | `sim_tests.blood:85-93,214-269`; `terra_web_tests.blood:66`; `verify.mjs:299`; `jonlib_tests.blood:6160-6198` | Joint coverage gaps across `sim_tests`, `terra_web_tests`, `verify.mjs` (`d3_ex_count >= 11`), and Property #46 | Resolved (M40A) |
| `T09` | P2 | `terra_core/render.blood:323-331` | Joint draws emit degenerate zero-height cubes when `pa == pb` | Resolved (M40A) |
| `T10` | P2 | `README.md:37,50`; `docs/BENCHMARKS.md:22` | `README.md` omits M39 joints/blending & Terra M35–M39 features; `BENCHMARKS.md` warmup note inaccurate | Resolved (M40A) |

## Axis 4 — M38B Native Audio, Vulkan, Metal, iOS & D3D11 (`N01`–`N11`)

| ID | Sev | Location | Summary | Status |
|---|---|---|---|---|
| `N01` | P1 | `jonlib_mac/renderer.blood:303-321`; `window_ios.blood:309-327`; `jonlib_{mac,ios}.m` | `end_texture_mode` poisons `frame_failed = true` at `rt_depth == 0` and flushes/encodes GPU work on failed frames | Resolved (M40B) |
| `N02` | P1 | `jonlib_mac/renderer.blood:852-899`; `window_ios.blood:858-905`; `jonlib_{mac,ios}.m` | `begin_drawing`/`end_drawing` flush abandoned 2D/RT work, drop `rt_end` failures, leave Metal frame state dirty | Resolved (M40B) |
| `N03` | P1 | All 5 native `window_*/renderer.blood` | `end_drawing`/`Offscreen.present`/`snapshot_image` skip post-`flush()` `frame_failed` re-checks; `snapshot_image` drops readback failure | Resolved (M40B) |
| `N04` | P1 | `jonlib_win.c:2333-2342`; `window_win.blood:344-351,989-991,1258-1260` | `jonlib_win_end_frame` ignores `IDXGISwapChain_Present` HRESULT and `c->d3d_ready`, making Blood check dead code | Resolved (M40B) |
| `N05` | P1 | `jonlib_{linux,android}.c` `vk_end_once`, `vk_create_swapchain`, `end_frame`, `bind_window` | `VK_ERROR_DEVICE_LOST` in `vkQueueSubmit`/swapchain calls never latches `vk_lost = 1; vk_ready = 0;` | Resolved (M40B) |
| `N06` | P1 | `window_{linux,android,win}.blood` | Wrappers never drain `target_stack`, drop `rt_end` errors, cache stale `vk_active`, omit Android `AppControl.last_frame_failed()` | Resolved (M40B) |
| `N07` | P1 | `jonlib_linux.c:5170-5211,5452-5459` | Stale `ac->count_frames` persists in `queued_frames()` forever after live Pulse/ALSA worker exits | Resolved (M40B) |
| `N08` | P2 | `jonlib_linux.c:5164-5222` | PulseAudio `PA_ERR_NODATA` zeroes `last_lat_frames` & `pa_latency_frames`, causing burst pumping & disabling idle polling | Resolved (M40B) |
| `N09` | P2 | `jonlib_{linux,win}.c`, `audio_{linux,win}.blood` | `!headless && !audio_live` returning `0` conflates init-time fallback with death and wedges `pump_audio` `pending_*` | Resolved (M40B) |
| `N10` | P2 | `jonlib_win.c:2570-2761` | `win_wasapi_hr_fatal` allowlist misses permanent COM/WASAPI errors; `SRWLOCK` held across COM stalls `audio_is_live()` | Resolved (M40B) |
| `N11` | P2 | All 5 native `window_*/renderer.blood` | `draw_skybox_3d`/`shader_draw*`/`readback` discard `0` errors; post-`flush` `frame_failed` gaps; `clear` clobbers `frame_open` inside RTs | Resolved (M40B) |

---

## Verified Clean
- `dv_basis`, `dv_inv_inertia_mul`, `k_point_col`, `solve_3x3_sym`, impulse/limit/motor signs, kinematic protection, slotmap `0xFFFFFFFF -> 0` retirement, SAP-vs-brute parity with `pair_blocked_by_joint`, and max-component-scaled `local_axis` normalization in `physics3d.blood`.
- `math.Quat.slerp` edge cases, `bone_weights` bounds/NaN handling, borrow-checker aliasing safety, `dt` overshoot on promotion, `wrap_clip_time`, `blend_alpha`, order-independent parent traversal, and `@budget(max_heap_allocs: 0)` wrappers in `anim.blood`.
- 34-kernel CI `--prove` parity, matching M39 doc metrics/test counts, `ik_segment_transform` `pa == pb` finiteness, `WebTerraState` `800 B` ABI & JS offsets, `bench_engine` #27 capacity & sink, and M39 `collide_connected: false` contact suppression test.
- M38B Vulkan `vk_lost` symmetry in `clear_active`/`submit_batch*`/`end_frame`, ALSA `-EINTR`/`0` retry loop, WASAPI HRESULT hex constants & `client_started` stop, Metal/iOS native `rt_end` failure pop, and `jonlib_ios.AppControl.last_frame_failed()`.

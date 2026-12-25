# Adversarial Review #8 (M30B `149f52d` & M31 `07b6e4b`)

Four-axis read-only audit covering `examples/terra_core/`, `examples/terra_bot/`, M30B native/web/benchmark/CI changes, and workspace docs/boundaries.

**Summary:** `46` raw findings across 4 axes (**`0` P0**, **`19` P1**, **`27` P2**; `Q01`≡`N01`, `R13`≡`S04`≡`Q02` overlapping).
**Remediation Status:** **`46/46` resolved** across **M32A** (`d30e50d`), **M32B** (`e33cca1`), and **M33** (`Q05` resolved via dedicated `examples/terra_bot_linux/` + `examples/terra_bot_win/` entry packages and `examples/terra_bot_web/`).

---

## Axis 1 — `terra_core` Simulation, Math & `pkg/fletch` (`S01`–`S10`)

| ID | Sev | Area | Summary | Planned |
|---|---|---|---|---|
| `S01` | P1 | `terra_core/sim.blood` | Unconstrained `solve_aim_ik_3d(..., PI)` barrel-rolls turret upside-down when beacon passes behind walker (`turret_up.y = -0.956`) | Resolved (M32A) |
| `S02` | P1 | `terra_core/sim.blood` | `advance()` hardcodes `1/60s` instead of `w.loop_state.fixed_dt` and drops paired front-foot / multi-substep events | Resolved (M32A) |
| `S03` | P1 | `terra_core/sim.blood` | Stance foot tether (`0.98m`) exceeds 2-bone leg reach (`1.80m`) during max walk+turn, detaching `leg_ik[i].tip` from planted foot | Resolved (M32A) |
| `S04` | P2 | `terra_core/sim.blood` | `push_hud_trail_for_screen` pushes bogus coords at `0×0` and inverts `clamp` bounds below `16 px` | Resolved (M32A) |
| `S05` | P2 | `terra_core/sim.blood` | Unbounded `f32` accumulation in `sim_time`, `beacon_angle`, `walker_yaw`; non-finite `.to_u64()` / clamp gaps | Resolved (M32A) |
| `S06` | P2 | `terra_core/sim.blood` | `state_hash()` omits dynamic sim fields and hashes `-0.0` differently from `+0.0` | Resolved (M32A) |
| `S07` | P2 | `terra_core/sim.blood` | `nav_map` stores `tile_w/h=150u32` (cm vs meters); drones in solid `FLOW_UNREACHABLE` ridge cells receive zero inward flow | Resolved (M32A) |
| `S08` | P2 | `terra_core/sim.blood` | `beacon_trail`/`arm_trail` ring capacities clip tails at ~22–27% of `lifetime`; `dust_emitter.config.origin` stays mutated | Resolved (M32A) |
| `S09` | P2 | `pkg/fletch/render3d.blood` | `Camera3D.world_to_screen` returns `.Some(Vec3(NaN))` when `clip.w` is `NaN` | Resolved (M32A) |
| `S10` | P2 | `pkg/fletch/terrain.blood` | `TerrainField.set_height_at_vertex` runs redundant O(N) `recompute_bounds()` when expanding a flat field | Resolved (M32A) |

## Axis 2 — `terra_core` Rendering & `terra_bot` Harness (`R01`–`R15`)

| ID | Sev | Area | Summary | Planned |
|---|---|---|---|---|
| `R01` | P1 | `terra_bot_tests.blood` | `count_non_bg` is defeated by `draw_skybox_3d` (passes even with zero geometry) | Resolved (M32A) |
| `R02` | P1 | `terra_core/render.blood` | `drone_mat` leaks onto laser beam, hit marker, trails, and dust billboards (`leg_mat`/`arm_mat` tint per-draw hues) | Resolved (M32A) |
| `R03` | P1 | `pkg/fletch/particles.blood` | Unsorted translucent 3D dust billboards write depth in swap-remove order (halo cutouts) | Resolved (M32A) |
| `R04` | P1 | `terra_bot/main.blood` | `parse_u64_ascii` traps on `TERRA_SMOKE_FRAMES` overflow and silently ignores bad input | Resolved (M32A) |
| `R05` | P1 | `terra_bot/main.blood` | `TERRA_HEADLESS_PNG` exits `0` on mismatch / Offscreen failure and defaults to shared `/tmp/terra_sw.png` | Resolved (M32A) |
| `R06` | P2 | `terra_bot_tests.blood` | `512×512` shadow silhouette rounding vs `mismatched <= 192` cap; small lost meshes masked inside global budget | Resolved (M32A) |
| `R07` | P2 | `terra_core/render.blood` | `dust_tex` radial gradient border midpoints have `alpha ≈ 19` instead of `0`, drawing faint clipped squares | Resolved (M32A) |
| `R08` | P2 | `terra_core/render.blood` | HUD status line clips past `screen_w = 256` with no backdrop | Resolved (M32A) |
| `R09` | P2 | `terra_core/render.blood` | `ShadowConfig` half-extent `11.0` following walker clips outer terrain/drones near `±8.2` and swims without snapping | Resolved (M32A) |
| `R10` | P2 | `terra_core/render.blood` | Shadow pass calls `set_material_3d` 6 times, splitting depth-only pass into 6 flushes/submits | Resolved (M32A) |
| `R11` | P2 | `terra_bot/main.blood` | `window_should_close()` not re-checked after `begin_drawing()`, running one extra frame on close | Resolved (M32A) |
| `R12` | P2 | `terra_bot/main.blood` | Unclamped `step_dt` wipes `hud_trail` on frame hitches and pushes at render rate instead of fixed-step rate | Resolved (M32A) |
| `R13` | P2 | `terra_core/sim.blood` | Overlap of `S04`: `push_hud_trail_for_screen` clamps `lo > hi` below `16 px` | Resolved (M32A) |
| `R14` | P2 | `terra_bot/main.blood` | `top_up_audio(3072u32)` gives only 64 ms ring headroom | Resolved (M32A) |
| `R15` | P2 | `terra_bot/main.blood` / `render.blood` | Missing `@target` guard (queued in `Q05`/M33), missing `Key.R`/`Key.Escape`/deadzone, missing arm joint spheres | Resolved (M32A) |

## Axis 3 — M30B Native, Web & Benchmarks (`N01`–`N11`)

| ID | Sev | Area | Summary | Planned |
|---|---|---|---|---|
| `N01` | P1 | `fletch_web/runtime_web.blood` | `sync_draw_seq_after_clear()` zeroes `rt_pass_seq` and all `rt_descs.pad0` even while offscreen RT passes survive (reintroduces W02) | Resolved (M32B) |
| `N02` | P1 | `fletch_web/runtime_web.blood` | `stamp_rt_pass()` misorders nested RTs (missing parent re-stamp on `end_texture_mode`) and saturates at `0x7FFFFFFF` | Resolved (M32B) |
| `N03` | P1 | `fletch_web/runtime_web.blood` | `draw_seq` climbs to `0xFFFF` across RT clears/retires without compaction | Resolved (M32B) |
| `N04` | P1 | `fletch_linux` / `fletch_android` | `vk_end_once` returns `0` for both pre-submit and post-submit wait failures, risking image layout desync | Resolved (M32B) |
| `N05` | P1 | `fletch_linux` / `fletch_android` | Failed `begin_shadow_pass_3d` routes shadow casters into main color target and leaves stale C `vk_shadow_active` / `vk_env3d` | Resolved (M32B) |
| `N06` | P1 | `fletch_linux` / `fletch_android` | `frame_failed` ignored on `clear`, `begin_shadow_pass_3d`, `draw_skybox_3d`, `draw_mesh_instanced_3d`, `draw_shader_texture_impl`, and `Offscreen.present` | Resolved (M32B) |
| `N07` | P1 | `fletch_mac` / `fletch_ios` | `end_frame` still calls `presentDrawable` when `encode_empty_clear` fails; fresh empty `currentCmdBuf` left live | Resolved (M32B) |
| `N08` | P1 | `fletch_mac` / `fletch_ios` | `window_readback` / `rt_end` leave freshly created empty `currentCmdBuf` uncommitted on clear/resolve failure | Resolved (M32B) |
| `N09` | P2 | `fletch_web/runtime_web.blood` | `retire_rt_slot` does not guard `target_stack` or clear `rt_id_to_slot` aliases / dedup `pending_free_tex_slots` | Resolved (M32B) |
| `N10` | P2 | `fletch_web/web/bridge.mjs` | `node.connect` / `postMessage` unguarded in `createAudioStreamer`; `stop(true)` retains closed `AudioContext` refs | Resolved (M32B) |
| `N11` | P2 | `showcase/bench_engine.blood` | Residual DSE in `ribbon3d_128x1000` index/UV writes and elided straight-down warmup in `terrain_raycast_2000` | Resolved (M32B) |

## Axis 4 — Tests, Properties, CI, Wasm & Docs (`Q01`–`Q12`)

| ID | Sev | Area | Summary | Planned |
|---|---|---|---|---|
| `Q01` | P1 | `fletch_web/runtime_web.blood` | Duplicate of `N01` (`sync_draw_seq_after_clear()` clears `rt_descs.pad0` while RT draws survive; `fletch_web_tests.blood:509` asserts the bug) | Resolved (M32B) |
| `Q02` | P1 | `terra_core/sim_tests.blood` | Property test skips `NaN`/`±Inf`/extreme inputs, trails/dust/graph/`bend_normal`/`scan_hit.t`, `advance()`, and `push_hud_trail_for_screen` | Resolved (M32A) |
| `Q03` | P1 | `terra_core/sim_tests.blood` | Weak M31 assertions (1-step zero-alloc wrapper, hardcoded audio event, unchecked camera/shadow image deltas, incomplete `state_hash`) | Resolved (M32A) |
| `Q04` | P1 | `fletch_web_tests.blood` / `verify.mjs` | M30B test doesn't sample `rt_p` in `rt_c`, re-allocate retired slot, or verify `passOrder` in `verify.mjs` / `verify_browser.mjs` | Resolved (M32B) |
| `Q05` | P1 | `.github/workflows/ci.yml` / `terra_bot` | Linux/Windows CI don't build native game binaries; `terra_bot`/`nebula_drift` `main.blood` are macOS-only | Resolved (M33) |
| `Q06` | P2 | `fletch_mac_tests.blood` | M29 test leaves `t3` `fade_alpha = false`, weak cull/coverage checks, discarded `solve_fabrik_3d` / `push` results | Resolved (M32A) |
| `Q07` | P2 | `terra_bot_tests.blood` | Only tests `Follow` + shadows-on; add `Overview` + shadows-off parity check | Resolved (M32A) |
| `Q08` | P2 | `README.md` | 6 stale benchmark figures contradicting `docs/BENCHMARKS.md` Section 2 | Resolved (M32B) |
| `Q09` | P2 | `docs/BENCHMARKS.md` | Section 2 lines 46–48 carry M27 proof counts (`25/117/20`) contradicting Section 4 (`27/122/22`) | Resolved (M32B) |
| `Q10` | P2 | `docs/BENCHMARKS.md` | Stale M22/M24B Wasm32 notes/timing mixed into M30B header | Resolved (M32B) |
| `Q11` | P2 | `README.md` / `ADVERSARIAL-REVIEW-M29.md` | Scope phrasing for `terra_bot`/`nebula_drift` desktop windows; note `W03`/`W11` follow-ups resolved in M32 | Resolved (M32B) |
| `Q12` | P2 | `.github/workflows/ci.yml` | Explicit `set -euo pipefail` on bash test steps; check pure `terra_core` on `wasm32-unknown-unknown` | Resolved (M32B; `terra_bot_web` Wasm32 in M33) |

---

## Verified Clean Highlights
- Strict `caps: []` boundary intact across `pkg/fletch`, `pkg/fletch_web`, `examples/nebula_core`, `examples/nebula_drift_web`, and `examples/terra_core`.
- Zero AI attribution in commits or source/docs.
- `rotate_xz` vs `Quat.from_rotation_y`, `body_rot = tilt_q.mul(yaw_q)`, leg pole directions, terrain chunk seams, drone cone orientation, gamepad axis signs, skybox/IBL ordering, and Windows PowerShell `W01` (`$PSNativeCommandUseErrorActionPreference = $true` + `$LASTEXITCODE`) all verified clean.
- `159/159` exact test count accounting, `26 == 26 == 26` CI kernel list symmetry, `ci/lsan_lavapipe.supp` tight.

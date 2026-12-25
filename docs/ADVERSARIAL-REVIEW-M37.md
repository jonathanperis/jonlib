# Adversarial Review #11 (M36B `6708ba2` & M37 `8d7fd1a`)

Four-axis read-only audit covering `pkg/fletch/physics3d.blood` (narrowphase, terrain contacts, queries, integration, SAP broadphase, impulse/friction solver), `examples/terra_core/{sim,render,sim_tests}.blood`, `examples/terra_bot_web/{main,terra_web_tests}.blood`, `pkg/fletch_web/web/verify.mjs`, `examples/showcase/bench_engine.blood`, `pkg/fletch/fletch_tests.blood`, docs, and M36B native audio/Vulkan/Metal/iOS/D3D11/host/CI changes.

**Summary:** `36` unique verified findings across 4 axes (**`0` P0**, **`21` P1**, **`15` P2**; `S07` deduped into `P09`, `S10` deduped into `P01`).
**Remediation Plan:** **M38A** resolves `P01`–`P10`, `S01`–`S06`, `S08`–`S09`, `S11`, and `T01`–`T09` (`28/36`); **M38B** resolves `N01`–`N08` (`8/36`).

---

## Axis 1 — M37 `physics3d.blood` Narrowphase, Terrain Contacts, Queries & Handles (`P01`–`P10`)

| ID | Sev | Location | Summary | Status |
|---|---|---|---|---|
| `P01` | P1 | `physics3d.blood:1131-1132` | `clear()` resurrects retired `gen == 0` slots and wraps `0xFFFFFFFF -> 1` instead of retiring to `0` *(dedupes `S10`)* | Resolved (M38A) |
| `P02` | P1 | `physics3d.blood:586-603` | `emit_obb_face_contacts` clamps unclipped incident corners instead of Sutherland-Hodgman face clipping | Resolved (M38A) |
| `P03` | P1 | `physics3d.blood:565-566,592,596` | `plane_tol` scales with `min(ref_he) * 0.02`, emitting hovering `penetration = 0` contacts above large ground boxes | Resolved (M38A) |
| `P04` | P1 | `physics3d.blood:1399-1402` | `ny = max(gn.y, 0.25)` inflates steep-cliff penetration up to 25× and puts contact `pt` vertically above corner | Resolved (M38A) |
| `P05` | P1 | `physics3d.blood:1422-1434` | Center ridge probe uses `min(hx, hy, hz)` instead of oriented vertical support and skips whenever `found != 0` | Resolved (M38A) |
| `P06` | P1 | `physics3d.blood:1666-1670` | `sphere_cast` tests sharp Minkowski-expanded OBB instead of rounded box and returns sphere center as `point` | Resolved (M38A) |
| `P07` | P1 | `physics3d.blood:1695,1702` | `query_aabb` lacks inverted-bounds guard (`min_pt > max_pt`), returning spanning bodies | Resolved (M38A) |
| `P08` | P2 | `physics3d.blood:703` | Edge-edge `1.005` bias compares against prior edge-edge `best_pen` instead of `best_face_pen` | Resolved (M38A) |
| `P09` | P2 | `physics3d.blood:1347-1349` | `emit_terrain_contacts` omits `!terrain.is_valid()` guard, creating phantom box contacts at `origin` *(dedupes `S07`)* | Resolved (M38A) |
| `P10` | P2 | `physics3d.blood:1544-1546,1593-1597` | Inconsistent inside-shape ray normals (`ray_sphere_f64` outward vs `ray_obb_f64` `-dir`) | Resolved (M38A) |

## Axis 2 — M37 `physics3d.blood` Integration, SAP Broadphase & Solver (`S01`–`S11`, 9 unique)

| ID | Sev | Location | Summary | Status |
|---|---|---|---|---|
| `S01` | P1 | `physics3d.blood:819,870-895,1095,1465-1485` | SAP `max_pairs = min(mc, mb*16+64)` counts zero-contact AABB overlaps and truncates pre-canonical, breaking brute parity | Resolved (M38A) |
| `S02` | P1 | `physics3d.blood:1040-1067` | Multi-contact Baumgarte correction pushes each corner independently (4 coplanar corners push `1.8×` depth) | Resolved (M38A) |
| `S03` | P1 | `physics3d.blood:940-1039` | Sequential impulse lacks accumulated `(jn, jt1, jt2)` clamping, skips friction on `+1e-6`, recomputes `e` per iter | Resolved (M38A) |
| `S04` | P1 | `physics3d.blood:747,1463-1488,1515-1526` | `step`/`step_brute`/`step_on_terrain` still run broadphase & solver when `dt <= 0` or non-finite | Resolved (M38A) |
| `S05` | P1 | `physics3d.blood:1353,1519-1524` | `step_on_terrain` emits body-body/sensor pairs before terrain contacts, starving terrain under full buffer | Resolved (M38A) |
| `S06` | P2 | `physics3d.blood:851-865,897-911` | Insertion sort on `entries` and `out_pairs` degrades to `O(N^2)` / `O(P^2)` worst case | Resolved (M38A) |
| `S08` | P2 | `physics3d.blood:784-785` | Spin clamp `new_w.length()` overflows `f32` above `~2e19` and zeroes `ang_vel` instead of clamping to `60` | Resolved (M38A) |
| `S09` | P2 | `physics3d.blood:1012-1023` | 2-axis Coulomb friction ignores off-diagonal effective-mass coupling `K12` | Resolved (M38A) |
| `S11` | P2 | `physics3d.blood:759,776,828,839,1028,1288,1478` | Direct-kernel guards: `entries` scan cap, `is_finite(inv_m)`, `+Inf` AABB skip, atomic writeback, self-contact/unnorm `n`, `step_brute` outer break, `apply_torque` | Resolved (M38A) |

## Axis 3 — M37 Terra Core, Terra Web, Benchmarks, Tests & Docs (`T01`–`T09`)

| ID | Sev | Location | Summary | Status |
|---|---|---|---|---|
| `T01` | P1 | `terra_core/sim.blood:712-713,730` | `walker_body` kinematic collider is double-integrated ahead of `root_world` and hardcodes `vy = 0` | Resolved (M38A) |
| `T02` | P1 | `terra_core/sim.blood:956-964` | `state_hash()` omits physics `vel`, `ang_vel`, `walker_body` pose/vel, and `contact_count()` | Resolved (M38A) |
| `T03` | P1 | `terra_bot_web/main.blood:241,250-254,324-348` | `unpack_state` never syncs `w.walker_body` to unpacked walker pose/velocity | Resolved (M38A) |
| `T04` | P1 | `verify.mjs:263,285-298`; `terra_web_tests.blood:70-134` | Web assertions never verify `phys_*` movement, rotation, bounds, pause, reset, or NaN/zero-quat poisoning | Resolved (M38A) |
| `T05` | P1 | `fletch_tests.blood:5749-5861` | Missing OBB edge-edge, sphere-OBB interior, sloped terrain rotation, NaN/Inf, and full `rot/vel/ang` parity tests | Resolved (M38A) |
| `T06` | P2 | `README.md:60,62` | Still says `strict 29-kernel --prove` and shows 13 bench numbers from a different run than `BENCHMARKS.md` | Resolved (M38A) |
| `T07` | P2 | `docs/BENCHMARKS.md:144-173` | Reproducible Commands omits the 3 new M37 `--prove` kernels | Resolved (M38A) |
| `T08` | P2 | `terra_core/sim_tests.blood:3-16,44-59` | Zero-alloc burst wrapper stops at `1.3s < 1.5s` (never hits `beacon_pulse`) and lacks M37 physics assertions | Resolved (M38A) |
| `T09` | P2 | `bench_engine.blood:666-697,762-763` | Bench #25 omits pose/rot sink & parity assert; #26 sinks only `bp.y.to_i32()` | Resolved (M38A) |

## Axis 4 — M36B Native Audio, Vulkan, Metal, iOS, D3D11, Hosts & CI (`N01`–`N08`)

| ID | Sev | Location | Summary | Status |
|---|---|---|---|---|
| `N01` | P1 | `fletch_linux.c:4300-4347`; `fletch_android.c:4339-4386` | `clear_active` omits `if (win->vk_lost) return 0;` (fake `1` resets `frame_failed = false` in Offscreen) | Resolved (M38B) |
| `N02` | P1 | `fletch_mac/renderer.blood:311,842,865`; `window_ios.blood:310,861,884` | `rt_depth` diverges from native `ctx->rtDepth` on `rt_end` failure and unmatched `begin_texture_mode` | Resolved (M38B) |
| `N03` | P1 | All 5 native `window_*/renderer.blood`; `terra_bot*/main.blood` | `end_frame()` / `submit_batch*` / `flush_2d` return values discarded; `last_frame_failed()` misses present/submit failures | Resolved (M38B) |
| `N04` | P1 | `fletch_win.c:2640-2659,2697-2703,2712` | Unsynchronized `a->audio_live` and live WASAPI COM calls outside `a->mu` (direct `WinSys` data race) | Resolved (M38B) |
| `N05` | P2 | `fletch_linux.c:5135-5173` | PulseAudio worker polls blocking `pa_simple_get_latency()` every 2 ms on empty ring and ignores `lat_err` | Resolved (M38B) |
| `N06` | P2 | `fletch_win.c:2626-2703`; `fletch_linux.c:5348-5368` | Transient `GetBuffer` error kills WASAPI, `destroy` skips `Stop`, dead live streams spill into orphaned ring | Resolved (M38B) |
| `N07` | P2 | `fletch_linux.c:5208-5211` | ALSA worker treats `-EINTR` (and `0`) as fatal instead of retrying | Resolved (M38B) |
| `N08` | P2 | `fletch_linux.c:4431,4456,4721,5025+`; `fletch_android.c:4470+` | Empty `submit_batch*` returns `1` before `vk_lost`; `end_frame` omits `VK_ERROR_DEVICE_LOST` -> `vk_lost = 1` | Resolved (M38B) |

---

## Verified Clean
- `WebTerraState` 800B ABI, `phys_*` sanitization in `unpack_state`, `R` reset ordering, `dt == 0.0` pause guard, mesh-to-collider scale parity (`0.72` / `0.9048`), `Instance3D` tint multiply across all backends, zero-alloc `physics3d` runtime path, and `TerraAssets.create`/`destroy`.
- `Body3DId`/`sanitize_shape`/`compute_mass_inertia`/`body_world_aabb`, `collide_sphere_sphere_3d`, `collide_sphere_obb_3d`, `Box`-`Sphere` normal flip, `closest_point_on_segments`, `obb_support_edge`, `world_inv_inertia_mul`, `math.Quat.integrate`, `despawn` retirement, and `debug_draw` 12 edges.
- `mut out_n: u64` / `mut sensor_n: u32` in-out semantics in Blood `0.0.22`.
- M36B `pa_buffer_attr` alignment, `pa_simple_write` teardown, `pthread_mutex_init`/`pthread_create` cleanup, `vk_update_env_shadow_view` guard, `audio_{linux,win}.blood` `frames`-cap carry logic + tests, `shadow_active || shadow_failed` cleanup across all 5 native backends, `Offscreen.is_active()`, `IosContext.poll_events()`, and all 32 `--prove` kernels synced across `linux`/`macos`/`windows` CI.

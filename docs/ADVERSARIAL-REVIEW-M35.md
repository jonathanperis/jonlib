# Adversarial Review #10 (M34B `1661d67` & M35 `935b06f`)

Four-axis read-only audit covering `pkg/jonlib/{terrain,character3d,decal}.blood`, `examples/terra_core/{sim,render}.blood`, `examples/terra_bot_web/{main,terra_web_tests}.blood`, `pkg/jonlib_web/web/verify.mjs`, `examples/showcase/bench_engine.blood`, `pkg/jonlib/jonlib_tests.blood`, docs, and M34B native audio/Vulkan/Metal/iOS/Android/D3D11/host/CI changes.

**Summary:** `37` verified findings across 4 axes (**`0` P0**, **`14` P1**, **`23` P2**).
**Remediation Plan:** **M36A** resolves `T01`–`T08`, `D01`–`D09`, and `W01`–`W09` (`26/37`); **M36B** resolves `N01`–`N11` (`11/37`).

---

## Axis 1 — M35 `terrain.blood` & `character3d.blood` (`T01`–`T08`)

| ID | Sev | Location | Summary | Status |
|---|---|---|---|---|
| `T01` | P1 | `terrain.blood:1030,1049-1058` | Underground fallback mixes vertical gap with tilted normal (overshoots by `1/n.y`) | Resolved (M36A) |
| `T02` | P1 | `terrain.blood:1084,1087`; `character3d.blood:13,18,925` | `collide_sphere` inflates radii `<= 0.001` to `0.35`; `r * 2.0f32` overflows above `f32::MAX / 2` | Resolved (M36A) |
| `T03` | P1 | `character3d.blood:883-890,902-903` | `depenetrate_pos_terrain` checks `hn.length_sq()` post-normalize and omits `1/dot(push_n, h.normal)` scaling | Resolved (M36A) |
| `T04` | P2 | `terrain.blood:955-961,1033` | `terrain_collide_capsule_cells` omits `f32_max_x`/`f32_max_z` border parity | Resolved (M36A) |
| `T05` | P2 | `terrain.blood:991-994,1043-1047` | Underground fallback skips non-finite `heights` sanitization and `oy + raw` `f32` overflow | Resolved (M36A) |
| `T06` | P2 | `terrain.blood:1165-1167,1173-1174,1196,1207` | `gen_prop_scatter` overflows `span`, `spacing_sq`, `avoid_sq`, and distance checks in `f32` | Resolved (M36A) |
| `T07` | P2 | `terrain.blood:1218-1220` | `gen_prop_scatter` treats `align_to_normal` as angle clamp (`1.4 * align`) instead of `slerp` blend | Resolved (M36A) |
| `T08` | P2 | `terrain.blood:1122-1132,1176-1188` | `scatter_xorshift64` lacks warmup, pinning first draw `ux == 0.0` for seeds `1..=1023` | Resolved (M36A) |

## Axis 2 — M35 `decal.blood` & `examples/terra_core/` (`D01`–`D09`)

| ID | Sev | Location | Summary | Status |
|---|---|---|---|---|
| `D01` | P1 | `decal.blood:196` | `di % 64` lift causes z-fighting/depth inversion above 64 decals and popping on eviction | Resolved (M36A) |
| `D02` | P1 | `decal.blood:74,81` | `safe_age >= d.lifetime` checked before clamping `lifetime` to `[1e-3, 3600]` | Resolved (M36A) |
| `D03` | P1 | `decal.blood:183,192,206-210` | `decal_build_terrain_mesh_into` leaves `d.size` unbounded and omits `vp.is_finite()` check | Resolved (M36A) |
| `D04` | P2 | `decal.blood:164-169` | Up-front `n` cap drops newest decals and ignores skipped slots | Resolved (M36A) |
| `D05` | P2 | `decal.blood:206-210` | Flat XZ projection shears on steep slopes and overhangs terrain borders (`d.normal` unused) | Resolved (M36A) |
| `D06` | P1 | `terra_core/render.blood:88-134`; `sim.blood:10` | 8/14 rocks & 7/10 spires sit inside `WALKER_LIMIT_XZ = 8.2`; `rock 7` & `spire 4` interpenetrate (`0.565m`) | Resolved (M36A) |
| `D07` | P2 | `terra_core/render.blood:58-75,330` | Reusing `dust_tex` clips decal border alpha abruptly `59 -> 0` | Resolved (M36A) |
| `D08` | P2 | `terra_core/render.blood:229-230`; `sim.blood:398` | Hardcoded `32u64` scratch, duplicated unused pool scratch, and premature 32-decal eviction mid-fade | Resolved (M36A) |
| `D09` | P2 | `terra_core/sim.blood:852` | `state_hash()` hashes only `w.decals.count()`, ignoring decal fields | Resolved (M36A) |

## Axis 3 — M35 `terra_bot_web`, Benchmarks, Tests & Docs (`W01`–`W09`)

| ID | Sev | Location | Summary | Status |
|---|---|---|---|---|
| `W01` | P1 | `terra_bot_web/main.blood:306-316` | Unconditional scan scorch decal fires on paused/reset/non-pulse frames and doubles on pulse | Resolved (M36A) |
| `W02` | P1 | `terra_bot_web/main.blood:147-158,293-296` | `rebuild_trails` wipes decal fade, stamps airborne feet, and stamps on `R` reset | Resolved (M36A) |
| `W03` | P2 | `terra_web_tests.blood:53,60-62,78`; `verify.mjs:285-340` | M35 web assertions check only `inst_count >= 16`; stale `tsd3C >= 2 && td3xC >= 6` | Resolved (M36A) |
| `W04` | P2 | `jonlib_tests.blood:5558-5582` | Vacuous `img.w == 64u32` assertion in `DecalPool3D` software render test | Resolved (M36A) |
| `W05` | P2 | `jonlib_tests.blood:5435-5439,5571-5573` | `decal_update_and_build_zero_alloc` uses hardcoded 1-item `raw` instead of `pool` | Resolved (M36A) |
| `W06` | P2 | `jonlib_tests.blood:5611-5677` | Two M35 `std.Tape` property tests omit determinism/filter/field-finiteness checks | Resolved (M36A) |
| `W07` | P2 | `jonlib_tests.blood:5446-5609` | Thin M35 collision/scatter edge coverage (slopes, coyote, invalid dt, full-transform determinism) | Resolved (M36A) |
| `W08` | P2 | `bench_engine.blood:376-455,679-681` | Discarded warmups, dead `d_pool`, invariant decal loop, partial sinks in #23–#24; #14/#22 mismatch | Resolved (M36A) |
| `W09` | P2 | `docs/BENCHMARKS.md:23`; `README.md:33` | Minor doc drift (`BENCHMARKS.md` warmup claim; `README.md` omits `decal.blood`/`gen_prop_scatter`) | Resolved (M36A) |

## Axis 4 — M34B Native Audio, Vulkan, Metal, D3D11, Hosts & CI (`N01`–`N11`)

| ID | Sev | Location | Summary | Status |
|---|---|---|---|---|
| `N01` | P1 | `jonlib_linux.c:5131-5134,5188,5232-5238` | PulseAudio `pa_simple_new(..., NULL)` blocks teardown indefinitely and ignores write errors | Resolved (M36B) |
| `N02` | P1 | `jonlib_linux.c:5107-5160,5188,5265-5276` | Linux PA `queued_frames()` ignores PA server latency, over-mixing ~6x | Resolved (M36B) |
| `N03` | P1 | `jonlib_linux.c:5140-5156` | ALSA worker busy-spins on failed `snd_pcm_prepare`, misses `-ESTRPIPE`, drops audio on fatal error | Resolved (M36B) |
| `N04` | P1 | All 5 native `window_*/renderer.blood` | Unclosed/failed shadow pass flushes shadow geometry to main pass & leaves `shadow_cfg.enabled = true` | Resolved (M36B) |
| `N05` | P1 | `jonlib_{linux,android}.c` `shadow_end` | Calls `vkUpdateDescriptorSets` after `vk_end_once` sets `win->vk_ready = 0` | Resolved (M36B) |
| `N06` | P2 | `jonlib_{linux,android}.c` `begin_frame`/`submit_batch*`/`end_frame` | Device loss (`vk_ready = 0`) falls through to fake-success `1` | Resolved (M36B) |
| `N07` | P2 | `jonlib_linux.c:5169,5215-5221`; `jonlib_win.c:2599-2607` | Unchecked `pthread_mutex_init`; failed `pthread_create`/WASAPI init leaves OS handles open | Resolved (M36B) |
| `N08` | P2 | `jonlib_win.c:2683-2689` | WASAPI `GetCurrentPadding` failure returns `0u`, stalling `pending_off..pending_len` forever | Resolved (M36B) |
| `N09` | P2 | `jonlib_mac/renderer.blood`; `jonlib_ios/window_ios.blood` | `snapshot_image()` & `Offscreen.is_active()` ignore `frame_failed`; `clear()`/`poll_events` parity | Resolved (M36B) |
| `N10` | P2 | `.github/workflows/ci.yml:227-228`; desktop hosts | macOS CI skips `TERRA_HEADLESS_PNG`; smoke ignores `frame_failed`; missing partial-push tests | Resolved (M36B) |
| `N11` | P2 | `audio_{linux,win}.blood` | `pump_audio(frames)` ignores `frames` cap while draining carried pending samples | Resolved (M36B) |

---

## Verified Clean
- `M15_MAX_*` capacities (`bridge.mjs`, `verify.mjs`, `terra_web_tests.blood`, `runtime_web.blood`) all match cleanly with headroom.
- `linux_audio_worker` ring buffer mutexing and join-before-free teardown have zero data races.
- `jonlib_win_draw_skybox_3d` `env_dirty`, `jonlib_win_shadow_begin` error resets, `WM_SIZE` `rtv == NULL` recovery, `jonlib_mac.m` macOS 27 pragma & pre-cmdbuf guards, and `events_polled` pairing all verified clean.
- Doc numbers in `BENCHMARKS.md` and `README.md` match `935b06f` run output 100%.

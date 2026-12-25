# Adversarial Review #7 (M28B–M29)

Four-axis adversarial audit performed at `f0f21eb` (**M29**) covering `terrain.blood`, `ik.blood`, `trails.blood`, and M28B native/web/CI changes (`05a3278`).

**Totals:** `36/36` findings resolved (`3` P0, `23` P1, `10` P2; `25` pure-Blood fixed in M30A, `11` native/web/CI fixed in M30B).

| ID | Sev | Area | Location | Summary | Status |
|---|---|---|---|---|---|
| T01 | P1 | Terrain | `pkg/jonlib/terrain.blood:182-193,268-307,539-546,752` | `sample_height_clamped` drops to `origin.y` on `f32`-rounded non-dyadic `cell_size` bounds; `bounds().max` fails `sample_height`/`raycast` | Fixed in M30A |
| T02 | P1 | Terrain | `pkg/jonlib/terrain.blood:3-4,70-74,114-118,145-149` | `MAX_TERRAIN_DIM=2049` vs `MAX_TERRAIN_CELLS=4194304` rejects canonical `2049x2049` and `2049x2048` terrains | Fixed in M30A |
| T03 | P1 | Terrain | `pkg/jonlib/terrain.blood:403,433-459,526-610` | Unscaled `1e-12`/`1e-5` thresholds and iterative `t_max += t_delta` drift miss solid terrain on small `cell_size`, non-unit dirs, or distant origins | Fixed in M30A |
| T04 | P1 | Terrain | `pkg/jonlib/terrain.blood:661-756` | Public `terrain_build_grid_into` emits `NaN`/`Inf` positions and corrupts 4 neighbor normals on non-finite `heights` | Fixed in M30A |
| T05 | P1 | Terrain | `pkg/jonlib/terrain.blood:182-225,541-542` | `set_height_at_vertex` leaves `min_h`/`max_h` (`bounds()`) permanently stale after lowering a peak or raising a valley | Fixed in M30A |
| T06 | P1 | Terrain | `pkg/jonlib/terrain.blood:62-97,172-193,239,559,750-752` | Unbounded finite `origin`/`cell_size`/`heights` overflow `f32` in bounds, normals, raycast `point`, and mesh vertices | Fixed in M30A |
| T07 | P2 | Terrain | `pkg/jonlib/terrain.blood:410-415,506-515,592-610` | `1e-9` barycentric padding admits phantom hits above `max_h`; diagonal tie-break disagrees with `sample_normal`; underside semantics undocumented | Fixed in M30A |
| T08 | P2 | Tests | `pkg/jonlib/jonlib_tests.blood:4966-5047,5137-5162` | M29 terrain property test hardcodes vertical rays (0% DDA loop coverage) and omits non-dyadic `cell_size`, `sample_height_clamped`, and bounds checks | Fixed in M30A |
| K01 | P0 | IK | `pkg/jonlib/ik.blood:421-430,460,476-477,492` | `safe_arc_quat` rotates around `up_hint x f` (90° wrong antiparallel axis) and snaps `0.81°` early (`d < -0.9999`) | Fixed in M30A |
| K02 | P0 | IK | `pkg/jonlib/ik.blood:153-154,216-217,291,335-411` | Unchecked `f64 -> f32` writeback overflows to `±Inf`/`NaN` on valid finite inputs across TwoBone 3D/2D and FABRIK | Fixed in M30A |
| K03 | P1 | IK | `pkg/jonlib/ik.blood:446,450-454` | `solve_aim_ik_3d` maps `NaN`/`-Inf` `max_angle_rad` to unclamped `PI` and overflows `target - origin` in `f32` | Fixed in M30A |
| K04 | P1 | IK | `pkg/jonlib/ik.blood:238,292,405` | `solve_fabrik_3d` silently widens any `tolerance < 1e-5` up to `1e-3`, falsely reporting `reached: true` | Fixed in M30A |
| K05 | P1 | IK | `pkg/jonlib/ik.blood:84,191` | `solve_two_bone_ik_3d`/`2d` use absolute `1e-4` reachability tolerance, falsely reporting `reached: true` on small bones | Fixed in M30A |
| K06 | P1 | IK | `pkg/jonlib/ik.blood:487-491` | `ik_segment_transform` overflows `mid = (a + b) * 0.5` at `2e38` and `len` at `1.85e19` in `f32` | Fixed in M30A |
| K07 | P1 | IK | `pkg/jonlib/ik.blood:124-139,202-213` | Catastrophic cancellation in Law of Cosines collapses `tip` off target by `l2` when `l1 / l2 >= 1e8` | Fixed in M30A |
| K08 | P1 | IK | `pkg/jonlib/ik.blood:273,328-410` | `solve_fabrik_3d` stalls on reachable near-180° 2-bone folds and lacks inner dead-zone handling | Fixed in M30A |
| K09 | P2 | IK | `pkg/jonlib/ik.blood:85-86,192-193,239,474-490` | Degenerate-input edge semantics (`l1==l2` `1e-9` offset, `max_iters==0` clamped to `1`, `f32` rotation deltas, `a==b` scale pop) | Fixed in M30A |
| K10 | P2 | Tests | `pkg/jonlib/jonlib_tests.blood:5049-5101,5165-5197` | IK property test discards FABRIK result and misses non-zero root, random poles, inner dead-zone, `n=2/3`, 2D IK, and Aim IK | Fixed in M30A |
| R01 | P1 | Trails | `pkg/jonlib/trails.blood:438-458` | `ribbon_side_and_normal` checks `length_sq() < 1e-6` after `.normalize_or_zero()`, amplifying 1-ULP noise into 180° corkscrews | Fixed in M30A |
| R02 | P1 | Trails | `pkg/jonlib/trails.blood:183-233,316-322,490-531,595-603` | Unvalidated non-finite sample fields and `f32` width/offset overflow emit `NaN`/`±Inf` vertices even via safe API | Fixed in M30A |
| R03 | P1 | Trails | `pkg/jonlib/trails.blood:439-458` | `ribbon_side_and_normal` ignores `last_side` continuity (dead code at L451) and snaps 180° on camera alignment | Fixed in M30A |
| R04 | P1 | Trails | `pkg/jonlib/trails.blood:102-104,208-216,307-315,385-387,499-517,581-594` | `f32` distance and tangent overflow at `>= 1.845e19` falsely rejects valid pushes (even `min_dist == 0`) and collapses tangents | Fixed in M30A |
| R05 | P1 | Tests | `pkg/jonlib/jonlib_tests.blood:5103-5135,5198-5228` | Trail property test never checks vertex/normal finiteness; misses `draw`, `sample_at`, `clear`, direct kernels, and wrapped `min_dist` | Fixed in M30A |
| R06 | P2 | Trails | `pkg/jonlib/trails.blood:213-258,312-327,528-529,601-602` | Inverted 2D triangle winding and flipped `uv.y` in `Trail2D`, plus flipped `uv.y` in `RibbonTrail3D` | Fixed in M30A |
| R07 | P2 | Trails | `pkg/jonlib/trails.blood:180-217,283-316` | Hardcoded initial `(0, 1)` twist on coincident leading vertical points and bowtie flip on 180° hairpins | Fixed in M30A |
| W01 | P0 | CI | `.github/workflows/ci.yml:246-291` | Windows PowerShell lacks `$PSNativeCommandUseErrorActionPreference = $true` / `$LASTEXITCODE` checks, silently masking `blood test` failures | Fixed in M30B |
| W02 | P1 | Web | `pkg/jonlib_web/web/bridge.mjs:2510,2554,2781-2809,3032,3313-3358` | Post-pass RT `texMap.set` breaks cross-RT sampling permanently when consumer RT precedes producer RT in `rt_descs` | Fixed in M30B |
| W03 | P1 | Web | `pkg/jonlib_web/runtime_web.blood:914-923,1384-1439,2143-2218` | `draw_seq` saturates at `0xFFFF` and is not reset by `clear()`/`clear_gpu()`, reintroducing X04 draw-order bug | Fixed in M30B |
| W04 | P1 | Vulkan | `jonlib_linux.c:1800-1801,4882`; `jonlib_android.c:1835-1836,4925` | `shader_draw_tex` and `vk_upload_tex_region` mutate `layout = SHADER_READ_ONLY_OPTIMAL` before `vk_end_once` succeeds | Fixed in M30B |
| W05 | P1 | Vulkan | `jonlib_linux.c:4372-4482`; `window_linux.blood:84,175,331,1308` (+ Android) | Blood callers discard `begin_frame`/`shadow_begin` `0` returns, rendering uncleared ghost frames or shadow casters into main color | Fixed in M30B |
| W06 | P1 | Metal | `jonlib_mac.m:2307,2321-2331,3587-3634,3698-3708` (+ iOS) | `encode_empty_clear` return ignored in `end_frame`/`rt_end`; MSAA `window_readback` leaves `currentCmdBuf` uncommitted on `renc == nil` | Fixed in M30B |
| W07 | P1 | Bench | `examples/showcase/bench_engine.blood:433-486` | M29 benchmark #21 dead-store DCE risk on unread `rt_vs`/`rt_is`, boolean-only sinks in #19/#20, and missing warmups | Fixed in M30B |
| W08 | P2 | Web | `pkg/jonlib_web/web/bridge.mjs:2733-2739,3247-3253` | `emit2dAndPfx`/`emit2dAndPfxGl` drop PostFX if `overlayMode === null`; unused `emit2dList`/`emit2d` dead functions | Fixed in M30B |
| W09 | P2 | Web | `pkg/jonlib_web/web/bridge.mjs:650-655,730-735` | `createAudioStreamer` lacks `try/catch` around `new AudioWorkletNode(...)` and `fallbackFn(...)` | Fixed in M30B |
| W10 | P2 | Web | `pkg/jonlib_web/runtime_web.blood:850-891`; `jonlib_web_tests.blood:299` | `retire_rt_slot` pushes `free_rt_slots` without existence/dedup guard; unmasked `flags >> 8u32` assertion | Fixed in M30B |
| W11 | P2 | CI/Tests | `.github/workflows/ci.yml:56-79,162-185,256-282`; `jonlib_mac_tests.blood:1416-1547` | Missing `TerrainField.raycast`/`cull_terrain_chunks` in CI `--prove` gate; M29 Metal test disables `fade_alpha` and discards cull count | Fixed in M30B |

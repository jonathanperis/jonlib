# Adversarial Review #5 (M24–M25)

Four-axis adversarial audit performed at `157893a` (**M25**) covering `SpatialGrid2D` & `PhysicsWorld2D`, `CharacterController3D` & `Bvh3D`, `SpriteAnim` & M24A core hardening, and M24B–M24D native/web shims & CI.

**Totals:** `50` findings (`12` P0, `23` P1, `15` P2) — **`50/50` resolved** (`A01`–`A35` in M26A, `A36`–`A50` in M26B).

| ID | Sev | Area | Location | Summary | Status |
|---|---|---|---|---|---|
| A01 | P0 | Spatial | `pkg/fletch/spatial.blood:57-95,208-262` | Straddling / exact-outer-boundary items clamped into grid and missed by outside queries | Fixed in M26A |
| A02 | P0 | Spatial | `pkg/fletch/spatial.blood:422-439` | `query_radius` computes `center ± radius` in `f32`, overflowing to `+Inf` and skipping grid | Fixed in M26A |
| A03 | P0 | Physics2D | `pkg/fletch/physics2d.blood:745-755` | `step_broadphase` allocates and drops collisions when `live_count > grid.capacity` | Fixed in M26A |
| A04 | P0 | Spatial | `pkg/fletch/spatial.blood:88,101-107` | `pub` `cols`/`rows`/`cell_size` allow `cols - 1` underflow trap and `inv_cell` desync | Fixed in M26A |
| A05 | P1 | Spatial | `pkg/fletch/spatial.blood:202-209` | `rebuild` caps `si` before skipping invalid items, dropping trailing valid items | Fixed in M26A |
| A06 | P1 | Spatial | `pkg/fletch/spatial.blood:69,105,134` | `f32` `inv_cell` loses precision on huge/non-power-of-two `cell_size` | Fixed in M26A |
| A07 | P1 | Proofs | `pkg/fletch/spatial.blood`, `ci.yml` | `query_aabb`, `query_radius`, `query_active_pairs` missing from `--prove` CI gates | Fixed in M26A |
| A08 | P1 | Physics2D | `pkg/fletch/physics2d.blood:745-770` | Static-static pairs flood `bp.max_pairs` and starve dynamic contacts | Fixed in M26A |
| A09 | P1 | Physics2D | `pkg/fletch/physics2d.blood:755-780` | Unsorted per-`body_a` contact order caused `3529/3522` Gauss-Seidel drift | Fixed in M26A |
| A10 | P1 | Proofs | `pkg/fletch/physics2d.blood:605-784` | Helper extraction dropped `step` proof from `30` to `9`; helpers un-gated in CI | Fixed in M26A |
| A11 | P0 | Char3D | `pkg/fletch/character3d.blood:577-627` | Stair step-up climbs steep ramps up to `85°` and fakes `Vec3.Y` `ground_normal` | Fixed in M26A |
| A12 | P0 | Char3D | `pkg/fletch/character3d.blood:469,591-624` | Stair bisection levitates up `90°` corners / `skin_width == 0` when `hi_y` or `mh` hits wall | Fixed in M26A |
| A13 | P0 | Char3D | `pkg/fletch/character3d.blood:296-312` | Case 2 wrong-side flip uses `r - dist` (tunneling) and misfires on `>30°` ramp edges | Fixed in M26A |
| A14 | P1 | Char3D | `pkg/fletch/character3d.blood:342-448` | Capped `ws.cand_tris` drops triangles in dense meshes & allows heap alloc if mutated | Fixed in M26A |
| A15 | P1 | BVH | `pkg/fletch/bvh.blood:543-576` | `query_aabb_capped` checks total len instead of `added`; missing `ri > ni` cycle guard | Fixed in M26A |
| A16 | P1 | Char3D | `pkg/fletch/character3d.blood:523-668` | `stepped_up`/`grounded`/`on_wall` leak across substeps; step-up fires mid-jump | Fixed in M26A |
| A17 | P1 | Char3D | `pkg/fletch/character3d.blood:245-263` | Case 1 plane-normal ejection teleports across thin horizontal shelves; `side == 0` bias | Fixed in M26A |
| A18 | P1 | Char3D | `pkg/fletch/character3d.blood:512-538` | Missing `is_finite` on `max_slope_deg`/timers; `coyote_time=0`/`jump_buffer=0` blocks jump | Fixed in M26A |
| A19 | P1 | Char3D | `pkg/fletch/character3d.blood:471,542` | `skin*0.25` lift flickers `grounded` at 120 Hz / 9.8 gravity when `step_height == 0` | Fixed in M26A |
| A20 | P1 | Char3D | `pkg/fletch/character3d.blood:527-558` | Unbounded `wish_vel` + `substeps=8` cap allows tunneling & `to_u32()` overflow | Fixed in M26A |
| A21 | P2 | Char3D | `pkg/fletch/character3d.blood:18-37,225` | Struct-literal `Capsule3D` mismatch between `center()`, `segment()`, `capsule_tri_hit` | Fixed in M26A |
| A22 | P2 | Char3D | `pkg/fletch/character3d.blood:41-54` | `draw_capsule_3d` draws phantom dot on `radius <= 0` and duplicate spheres when `cyl_h == 0` | Fixed in M26A |
| A23 | P2 | Char3D | `pkg/fletch/character3d.blood:666-678` | Downhill snap allows `+0.01` upward lift, ignores ceilings/XZ shift/`hit_count` | Fixed in M26A |
| A24 | P2 | Char3D | `pkg/fletch/character3d.blood:471,630-635` | `res_h` lifts vertically on steep slopes; averaged push mis-projects in 2-wall corners | Fixed in M26A |
| A25 | P2 | Char3D | `pkg/fletch/character3d.blood:376` | Unused `CharacterInput3D.jump_held` (wired for variable-height jump cut) | Fixed in M26A |
| A26 | P0 | SpriteAnim | `pkg/fletch/sprite_anim.blood:30-60,99-111` | Unbounded `cols*rows` / `count` OOM DoS and missing `tex.is_none()` check | Fixed in M26A |
| A27 | P0 | SpriteAnim | `pkg/fletch/sprite_anim.blood:281-310,388` | Huge `dt` / `speed` cancellation leaves `elapsed ~ 1e22` or `+Inf` | Fixed in M26A |
| A28 | P1 | SpriteAnim | `pkg/fletch/sprite_anim.blood:299-313` | `max_adv=1024` truncates long clips; `O(n)` `clip_cycle_duration_f64` runs every frame | Fixed in M26A |
| A29 | P1 | SpriteAnim | `pkg/fletch/sprite_anim.blood:62-69,395-419` | `draw` emits `NaN`/`Inf` quads and drops negative `scale` flip signs | Fixed in M26A |
| A30 | P2 | SpriteAnim | `pkg/fletch/sprite_anim.blood:196,246,496` | Stale `last_event`, paused auto-transition unpauses, same-frame event wiped | Fixed in M26A |
| A31 | P2 | SpriteAnim | `pkg/fletch/sprite_anim.blood:91-97,184` | Tiny positive `fps` turns into `100,000 FPS`; `total_duration` can overflow to `+Inf` | Fixed in M26A |
| A32 | P1 | Audio DSP | `pkg/fletch/audio.blood:372-384,1292` | Reverb double-scales RT60 linearly with sample rate (`scale_reverb_lengths` + `pow`) | Fixed in M26A |
| A33 | P1 | Audio DSP | `pkg/fletch/audio.blood:1106-1122` | Per-voice 3D spatial LPF & voice/music mix lack `dsp_flush` `NaN` protection | Fixed in M26A |
| A34 | P1 | TileMap2D | `pkg/fletch/tilemap.blood:254,271,295,312` | Post-sweep `f32` rounding can embed into solid wall and lock perpendicular slide | Fixed in M26A |
| A35 | P1 | Skinning | `pkg/fletch/anim.blood:276-294` | Cofactor normal flips inside-out on `det < 0` mirrored bones and biases by `scale^2` | Fixed in M26A |
| A36 | P0 | Vulkan | `fletch_linux.c:2256,4851`; `fletch_android.c:2339,4948` | Swapchain recreation permanently stops after transient failure (e.g. `0×0` minimize) | Fixed in M26B |
| A37 | P0 | Metal | `fletch_mac.m:3663`; `fletch_ios.m:3837` | `window_readback` wipes active RT on main `pendingClear` & omits MSAA RT resolve | Fixed in M26B |
| A38 | P0 | Vulkan | `fletch_linux.c:1608+`; `fletch_android.c:1646+` | `vk_end_once` failure lacks `vkDeviceWaitIdle`; layouts updated before submit ok | Fixed in M26B |
| A39 | P1 | Linux Vk | `fletch_linux.c:708,3602,4293` | Missing `vk_resize_main_target` on resize and Wayland `vk_sc_dirty = 1` | Fixed in M26B |
| A40 | P1 | WebGPU | `pkg/fletch_web/runtime_web.blood:208,891` | Monotonic `next_tex_slot` exhausts 10-bit PBR (`1024`) & 16-bit albedo (`65536`) | Fixed in M26B |
| A41 | P1 | Web Host | `pkg/fletch_web/web/bridge.mjs:2700,3172` | `emitPfxList`/`emitPfx` ignore `WebPostFxCmd.flags` bit 0 (`overlay_bit`) | Fixed in M26B |
| A42 | P1 | Vulkan | `fletch_linux.c:4132,4401`; `fletch_android.c:4223,4499` | `rt_end` and `shadow_end` return `1` when `vk_begin_once` returns `VK_NULL_HANDLE` | Fixed in M26B |
| A43 | P1 | CI | `.github/workflows/ci.yml:52,145` | Bare `blood profile --prove` exits `0` even when proof regresses below `100.0%` | Fixed in M26B |
| A44 | P2 | Native | `fletch_linux.c`, `fletch_android.c`, `fletch_win.c` | `rt_create_msaa` leaks slot when free list capacity is `0` | Fixed in M26B |
| A45 | P2 | Web | `pkg/fletch_web/runtime_web.blood:1728,2321` | `unload_texture` permits unloading RT-owned placeholder textures | Fixed in M26B |
| A46 | P2 | WebGL2 | `pkg/fletch_web/web/bridge.mjs:3201-3231` | WebGL2 registers RT `colorTex` in `texMap` inside render loop instead of pre-pass | Fixed in M26B |
| A47 | P2 | Native | `fletch_mac.m`, `fletch_ios.m`, `fletch_linux.c`, `fletch_android.c` | Missing zero-dim/overflow guards in Metal `window_readback` & null-FB in Vk `clear_active` | Fixed in M26B |
| A48 | P2 | Web Host | `pkg/fletch_web/web/bridge.mjs:486,707` | `createWebGpuBackend.dispose` omits `device.destroy()`; `createAudioStreamer` lacks catch/error recovery | Fixed in M26B |
| A49 | P2 | Vulkan | `fletch_linux.c:4857,4921`; `fletch_android.c:4954,5018` | Asymmetric `acquire` non-`OUT_OF_DATE` / `present` `OUT_OF_DATE` handling | Fixed in M26B |
| A50 | P2 | CI/Web | `.github/workflows/ci.yml`, `verify.mjs` | Multi-frame Wasm32 churn check, Weston socket failure dump, Windows property seeds | Fixed in M26B |

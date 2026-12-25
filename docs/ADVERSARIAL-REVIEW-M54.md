# Adversarial Review #18 — M53 (`d626fab`) & M54 (`3eb5f8e`)

4-axis read-only audit covering the `pkg/fletch_web` library/demo split (`M53` / `v0.1.0-alpha.2`) and retained GPU static meshes (`GpuMeshId`) + dynamic Wasm32 staging (`M54` / `v0.1.0-alpha.3`).

**Summary:** `17/17` findings (`2` Critical, `4` High, `7` Medium, `4` Low) — **all `17/17` resolved in M55 (`v0.1.0-alpha.4`)**.

---

## Axis 1 — Pure-Blood Core, `GpuMeshId` Semantics & Package Split

### `REV18-07` (`MEDIUM`) — `pkg/fletch/package.blood` omitted `test_caps: []`
- **Location:** `pkg/fletch/package.blood:1-14`
- **Issue:** All 6 backend manifests declared both `caps: []` and `test_caps: []`, and docs asserted all 7 `pkg/*` packages enforced `test_caps: []`, while `pkg/fletch/package.blood` declared only `caps: []`.
- **Resolved in M55:** Added `test_caps: []` to `pkg/fletch/package.blood` and bumped all 7 `pkg/*/package.blood` manifests to `0.1.0-alpha.4`.

### `REV18-08` (`MEDIUM`) — `GpuMeshSlot` / `GpuMeshSlotMap` & `SoftwareRenderer.gpu_meshes` exposed mutable internals
- **Location:** `pkg/fletch/render3d.blood:1569-1580, 1617-1623`, `pkg/fletch/software.blood:559, 807-832`, `pkg/fletch_web/runtime_web.blood`
- **Issue:** Unlike sibling slotmaps (`TextureSlotMap`, `ShaderSlotMap`, `SoundSlotMap`, `RenderTextureSlotMap`), `GpuMeshSlot`, `GpuMeshSlotMap.{slots, free_list, live_count}`, and `SoftwareRenderer.gpu_meshes` were all `pub`, and `insert` did not check `!map.slots[idx].alive` on free-list reuse.
- **Resolved in M55:** Privatized `GpuMeshSlot`, `GpuMeshSlotMap` fields, and `SoftwareRenderer.gpu_meshes`; guarded free-list reuse with `!map.slots[idx].alive`; added view accessors (`slot_count`, `slot_is_alive`, `slot_gen`, `slot_counts`, `slot_vertex`, `slot_index`, `push_to_batch`), eliminating `std.mem.replace` in `software.blood` and direct slot accesses in `runtime_web.blood`.

### `REV18-15` (`LOW`) — Stale `examples/fletch_web_demo/package.blood` version (`0.1.0-alpha.2`) & doc/site count drift
- **Location:** `examples/fletch_web_demo/package.blood:3`, `docs/BENCHMARKS.md:3,22-74,84-142,167,173-227`, `README.md:89`, `site/public/site.webmanifest:4`, `site/src/content/docs/{getting-started,verification}.md`, `docs/ARCHITECTURE.md:115`
- **Issue:** `examples/fletch_web_demo` lagged at `0.1.0-alpha.2` vs sibling examples (`0.1.0`); `docs/BENCHMARKS.md` still invoked `fletch_web.root`, omitted kernel #53 (`validate_gpu_mesh_indices`) and `FLETCH_BENCH_GPUMESH=1`, and grouped `gpumesh_307k` under the 40-workload Engine Subsystems table; `README.md:89` and `site.webmanifest` still said `52` proofs; `getting-started.md` and `ARCHITECTURE.md` still described `pkg/fletch_web` as a cdylib rather than a pure library.
- **Resolved in M55:** Normalized `examples/fletch_web_demo/package.blood` to `0.1.0`, split `gpumesh_307k` into its own 3D Metal subsection (`40` engine workloads == `40` rows), fixed `fletch_web_demo.root` + kernel #53 + `FLETCH_BENCH_GPUMESH=1` commands, synced `53/53` proofs and `209/209` tests across all docs & `site/`.

### `REV18-16` (`LOW`) — Unchecked `i32` overflow in Wasm demo exports & missing index overflow guard in `Batcher3D.push_mesh`
- **Location:** `examples/fletch_web_demo/main.blood:341-347, 475`, `pkg/fletch/render3d.blood:1139-1155`
- **Issue:** `fletch_web_build_m15_scene` subtracted from `h.to_i32()` without bounding `w`/`h`; `fletch_web_measure_ascii` multiplied in `i32`; `Batcher3D.push_mesh` checked vertex `u32` overflow without checking `b.indices.len() + i_len > 0xFFFFFFFFu64`.
- **Resolved in M55:** Guarded `w <= 16384 && h <= 16384`, widened `fletch_web_measure_ascii` to `i64` clamped to `i32::MAX`, and added `|| b.indices.len() + i_len > 0xFFFFFFFFu64` in `Batcher3D.push_mesh`.

---

## Axis 2 — Apple Metal Backends (macOS & iOS)

### `REV18-03` (`HIGH`, shared with Axis 3) — Drawing a stale/unloaded `GpuMeshId` poisoned `ctx.frame_failed = true`
- **Location:** `pkg/fletch_mac/{renderer.blood:757-785, mac/fletch_mac.m:3881-3883}`, `pkg/fletch_ios/{window_ios.blood:763-791, ios/fletch_ios.m:4055-4057}`, `pkg/fletch_linux/{window_linux.blood:424-495, linux/fletch_linux.c:5015-5017}`, `pkg/fletch_android/{window_android.blood:422-493, android/fletch_android.c:5052-5054}`, `pkg/fletch_win/{window_win.blood:403-474, win/fletch_win.c:2531-2533}`
- **Issue:** `draw_mesh_gpu_instanced` only checked `id.gen == 0u32`; stale non-zero handles returned `0` from `*_submit_mesh_3d`, latching `frame_failed = true` and discarding the entire frame (diverging from `Headless.Software` and `fletch_web`).
- **Resolved in M55:** Added `mesh_valid` / `is_mesh_gpu_valid` pre-flush guards across all 5 native backends (after `!is_vk_live`/`!is_d3d_live` checks on Linux/Android/Windows so real device loss still latches failure), and changed C/ObjC `*_submit_mesh_3d` to return `1` (no-op) for stale/out-of-range mesh handles.

### `REV18-09` (`MEDIUM`, shared with Axis 3) — Empty `(NULL, 0)` instance slice handling at C/FFI boundary
- **Location:** `pkg/fletch_mac/mac/fletch_mac.m:3754-3767, 3873-3874`, `pkg/fletch_ios/ios/fletch_ios.m:3928-3941, 4047-4048`, `pkg/fletch_linux/linux/fletch_linux.c:5012-5015`, `pkg/fletch_android/android/fletch_android.c:5049-5052`, `pkg/fletch_win/win/fletch_win.c:2528-2531`
- **Issue:** `*_submit_mesh_3d` rejected `instances == NULL` before `instance_count == 0u` (and before checking device health on Vulkan/D3D11); `fletch_{mac,ios}_submit_batch_3d_inst` passed `(NULL, 0)` straight to `submit_batch_3d_impl`, rendering 1 un-instanced copy.
- **Resolved in M55:** Reordered validation in all 5 `*_submit_mesh_3d` functions (`handle`/`uniforms` -> device liveness -> `instance_count == 0u ? 1` -> `instances == NULL ? 0` -> stale handle `1`) and added matching empty-slice guards to `fletch_{mac,ios}_submit_batch_3d_inst`.

*Verified clean:* ARC `FletchMeshSlot` slotmap & command-buffer retention, shadow/color/MSAA/PBR parity, and the zero-mutex direct-to-Metal 2D ring fast path (`cf67498`).

---

## Axis 3 — Vulkan (Linux/Android) & Direct3D 11 (Windows)

### `REV18-10` (`MEDIUM`) — `*_mesh_destroy` left `vk_ready = 1` on `VK_ERROR_DEVICE_LOST` and ignored other wait errors
- **Location:** `pkg/fletch_linux/linux/fletch_linux.c:3830, 4961-4964`, `pkg/fletch_android/android/fletch_android.c:3867, 4998-5001`
- **Issue:** `vkDeviceWaitIdle` error handling only set `vk_lost = 1` without clearing `vk_ready = 0`, while `vk_is_active` checked only `vk_ready`; non-`DEVICE_LOST` errors fell through into `vkDestroyBuffer`/`vkFreeMemory`.
- **Resolved in M55:** Checked `VkResult wr != VK_SUCCESS` (clearing both `vk_ready = 0` and `vk_lost = 1` on `VK_ERROR_DEVICE_LOST` and returning `0` on any error), and hardened `*_vk_is_active` to `win->vk_ready && !win->vk_lost`.

### `REV18-11` (`MEDIUM`) — Missing headless `GpuMeshSlotMap` fallback in `LinuxContext` / `AndroidContext` when `!ctx.vk_active`
- **Location:** `pkg/fletch_linux/window_linux.blood:4-34, 376-411`, `pkg/fletch_android/window_android.blood:4-33, 374-409`
- **Issue:** Headless sessions (`!ctx.vk_active`) maintained CPU slotmaps for textures and RTs, but `load_mesh_gpu`/`unload_mesh_gpu`/`is_mesh_gpu_valid` unconditionally failed without Vulkan.
- **Resolved in M55:** Added `gpu_meshes: fletch.GpuMeshSlotMap` to `LinuxContext` and `AndroidContext`, branching explicitly on `ctx.vk_active` so mid-session device loss never collides with Vulkan handles.

### `REV18-17` (`LOW`) — Post-grow `UINT32_MAX` and unchecked `realloc` multiplication
- **Location:** `pkg/fletch_linux/linux/fletch_linux.c:4915-4934, 4974-4978`, `pkg/fletch_android/android/fletch_android.c:4952-4971, 5011-5015`, `pkg/fletch_win/win/fletch_win.c:2458-2475, 2500-2504`
- **Issue:** `len >= UINT32_MAX` was checked after doubling/`realloc`, and `cap * 2` / `nc * sizeof(...)` lacked `SIZE_MAX` guards.
- **Resolved in M55:** Moved `len >= UINT32_MAX` ahead of growth and added `SIZE_MAX / 2` and `SIZE_MAX / sizeof(...)` guards before every `realloc`.

---

## Axis 4 — Wasm32 Runtime, `bridge.mjs`, Tests, Benchmarks & CI

### `REV18-01` (`CRITICAL`) — Packed `target_rt` broke clear/retire loops and `compact_v3_after_clear`
- **Location:** `pkg/fletch_web/runtime_web.blood:853-982, 1091, 1614, 1644, 2657, 2704`
- **Issue:** Retaining `mesh_slot` in upper 16 bits of `target_rt` prevented clear/retire loops from matching `& 0xFFu32`, and `compact_v3_after_clear` treated retained draws as streaming `r.i3`/`r.v3` indices (dropping draws or corrupting `first_index`, `uniform_idx`, and `first_instance`, and returning early on retained-only frames).
- **Resolved in M55:** Masked `(r.d3_ex[i].target_rt & 0xFFu32)` in all 5 loops and rewrote `compact_v3_after_clear` to separate streaming vs retained draws, preserving `first_index = 0` and compacting `u3`/`instances` even when `r.v3.len() == 0`.

### `REV18-02` (`CRITICAL`) — `syncMeshes` / `meshCache` in `bridge.mjs` was unreachable with no `WebMeshDesc` decoder
- **Location:** `pkg/fletch_web/web/bridge.mjs:2549, 2783-2814, 3186, 3207, 3784, 3857-3925`
- **Issue:** Internal backends returned `syncMeshes`, but no exported API exposed it or decoded the 32-byte `WebMeshDesc` struct.
- **Resolved in M55:** Exported `readM15MeshDescs`, `allocM15Scratch`, `freeM15Scratch`, and `createM15WebRenderer`, exposed `syncMeshes` + `onBeforeRender` on `mountM15Web`, and verified end-to-end on WebGPU + WebGL2 in Chrome 159.

### `REV18-04` (`HIGH`) — Mid-frame `unload_mesh_gpu` freed/recycled `gpu_slot` while current-frame draws referenced it
- **Location:** `pkg/fletch_web/runtime_web.blood:1849-1860`
- **Issue:** Unloading and reloading within the same frame dropped or overwrote geometry referenced by already-recorded `d3_ex`/`shadow_d3` items.
- **Resolved in M55:** Added `PendingRetireWebMesh` deferred retirement (snapshotting dirty geometry if not yet exported, keeping retired slots exported through the current frame, and releasing them in `reset_frame()`).

### `REV18-05` (`HIGH`) — `syncMeshes` destroyed cached GPU buffers before bounds validation
- **Location:** `pkg/fletch_web/web/bridge.mjs:2791-2805, 3350-3397`
- **Issue:** WebGPU destroyed `entry.{vbuf,ibuf}` before validating `vertsBytes`/`indicesBytes` ranges (leaving destroyed entries on throw); WebGL2 silently clamped `subarray` while keeping full draw counts.
- **Resolved in M55:** Validated `Uint8Array` and `inRange(...)` before allocation, uploaded new resources in `try/catch` (cleaning up on throw), and only destroyed old entries after upload succeeded (or evicted cleanly on invalid dirty descriptors).

### `REV18-06` (`HIGH`) — Missing end-to-end retained-mesh tests in `fletch_web`, `verify_browser.mjs`, and `fletch_android`
- **Location:** `pkg/fletch_web/fletch_web_tests.blood`, `pkg/fletch_web/web/{verify.mjs,verify_browser.mjs}`, `pkg/fletch_android/fletch_android_tests.blood`
- **Issue:** Neither `verify.mjs` nor `verify_browser.mjs` executed `syncMeshes` / `createWebHostHelpers`; `fletch_web_tests` lacked `size=32` ABI assert, `GpuCanvas`, shadow, clear/compaction, and mid-frame unload coverage; `fletch_android` had no `GpuMeshId` test.
- **Resolved in M55:** Added `fletch_web_build_gpumesh_frame` in `examples/fletch_web_demo/main.blood`, extended `verify.mjs` (`gpumesh=ok, helpers=ok`) and `verify_browser.mjs` (`12/12` strict-backend incl. `gpumesh-webgpu` & `gpumesh-webgl2`), expanded `fletch_web_tests` (`size=32` + `M55 GpuCanvas`), added stale-handle assertions across macOS/iOS/Linux/Windows, and added `M55 retained GpuMeshId` test in `fletch_android_tests.blood`.

### `REV18-12` (`MEDIUM`) — `GpuCanvas` legacy fallback ordering, `touch_active_rt_if_resumed()`, and dead `export_gpu_meshes`
- **Location:** `pkg/fletch_web/runtime_web.blood:1877-2003, 2424-2506, 2646, 2958-3094, 3434-3516`
- **Issue:** Legacy `GpuCanvas.draw_mesh_gpu*` and `emit_retained_mesh_draw` staged geometry/instances before checking camera; `GpuCanvas.clear` missed `touch_active_rt_if_resumed()`; `WebGpuRecorder.export_gpu_meshes` was dead duplicated code.
- **Resolved in M55:** Checked camera before staging everywhere, extracted shared `draw_mesh_slot_legacy_gpu`, added `touch_active_rt_if_resumed()` to `GpuCanvas.clear`, and removed the unused `WebGpuRecorder.export_gpu_meshes` method.

### `REV18-13` (`MEDIUM`) — `resolveM15Limits`, hardcoded `M15_MAX_RTD`, `ub2` bind-group rebuild, and `createWebHostHelpers()`
- **Location:** `pkg/fletch_web/web/bridge.mjs:2419-2421, 2772, 2884, 2939, 3488, 3726, 3824-3854`
- **Issue:** `resolveM15Limits` skipped sanitization; RT checks hardcoded `M15_MAX_RTD` (`8`); WebGPU discarded `g2.grown` on `ub2` resize without rebuilding 2D bind groups; `storageSet`/`storageRemove` returned `true` when `localStorage` was absent; `downloadBlob` lacked `document.body` + `try/finally` URL cleanup.
- **Resolved in M55:** Sanitized positive finite integer overrides (`maxRtd` clamped `1..64`), grew `vpStaging` and replaced hardcoded `M15_MAX_RTD` checks with `maxRtd`, rebuilt `whiteEnt`/`texCache`/`rtCache` 2D bind groups when `g2.grown` is true, checked `localStorage` explicitly before returning `true`, and hardened `downloadBlob` with `try/finally` and a `15s` revoke delay.

### `REV18-14` (`MEDIUM`) — `FLETCH_BENCH_GPUMESH=1` cold-ring warmup bias and missing parity check
- **Location:** `examples/showcase/main.blood:58-96`
- **Issue:** Only `draw_mesh_gpu_instanced` ran during the 3-frame warmup, charging the streaming baseline for 3 cold Metal ring-buffer reallocations and GPU wait stalls; checksum parity was unasserted.
- **Resolved in M55:** Warmed all 3 ring slots for **both** streaming and retained paths before timing, asserted `stream_ck == ret_ck` and `!last_frame_failed()`, and re-recorded unbiased results (`stream=1.367 ms` vs `retained=1.176 ms`, `850 fps`, `1.16×`, `ck=15187576802535352865`).

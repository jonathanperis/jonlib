# Adversarial Review #9 (M32B `e33cca1` & M33 `6bd93a1`)

Four-axis read-only audit covering `examples/terra_bot_web/`, `examples/terra_bot_{linux,win}/`, `examples/terra_core/host_helpers.blood`, `pkg/fletch_web/{runtime_web,fletch_web_tests}.blood`, `pkg/fletch_web/web/{bridge.mjs,index.html,verify.mjs,verify_browser.mjs,audio_worklet.js}`, `examples/showcase/bench_engine.blood`, native Metal/iOS/Vulkan/Android/D3D11 shims, CI, and docs.

**Summary:** `46` verified findings across 4 axes (**`1` P0**, **`29` P1**, **`16` P2** raw; overlaps `H05 ≡ N04` and `H08` / `W11`).
**Remediation Status:** **`46/46` resolved** — **M34A** (`5183a2d`) resolves `W01`–`W12`, `B01`–`B10`, `H06`–`H08`, and `H10` (`26/46`); **M34B** resolves `H01`–`H05`, `H09`, and `N01`–`N14` (`20/46`, plus `H08` CI execution).

---

## Axis 1 — `terra_bot_web`, `host_helpers` & `fletch_web` Runtime (`W01`–`W12`)

| ID | Sev | Area | Summary | Status |
|---|---|---|---|---|
| `W01` | P1 | `terra_bot_web/main.blood` | `1 Hz` right-channel phase click (`p % sr` with `1.498f32`), rectified `0.5 Hz` LFO cusp, and `H`-toggle click | Resolved (M34A) |
| `W02` | P1 | `terra_bot_web/main.blood` | Unsanitized `WebTerraState` / `WebInputPacket` NaN/Inf permanently poison `body_y`, gait, `beacon_trail`, and keyboard steering | Resolved (M34A) |
| `W03` | P1 | `terra_bot_web/main.blood` | `WebTerraState` truncates `sim_time_f64` to `f32` every frame, losing precision and stalling at ~72.8h | Resolved (M34A) |
| `W04` | P1 | `terra_bot_web/main.blood` | Stateless unpack drops `arm_trail`/`hud_trail`/dust, mis-seeds FABRIK `arm_joints`, bypasses pause `dt==0`, double-runs FlowField BFS | Resolved (M34A) |
| `W05` | P1 | `fletch_web/runtime_web.blood` | `sync_draw_seq_after_clear` -> `pack_d2_flags` 16-bit sequence overflow wraps `seq` to `0` permanently | Resolved (M34A) |
| `W06` | P1 | `fletch_web/runtime_web.blood` | Unconditional parent `stamp_rt_pass` in `end_texture_mode` inverts RT pass order when inner RT samples outer RT | Resolved (M34A) |
| `W07` | P1 | `fletch_web/runtime_web.blood` | Mid-frame `unload_render_texture` deletes `rt_descs`/draws while main-canvas commands still sample its `tex_slot` | Resolved (M34A) |
| `W08` | P1 | `fletch_web/runtime_web.blood` | Direct `retire_rt_slot` leaves `tex_id_to_slot` stale (leaking `tex_slot`) and `begin_texture_mode` allows retired RT handles | Resolved (M34A) |
| `W09` | P2 | `terra_bot_web/main.blood` | `R` reset clobbers same-frame `C`/`H`, drops `beacon_trail`, leaves `seed==0`, commits `state` on failed export | Resolved (M34A) |
| `W10` | P2 | `fletch_web/runtime_web.blood` | Main-canvas `clear` calls `r.batch.clear()`, wiping active `Camera2D` | Resolved (M34A) |
| `W11` | P2 | `terra_core/host_helpers.blood` | Checked overflow on `42u64 + frames`; zero unit tests for `host_helpers.blood` (overlaps `H08`) | Resolved (M34A) |
| `W12` | P2 | `terra_web_tests` / `fletch_web_tests` | Tautological `wgsl_decl` substring checks, missing `abi` dep / unused deps, missing M32B/M33 regression tests | Resolved (M34A) |

## Axis 2 — Cross-OS Desktop Hosts & Benchmarks (`H01`–`H10`)

| ID | Sev | Area | Summary | Status |
|---|---|---|---|---|
| `H01` | P0 | `terra_bot_{linux,win}` / `fletch_{linux,win}` | `top_up_audio(4608)` throttles Linux PulseAudio to 10.4 FPS and drops ~22% audio/frame on WASAPI & ALSA (`queued_frames` stays `0`) | Resolved (M34B) |
| `H02` | P1 | `terra_bot*` / `fletch_{mac,linux,win}` | Unchecked Window/display init failure spins at 100% CPU interactively and false-passes smoke mode | Resolved (M34B) |
| `H03` | P1 | `terra_bot*` / `fletch_{mac,linux,win}` | `TERRA_HEADLESS_PNG` never checks GPU `Offscreen` activation, writing blank PNGs on failure | Resolved (M34B) |
| `H04` | P1 | `terra_bot*` / `fletch_{mac,linux,win}` | Breaking out after `begin_drawing()` without `end_drawing()` on close/`Escape` leaks open frame/semaphore state | Resolved (M34B) |
| `H05` | P1 | `fletch_linux/window_linux.blood` | `LinuxContext.clear()` resets `ctx.frame_failed = false`, defeating M32B `N06` (equiv `N04`) | Resolved (M34B) |
| `H06` | P1 | `terra_core/host_helpers.blood` | Smoke mode uses wall-clock `get_frame_time()`, risking `steps=0` on fast/120 Hz runs | Resolved (M34A) |
| `H07` | P2 | `showcase/bench_engine.blood` | Residual warmup/DSE flaws and 109k-iter inner XOR overhead in #21, trig/short-ray in #19, missing `.normal` sink in #4 | Resolved (M34A) |
| `H08` | P2 | `terra_core/sim_tests.blood` / `ci.yml` | Zero test coverage for `host_helpers.blood`; CI does not execute `terra_bot_linux`/`terra_bot_win` (CI part in M34B) | Resolved (M34A + M34B) |
| `H09` | P2 | `terra_bot_{linux,win}/main.blood` | UTF-8 em-dash renders as mojibake under Win32 `CreateWindowExA` and X11 `XStoreName` | Resolved (M34B) |
| `H10` | P2 | `terra_bot*/package.blood` | Unused `math` direct dependency in all 3 desktop host manifests | Resolved (M34A) |

## Axis 3 — Web Bridge, AudioWorklet, HTML & Verifiers (`B01`–`B10`)

| ID | Sev | Area | Summary | Status |
|---|---|---|---|---|
| `B01` | P1 | `bridge.mjs` / `audio_worklet.js` | `postMessage("push"/"nack")` failure leaves `needPending = true` latched; `start()` returns `true` after pre-fill failure | Resolved (M34A) |
| `B02` | P1 | `bridge.mjs` | Double-free of `allocated` Wasm scratch blocks in `allocNebulaScratch` / `allocTerraScratch` | Resolved (M34A) |
| `B03` | P1 | `verify.mjs` | `nebulaPath` reads `hu` after `blood_free(nhdr)` and 30 overwriting frame calls | Resolved (M34A) |
| `B04` | P1 | `bridge.mjs` | `mountTerraWeb` omits right-stick turn (`axes[2]`), camera (`buttons[3]`), and shadow toggle (`buttons[1]`) | Resolved (M34A) |
| `B05` | P1 | `verify_browser.mjs` | `typeof v.nebulaStarted !== "boolean"` accepts `false`; `Page.navigate` polls without awaiting `loadEventFired`/mode check | Resolved (M34A) |
| `B06` | P1 | `verify_browser.mjs` | Terra PNGs capture only `SHD OFF`; `runAudioWorkletCase` skips `terra_bot_web` and `KeyR` reset | Resolved (M34A) |
| `B07` | P2 | `bridge.mjs` | `ensureModule().then` re-populates `loadedCtx` after `stop(true)` if `addModule` resolves late | Resolved (M34A) |
| `B08` | P2 | `index.html` / `bridge.mjs` | UI `#audio` desyncs on async stop/fallback, stays enabled in `m15`/error, and never restores status banner | Resolved (M34A) |
| `B09` | P2 | `bridge.mjs` | Missing `res.ok`, unguarded init/first-frame leaks, uncaught `audioCtx.close()` rejection, meta/ctrl/alt stuck keys, dead `"Space"` | Resolved (M34A) |
| `B10` | P2 | `verify.mjs` | `apcm` timing hides frame-1 bump; skips `KeyC`/`KeyH`/`KeyR` & audio wrap/continuity checks; missing `--terra` usage | Resolved (M34A) |

## Axis 4 — Native Shims, CI & Docs (`N01`–`N14`)

| ID | Sev | Area | Summary | Status |
|---|---|---|---|---|
| `N01` | P1 | `fletch_{linux,android}.c` | Four `vk_end_once` callers use `if (!vk_end_once(...))`, treating wait-fail `-1` as success; `init_cb == NULL` gap | Resolved (M34B) |
| `N02` | P1 | `fletch_{linux,android}.c` | `shader_draw_tex` returns `0` on `sub_ok == -1` before committing `*layout`/`*pend_clear` | Resolved (M34B) |
| `N03` | P1 | `fletch_{linux,android}` | Failed `shadow_end` leaves `vk_env_desc` sampling depth attachment; Blood ignores `shadow_end` return value | Resolved (M34B) |
| `N04` | P1 | `window_{linux,android}.blood` | `clear()` clobbers `frame_failed = false`; `begin_texture_mode` bypasses `frame_failed` (equiv `H05`) | Resolved (M34B) |
| `N05` | P1 | `window_{linux,android}.blood` | `shadow_failed` never resets across frames; `end_shadow_pass_3d` calls `batch3d.clear()` wiping camera | Resolved (M34B) |
| `N06` | P2 | `fletch_{linux,android}.c` | `vk_end_once` ignores `vkDeviceWaitIdle` failure, risking reuse of pending `vk_once_cb`/`vk_once_fence` | Resolved (M34B) |
| `N07` | P1 | `fletch_mac/mac/fletch_mac.m` | `MTLStorageModeManaged`/`synchronizeResource:` break `-Werror` on macOS 27 SDK | Resolved (M34B) |
| `N08` | P1 | `fletch_{mac,ios}.m` | `submit_batch_3d_impl` allocates `currentCmdBuf` before target check; 6 encoder sites miss `nil` guards & early-return clears | Resolved (M34B) |
| `N09` | P2 | `fletch_{mac,ios}.m` | `end_frame` allocates empty cmdbuf after clear failure and returns `1` on nil cmdbuf with live drawable | Resolved (M34B) |
| `N10` | P1 | `fletch_win/win/fletch_win.c` | `draw_skybox_3d` overwrites `c->cb_env` without setting `c->env_dirty = 1` | Resolved (M34B) |
| `N11` | P1 | `fletch_{win,mac,ios}` | Missing `shadow_failed`/`frame_failed` guards route shadow casters into main color target on failure | Resolved (M34B) |
| `N12` | P2 | `fletch_win/win/fletch_win.c` | `WM_SIZE` strands `c->rtv == NULL` if `ResizeBuffers`/`win_create_main_targets` fails once | Resolved (M34B) |
| `N13` | P1 | `.github/workflows/ci.yml` | CI skips `M32A` `terra_core` and `terra_bot_web` under `--asan` and never runs `terra_bot_{linux,win}` binaries | Resolved (M34B) |
| `N14` | P2 | `README.md` / `docs/BENCHMARKS.md` | 6 engine benchmark rows disagree between `README.md` and `BENCHMARKS.md`; stale `M30B` label | Resolved (M34B) |

---

## Verified Clean Highlights
- Zero `caps: []` violations across `pkg/fletch`, `pkg/fletch_web`, `examples/nebula_core`, `examples/nebula_drift_web`, `examples/terra_core`, and `examples/terra_bot_web`.
- M15 buffer capacity parity (`M15_MAX_V3 = 16384`, `M15_MAX_I3 = 49152`) matches across `bridge.mjs`, `verify.mjs`, and `terra_web_tests.blood`.
- `makeMemViews` detachment safety and `26 == 26 == 26` CI proof list symmetry verified clean.
- Zero AI attribution anywhere in repository history, source, or docs.
- Windows `<math.h>` fix confirmed live on GitHub Actions (`M33` `6bd93a1` passed both `linux` and `windows`).

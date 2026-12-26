# Adversarial Review #21 (M73) — Round 4 Remediation (`bc22ebf..378a628`)

Scope: 4-axis read-only audit covering `M71` (`66332c5`: `R4-P2`, `R4-05b`, `R4-04`) and `M72` (`5eb2feb` + `378a628`: `R4-01`, `R4-02`, `R4-03`).

**Totals:** 33 verified findings — **0 P0, 11 P1, 22 P2** — **33/33 remediated**.

## Axis 1 — `meshopt.blood` & `model.blood` (6 findings: 2 P1, 4 P2)

| ID | Sev | Location | Issue & Resolution | Status |
|---|---|---|---|---|
| `A1-01` | P2 | `pkg/fletch/meshopt.blood:366,734,924` | Split final cursor checks into `Truncated` (`OutOfBounds`) vs `TrailingData` (`InvalidGlb`) across vertex, index, and sequence decoders. | Fixed |
| `A1-02` | P1 | `pkg/fletch/meshopt.blood:1087` | Rejected `mode != .Attributes && filter != .None` with `MeshoptError.InvalidParams`. | Fixed |
| `A1-03` | P1 | `pkg/fletch/model.blood:500` | Validated `raw_bv_stride` matches `estride` and rejected non-zero `bufferView.byteStride` on non-`ATTRIBUTES` modes. | Fixed |
| `A1-04` | P2 | `pkg/fletch/meshopt.blood:932` | Documented 30-bit signed delta range on `meshopt_encode_index_sequence` and added `meshopt_encode_index_sequence_checked`. | Fixed |
| `A1-05` | P2 | `pkg/fletch/model.blood:438,472,481,483` | Strict validation for `"buffer"` (non-negative integer), `"filter"` (non-empty string), and `estride == 0 -> InvalidGlb`. | Fixed |
| `A1-06` | P2 | `pkg/fletch/fletch_tests.blood` | Added regression tests for `0xFE` non-zero aux, `0xFF 0x00`, `0xFF` non-zero aux, v0 header, full high-byte/index checks, truncated/trailing/limit/param errors, and `parse_glb_animated_bytes` error propagation. | Fixed |

## Axis 2 — Streaming MP3 & `play_music_sync` (9 findings: 3 P1, 6 P2)

| ID | Sev | Location | Issue & Resolution | Status |
|---|---|---|---|---|
| `A2-01` | P1 | `pkg/fletch/audio.blood:622,1749,1785` | Extracted shared `music_stream_seek_and_fill` helper checking seek result and looping `decode_buf_head` across refills/flushed tails. | Fixed |
| `A2-02` | P1 | `pkg/fletch/mp3.blood:1434,1499` | Full-frame `synth_pcm = false` probe in `Mp3Stream.open` and dynamic `min_reserv` (`511`/`255`) backward pre-roll in `seek_frame`. | Fixed |
| `A2-03` | P1 | `pkg/fletch/audio.blood:2292,2333` | Handled `eof_reached && bpos >= bframes` wrap/stop immediately inside the sample loop without emitting DC hold. | Fixed |
| `A2-04` | P2 | `pkg/fletch/mp3.blood:1514` | Rejected `out_stereo.len() < MP3_MAX_FRAME_LEN * 2` before advancing stream cursors. | Fixed |
| `A2-05` | P2 | `pkg/fletch/mp3.blood:1307`, `audio.blood:1627` | Added `Mp3Stream.open_pretrimmed` for `set_music_loop_points` so trailing `"TAG"` payload bytes are never double-stripped. | Fixed |
| `A2-06` | P2 | `pkg/fletch/audio.blood:1462` | `play_music` clears `playing` on failed initial refill; `play_music_sync` resets target stems to frame 0 and counts only playable stems. | Fixed |
| `A2-07` | P2 | `pkg/fletch/audio.blood:2346` | Reset `bpos = 0.0; played = 0.0` when loop-wrap `tf > 0` seek fails. | Fixed |
| `A2-08` | P2 | `pkg/fletch/audio.blood`, `pkg/fletch_*/audio_*.blood` | Added `Mixer.insert_music_mp3` and moved `Mp3Stream.open` outside `Shared.with_mutex(state)` across all 6 audio layers. | Fixed |
| `A2-09` | P2 | `pkg/fletch/fletch_tests.blood` | Added tests for >1152-frame refills, tail seeks, undersized decode buffer, `crossfade_music`, `set_music_loop_points`, sync playhead reset, empty/stale sync calls, and `insert_music_mp3`. | Fixed |

## Axis 3 — Cross-OS Rumble & `sample_shadow` Shims (8 findings: 3 P1, 5 P2)

| ID | Sev | Location | Issue & Resolution | Status |
|---|---|---|---|---|
| `A3-01` | P1 | `fletch_mac.m`, `fletch_ios.m` | Stored `hapticPlayersL/R[4]`; stopped prior player on `mag <= 0` and before replacement to prevent overlapping players and stuck single motors. | Fixed |
| `A3-02` | P1 | `fletch_mac.m`, `fletch_ios.m` | Reconciled `hapticControllers[4]` against live `[GCController controllers]` by pointer identity, clearing disconnected slots and migrating engines on index compaction. | Fixed |
| `A3-03` | P2 | `fletch_mac.m`, `fletch_ios.m` | Kept CoreHaptics engines warm across stop/start (stopping only pattern players), installed `resetHandler`/`stoppedHandler`, and added `GCHapticsLocalityDefault` fallback for right-only rumble. | Fixed |
| `A3-04` | P2 | `core.blood`, all 5 native layers | Zeroed rumble state in `InputState.set_gamepad_connected(..., false, ...)`; native layers verify availability and FFI return `!= 0` before mutating `ctx.input`. | Fixed |
| `A3-05` | P2 | `pkg/fletch_linux/linux/fletch_linux.c` | Returned `1` on connected no-op stop (`js_ev_fds[i] < 0`), clamped positive `dur_ms` to `>= 1`, and stopped/cleared `js_ff_active`/`js_ff_end_ns` on failed `write`. | Fixed |
| `A3-06` | P1 | `fletch_mac.m`, `fletch_ios.m`, `fletch_win.c` | Guarded `shadowTex`/`shadow_srv` binding with `!shadowActive`/`!shadow_active` across both `shader_draw_tex_depth` and 3D submit helpers. | Fixed |
| `A3-07` | P2 | `pkg/fletch/software.blood:1889` | Passed `depth_tex` directly without substituting stale active-RT `depth_texture`. | Fixed |
| `A3-08` | P2 | `pkg/fletch/shader_transpile.blood:724` | Looped sentinel search past collisions in `find_sample_tex_fn`, `find_sample_depth_fn`, and `find_sample_shadow_fn`; added regression test. | Fixed |

## Axis 4 — Web Input, Host Helpers, Limits & PostFX (10 findings: 3 P1, 7 P2)

| ID | Sev | Location | Issue & Resolution | Status |
|---|---|---|---|---|
| `A4-01` | P1 | `pkg/fletch_web/web/bridge.mjs` | Hardened `replaceUrl` to derive `baseOrigin`, reject scheme/`//`/`/\`/`\\` when origin is `"null"`, and require `http:`/`https:` + exact origin match otherwise. | Fixed |
| `A4-02` | P1 | `pkg/fletch_web/web/bridge.mjs` | `playGamepadRumble` validates integer `pad` in `[0, 3]` and `gp.connected !== false`, clamps positive `durMs >= 1`, and returns `false` on stop when `act.reset` is missing. | Fixed |
| `A4-03` | P1 | `bridge.mjs`, `runtime_web.blood` | Removed dead `shadow_tex`/`sample_shadow_clamped` (binding 3) and `u_shadow`/`sampleShadowClamped` from preset PostFX shaders/bind-group layout; documented that Web custom shadow+depth raymarch uses `Shader3D` directly. | Fixed |
| `A4-04` | P2 | `pkg/fletch_web/web/bridge.mjs` | Separated touch state from mouse button state in `mountFletchWeb` and `attachWebInputListeners` so lifting a touch never clears held mouse buttons. | Fixed |
| `A4-05` | P2 | `pkg/fletch_web/web/bridge.mjs` | Reset touch state in `onBlur`, separated `touchSteerMask` from `keyMask`, promoted `ev.touches[0]` on multi-touch release, and guarded coords with `Number.isFinite`. | Fixed |
| `A4-06` | P2 | `pkg/fletch_web/web_host.blood` | Cleared `pending_rumble[pi]` on pad disconnect and folded `pkt.modifiers` bits `0..3` into `curr_keys` when neither explicit Left/Right key is down. | Fixed |
| `A4-07` | P2 | `pkg/fletch_web/web/bridge.mjs` | Cleared WebGPU `dummyShadow` once to `1.0` at init and guarded WebGL2 `emit3d` shadow binding with `ex.hasShadow && ex.shadowMapSize > 0`. | Fixed |
| `A4-08` | P2 | `bridge.mjs`, `verify.mjs` | Kept raised `M15_DEFAULT_LIMITS` (`maxTp=4194304`, `maxInst=512`, `maxD3x=256`, `maxU3=256`), passed `COMPACT_DEMO_LIMITS` in `allocNebulaScratch`/`allocTerraScratch` (updating `callNebulaFrame`/`callTerraFrame` to read `s.lim`), and tested raised defaults in `verify.mjs`. | Fixed |
| `A4-09` | P2 | `pkg/fletch_web/web/bridge.mjs` | `urlParams()` preserves duplicate keys via `append()` (with search-key override `Set`) and ignores `#/` hash routes without `?`. | Fixed |
| `A4-10` | P2 | `pkg/fletch_web/web/bridge.mjs` | Removed `inp.repeat.delete(ev.code)` from `onKeyUp` and tracked all 5 mouse button bits via `ev.buttons` (falling back to `1 << ev.button`). | Fixed |

# Adversarial Review #20 — M65–M68B (`43921a2..b2c30f1`)

4-axis read-only adversarial audit covering Round-3 Studio parity items `R3-01..R3-18` across `Shader3D`/PostFX/depth-copy, all 5 native C/Obj-C backends, WebGPU/WebGL2/glTF/codecs/KTX2, and audio/MP3/Studio UI/tests/CI.

- **Commit range:** `43921a2..b2c30f1` (`M65`, `M66A`, `M66B`, `M67`, `M68A`, `M68B`)
- **Total unique findings:** **47** (`5 P0`, `23 P1`, `19 P2`) — 2 cross-axis duplicates merged (`N05` into `S01`, `N17` into `S05`).
- **Remediation status:** **47/47 Resolved** across M69A (native shims, `Shader3D`, PostFX, WebGPU/WebGL2, glTF, KTX2) and M69B (audio, MP3, Studio UI, regression tests, report).

---

## Axis 1 — `Shader3D`, World Displace, Depth Copy & PostFX (13 findings)

| ID | Sev | Location | Defect | Status |
|---|---|---|---|---|
| S01 | P0 | `pkg/fletch_linux/linux/fletch_linux.c:6643-6686`, `pkg/fletch_android/android/fletch_android.c:5567-5610` | Vulkan `rt_copy_depth` leaves `dst->pending_clear = 1` (wiping copied depth), fabricates illegal `oldLayout` from `UNDEFINED`, skips `vk_tex[depth_tex_slot].layout` sync, and ignores `vk_end_once == -1` *(merges `N05`)* | Resolved |
| S02 | P0 | `pkg/fletch/shader3d.blood:1487-1494` | HLSL50 matrix indexing `m[i]` extracts row `i` instead of column `i` (`transpose(m)[i]`) | Resolved |
| S03 | P0 | `pkg/fletch/shader3d.blood:1785,1805` | HLSL50 uninitialized local fixed arrays emit invalid FXC syntax `(T[N])0` | Resolved |
| S04 | P0 | `pkg/fletch/shader3d.blood:1645-1652,1833` | WGSL FS helper calling `set_varying_0`/`set_varying_1` emits illegal bare `0.0;` | Resolved |
| S05 | P1 | All 7 backends (`software`, `mac`, `ios`, `linux`, `android`, `win`, `web`) | `copy_render_texture_depth` accepts MSAA `dst` leaving MSAA depth stale/uninitialized (and unresolved MSAA `src` on Vulkan) *(merges `N17`)* | Resolved |
| S06 | P1 | `pkg/fletch/shader3d.blood` (all 5 GPU emitters + CPU `eval_vertex_ex`) | World-normal transform uses `model * vec4(dn, 0.0)` instead of 3x3 cofactor/inverse-transpose | Resolved |
| S07 | P1 | All 6 GPU backends' `push_mesh_3d` | Active `Shader3DId` pre-bakes `transform` on CPU instead of routing through 1-instance draw | Resolved |
| S08 | P1 | `pkg/fletch/shader3d.blood:3324-3377`, `pkg/fletch/render3d.blood:4225` | CPU `dFdx`/`dFdy`/`fwidth` returns `0.0` for local variables, helper params, and `screen_uv()` | Resolved |
| S09 | P1 | `pkg/fletch/postfx.blood:661-668,1115`, `pkg/fletch_web/web/bridge.mjs:2324-2331,3183` | `PostFxPass.ssr` self-intersects at step 1 on constant-depth surfaces (`sd <= ray_d`) | Resolved |
| S10 | P1 | `pkg/fletch_web/web/bridge.mjs:4199,5182` | WebGPU/WebGL2 zero `ext3d` defaults when `!hasExt3d`, eliminating dielectric GGX specular for `rig.lights[1..3]` | Resolved |
| S11 | P2 | `pkg/fletch/shader3d.blood:3040-3050,3828-3858` | CPU evaluator drops `u3d.vp`/`u3d.model`/`u3d.light_vp` reads and member/swizzle assignments | Resolved |
| S12 | P2 | `pkg/fletch_linux/window_linux.blood:1123`, `pkg/fletch_android/window_android.blood:1122` | Non-Vulkan software fallback `copy_render_texture_depth` unconditionally returns `false` | Resolved |
| S13 | P2 | `pkg/fletch/software.blood:1022,1024`, `pkg/fletch/render3d.blood:3460-3536` | Software custom-shader shadow pass drops `tint` (`Instance3D.to_tint()`) | Resolved |

## Axis 2 — Native Desktop & Mobile Shims (16 unique findings; `N05`→`S01`, `N17`→`S05`)

| ID | Sev | Location | Defect | Status |
|---|---|---|---|---|
| N01 | P0 | `pkg/fletch_linux/linux/fletch_linux.c:9769-9771` | Heap use-after-free reading `job->gen` after detached `fletch_linux_portal_thread` frees `job` | Resolved |
| N02 | P1 | `pkg/fletch_linux/linux/fletch_linux.c:1297-1376` | Wayland `wl_data_device` mixes clipboard selection offers into `win->wl_dnd_offer` | Resolved |
| N03 | P1 | `pkg/fletch_linux/linux/fletch_linux.c:5541-5554` | Wayland `wl_display_prepare_read` loop spins infinitely on compositor disconnect/error | Resolved |
| N04 | P1 | `pkg/fletch_win/win/fletch_win.c:4705,4747-4784,4820-4821,4858` | Worker-thread `FileDialog` passes main-thread `hwndOwner` (modal deadlock) and drops `WM_QUIT` | Resolved |
| N06 | P1 | `pkg/fletch_linux/linux/fletch_linux.c:1722-1772` | X11 XIM `x11_xim_preedit_draw` deletes preedit text on feedback-only updates | Resolved |
| N07 | P1 | `pkg/fletch_linux/linux/fletch_linux.c:7620-7632,8104-8129,8188` | Wayland HiDPI leaves scissor, dst rect, and `frame_bytes.resolution` unscaled on 2D shaders/skyboxes | Resolved |
| N08 | P1 | `pkg/fletch_linux/linux/fletch_linux.c:725-747` | Wayland-only Linux build fails `-Werror=unused-function` on X11 UTF-8 helpers | Resolved |
| N09 | P1 | `pkg/fletch_mac/mac/fletch_mac.m:2517-2522` | macOS 15 cursor APIs lack compile-time `__MAC_15_0` SDK guard | Resolved |
| N10 | P1 | `pkg/fletch_win/win/fletch_win.c:4583-4589,4725-4728` | `WideCharToMultiByte` off-by-one when UTF-8 byte length equals `cap` | Resolved |
| N11 | P2 | `pkg/fletch_linux/linux/fletch_linux.c:857-875,1045-1052` | Wayland `wl_ptr_leave` leaves `wl_ptr_entered` set; shm cursor omits `buffer_scale` and hotspot scaling | Resolved |
| N12 | P2 | `pkg/fletch_linux/linux/fletch_linux.c:5586-5591` | X11 `FocusOut` clears `x11_key_down` without emitting `FLETCH_EV_KEY_UP` | Resolved |
| N13 | P2 | `pkg/fletch_linux/linux/fletch_linux.c:9424-9477` | XDG Portal filter serializer mangles `*`/`*.png`/whitespace/empty groups | Resolved |
| N14 | P2 | `pkg/fletch_win/win/fletch_win.c:2089-2096` | `fletch_win_destroy` leaks thread-local `ShowCursor(FALSE)` counter | Resolved |
| N15 | P2 | `pkg/fletch_win/win/fletch_win.c:1399-1405` | `WM_SETFOCUS` never re-applies `ClipCursor` dropped by `WM_KILLFOCUS` | Resolved |
| N16 | P2 | `pkg/fletch_linux/linux/fletch_linux.c:9077-9083,9247,9663-9672` | `dup2`/`close` hazard if fd==1/2 and non-async-signal-safe `execvp` after `fork()` | Resolved |
| N18 | P2 | `pkg/fletch_mac/mac/fletch_mac.m:1463` | Unsigned wraparound in `setMarkedText:` range clamp (`loc + len > text.length`) | Resolved |

## Axis 3 — WebGPU/WebGL2, glTF & KTX2 (7 findings)

| ID | Sev | Location | Defect | Status |
|---|---|---|---|---|
| W01 | P1 | `pkg/fletch_web/runtime_web.blood:1048-1055,1098-1116` | `prune_dead_c3d_tex_refs` matches only 8-bit `target_rt >> 8` (drops refs for draw #256..4096) | Resolved |
| W02 | P1 | `pkg/fletch_web/runtime_web.blood:4457-4463` | `GpuPassCanvas.copy_render_texture_depth` flushes without `s3d_state`, dropping active `Shader3D` | Resolved |
| W03 | P1 | `pkg/fletch_web/runtime_web.blood:897,1575,2515,2636,4903`, `pkg/fletch_web/web/bridge.mjs:4591,5656` | Depth-copy reopened-source `passOrder` inversion, stale clear flags, and premature same-frame `src` retire | Resolved |
| W04 | P1 | `pkg/fletch/render3d.blood:2515`, all 14 `Draw3D` layers, `pkg/fletch/model.blood:1432-1465` | `draw_model_world` resets caller's `Material3DExt` back to `.BlinnPhong` after standard glTF draws | Resolved |
| W05 | P1 | `pkg/fletch/model.blood:958-1028` | `KHR_texture_basisu` hard-fails on BasisLZ/UASTC KTX2 despite PNG/JPEG fallback and reverses spec precedence | Resolved |
| W06 | P2 | `pkg/fletch/ktx2.blood:297-344` | `to_ktx2_bytes` writes mips largest-to-smallest instead of KTX2 §3.7–§3.8 smallest-to-largest with spurious 16B padding | Resolved |
| W07 | P2 | `pkg/fletch_web/runtime_web.blood:446-459,748-751,3621,4401,5421` | Same-frame `unload_texture` drops anisotropy/sampler `pad` flags on deferred compressed textures | Resolved |

## Axis 4 — Audio, MP3, Studio UI & Tests (11 findings)

| ID | Sev | Location | Defect | Status |
|---|---|---|---|---|
| A01 | P1 | `pkg/fletch/ui_studio.blood:304-312,351,599-607,647` | Stationary mouse inside open popup resets `popup_nav_idx`, blocking keyboard/gamepad nav | Resolved |
| A02 | P1 | `pkg/fletch/ui.blood:668,872,919,979,1038,1279,1519`, `pkg/fletch/ui_studio.blood:222,384,897,966,1361` | Gamepad `nav_confirm` closes open dropdown without committing; popups don't block background keyboard/gamepad input | Resolved |
| A03 | P1 | `pkg/fletch/ui.blood:650-655` | `UiContext.end_frame` ignores active IME composition on `Tab`, blurring mid-composition | Resolved |
| A04 | P1 | `pkg/fletch/mp3.blood:1167-1176,1293-1309` | `Lavf 0/0` triggers spurious trim; missing 1-granule flush drops trailing samples or rejects short MPEG-2 when `lame_padding < 529` | Resolved |
| A05 | P2 | `pkg/fletch/audio.blood:1012-1028,1083-1093,1336-1378` | `Mixer.play_on_bus` steals inactive voices with active `declick_rem`; resume/play leave stale `declick_l/r` | Resolved |
| A06 | P2 | `pkg/fletch/audio.blood:881,922,1731` | `master_cur_volume` / `bus_cur_volumes` lack `volumes_init`, popping on first frame when starting muted | Resolved |
| A07 | P2 | `pkg/fletch/ui_studio.blood:775-789` | `cp_hex_replace_bytes` allows shifting existing `'#'` past index 0 | Resolved |
| A08 | P2 | `pkg/fletch/ui_studio.blood:881-888,1050-1057` | `color_picker_core` reports `changed = true` and wipes preserved HSV on no-op hex focus/blur | Resolved |
| A09 | P2 | `pkg/fletch/ui_studio.blood:1509-1522` | `multiline_edit_core` forward-`Delete` at soft word-wrap boundary clears `wrap_end_affinity` | Resolved |
| A10 | P2 | `pkg/fletch/ui.blood:446,704,735-739` | `UiContext.prev_modal_rect` is always `{0,0,0,0}` after balanced `ui_begin_modal`/`ui_end_modal` | Resolved |
| A11 | P2 | `pkg/fletch/fletch_tests.blood:12415-12423,12583-12612` | Vacuous IME pixel assertion and unexercised modal hex-blur + cut/copy checks | Resolved |

---

## Verification Matrix

- **C23 strict syntax (`-std=c23 -Wall -Wextra -Werror`):** Linux full, Linux Wayland-only (`X11=0`), Android NDK / Linux.
- **Blood checks & lint:** `blood check` + `blood lint pkg/ examples/` (`0` findings), `pkg/fletch` and `pkg/fletch_web` remain `caps: []` and `test_caps: []`.
- **Tests & properties:** `blood test --skip-tag display`, `63/63` VM `std.Tape` properties (`--seeds 0:64`), `hello_frame.main` determinism.
- **Proofs:** `59/59` strict `--prove` kernels (`0 checked`).
- **ASan:** Lavapipe (`pkg/fletch_linux/`, `pkg/fletch_android/`, `examples/terra_bot_web/`), Xvfb X11, headless Weston Wayland.
- **Wasm32:** `--release --opt z` builds + `node pkg/fletch_web/web/verify.mjs` (`0` imports, `stable30=ok`, `helpers=ok`).
- **Cross-OS CI:** GitHub Actions `linux`, `macos`, `windows`, and `Pages`.

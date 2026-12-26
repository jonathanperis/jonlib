# Changelog

All notable changes to **Fletch** are documented in this file.

## [0.1.0-beta.3] - 2026-12-26

Resolves all Source Audit Round 4 items (`R4-P2`, `R4-01`, `R4-02`, `R4-03`, `R4-04`, `R4-05b`), verifies `6/6` real-asset probes (`48/48` `EXT_meshopt_compression` GLBs, `50/50` MP3 stems, `72/72` 2K BC7 KTX2 textures), and fixes all **33/33** findings from Adversarial Review #21 (`docs/ADVERSARIAL-REVIEW-M73.md`: `0 P0`, `11 P1`, `22 P2`).

### Install

```sh
export PATH="$HOME/.blood/bin:$PATH"
blood pkg add github:jonathanperis/fletch@v0.1.0-beta.3 --path pkg/fletch
blood pkg add github:jonathanperis/fletch@v0.1.0-beta.3 --path pkg/fletch_web   # zero --allow-ffi
blood pkg add github:jonathanperis/fletch@v0.1.0-beta.3 --path pkg/fletch_mac --allow-ffi
blood pkg add math
blood pkg add image
blood pkg lock
blood pkg fetch
```

### Changes

- **P0 `EXT_meshopt_compression` Multi-Primitive Reset & Diagnostics (`R4-P2`, `R4-05b`):**
  - Fixed `meshopt_decode_index_buffer` (`pkg/fletch/meshopt.blood`) so both `codetri == 0xFE` and `0xFF` reset `next = 0` when `codeaux == 0x00`, fixing all multi-primitive `EXT_meshopt_compression` GLBs (`48/48` real GLBs parsed cleanly with `0` non-finite vertices/skin weights).
  - Mapped `MeshoptError` variants semantically into `ModelError` (`model.blood`) instead of collapsing errors to `InvalidGlb`, split `Truncated` vs `TrailingData` cursor checks, rejected post-decompression filters on `TRIANGLES`/`INDICES`, added strict `bufferView.byteStride`/`buffer`/`filter` validation, and added `meshopt_encode_index_sequence_checked`.
- **Streaming MP3 Music Decoder & Sample-Locked Multi-Stem Start (`R4-04`):**
  - Added pure-Blood streaming `Mp3Stream` (`mp3.blood`) with frame-by-frame bit-reservoir/MDCT/QMF state, Xing/LAME priming/padding trim, `open_pretrimmed`, full-frame `synth_pcm = false` open probe, and dynamic `min_reserv` (`511`/`255`) backward seek pre-roll. Cuts World 1 3-stem BGM RAM from `18.43 MB` eager PCM down to `~0.37 MB` compressed + `~105 KB` scratch (`~37×` reduction; all 50 stems `1.97 MB` compressed vs `96.83 MB` PCM).
  - Added `Mixer.insert_music_mp3` (keeping `Mp3Stream.open` outside mixer mutexes across all 6 audio layers) and atomic frame-0 aligned `play_music_sync(ids: [MusicId])` across `Mixer`, `service Audio`, and all 7 backends.
- **Cross-OS Gamepad Rumble / Haptics (`R4-01`):**
  - Added `set_gamepad_vibration(pad: u32, left_motor: f32, right_motor: f32, duration_sec: f32) -> bool` on `service Input` and `InputState` across all 7 backends: Windows `XInputSetState`, Linux `evdev` `FF_RUMBLE` (`EVIOCSFF`/`EV_FF`), macOS & iOS `CoreHaptics` (`hapticPlayersL/R[4]`, identity reconciliation across index compaction, warm engines, `GCHapticsLocalityDefault` fallback), Android NDK-safe stub, and Web `Gamepad.vibrationActuator` (`playGamepadRumble`).
- **Web Multi-Touch, 4 Gamepads, Host Helpers & Default Ceilings (`R4-02`):**
  - Added full DOM touch listeners forwarding up to 10 touch points and expanded `WebInputPacketEx` to `308 B` forwarding all 4 gamepads (`gp_connected_mask`, buttons, axes), 5-bit mouse button masks, same-frame key-repeat preservation, and modifier folding into `fletch_web.Input`.
  - Extended `createWebHostHelpers()` with `urlHash()`, `setUrlHash(hash)`, hardened `replaceUrl(url)`, duplicate-preserving hash-aware `urlParams()`, and validated `playGamepadRumble(...)`.
  - Raised `M15_DEFAULT_LIMITS` (`maxTp=4,194,304`, `maxInst=512`, `maxD3x=256`, `maxU3=256`, `maxD3=256`, `maxTd=64`, `maxSd3=128`) while scoping `mountNebulaWeb`/`mountTerraWeb` to compact `COMPACT_DEMO_LIMITS`.
- **Custom PostFX `sample_shadow(uv)` (`R4-03`):**
  - Exposed `sample_shadow(uv)` and `draw_shader_texture_depth` alongside `sample_depth(uv)` across CPU (`Headless.Software`), Metal (macOS/iOS `texture(2)`/`sampler(2)`), Vulkan (Linux/Android `binding=4`), and D3D11 (`t2`/`s2`) with `!shadowActive` / shadow-off `1.0` fallback and collision-safe sentinel rewriting (`shader_transpile.blood`). On Web (`pkg/fletch_web`), removed unused PostFX shadow bindings from preset shaders; custom shadow+depth raymarch uses fullscreen `Shader3D` directly on WebGPU/WebGL2.
- **Adversarial Review #21 (`docs/ADVERSARIAL-REVIEW-M73.md`):**
  - Resolved `33/33` verified findings (`0 P0`, `11 P1`, `22 P2`) across `meshopt`/`model`, streaming MP3/`play_music_sync`, cross-OS rumble/`sample_shadow` shims, and Web input/helpers/limits/PostFX, with targeted regression tests across `pkg/fletch`, `pkg/fletch_web`, and `verify.mjs`.

### Verification

- `blood check`: `ok: check`; `blood lint pkg/ examples/`: `ok: 0 lint findings`.
- Cross-OS CI (`3/3` green on `c15d082`): macOS **`281/281`** (`50` skipped), Linux **`261/261`** (`68` skipped), Windows **`249/249`** (`82` skipped), `0` failed, `0` refused.
- `blood test --seeds 0:64 -k 'property:'`: **`63/63`** passed across Linux, macOS, and Windows.
- Standalone `--prove`: **`59/59`** kernels at `0 checked` (`'(^|[^0-9])0 checked([^0-9]|$)'`) across Linux, macOS, and Windows.
- Sanitizers (`--asan`): macOS **`64`** tests (`fletch_mac` `35`, `fletch_ios` `7`, `showcase` `14`, `nebula_drift` `1`, `nebula_core` `1`, `terra_bot` `1`, `terra_core` `4`, `terra_bot_web` `1`) + Linux Lavapipe/Xvfb/Weston **`43`** tests (`fletch_linux` `21`, `fletch_android` `12`, `nebula_drift` `1`, `nebula_core` `1`, `terra_bot` `1`, `terra_core` `4`, `terra_bot_web` `1`, X11 `1`, Wayland `1`).
- Real-asset probe (`round4_probe`): **`6/6` passed** (`48/48` GLBs, `99` parts, `69,810` verts, `333,462` idxs, `0` non-finite, `45` clearcoat, `27` emissive, `14` anim, `7` skins, `44` clips, `0` skin_nf; `72/72` KTX2s; `50/50` MP3s; `20/20` Shader3D targets; `4/4` resizes; `8/8` RT unloads).
- `hello_frame`: `fnv1a=14484642444526898942`.
- Wasm32 `--emit cdylib --release --opt z` (`clang 18` / `lld 18`): `fletch_web` `691,360 B`, `nebula_drift_web` `194,702 B`, `terra_bot_web` `420,881 B` — all `0` imports, `gpumesh=ok`, `hdr_diorama=ok`, `m57_diorama=ok`, `stable30=ok`, `helpers=ok` (raised `M15_DEFAULT_LIMITS` verified).
- Hardware Metal Chrome 159 CDP (`verify_browser.mjs`, Mac Mini, SHA-256-verified Pages Wasm32): **`16/16`** passed (`0` console/WebGPU/AudioWorklet errors, `15/15` PNGs visually audited and pixel-diffed vs baseline with zero regressions).

## [0.1.0-beta.2] - 2026-12-26

Completes all 18/18 Round-3 Studio audit items (`R3-01`–`R3-18`) across desktop OS backends, `Shader3D`/PostFX, WebGPU/WebGL2, glTF PBR/meshopt, dynamic Huffman codecs, KTX2/BC7, native audio rings/WASAPI/DSP/MP3, and immediate-mode Studio UI, plus resolves all **47/47** findings from Adversarial Review #20 (`docs/ADVERSARIAL-REVIEW-M69.md`). Also unifies `fletch.WindowControl`, adds GA4 Consent Mode v2 to the docs site, and passes `16/16` live Metal Chrome 159 CDP checks (15/15 PNGs visually audited).

### Install

```sh
export PATH="$HOME/.blood/bin:$PATH"
blood pkg add github:jonathanperis/fletch@v0.1.0-beta.2 --path pkg/fletch
blood pkg add github:jonathanperis/fletch@v0.1.0-beta.2 --path pkg/fletch_web   # zero --allow-ffi
blood pkg add github:jonathanperis/fletch@v0.1.0-beta.2 --path pkg/fletch_mac --allow-ffi
blood pkg add math
blood pkg add image
blood pkg lock
blood pkg fetch
```

### Changes

- **Desktop OS, Windowing, Input, DPI, Portal, File Drop & Vulkan Culling (`R3-01`–`R3-05`, `R3-15`, `R3-16.3`/`R3-16.4`):**
  - Fixed Linux and Android Vulkan CCW backface culling (`R3-01`).
  - Fixed macOS `performKeyEquivalent:`, `Cmd` key-up synthesis, left/right modifiers, `NSTrackingArea`, and backing-scale delegate (`R3-02`, `R3-16.3`).
  - Upgraded Windows to Unicode `W` window APIs, Per-Monitor V2 DPI, `Alt+F4`, `SetCapture`, and Win32 `FileDialog` (`R3-03`, `R3-05`).
  - Hardened Wayland `prepare_read`, cursors, HiDPI, key repeat, X11 UTF-8/XIM, `dlopen` `libdbus-1` / private XDG Portal dialogs, and drag-and-drop (`R3-04`, `R3-05`).
  - Added Linux `xpad`/Steam Deck D-Pad HAT + axis remapping and `pad.name` (`R3-15`).
  - Unified window lifecycle controls under `fletch.WindowControl` (`R3-16.4`).
- **`Shader3D`, Depth Copy, PBR Lights/Fog & SSR (`R3-06`–`R3-08`, `R3-13`):**
  - Added `Shader3D` world-space vertex displacement `displace_world` (`R3-06`), `copy_render_texture_depth` across all 7 backends (`R3-07`), and expanded `Shader3D` transpiler/CPU execution to `1024 B` Params, `8` auxiliary texture slots, arrays, `mat3x3f`, varyings, and `discard;` (`R3-08`).
  - Unified `rig_lights[1..3]` and `Fog3D` parity in `Shader3D` and fixed SSR ray-depth march + self-intersection bias (`R3-10.3`, `R3-13`).
- **WebGPU/WebGL2, glTF PBR, Dynamic Huffman Codecs & KTX2 (`R3-10`, `R3-12`, `R3-17`, `R3-18`):**
  - Fixed WebGPU/WebGL2 mipmaps & anisotropy, compressed-texture slot reuse, `aux` wrap modes, multi-RT `screen_uv()`, `Shader3D` draws above 255, and added `fletch_web/web_host.blood` (`R3-10`).
  - Enabled glTF 2.0 PBR defaults, `SkinnedPart.material_ext`, and `EXT_meshopt` v1 stride decoding (`R3-12`).
  - Added `BTYPE=10` dynamic Huffman inflate golden verification, pre-decode Base64 caps, and lenient Base64url decoding in `codec.blood` (`R3-17`).
  - Fixed KTX2 DFD alignment and reverse mip layout plus CPU BC7 decode fallback (`R3-18`).
- **Audio Rings, WASAPI, Bus DSP, QOA Loops, MP3 Trim & Studio UI (`R3-09`, `R3-11`, `R3-14`, `R3-16.1`/`R3-16.2`):**
  - Hardened macOS/iOS/Android native audio carryover rings and enabled Windows WASAPI `AUDCLNT_STREAMFLAGS_AUTOCONVERTPCM` on an MTA worker (`R3-09`).
  - Wired proved kernel #59 gain ramping into `Mixer.render_interleaved`, expanded concurrent music streams to `16`, added gapless QOA looping with linear interpolation, per-bus `set_bus_effect` / `get_bus_duck_gain`, and MP3 Xing/LAME priming/padding trim (`R3-14`).
  - Fixed UI modal/popup z-order, nested modal stack, stationary-mouse & gamepad popup navigation, macOS/Linux/Win32 IME preedit, `ui_multiline_textbox` caret auto-scroll/PageUp/PageDown/wrap-end/Tab/Undo repeat, and `ui_color_picker` external sync & full hex editing (`R3-11`, `R3-16.1`, `R3-16.2`).
- **Adversarial Review #20 (`docs/ADVERSARIAL-REVIEW-M69.md`):**
  - Resolved `47/47` findings (`5 P0`, `23 P1`, `19 P2`) across native shims & cross-backend MSAA/Vulkan depth copy (`fletch_linux`, `fletch_android`, `fletch_mac`, `fletch_ios`, `fletch_win`), `Shader3D`/PostFX/WebGPU/WebGL2/glTF/KTX2, audio declick/initial-volume snap, MP3 short-padding flush, and UI popup/hex/wrap-delete edge cases, with targeted regression tests.

### Verification

- `blood check`: `ok: check`; `blood lint pkg/ examples/`: `ok: 0 lint findings`.
- Cross-OS CI (`3/3` green on `d2dfe8d`): macOS `275/275` (`49` skipped), Linux `254/254` (`68` skipped), Windows `243/243` (`81` skipped), `0` failed, `0` refused.
- `blood test --seeds 0:64 -k 'property:'`: `63/63` passed across Linux, macOS, and Windows.
- Standalone `--prove`: `59/59` kernels at `0 checked` (`'(^|[^0-9])0 checked([^0-9]|$)'`) across Linux, macOS, and Windows.
- Sanitizers (`--asan`): macOS (`fletch_mac` `35/35`, `fletch_ios` `7/7`, `showcase` `14/14`, `nebula_drift` `1/1`, `nebula_core` `1/1`, `terra_bot` `1/1`, `terra_core` `4/4`, `terra_bot_web` `1/1`); Linux Lavapipe + Xvfb X11 + Weston Wayland (`fletch_linux` `20/20`, `fletch_android` `12/12`, `nebula_drift` `1/1`, `nebula_core` `1/1`, `terra_bot` `1/1`, `terra_core` `4/4`, `terra_bot_web` `1/1`, X11 `1/1`, Wayland `1/1`).
- `hello_frame`: `fnv1a=14484642444526898942`.
- Wasm32 `--emit cdylib --release --opt z`: Linux `clang 18` `fletch_web` `691,360 B`, `nebula_drift_web` `194,702 B`, `terra_bot_web` `420,881 B` (macOS `clang 23`: `677,767 B`, `190,392 B`, `410,341 B`) — all `0` imports, `gpumesh=ok`, `hdr_diorama=ok`, `m57_diorama=ok`, `stable30=ok`, `helpers=ok`.
- Hardware Metal Chrome 159 CDP (`verify_browser.mjs`, Mac Mini): `16/16` passed (`0` console/WebGPU/AudioWorklet errors, `15/15` PNGs visually audited).

## [0.1.0-beta.1] - 2026-12-26

Completes all 15/15 Round-2 Studio parity items (`R2-01`–`R2-15`), adds pure-Blood RFC 1951 deflate/inflate + Base64url + SHA-256 codecs, `EXT_meshopt_compression`, and KTX2 v2 / GPU compressed textures across all 7 backends, adds opt-in `fletch_web.GpuPassCanvasLite` (cutting non-Shader3D Wasm32 builds by 18%–32%), and resolves all 47 findings from Adversarial Review #19 (`docs/ADVERSARIAL-REVIEW-M63.md`).

### Install

```sh
export PATH="$HOME/.blood/bin:$PATH"
blood pkg add github:jonathanperis/fletch@v0.1.0-beta.1 --path pkg/fletch
blood pkg add github:jonathanperis/fletch@v0.1.0-beta.1 --path pkg/fletch_web   # zero --allow-ffi
blood pkg add github:jonathanperis/fletch@v0.1.0-beta.1 --path pkg/fletch_mac --allow-ffi
blood pkg add math
blood pkg add image
blood pkg lock
blood pkg fetch
```

### Changes

- **Pure-Blood Codecs & GPU Compressed Textures (`codec.blood`, `meshopt.blood`, `ktx2.blood`, `caps: []`):**
  - Added pure-Blood RFC 1951 raw deflate/inflate, Base64url, and SHA-256 (`codec.blood`), `EXT_meshopt_compression` decoding (`meshopt.blood` + proved kernel #57 `fletch.meshopt_reconstruct_vertex_plane` `8/0`), and KTX2 v2 + BC3/BC7/ASTC4x4 GPU compressed texture upload across all 7 backends (with CPU BC3 fallback and strict `mip_count <= max_mips` + block-alignment validation).
- **Linear/sRGB Color, Cross-OS PBR Parity, Render State, Anisotropy & PostFX (`R2-01`–`R2-03`, `R2-06`, `R2-07`, `R2-09`):**
  - Added `TextureColorSpace` (`.Srgb`/`.Linear` + `load_texture_srgb` + proved kernel #58 `fletch.srgb_rgba8_to_linear_batch` `18/0`) across all 7 backends to eliminate double-gamma washout.
  - Unified Cook-Torrance GGX diffuse energy conservation `(1 - F) * (1 - metal) / PI` across all 7 backends.
  - Added `RenderState3D` (`begin_render_state_3d`/`end_render_state_3d`: `depth_test`, `depth_write`, `cull_mode`, plus consistent 3D/`Shader3D` `BlendMode`).
  - Added configurable `1x`–`16x` anisotropic texture sampling (`set_texture_anisotropy`).
  - Added `PostFxKind.CasSharpen` (AMD FidelityFX CAS) and `PostFxKind.Ssr` (depth-aware Screen-Space Reflections) -> **15** built-in PostFX passes.
  - Parsed `KHR_materials_emissive_strength` in `model.blood` and added in-place `update_mesh_gpu(id, mesh)` across all 7 backends (`D3D11_USAGE_DEFAULT` on Windows, atomic VB/IB replacement on Metal/D3D11).
- **82-Key Input, Deferred Popups, OS Desktop UX & Pro Text Editing (`R2-04`, `R2-05`, `R2-10`–`R2-13`):**
  - Expanded `Key` to 82 keys (+16 navigation/punctuation keys), wired `Home`/`End`, and switched Studio editing shortcuts (`Ctrl/Cmd+A/C/X/V/Z/Y`) to physical keys with `AltGr` excluded from `KeyModifiers.primary_shortcut()`.
  - Deferred open `ui_dropdown_ex` and `ui_context_menu` rendering/hit-testing/scrolling into an end-of-frame overlay pass with prev-frame click blocking, modal guards, and viewport flip/clamp.
  - Added 11-shape `MouseCursor` + `set_mouse_cursor` across desktop/web, non-blocking async `FileDialog` (Linux XDG Desktop Portal worker thread with `optional=dbus-1`, `kdialog`/`zenity`/`yad` fallback via `fork`/`execvp`, X11 `Xdnd` file drop, Win32 `CoInitializeEx`), and portable `backing_scale`/`is_window_resized`/`is_close_requested`/`cancel_window_close`.
  - Upgraded `ui_textbox_ex`/`ui_multiline_textbox` (click-to-place caret, Shift/drag selection, Up/Down line navigation, word wrap, UTF-8 boundary snapping, pre-draw Cut) and smooth interpolated SV/Hue + `#RRGGBBAA` hex `ui_color_picker`.
- **`Shader3D` Expressiveness, Audio Sub-Buses & `GpuPassCanvasLite` (`R2-08`, `R2-14`, `R2-15`):**
  - Added `Shader3D` readable scene `Depth32F` (`sample_scene_depth`, `screen_uv()` with viewport dims via `ext3d.extra_meta.zw`), 4 auxiliary texture slots + vertex `sample_aux_lod`, `dFdx`/`dFdy`/`fwidth`, 2-cascade CSM+PCSS, `eval_extra_lights`, `sample_sky_ibl`, and shadow-pass vertex displacement across all 5 GPU emitters + CPU.
  - Added `Music`/`Sfx`/`Ambience` sub-bus gains, `AudioDuckMode { Off, Manual, AutoOnSfx }`, loop points with persisted QOA crossfade state, equal-power BGM crossfade, and proved kernel #59 `fletch.audio_apply_bus_gain_ramp_stereo` (`9/0`).
  - Split `Shader3DSlotMap` out of `fletch_web.GpuPassCanvasLite` (`nebula_drift_web`: `189,466 B`, `terra_bot_web`: `409,457 B`, `fletch_web_demo`: `550,532 B`, all `0` Wasm32 imports).
- **Adversarial Review #19 (`docs/ADVERSARIAL-REVIEW-M63.md`):**
  - Resolved `47/47` findings (`11 P0`, `22 P1`, `14 P2`) across core rendering/`Shader3D`/audio/codecs, UI/input/platform, all 5 native C/Obj-C shims (incl. Linux/Android Vulkan `vk_create_depth_resolve_pipe`/`vk_create_shader_pipe_rp`, Windows `ID3DBlob`/`D3D11_USAGE_DEFAULT`/`CheckFormatSupport`, slice ABI `size_t len` on `file_dialog_poll`/`get_ime_preedit`, missing `.h` prototypes), and Wasm32/`bridge.mjs` (WebGPU `lastCasc = -1`, WebGL2 depth-only shadow programs `progSh`/`progShInst`, `depthMapGl` lookup, deferred compressed texture retirement).

### API Notes

- `Mixer.set_bus_ducking` takes `AudioDuckMode { Off, Manual, AutoOnSfx }`.
- `fletch_web.GpuPassCanvasLite` is the opt-in layer for Wasm32 apps that do not use custom 3D shaders.
- `Shader3D` rejects `bool` in `struct Params` and packs `vec3*` at 16B stride. `sample_sky_ibl(dir, roughness)` scales by `ibl_strength` when `has_ibl` is true, else `1.0`.
- `KeyModifiers.primary_shortcut()` returns `(ctrl && !alt) || super_key` (excluding `AltGr`).

### Verification

- `blood check`: `ok: check`; `blood lint pkg/ examples/`: `ok: 0 lint findings`.
- `blood test --skip-tag display`: `256/256` passed (`0` failed, `40` cross-OS skipped, `0` refused).
- `blood test --seeds 0:64 -k 'property:'`: `63/63` passed.
- Standalone `--prove`: `59/59` kernels at `0 checked` (`'(^|[^0-9])0 checked([^0-9]|$)'`).
- macOS ASan: `53/53` (`fletch_mac`/`ios`/`showcase`/`terra_bot_web`), `1/1` (`nebula_core` deterministic), `4/4` (`terra_core` M3).
- `hello_frame`: `fnv1a=14484642444526898942`.
- Wasm32 `--emit cdylib --release --opt z`: `fletch_web` `550,532 B`, `nebula_drift_web` `189,466 B`, `terra_bot_web` `409,457 B` (`0` imports, `stable30=ok`, `helpers=ok`).
- Chrome 159 CDP (`verify_browser.mjs`): `16/16` passed.

## [0.1.0-alpha.7] - 2026-12-25

Adds native desktop/editor OS platform services (`Clipboard`, `FileDialog`, `Shell`, drag-and-drop files, UTF-8/IME composition, and modifier/shortcut helpers across all 7 backends) and an expanded immediate-mode Studio UI widget kit (`ttf.blood`/SDF font binding, 9 new widgets, modal focus trap, and Gamepad D-pad/Stick navigation).

### Install

```sh
export PATH="$HOME/.blood/bin:$PATH"
blood pkg add github:jonathanperis/fletch@v0.1.0-alpha.7 --path pkg/fletch
blood pkg add github:jonathanperis/fletch@v0.1.0-alpha.7 --path pkg/fletch_web   # zero --allow-ffi
blood pkg add github:jonathanperis/fletch@v0.1.0-alpha.7 --path pkg/fletch_mac --allow-ffi
blood pkg add math
blood pkg add image
blood pkg lock
blood pkg fetch
```

### Changes

- **Pure-Blood Core Platform & Input (`pkg/fletch/platform.blood`, `core.blood`, `replay.blood`, `caps: []`):**
  - Added `KeyModifiers` (`.any()`, `.primary_shortcut()`, `.to_bits()`, `.from_bits()`), `ImeComposition` (`.empty()`, `.is_active()`, `.duplicate()`), `FileFilter`, `format_file_filter_spec`, `is_safe_open_url` (`http://`, `https://`, `mailto:` allowlist), `is_safe_app_name`, and `is_valid_input_scalar`.
  - Added `service Clipboard` (`get_text`/`set_text`), `service FileDialog` (`open_file`/`save_file`), `service Shell` (`open_url`/`app_data_dir`), free wrappers, and deterministic `fletch.Headless.Platform` + `fletch.Headless.PlatformControl`.
  - Extended `InputState`, `service Input`, `fletch.Input.Test`, and `fletch.Headless.Replay` with `dropped_files()`, `text_input()`, `ime_composition()`, full valid Unicode scalar queuing, and `get_key_modifiers` / `is_{shift,ctrl,alt,super}_down` / `is_shortcut_pressed` (keeping `"FRPL"` v1 unchanged).
- **All 6 Hardware Backends (`fletch_mac`, `fletch_ios`, `fletch_linux`, `fletch_android`, `fletch_win`, `fletch_web`):**
  - **macOS:** `NSPasteboard`, `NSOpenPanel`/`NSSavePanel`, `NSWorkspace` (scheme-allowlisted), `NSApplicationSupportDirectory`, `NSDraggingDestination` file-drop ring, UTF-16 surrogate pair decoding, IME preedit polling, and `fletch_mac.Platform`.
  - **Linux:** Safe `fork`/`execvp` (`wl-copy`/`wl-paste`, `xclip`/`xsel`, `zenity`, double-fork `xdg-open` — zero `system()`/`popen()`) with in-process headless clipboard fallback, `XDG_DATA_HOME`/`~/.local/share`, and `fletch_linux.Platform`. *(X11 `Xdnd` client message hook deferred to a follow-up.)*
  - **Windows:** `CF_UNICODETEXT` clipboard, `GetOpenFileNameW`/`GetSaveFileNameW`, `ShellExecuteW`, `%APPDATA%`, `DragAcceptFiles`/`WM_DROPFILES`, `WM_CHAR` surrogate pairs, `ImmGetCompositionStringW` IME preedit, `#else` stubs, and `fletch_win.Platform` (`shell32`, `comdlg32`, `imm32` linked).
  - **iOS & Android:** `fletch_ios.Platform` (`UIPasteboard`/`NSPasteboard`, `openURL`, `NSApplicationSupportDirectory`) and `fletch_android.Platform` (safe app-data fallback) + `Input` wiring.
  - **Web (`bridge.mjs`):** Added `openUrl(url)` (strict scheme/control validation + `noopener,noreferrer`) and `attachFileDrop(element, onFiles)` to `createWebHostHelpers()` (asserted in `verify.mjs`).
- **Studio Immediate-Mode UI Kit (`pkg/fletch/ui.blood`, `ui_studio.blood`, `caps: []`):**
  - Added `UiFontMode` (`Bitmap`, `Ttf`, `Sdf`, `SdfGpu`) with `Option<FontAtlas>` binding (`set_font_{bitmap,ttf,sdf,sdf_gpu}`), full UTF-8 `ui_textbox`, Gamepad 0 stick hysteresis + D-pad/`A`/`B`/`LB`/`RB` navigation, 2D spatial focus stepping + `Tab`/`Shift+Tab`, and modal focus trap (`ui_begin_modal`/`ui_end_modal`).
  - Added `ui_dropdown`, `ui_tabs`, `ui_split_pane` (`UiSplitAxis`, `UiSplitResult`), `ui_context_menu_trigger` / `ui_context_menu`, `ui_tooltip` / `ui_draw_pending_tooltip`, `rgb_to_hsv` / `ui_color_picker`, `ui_multiline_textbox` / `ui_multiline_textbox_clipboard` (`Ctrl/Cmd+C/X/V/A`), `ui_virtual_list_range`, `ui_virtual_list`, `ui_outline_row` (`UiOutlineRowState`), and proved zero-alloc kernel **#56** `ui_compute_virtual_row_rects` (`5 proved, 0 checked (100.0% loop-proved)`).

### Verified Snapshot (`v0.1.0-alpha.7`)

- Native/JS syntax: 5/5 C/ObjC `-std=c23 -Wall -Wextra` + 3/3 Node `--check` clean.
- `blood check`: `ok: check`, `blood lint pkg/ examples/`: `0` findings.
- `blood test --skip-tag display`: `232/232` passed, `0` failed, `34` cross-OS skipped.
- `blood test --seeds 0:64 -k property:`: `59/59` passed.
- Standalone `--prove`: `56/56` kernels at `0 checked` (incl. `fletch.ui_compute_virtual_row_rects` `5/0`).
- macOS ASan: `8/8` suites green (`fletch_mac` `29`, `fletch_ios` `10`, `showcase` `7`, `nebula_drift` `1`, `nebula_core` `1`, `terra_bot` `1`, `terra_core` `4`, `terra_bot_web` `1`).
- `hello_frame`: `fnv1a=14484642444526898942`.
- Engine Bench #43: `ui_studio_virtual_list_100k_1000=0.01475 ms` (`14.8 ns`/pass, `built=25,000`).
- Wasm32 `--release --opt z`: `fletch_web` `484,174 B`, `nebula_drift_web` `277,729 B`, `terra_bot_web` `499,894 B` (all `0` imports, `stable30=ok`, `helpers=ok`).
- Chrome 159 CDP: `16/16` green.

## [0.1.0-alpha.6] - 2026-12-25

Adds custom 3D vertex/fragment WGSL shaders bound on `Draw3D` (`Shader3DId`), upgraded 3D PBR (`Cook-Torrance GGX`, clearcoat, wrap-SSS, and glTF `KHR_materials_clearcoat`/`KHR_materials_specular`), distance + height fog, 2-cascade CSM + PCSS soft shadows, and 16 local lights (`4 + 12`) across all 7 backends.

### Install

```sh
export PATH="$HOME/.blood/bin:$PATH"
blood pkg add github:jonathanperis/fletch@v0.1.0-alpha.6 --path pkg/fletch
blood pkg add github:jonathanperis/fletch@v0.1.0-alpha.6 --path pkg/fletch_web   # zero --allow-ffi
blood pkg add github:jonathanperis/fletch@v0.1.0-alpha.6 --path pkg/fletch_mac --allow-ffi
blood pkg add math
blood pkg add image
blood pkg lock
blood pkg fetch
```

### Changes

- **Custom 3D WGSL Shaders (`pkg/fletch/shader3d.blood`, `core.blood`, `render3d.blood`, `software.blood`):**
  - Added generational `@derive(Copy)` `Shader3DId`, `Shader3DSceneUniforms` (`288 B`), `Shader3DProg`, `Shader3DSlotMap` (`pack_params_256`), parser/checker (`parse_shader_3d_wgsl`), CPU evaluator, and 3 built-in WGSL presets (`SHADER_3D_WATER_WGSL`, `SHADER_3D_FOLIAGE_WIND_WGSL`, `SHADER_3D_CLAY_STRATA_WGSL`).
  - Added 5 lazy backend emitters (`emit_msl_3d`, `emit_glsl450_3d`, `emit_hlsl50_3d`, `emit_wgsl_3d`, `emit_glsl300_3d`) with cross-API Y-flip, Z-remap, shadow-V mapping, and 2:1 CSM atlas left-half clamping.
  - Added `Draw3D` methods and free wrappers: `load_shader_3d_wgsl`, `unload_shader_3d`, `is_shader_3d_valid`, `set_shader_3d_{f32,vec2,vec3,vec4,color,texture}`, `begin_shader_mode_3d`, and `end_shader_mode_3d`.
- **Upgraded 3D PBR, Fog, CSM/PCSS & 16 Local Lights (`render3d.blood`, `model.blood`):**
  - Added `ShadingModel3D` (`.BlinnPhong`, `.PbrGgx`, `.ClaySss`), `Material3DExt`, `FogMode3D`, `Fog3D`, `CsmShadowConfig`, `ExtraLights3D` (12 extra lights for 16 total), and `Ext3DUniforms` (`944 B`), plus `set_material_ext_3d`, `set_fog_3d`, `set_extra_lights_3d`, and `begin_shadow_cascade_3d`.
  - Added `eval_pbr_ggx_light`, `eval_vogel_sample`, `sample_shadow_csm_pcss`, `rasterize_shadow_batch_3d_atlas`, `rasterize_env_screen_tri_ext`, `rasterize_batch_3d_env_ext`, and `rasterize_batch_3d_custom`.
  - Fixed pre-texture lighting clamp in the legacy `!has_pbr` branch of `rasterize_env_screen_tri_ext` to preserve exact Metal vs. `Headless.Software` parity.
  - Added proved zero-panic batch kernel `eval_pbr_ggx_fog_batch` (**kernel #55**, `12 proved, 0 checked (100.0% loop-proved)`, `@budget(max_heap_allocs: 0)` verified).
  - Parsed glTF 2.0 `KHR_materials_clearcoat` and `KHR_materials_specular` extensions in `model.blood`.
- **All 6 Hardware Backends (`fletch_mac`, `fletch_ios`, `fletch_linux`, `fletch_android`, `fletch_win`, `fletch_web`):**
  - Added `Ext3DUniforms` (`944 B`), `Shader3DSceneUniforms` (`288 B`), 2-cascade CSM shadow atlas + PCSS sampling, 16-light evaluation, fog, and custom 3D shader pipelines across Metal, iOS, Vulkan, Android (`#if FLETCH_HAVE_VK_RENDER` guarded), D3D11, WebGPU, and WebGL2 with ABI size assertions on every backend.
  - Extended `pkg/fletch_web` (`caps: []`, zero `ffi:`) with `WebExt3DUniforms` (`944 B`), `WebShader3DScene` (`288 B`), `WebShader3DDesc` (`40 B`), `WebShader3DDraw` (`560 B`), `export_ext_3d`, `export_custom_shaders_3d`, and updated `bridge.mjs` (replacing invalid WGSL matrix `select()` with `if` branch).
  - Added `fletch_web_build_m57_diorama_frame` in `examples/fletch_web_demo/main.blood`, `m57_diorama=ok` in `verify.mjs`, and WebGPU/WebGL2 diorama checks in `verify_browser.mjs` (`16/16` Chrome 159 CDP cases green, PNGs visually inspected).
- **Wasm32 Size Note:** Referencing `Shader3DSlotMap` (WGSL 3D parser + WGSL/GLSL ES 3.00 emitters) inside `GpuPassCanvas`/`GpuCanvas` raised `--opt z` sizes to `fletch_web` `484,174 B`, `nebula_drift_web` `277,729 B`, and `terra_bot_web` `499,894 B` (all `0` imports). Splitting `Shader3DSlotMap` behind an optional layer/flag is planned as a follow-up to reclaim ~100 KB for non-custom-3D-shader builds.

### Verified Snapshot (`v0.1.0-alpha.6`)

- `blood check`: `ok: check`, `blood lint pkg/ examples/`: `0` findings.
- Native/JS syntax: 5/5 C/ObjC `-Wall -Wextra` + 3/3 Node `--check` clean.
- `blood test --skip-tag display`: `225/225` passed, `0` failed, `32` cross-OS skipped.
- `blood test --seeds 0:64 -k property:`: `58/58` passed.
- Standalone `--prove`: `55/55` kernels at `0 checked` (incl. `fletch.eval_pbr_ggx_fog_batch` `12/0`).
- macOS ASan: `8/8` suites green (`fletch_mac` `28`, `fletch_ios` `9`, `showcase` `7`, `nebula_drift` `1`, `nebula_core` `1`, `terra_bot` `1`, `terra_core` `4`, `terra_bot_web` `1`).
- `hello_frame`: `fnv1a=14484642444526898942`.
- Engine Bench #42: `pbr_ggx_fog_4096_100=20.432 ms` (`204.3 µs`/pass, `4,096` verts × `100`).
- Wasm32 `--release --opt z`: `fletch_web` `484,174 B`, `nebula_drift_web` `277,729 B`, `terra_bot_web` `499,894 B` (all `0` imports, `stable30=ok`).
- Chrome 159 CDP: `16/16` green (incl. `m57-diorama-webgpu` `244` and `m57-diorama-webgl2` `242`, `ext3d=true csm=true c3d=2/2`).

## [0.1.0-alpha.5] - 2026-12-25

Adds linear HDR `RGBA16F` render targets, readable `Depth32F` textures, and a cross-backend diorama Post-FX stack (AgX filmic tonemapping, multi-mip Dual-Kawase bloom, depth-aware Tilt-Shift / Split DoF, SSAO + screen-space contact shadows, and depth-aware volumetric mist) across all 7 backends.

### Install

```sh
export PATH="$HOME/.blood/bin:$PATH"
blood pkg add github:jonathanperis/fletch@v0.1.0-alpha.5 --path pkg/fletch
blood pkg add github:jonathanperis/fletch@v0.1.0-alpha.5 --path pkg/fletch_web   # zero --allow-ffi
blood pkg add github:jonathanperis/fletch@v0.1.0-alpha.5 --path pkg/fletch_mac --allow-ffi
blood pkg add math
blood pkg add image
blood pkg lock
blood pkg fetch
```

### Changes

- **Pure-Blood Core & HDR/Depth Targets (`pkg/fletch`):**
  - Extended `RenderTextureId` with `depth_texture` and `hdr`, added `load_render_texture_hdr(width, height, samples)`, `render_texture_depth(rt)`, `render_texture_is_hdr(rt)`, and `draw_postfx_depth(pass, color_tex, depth_tex, dst, time)` on `service Draw`.
  - Added linear HDR `Framebuffer.new_hdr` / `set_pixel_hdr`, `TextureSlotMap.{insert_hdr,insert_depth,update_hdr,update_depth,sample_rgba_f32,sample_depth_f32}` (honoring `.Repeat`/`.Clamp` wrap and `.Point`/`.Bilinear` filtering), and `RenderTextureSlotMap.{insert_ex,insert_gpu_only_ex,remove_pair}`.
  - Fixed `TextureSlotMap.sample_rgba_f32` UV wrapping for non-HDR LDR textures (preserving exact Metal vs. Software parity on `.Repeat` PBR maps).
  - Unclamped HDR 3D vertex/fragment shading and procedural skyboxes (`eval_sky_rgb_hdr`) up to `65504.0` when rendering to HDR targets.
- **Diorama Post-FX Stack (`postfx.blood`, `shader_transpile.blood`, `shader_cpu.blood`):**
  - Added 6 new `PostFxKind` presets (`POSTFX_KIND_COUNT = 13`): `AgxTonemap`, `DualKawaseDown`, `DualKawaseUp`, `TiltShiftDof`, `SsaoContactShadow`, and `VolumetricMist`, plus `DualKawaseBloomChain` (`create`/`render`/`composite`/`unload`) and `apply_postfx_cpu_depth`.
  - Added proved zero-panic batch kernel `agx_tonemap_buffer` (**kernel #54**, `18 proved, 0 checked`, `@budget(max_heap_allocs: 0)` verified).
  - Rewrote `pkg/shader` transpilation to bind `sample_depth` (`depth2d<float> _depth_tex` MSL, `sampler2D _depth_tex` GLSL 450, `Texture2D<float> _depth_tex` HLSL 5.0) and widen fragment output clamps to `65504.0` RGB for HDR targets.
- **All 6 Hardware Backends (`fletch_mac`, `fletch_ios`, `fletch_linux`, `fletch_android`, `fletch_win`, `fletch_web`):**
  - Added `RGBA16F` (`RGBA16Float` / `R16G16B16A16_SFLOAT` / `R16G16B16A16_FLOAT` / `rgba16float`) 1× and 4× MSAA render targets, readable `Depth32F` textures with MSAA depth resolve (native Metal resolve, Vulkan `gl_FragDepth`, D3D11 `SV_Depth`), HDR shader pipelines, and `shader_draw_tex_depth` across Metal, iOS, Vulkan, Android (`#if FLETCH_HAVE_VK_RENDER` guarded), D3D11, WebGPU (`texture_depth_2d` + `textureLoad`, `pipeCache` keyed by `${fmt}:${depthFmt}`), and WebGL2 (`EXT_color_buffer_float`/`RGBA16F` fallback + `colorFbo` anti-feedback guard).
  - Raised `pkg/fletch_web` RT limit `8 → 16`, tracked both color and depth slots through deferred mid-frame retirement, exported `fletch_web_build_hdr_diorama_frame` (6-RT ping-pong chain), and verified pixel-identical WebGPU/WebGL2 diorama rendering in headless Chrome 159 (`14/14` CDP cases).

### Verified Snapshot (`v0.1.0-alpha.5`)

- `blood check`: `ok: check`, `blood lint pkg/ examples/`: `0` findings.
- `blood test --skip-tag display`: `215/215` passed, `0` failed, `32` cross-OS skipped.
- `blood test --seeds 0:64 -k property:`: `57/57` passed.
- Standalone `--prove`: `54/54` kernels at `0 checked`.
- macOS ASan: `8/8` suites green (`fletch_mac` `27`, `fletch_ios` `8`, `showcase` `7`, `nebula_drift` `1`, `nebula_core` `1`, `terra_bot` `1`, `terra_core` `4`, `terra_bot_web` `1`).
- `hello_frame`: `fnv1a=14484642444526898942`.
- Wasm32 `--release --opt z`: `fletch_web` `260,752 B`, `nebula_drift_web` `181,158 B`, `terra_bot_web` `401,024 B` (all `0` imports, `stable30=ok`).
- Chrome 159 CDP: `14/14` green (incl. `hdr-diorama-webgpu` and `hdr-diorama-webgl2`).

## [0.1.0-alpha.4] - 2026-12-25

Resolves all **17 Review #18 findings** across `GpuMeshId`, `pkg/fletch_web/web/bridge.mjs`, all 6 hardware backends, and `pkg/fletch` manifests, and adds end-to-end WebGPU/WebGL2 retained-mesh browser verification.

### Install

```sh
export PATH="$HOME/.blood/bin:$PATH"
blood pkg add github:jonathanperis/fletch@v0.1.0-alpha.4 --path pkg/fletch
blood pkg add github:jonathanperis/fletch@v0.1.0-alpha.4 --path pkg/fletch_web   # zero --allow-ffi
blood pkg add github:jonathanperis/fletch@v0.1.0-alpha.4 --path pkg/fletch_mac --allow-ffi
blood pkg add math
blood pkg add image
blood pkg lock
blood pkg fetch
```

### Changes

- **Pure-Blood Core & Package Hygiene (`pkg/fletch`, `examples/fletch_web_demo`):**
  - Added `test_caps: []` to `pkg/fletch/package.blood` (all 7 `pkg/*` manifests bumped to `0.1.0-alpha.4`) and normalized `examples/fletch_web_demo/package.blood` to `0.1.0`.
  - Privatized `GpuMeshSlot`, `GpuMeshSlotMap` internals, and `SoftwareRenderer.gpu_meshes` with read-only/view accessors (`slot_count`, `slot_is_alive`, `slot_gen`, `slot_counts`, `slot_vertex`, `slot_index`, `push_to_batch`), guarded free-list reuse with `!alive`, and eliminated `std.mem.replace` in `software.blood`.
  - Added index overflow guard in `Batcher3D.push_mesh` and widened/bounded `fletch_web_build_m15_scene` + `fletch_web_measure_ascii` against untrusted Wasm inputs.
- **Native Hardware Backends (Metal, Vulkan, D3D11):**
  - Guarded stale/unloaded `GpuMeshId` draws with `mesh_valid` / `is_mesh_gpu_valid` across macOS, iOS, Linux, Android, and Windows (after device-loss checks on Vulkan/D3D11) and returned `1` (no-op) in C/ObjC `*_submit_mesh_3d` so stale handles never poison `frame_failed`.
  - Reordered empty `(NULL, 0)` instance-slice validation across all 5 C/ObjC `*_submit_mesh_3d` entrypoints plus `fletch_{mac,ios}_submit_batch_3d_inst`.
  - Hardened Vulkan `*_mesh_destroy` (`vk_ready = 0` on `VK_ERROR_DEVICE_LOST`, return `0` on any `vkDeviceWaitIdle` error) and `*_vk_is_active`, added headless `GpuMeshSlotMap` fallback on Linux/Android when `!ctx.vk_active`, and guarded `UINT32_MAX`/`SIZE_MAX` before `realloc` on Linux/Android/Windows.
- **Wasm32 Runtime & `bridge.mjs`:**
  - Masked `target_rt & 0xFFu32` across all 5 clear/retire loops and rewrote `compact_v3_after_clear` to preserve retained `GpuMeshId` draws (`first_index = 0`) and compact uniforms/instances on retained-only and mixed frames.
  - Added `PendingRetireWebMesh` deferred retirement for mid-frame `unload_mesh_gpu`, guarded camera before staging, added `touch_active_rt_if_resumed()` to `GpuCanvas.clear`, and removed dead `WebGpuRecorder.export_gpu_meshes`.
  - Exported `readM15MeshDescs`, `allocM15Scratch`, `freeM15Scratch`, and `createM15WebRenderer` (plus `syncMeshes` / `onBeforeRender` on `mountM15Web`), made `syncMeshes` bounds-validated and exception-safe on WebGPU & WebGL2, sanitized `resolveM15Limits` + `maxRtd` + `ub2` bind-group rebuild, and hardened `createWebHostHelpers()` (`localStorage` absent check, `downloadBlob` `try/finally` + `15s` revoke).
- **Tests, Benchmark & Docs:**
  - Fixed `FLETCH_BENCH_GPUMESH=1` warmup bias (both streaming and retained paths 3-slot warmed, `stream_ck == ret_ck` asserted): `256,000` static + `51,200` shadow = **`307,200` tris/frame** in `stream=1.367 ms` vs **`retained=1.176 ms` (`850 fps`, `1.16×` faster)**.
  - Added `fletch_web_build_gpumesh_frame`, `verify.mjs` (`gpumesh=ok, helpers=ok`), Chrome 159 CDP `12/12` (incl. `gpumesh-webgpu` & `gpumesh-webgl2`), stale-handle draw checks on macOS/iOS/Linux/Windows, `fletch_android` `GpuMeshId` test, and `fletch_web` `size=32` ABI + `GpuCanvas` tests.
- **License:** Relicense Fletch under dual `MIT OR Apache-2.0` (`LICENSE`, `LICENSE-MIT`, `LICENSE-APACHE`), replacing the legacy Bend 2 zlib notice.

### Verified Snapshot (`v0.1.0-alpha.4`)

- `NODE_OK=4`, `C_OK=6`, `blood check`: `ok: check`, `blood lint pkg/ examples/`: `0` findings.
- `blood test --skip-tag display`: `209/209` passed, `0` failed, `29` cross-OS skipped.
- `blood test --seeds 0:64 -k property:`: `56/56` passed.
- Standalone `--prove`: `53/53` heavy kernels at `0 checked`.
- macOS `--asan`: `8/8` suites clean (`fletch_mac` `26/26`, `fletch_ios` `7/7`, `showcase` `7/7`, `nebula_drift` `1/1`, `nebula_core` `1/1`, `terra_bot` `1/1`, `terra_core` `4/4`, `terra_bot_web` `1/1`).
- `hello_frame.main`: `fnv1a=14484642444526898942`.
- Wasm32 `--release --opt z`: `fletch_web` `235,278 B` (incl. `fletch_web_build_gpumesh_frame`), `nebula_drift_web` `179,388 B`, `terra_bot_web` `400,419 B` — all `0` imports, `stable30=ok`, Chrome 159 CDP `12/12` green.

## [0.1.0-alpha.3] - 2026-12-25

Adds **retained GPU static meshes (`GpuMeshId`)** across all 7 rendering backends plus **dynamic growable WebGPU/WebGL2 buffers, retained `meshCache`, and browser host helpers** in `pkg/fletch_web/web/bridge.mjs`.

### Install

```sh
export PATH="$HOME/.blood/bin:$PATH"
blood pkg add github:jonathanperis/fletch@v0.1.0-alpha.3 --path pkg/fletch
blood pkg add github:jonathanperis/fletch@v0.1.0-alpha.3 --path pkg/fletch_web   # zero --allow-ffi
blood pkg add github:jonathanperis/fletch@v0.1.0-alpha.3 --path pkg/fletch_mac --allow-ffi
blood pkg add math
blood pkg add image
blood pkg lock
blood pkg fetch
```

### Changes

- **Pure-Blood `GpuMeshId` API (`pkg/fletch`, `caps: []`):**
  - Added `@derive(Copy, Eq, Show) GpuMeshId` (`id`, `gen`, `vertex_count`, `index_count`), `GpuMeshSlotMap`, and proved kernel #53 `validate_gpu_mesh_indices` (`3 proved, 0 checked`).
  - Extended `service Draw3D` and free functions with `load_mesh_gpu`, `unload_mesh_gpu`, `is_mesh_gpu_valid`, `draw_mesh_gpu`, and `draw_mesh_gpu_instanced`.
  - Implemented zero-clone `Headless.Software` parity (`0`-pixel `image.diff` vs `draw_mesh_3d`/`draw_mesh_instanced_3d`).
- **Retained static VBO+IBO across all 6 hardware backends:**
  - `fletch_mac` & `fletch_ios`: Obj-C ARC `FletchMeshSlot` (`calloc` element-by-element grow + `-dealloc` cleanup), `mesh_{create,destroy,valid}`, `submit_mesh_3d`, static buffers bound in both shadow & color passes (zero-mutex 2D ring fast path preserved).
  - `fletch_linux` & `fletch_android`: Vulkan static VBO/IBOs guarded under `#if FLETCH_HAVE_VK_RENDER` with clean `#else` stubs for Android NDK.
  - `fletch_win`: Direct3D 11 `D3D11_USAGE_IMMUTABLE` VBO/IBOs with non-Windows `#else` stubs.
  - `fletch_web` + `bridge.mjs`: `WebMeshDesc` (32B), `FrameControl.{enable_gpu_meshes, export_gpu_meshes}` (upload-once with `0`-byte subsequent frames & legacy fallback when disabled), retained `meshCache` + `syncMeshes`, dynamic growable GPU buffers with `opts.limits` overrides, and `createWebHostHelpers()` (`fetchBytes`, `storage*`, `urlParams`, `clipboard*`, `downloadBlob`).
- **Tests, Benchmark & CI:**
  - Added `GpuMeshId` parity/unit tests across `fletch`, `fletch_mac`, `fletch_ios`, `fletch_linux`, `fletch_win`, and `fletch_web` plus VM `std.Tape` Property #56 (`GpuMeshSlotMap`).
  - Added `FLETCH_BENCH_GPUMESH=1` (`256,000` static + `51,200` shadow = `307,200` tris/frame on `800×600` Apple M1 Metal `--release`: `stream=1.406 ms` vs **`retained=1.182 ms` / `845 fps` / `1.19×` faster**).
  - Added `fletch.validate_gpu_mesh_indices` to all 3 OS `--prove` lists in `.github/workflows/ci.yml` (`53/53` strict `0 checked`).
  - Bumped all 7 `pkg/*/package.blood` manifests to `0.1.0-alpha.3`.

### Verified Snapshot (`v0.1.0-alpha.3`)

- `blood check`: `ok: check`; `blood lint pkg/ examples/`: `0` findings.
- `blood test --skip-tag display`: `208/208` passed, `0` failed, `28` cross-OS skipped.
- `blood test --seeds 0:64 -k property:`: `56/56` passed.
- Standalone `--prove`: `53/53` heavy kernels at `0 checked`.
- macOS `--asan`: `8/8` suites clean (`fletch_mac` `26/26`, `fletch_ios` `7/7`, `showcase` `7/7`, `nebula_drift` `1/1`, `nebula_core` `1/1`, `terra_bot` `1/1`, `terra_core` `4/4`, `terra_bot_web` `1/1`).
- `hello_frame.main`: `fnv1a=14484642444526898942`.
- Wasm32 `--release --opt z`: `fletch_web` `198,672 B` (`+82 B`), `nebula_drift_web` `177,578 B` (`+160 B`), `terra_bot_web` `398,320 B` (`+98 B`) — all `0` imports, `stable30=ok`, Chrome 159 CDP `10/10` green.

## [0.1.0-alpha.2] - 2026-12-25

Splits demo exports out of `pkg/fletch_web` (`PKG-04`), making all 7 published `pkg/*` manifests zero-capability (`caps: []`, `test_caps: []`) with `pkg/fletch_web` requiring zero `--allow-ffi`.

### Install

```sh
export PATH="$HOME/.blood/bin:$PATH"
blood pkg add github:jonathanperis/fletch@v0.1.0-alpha.2 --path pkg/fletch
blood pkg add github:jonathanperis/fletch@v0.1.0-alpha.2 --path pkg/fletch_web   # zero --allow-ffi
blood pkg add github:jonathanperis/fletch@v0.1.0-alpha.2 --path pkg/fletch_mac --allow-ffi
blood pkg add math
blood pkg add image
blood pkg lock
blood pkg fetch
```

### Changes

- **`pkg/fletch_web` library/demo split (`PKG-04`):** Moved the 7 `@export("fletch_web_*")` demo entrypoints and `ffi:` block out of `pkg/fletch_web` into `examples/fletch_web_demo/`. External pure-Blood Wasm32 consumers can now add `pkg/fletch_web` without `--allow-ffi`.
- **Clean Modern GPU canvas label:** Removed internal milestone numbering from the demo canvas overlay (`"FLETCH WEBGPU/GL2"`).
- **Wasm32 CI & site build:** Updated `.github/workflows/ci.yml` and `scripts/build-site-wasm.sh` to build `fletch_web_demo.root`.
- **Version bump:** Bumped all 7 `pkg/*/package.blood` manifests to `0.1.0-alpha.2`.

### Verified Snapshot (`v0.1.0-alpha.2`)

- `blood check`: `ok: check`; `blood lint pkg/ examples/`: `0` findings.
- `blood test --skip-tag display`: `203/203` passed, `0` failed, `26` cross-OS skipped.
- `blood test --seeds 0:64 -k property:`: `55/55` passed.
- Standalone `--prove`: `52/52` heavy kernels at `0 checked`.
- macOS `--asan`: `8/8` suites clean.
- `hello_frame.main`: `fnv1a=14484642444526898942`.
- Wasm32 `--release --opt z`: `fletch_web` (`fletch_web_demo.root`) `198,590 B` (`+812 B`), `nebula_drift_web` `177,418 B` (`+0 B`), `terra_bot_web` `398,222 B` (`+0 B`) — all `0` imports, `stable30=ok`, Chrome 159 CDP `10/10` green.

## [0.1.0-alpha.1] - 2026-12-25

First SemVer prerelease of **Fletch** on **Blood `0.0.22`** (milestones M0–M51).

### Install

```sh
export PATH="$HOME/.blood/bin:$PATH"
blood pkg add github:jonathanperis/fletch@v0.1.0-alpha.1 --path pkg/fletch
blood pkg add github:jonathanperis/fletch@v0.1.0-alpha.1 --path pkg/fletch_mac --allow-ffi
blood pkg add math
blood pkg add image
blood pkg lock
blood pkg fetch
```

### Highlights

- **Pure-Blood Core (`pkg/fletch`, `caps: []`, `test_caps: []`, zero FFI):**
  - Immediate-mode 2D/3D drawing batchers, shapes, textures, mipmaps, render targets, and deterministic `Headless.Software` RGBA8 + ZO depth + `2×2` MSAA rasterizer.
  - Universal 400-byte PBR uniform ABI (`pkg/materials` OpenPBR 1.0, `PbrMaterialMaps`, dedicated per-map samplers, `3×3` PCF shadows, procedural skybox IBL, GPU instancing, 7 `PostFxKind` presets, WGSL→MSL/GLSL/HLSL transpiler).
  - `.obj` and binary glTF 2.0 `.glb` loaders, skeletal animation/blending/morph targets, `TwoBone`/`FABRIK`/`Aim` IK, Garland-Heckbert QEM mesh simplification & `LodGroup3D`.
  - Pure-Blood TrueType/SDF/multi-page fonts, `FontStack`, OpenType `GSUB`/`GPOS` shaping & bidi layout, immediate-mode `ui.blood`, easing/springs/splines, `ParticleEmitter2D`/`3D`, `Trail2D`/`RibbonTrail3D`, `SpriteAnimator`, `FixedStepLoop`, and `TransformGraph3D`.
  - Pure-Blood streaming audio (`WAV`, `QOA`, `FLAC`, `Ogg Vorbis I`, `MP3`), 3D spatial voices, procedural `sfx.blood`, zero-alloc master DSP (`Reverb`, `Chorus`, `SoftClip`), and binary `"FRPL"` `InputReplay` / `Headless.Replay`.
  - World & AI: chunked DDA-raycast `TerrainField`, `gen_prop_scatter`, `DecalPool3D` (terrain + `draw_oriented`), `TileMap2D`, `GridAStar`, `FlowField2D`, flocking/boids, `Bvh3D`, and zero-alloc 3D convex `NavMesh3D` + A*/SSFA funnel pathfinding.
- **Source-Engine-Inspired Embedded Collision & Unified Physics (`caps: []`):**
  - Shared `SurfacePropTable` (12 presets + `SurfaceProp.default()`), `SURF_*` flags, `CONTENTS_*`/`MASK_*`, `CGROUP_*`, and 3-tier `CollisionFilter` (`collision_common.blood`).
  - `CollisionWorld3D` (7 shapes incl. `TriMesh`/`Heightfield`/`Compound`, split BVH + SAP, exact `f64` GJK-Raycast `trace_hull`, 5-plane `move_and_slide_capsule` with `on_wall`/`on_ceiling`/`stepped_up`, `point_contents_filtered`, inside-priority `point_project`, `service Collision3D`).
  - `CollisionWorld2D` (6 shapes incl. rounded `ConvexPoly2D`, anti-ghost `Chain2D`, rotated `TileGrid2D`, conservative-advancement `trace_hull`, `bump`-style `move_and_slide`, `service Collision2D`, `PhysicsWorld2D.step_with_collision`, `sync_to_physics2d`).
  - `PhysicsWorld3D` + `gjk3d.blood` (Sphere/OBB/Capsule/ConvexHull, exact `f64` GJK+EPA, SAP, coupled `Distance`/`Spring`/`BallSocket`/`Hinge` joints, `Ragdoll3D`, XPBD `Cloth3D`).
  - Full synergy layer (`world_synergy.blood`): `PhysicsWorld3D.step_with_collision` (dynamic-only Baumgarte, body-body `SurfaceProp` combining, multi-contact front-face `TriMesh`, `owned_hull` auto-reclaim, `O(M)` mirror scratch, `world_contacts_truncated`), `sync_to_physics3d_with_dt`, `TransformGraph3D` root/child sync, `CharacterState3D.step_in_world`, surface-aware decals, world-colliding 2D/3D particles, substep-integrated `Cloth3D.step_in_world`, atomic solid `Ragdoll3D` binding + pre-validated hitscan impulses, world-translated `NavMesh3D.from_collision_terrain`, and `CollisionWorld2D.spawn_tilemap`.
- **Seven Hardware Targets (all `pkg/*` manifests `caps: []` and `test_caps: []`, zero `pkg/audio` dep):**
  - `Headless.Software`, `fletch_mac` (Metal + CoreAudio), `fletch_ios` (Metal + UIKit + AudioQueue), `fletch_linux` (Vulkan 1.0 + shaderc + Wayland/X11 + Pulse/ALSA), `fletch_android` (Vulkan 1.0/1.1 + NDK + AAudio), `fletch_win` (D3D11 + HLSL 5.0 + WASAPI + XInput), and `fletch_web` (zero-import Wasm32 WebGPU/WebGL2/Canvas2D + AudioWorklet).
- **Review #17 Remediation (M51):**
  - Resolved `WS1-01..14`, `WS2-01..16`, `TQ17-01..12`, and `PKG-01`/`PKG-03`/`PKG-05`/`PKG-06`/`PKG-08`/`PKG-09`/`PKG-10`/`PKG-11`/`PKG-12`/`PKG-13` (see [docs/ADVERSARIAL-REVIEW-M50.md](docs/ADVERSARIAL-REVIEW-M50.md)).
  - Removed uncalled `load_texture_from_file` from `pkg/fletch/textures.blood`, removed `pkg/audio` completely from `pkg/fletch_mac`, dropped `"-Werror"` from published `c_flags` (enforced strictly in CI), added `math`/`image` direct deps to `examples/hello_frame`, and upgraded M50 unit tests, Property #55, and Bench #36.

### Verified Snapshot (`M51` / `v0.1.0-alpha.1`)

- `blood check`: `ok: check`; `blood lint pkg/ examples/`: `0` findings.
- `blood test --skip-tag display`: `203/203` passed, `0` failed, `26` cross-OS skipped.
- `blood test --seeds 0:64 -k property:`: `55/55` passed.
- Standalone `--prove`: `52/52` heavy kernels at `0 checked` (strictly anchored across Linux, macOS, Windows CI).
- macOS `--asan`: `8/8` suites clean.
- `hello_frame.main`: `fnv1a=14484642444526898942`.
- Wasm32 `--release --opt z`: `fletch_web` `197,778 B`, `nebula_drift_web` `177,418 B`, `terra_bot_web` `398,222 B` (`+51 B` from `WS2-09` decal tangent fallback) — all `0` imports, `stable30=ok`, Chrome 159 CDP `10/10` green.

### Pre-Alpha Notes

- `pkg/fletch_web` currently bundles the 7 `@export("fletch_web_*")` demo entrypoints and `ffi:` in the library package (`PKG-04`); splitting demo exports into `examples/` is planned for a follow-up prerelease.
- `pkg/fletch_ios` and `pkg/fletch_android` manifests carry desktop-host CI `Link` blocks; compile the C/Obj-C shim on the host Xcode/NDK side (see `site/src/content/docs/backends.md`).
- Blood `0.0.22` itself is pre-alpha with no backward-compatibility guarantees before `1.0`.

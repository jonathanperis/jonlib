# Jonlib Third Gap Audit (Milestone M12)

> Follow-up to [RAYLIB-PARITY-SPIKE.md](RAYLIB-PARITY-SPIKE.md) (`cf67498` vs. Raylib `v6.2`) and [GAP-AUDIT-M9.md](GAP-AUDIT-M9.md) (M9). Audits **Jonlib at M12** across the pure-Blood core, all 7 target backends (Software, macOS, Linux, Windows, Wasm32, iOS, Android), and all examples.

## 1. Measured Codebase Footprint at M12

Measured across all source files under `pkg/` and `examples/` (excluding `.blood/` caches):

| Surface | Files | Lines | `pub fn` | `pub service` | Tests | Notes |
|---|---:|---:|---:|---:|---:|---|
| `pkg/jonlib/` (pure Blood, `caps: []`) | 20 | 17,301 | 641 | 9 | 43 | Zero FFI; adds `postfx`, `anim`, `ogg_vorbis`, `gestures`, SDF/paged TTF |
| `pkg/jonlib_mac/` (Metal + AppKit + CoreAudio + GameController) | 7 | 6,673 | 77 | 3 | 16 | Obj-C ARC shim, shadows, IBL, instancing, mipmaps, 4× MSAA, post-FX |
| `pkg/jonlib_linux/` (Vulkan 1.0 + `shaderc` + Wayland `xdg-shell`/X11 + Pulse/ALSA + evdev) | 8 | 7,028 | 43 | 3 | 9 | Full `xdg-shell` + `xkbcommon` + `wl_touch` (`weston` headless CI) |
| `pkg/jonlib_win/` (D3D11/WARP + Win32 + WASAPI + XInput) | 7 | 4,554 | 38 | 3 | 7 | HLSL 5.0 2D/3D PBR, shadows, IBL, instancing, MSAA, post-FX |
| `pkg/jonlib_web/` (Wasm32 + WebGPU/WebGL2/Canvas2D + WebAudio) | 8 | 2,933 | 14 | 1 | 3 | `caps: []`, `0` Wasm imports, reusable `GpuCanvas`, Chrome 159 CDP |
| `pkg/jonlib_ios/` (UIKit + `CAMetalLayer` + `UITouch` + `GCController` + `AudioQueue`) | 7 | 970 | 6 | 1 | 2 | Foundation shim; `iphoneos` clang + `ios-arm64` staticlib verified |
| `pkg/jonlib_android/` (`ANativeActivity` + `VK_KHR_android_surface` + `AAudio` + `AMotionEvent`) | 7 | 988 | 7 | 1 | 2 | Foundation shim; C23 + ABI/keycode verified; Linux stub test in CI |
| `examples/` (`hello_frame`, `hello_mac`, `star_runner`, `showcase`, `nebula_core`, `nebula_drift`, `nebula_drift_web`) | 25 | 4,204 | 79 | 0 | 14 | Shared `nebula_core` drives native and `0`-import Wasm32 web game |
| **Total workspace** | **89** | **44,651** | **905** | **21** | **96** | **79** local + **17** cross-OS `@target` tests |

By extension: `.blood` `30,439` LOC, `.c` `7,179` LOC, `.m` `4,048` LOC, `.mjs` `1,619` LOC, `.h` `1,293` LOC, `.html` `73` LOC.

## 2. Delta M9 -> M12

| Surface | M9 (`a6a04b8`) | M12 | Delta |
|---|---:|---:|---:|
| `pkg/jonlib/` LOC / `pub fn` | 12,010 / 545 | 17,301 / 641 | +5,291 LOC / +96 `pub fn` |
| `pkg/jonlib_mac/` LOC | 5,353 | 6,673 | +1,320 LOC |
| `pkg/jonlib_linux/` LOC | 4,846 | 7,028 | +2,182 LOC |
| `pkg/jonlib_win/` LOC | 3,271 | 4,554 | +1,283 LOC |
| `pkg/jonlib_web/` LOC | 1,517 | 2,933 | +1,416 LOC |
| `pkg/jonlib_ios/` LOC | 0 | 970 | +970 LOC (new) |
| `pkg/jonlib_android/` LOC | 0 | 988 | +988 LOC (new) |
| `pkg/jonlib` capability boundary | `caps: []` | `caps: []` | Unchanged |
| Wasm32 `jonlib_web` (`--opt z`) | 69,276 B (`0` imports) | 69,663 B (`0` imports) | +387 B (M11.2 parity fields) |
| Wasm32 `nebula_drift_web` (`--opt z`) | — | 705,518 B (`0` imports) | Playable full 3D game in browser |

### Every High-ROI Gap Closed in M10–M12

| M9 Audit Recommendation | Status at M12 | Proof |
|---|---|---|
| Interactive Wasm32 runtime (`jonlib_web`) | **Done (M10)** | Reusable `GpuCanvas` + shared `examples/nebula_core/` drives `examples/nebula_drift_web/` (`705,518` B, `0` imports, `216B` flat state) live in Chrome 159 WebGPU & WebGL2 with real CDP input |
| Shader pipeline v2 (`sample_tex` post-FX) | **Done (M10)** | 7 `PostFxKind` presets (`Passthrough`, `Bloom`, `CrtScanline`, `ChromaticAberration`, `VignetteGrade`, `WaterRipple`, `EdgeDetect`) + `sample_tex(uv)` rewriting across MSL 3.x, GLSL 450, HLSL 5.0 |
| Directional shadow maps, skybox/IBL, GPU instancing, mipmaps, 4× MSAA | **Done (M11)** | 3×3 PCF directional shadows (`EnvShadowUniforms` 144B), trig-free `Skybox3D`/cubemap/IBL, `Instance3D` (80B), trilinear mipmaps, 4× MSAA render targets across Software, Metal, Vulkan, D3D11, and Web |
| glTF 2.0 skeletal animation & skinning | **Done (M11)** | `pkg/jonlib/anim.blood`: joints, IBMs, TRS channels (linear/step/slerp), zero-alloc linear-blend skinning (`skin_mesh_hot_bench --prove`: `5 proved, 0 checked (100.0% loop-proved)`), `std.Tape` fuzzed |
| Full Wayland `xdg-shell` presentation & input | **Done (M12.1)** | Self-contained `jonlib_xdg_shell.h` (zero `wayland-scanner`), `xdg_wm_base`/`xdg_surface`/`xdg_toplevel`, `xkbcommon` UTF-32 `EV_CHAR`, `wl_touch` multi-touch, tested in CI under headless `weston` |
| Multi-page/SDF TrueType, strict UTF-8, font fallback | **Done (M12.2)** | `decode_utf8_next` (rejects overlongs, surrogates, `> U+10FFFF`), `build_font_atlas_paged`, Euclidean `build_font_atlas_sdf` + pure-Blood `render_sdf_glyph_image` / `draw_text_sdf` (flushed safely before temp unload) + GPU `SDF_GLYPH_WGSL` (verified GLSL/HLSL `_src_tex` emission), `FontStack` fallback |
| Ogg Vorbis I streaming decode | **Done (M12.3)** | Pure-Blood `pkg/jonlib/ogg_vorbis.blood` (`caps: []`): Ogg page framing, exact Vorbis I `avail[33]`/`has_avail[33]` Huffman trees, Floor 1, Residue 0/1/2, channel coupling, `2n`-point radix-2 FFT IMDCT, overlap-add. Decodes real `ffmpeg` 4,520B 44.1 kHz stereo 440 Hz fixture (Goertzel `p440 > 10×p220`, `> 10×p880`) + `std.Tape` fuzzed |
| Multi-touch & gesture recognizer | **Done (M12.4)** | `MAX_TOUCH_POINTS` (10) on `InputState` + `service Input` across all 7 backends + pure-Blood `GestureDetector` (`Tap`, `DoubleTap`, `Hold`, `Drag`, `Swipe`, `Pinch`, `PinchZoom`) + `std.Tape` invariants |
| iOS & Android backend foundations | **Done (M12.5)** | `pkg/jonlib_ios` (`iphoneos` clang `-Wall -Wextra -Werror` clean, ARC-safe `touchSlots` without pointer introspection, `ios-arm64` staticlib `439K` + `1.6K` C header) and `pkg/jonlib_android` (C23 `-Wall -Wextra -Werror` clean, ABI/keycode mapping, `ANativeActivity` + `VK_KHR_android_surface` + `AAudio` shim) |

## 3. Seven-Target Capability Matrix

Legend: **Live** = executed against real window/driver/browser; **CI** = executed headless in GitHub Actions or offscreen harness; **Foundation** = ABI/event/audio/surface shim verified by cross-compiler and tests, awaiting physical device SDK run; **Partial** = implemented with stated scope limits.

| Capability | `Headless.Software` | `jonlib_mac` (Metal) | `jonlib_linux` (Vulkan) | `jonlib_win` (D3D11) | `jonlib_web` (Wasm32) | `jonlib_ios` (UIKit/Metal) | `jonlib_android` (NDK/Vulkan) |
|---|---|---|---|---|---|---|---|
| 2D/3D batching + 4-light PBR (`400B` UBO) | Live | Live (`image.diff` verified) | CI (Lavapipe `image.diff`) | CI (WARP `image.diff`) | Live (Chrome 159 WebGPU/WebGL2) | Foundation (draw submission stubbed) | Foundation (draw submission stubbed) |
| `RenderTexture2D`, `BlendMode`, `ScissorMode`, MSAA | Live (`2×2` SS resolve) | Live (`4×` MSAA, `image.diff`) | CI (`4×` MSAA, `image.diff`) | CI (`4×` MSAA, `image.diff`) | Partial (`GpuCanvas` RT readback) | Foundation (slotmap only) | Foundation (slotmap only) |
| Shadows (3×3 PCF), Skybox/IBL, Instancing, Mipmaps | Live | Live (`image.diff` verified) | CI (`image.diff` verified) | CI (`image.diff` verified) | Live (`nebula_drift_web` + M11 fields) | Foundation (contract parity) | Foundation (contract parity) |
| Custom WGSL + `sample_tex` post-FX | Live (CPU interpreter) | Live (MSL 3.x) | CI (GLSL 450 / `shaderc`) | CI (HLSL 5.0 / `D3DCompile`) | Partial (fixed scene shaders + post-FX hooks) | Foundation (slotmap only) | Foundation (slotmap only) |
| Window presentation / swapchain | N/A | Live (`CAMetalLayer` VSync) | CI (X11 `xvfb` + Wayland `weston` headless) | Partial (Win32 swapchain built; CI WARP offscreen) | Live (`canvas` WebGPU/WebGL2/Canvas2D) | Foundation (`CAMetalLayer` view wired) | Foundation (`ANativeWindow` + `VK_KHR_android_surface`) |
| Audio (`WAV`/`QOA`/`FLAC`/`Ogg Vorbis` + DSP) | Live (`Headless.Audio`) | Live (CoreAudio `AudioQueue`) | Partial (Pulse/ALSA probe + headless ring) | Partial (WASAPI probe + headless ring) | Live/Partial (WebAudio bridge; silent CI) | Foundation (`AudioQueue` ring shim) | Foundation (`AAudio` ring shim) |
| Keyboard/mouse/gamepad/multi-touch | Live (`Input.Test`) | Live KB/mouse + `GCController` | CI `xkbcommon`/`wl_touch` + `evdev` | CI `XInput` poll + Win32 input | Live KB/mouse + Gamepad API | Foundation (`UITouch` ARC slots + `GCController`) | Foundation (`AMotionEvent`/`AKeyEvent`) |
| Safety / sanitizer | Ownership + 17 `std.Tape` props (`0:32`) | `--asan` clean (`16/16`, `7/7`, `1/1`) | `--asan` + `ci/lsan_lavapipe.supp` | Ownership + ABI static asserts | Wasm32 sandbox (`0` imports) | `--asan` clean (`2/2`) + `ios-arm64` staticlib | Non-NDK Linux stub test in CI |

### Live M12 Verification Evidence

- `blood check` → `ok: check`; `blood lint pkg/ examples/` → `ok: 0 lint findings`.
- `blood test` → `79/79 passed, 0 failed, 17 skipped (cross-OS), 0 refused`.
- `blood test --seeds 0:32 -k property:` → `17/17 passed` (32 cases per property, VM).
- `blood test --asan`: `pkg/jonlib_mac/` `16/16`, `pkg/jonlib_ios/` `2/2`, `examples/showcase/` `7/7`, `examples/nebula_drift/` `1/1` (2 cross-OS skipped).
- `blood profile jonlib.skin_mesh_hot_bench --prove` → `5 proved, 0 checked (100.0% loop-proved)`.
- `xcrun --sdk iphoneos clang -target arm64-apple-ios16.0 -std=c23 -fobjc-arc -Wall -Wextra -Werror -fsyntax-only` → clean; `blood build jonlib_ios.root --target ios-arm64 --emit staticlib --emit-header` → `libjonlib_ios.a` (`439K`) + `jonlib_ios.h` (`1.6K`).
- Wasm32 `--release --opt z`: `jonlib_web` `69,663` B (`0` imports, `fnv1a=5837910777572736257`, `peak=0.354`, `gpu=249v3/1194i3/3c3/512v2/2c2`); `nebula_drift_web` `705,518` B (`0` imports, `st=216B`, `gpu=2382v3/4d3/4u3/676v2/3d2/3tex`, `audio_peak=0.200`).
- Live Chrome 159 CDP (`verify_browser.mjs`, zero console errors/warnings):
  - `webgpu`: `frames=7`, `centerColorBuckets=235`
  - `webgl2`: `frames=10`, `centerColorBuckets=240`
  - `canvas2d`: `frames=10`, `centerColorBuckets=197`
  - `nebula-webgpu`: `frames=16`, `cam=1`, `dsp=1`, `centerColorBuckets=396`
  - `nebula-webgl2`: `frames=16`, `cam=1`, `dsp=1`, `centerColorBuckets=398`

## 4. Honest Remaining Boundaries

These are real engineering boundaries intentionally documented rather than overstated:

1. **Mobile Metal/Vulkan command encoders (`jonlib_ios`, `jonlib_android`):** Both packages are verified foundation shims (ABI, events, `UITouch`/`AMotionEvent`, `GCController`, `AudioQueue`/`AAudio`, `CAMetalLayer`/`VK_KHR_android_surface`, `ios-arm64` staticlib). Wiring the full 2D/3D/post-FX/shadow render encoders into `jonlib_ios.m` and `jonlib_android.c` plus Xcode/NDK device builds & signing belongs to a dedicated mobile milestone.
2. **CPU `sample_tex(uv)` evaluation:** `pkg/jonlib/shader_bridge.blood` stubs `sample_tex(uv)` on CPU for `pkg/shader` parsing, so `draw_text_sdf` evaluates SDF glyphs via the pure-Blood `render_sdf_glyph_image` reference path while `draw_text_sdf_gpu` + `SDF_GLYPH_WGSL` drive native GPU shaders.
3. **Physical desktop hardware & non-Chrome browsers:** Linux Vulkan (`xvfb-run` + `weston` headless) and Windows D3D11 (WARP) pass in CI; physical AMD/NVIDIA/Intel GPUs, real desktop speakers (Pulse/ALSA/WASAPI), physical controllers (`evdev`/`XInput`/`GCController`), and Firefox/Safari WebGPU still merit manual playtesting.
4. **Audio/codec tail:** `WAV`, `QOA`, `FLAC`, and `Ogg Vorbis I` are pure-Blood `caps: []` decoders. MP3 decode, 3D spatialized audio, and complex HarfBuzz-style bidirectional/ligature text shaping remain outside scope unless needed by a target game.
5. **Deliberately skipped Raylib legacy surface:** OpenGL 1.1 `rlgl` immediate-mode state and exotic/obsolete formats (`IQM`, `M3D`, `VOX`, `MOD`, `XM`, `PSD`, `PIC`).

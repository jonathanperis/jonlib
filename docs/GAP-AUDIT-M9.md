# Fletch Second Gap Audit (Milestone M9)

> Follow-up to [RAYLIB-PARITY-SPIKE.md](RAYLIB-PARITY-SPIKE.md) (baseline `cf67498` vs. Raylib `v6.2` and Blood `v0.0.22`). Audits the state of Fletch at **M9** across the pure core, all four hardware/browser backends, and the new flagship 3D game `examples/nebula_drift/`.

## 1. Codebase Footprint at M9

Measured across the workspace packages and `examples/nebula_drift/` (excluding `examples/hello_*`, `examples/star_runner/`, and `examples/showcase/`):

| Surface | Lines | Notes |
|---|---:|---|
| `pkg/fletch/` (pure Blood, `caps: []`) | 12,010 | `545` `pub fn`, `9` `pub service` contracts, zero FFI |
| `pkg/fletch_mac/` (Metal + AppKit + CoreAudio + GameController) | 5,353 | Obj-C ARC shim (`fletch_mac.m`, 2,919 LOC) + Blood wrappers |
| `pkg/fletch_linux/` (Vulkan 1.0 + `shaderc` + Wayland/X11 + Pulse/ALSA + evdev) | 4,846 | C23 shim (`fletch_linux.c`, 3,054 LOC) + Blood wrappers |
| `pkg/fletch_win/` (D3D11/WARP + Win32 + WASAPI + XInput) | 3,271 | C11 shim (`fletch_win.c`, 1,617 LOC) + Blood wrappers |
| `pkg/fletch_web/` (Wasm32 + WebGPU/WebGL2/Canvas2D + WebAudio) | 1,517 | `caps: []`, `0` Wasm imports, Chrome 159 CDP verifier |
| `examples/nebula_drift/` (flagship M9 3D game) | 840 | Pure deterministic sim, OBJ ship, canyon, 4-light PBR, WGSL sky, QOA/DSP |
| **Total audited** | **27,837** | **103** test / `@target` declarations across `pkg/` + `examples/` |

*(Note: line counts above were recorded right before the final swapchain assertion edit in `pkg/fletch_linux/fletch_linux_tests.blood`, +3 lines.)*

## 2. Delta Since First Audit (`cf67498` -> M9)

What milestones **M6**, **M7**, **M8**, and **M9** closed relative to the gaps identified in [RAYLIB-PARITY-SPIKE.md](RAYLIB-PARITY-SPIKE.md):

| Area (from M5 Audit) | Closed in M6-M9 | Remaining Caveat |
|---|---|---|
| Offscreen targets, blend, scissor | `RenderTextureId` (nested 2D+3D passes), `BlendMode` (`Alpha`, `Additive`, `Multiply`, `Premultiplied`), pixel-space `ScissorMode` on Software, Metal, Vulkan, D3D11 | WebGPU/WebGL2 browser bridge renders the fixed scene command stream, not arbitrary user-driven `RenderTextureId` passes |
| GPU texture controls | `update_texture`, `update_texture_rec`, `TextureFilter` (`Point`, `Bilinear`), `TextureWrap` (`Clamp`, `Repeat`), 9-slice `NPatch`, `pkg/noise` procedural generators | No mipmap chains, anisotropic filtering, or compressed GPU formats (BC/ASTC/ETC2) |
| Custom shaders | `pkg/shader` WGSL fragment bridge -> CPU interpreter (`Headless.Software`), MSL 3.x (`fletch_mac`), plus M9 pure-Blood transpiler `shader_transpile.blood` -> GLSL 450 (`shaderc`/Vulkan) and HLSL 5.0 (`D3DCompile`/D3D11) | Fragment-only uniform/procedural shaders (no custom vertex shaders, no texture samplers inside user WGSL, no WebGPU custom user shader API) |
| 3D camera & geometry | `camera.blood` (`Free`, `Orbital`, `FirstPerson`, `ThirdPerson`, gimbal clamp), procedural cylinder/cone/torus/heightmap, wireframes, ray-sphere/triangle/mesh/box collisions | No frustum culling helper or instanced mesh API |
| 3D models & lighting | Pure-Blood `.obj` and binary glTF 2.0 `.glb` loader (`std.json` + `pkg/image` + `math`), 4-light `LightRig` (`Directional`, `Point`, `Spot`), `Material3D` mapped from `pkg/materials` OpenPBR, universal 400B GPU uniform block | Static meshes only (no glTF skinning, skeletal animation, or morph targets); no shadows, cubemaps/skyboxes, IBL, or MSAA |
| 2D shapes & collisions | `draw_rectangle_pro`, gradients, ellipses, ring/sector lines, dashed lines, `draw_texture_ex`/`npatch`, line/point-line/point-poly/circle-line collisions | No rounded-rect SDF shader or spline editor widgets |
| Audio streaming & DSP | Pure-Blood `QOA` encoder + zero-alloc streaming frame decoder, `FLAC` decoding via `pkg/flac`, `MusicStream`, live per-voice controls, zero-alloc master DSP (`Gain`, `LowPass`, `HighPass`, `Delay`) | No OGG Vorbis or MP3 decoders; no 3D spatialized audio or per-bus effect graphs |
| Input & window polish | Unicode `get_char_pressed` ring, key repeat, cursor hide/lock, fullscreen, title/size, live screenshot readback, `GamepadButton`/`GamepadAxis` (`GameController` macOS, `evdev` Linux, `XInput` Windows, Gamepad API browser) | No touch/multi-touch gesture recognizer (`rgestures` equivalent) or clipboard/drag-and-drop file API |
| Cross-platform GPU | M8 brought live Vulkan 1.0 (Linux), D3D11/WARP (Windows), and WebGPU/WebGL2/Canvas2D (Wasm32). M9 adds Linux `VkSurfaceKHR`/`VkSwapchainKHR` blit presentation (Wayland/X11), Linux/Windows custom WGSL shaders, targeted LSAN suppression (`ci/lsan_lavapipe.supp`), and live Chrome 159 verification | See exact target matrix below for honest host boundaries |

## 3. Five-Target Capability Matrix

Legend: **Live** = executed against real window/driver/browser; **CI** = executed headless in GitHub Actions or offscreen harness; **Partial** = implemented with stated scope limits; **Missing** = not yet built.

| Capability | `Headless.Software` | `fletch_mac` (Metal) | `fletch_linux` (Vulkan) | `fletch_win` (D3D11) | `fletch_web` (Wasm32) |
|---|---|---|---|---|---|
| 2D batching + shapes + bitmap/TTF text | Live (deterministic CI) | Live (AppKit + Metal, zero-mutex ring) | CI (Lavapipe offscreen) | CI (WARP offscreen) | Live (Chrome 159 WebGPU/WebGL2/Canvas2D) |
| `RenderTexture2D`, `BlendMode`, `ScissorMode` | Live | Live (`image.diff` verified) | CI (`image.diff` verified) | CI (`image.diff` verified) | Missing (host scene demo only) |
| `update_texture(_rec)`, filter/wrap | Live | Live (`image.diff` verified) | CI (`image.diff` verified) | CI (`image.diff` verified) | Partial (scene atlas upload only) |
| 3D depth + 4-light PBR (`400B` UBO) | Live | Live (`nebula_drift` 9 px diff @ 640x480) | CI (`image.diff` verified) | CI (`image.diff` verified) | Live (WebGPU + WebGL2 in Chrome 159) |
| Custom WGSL fragment shaders (`pkg/shader`) | Live (CPU interpreter) | Live (MSL 3.x, `image.diff` verified) | CI (GLSL 450 via `shaderc`) | CI (HLSL 5.0 via `D3DCompile`) | Missing (fixed WGSL/GLSL ES scene shaders) |
| Window presentation / swapchain | N/A | Live (`CAMetalLayer` VSync) | Partial (X11 swapchain tested via `xvfb-run`; Wayland surface code built, no full `xdg-shell` loop) | Partial (Win32 swapchain built; CI tests offscreen WARP) | Live (`canvas` WebGPU/WebGL2/Canvas2D) |
| Live audio (`QOA`/`FLAC`/`WAV` + DSP) | Live (`Headless.Audio`) | Live (CoreAudio `AudioQueue`, `audio_live=true`) | Partial (Pulse/ALSA probe + headless ring in CI) | Partial (WASAPI probe + headless ring in CI) | Partial (WebAudio bridge wired; headless Node/Chrome silent check) |
| Gamepads | Live (`Input.Test`) | Partial (`GameController` wired; no physical pad CI) | Partial (`evdev` wired; no physical pad CI) | Partial (`XInput` polled in CI; no physical pad) | Partial (Gamepad API wired in `bridge.mjs`) |
| Memory sanitizer / leak checking | Blood ownership + VM `std.Tape` | `--asan` clean (`pkg/fletch_mac`, `showcase`, `nebula_drift`) | `--asan` + `LSAN_OPTIONS=suppressions=ci/lsan_lavapipe.supp` | Not run under ASan on Windows CI | Wasm32 sandbox (`0` imports, `69,276` B `--opt z`) |

### Verified Browser Evidence (M9)

- Tooling: [verify_browser.mjs](../pkg/fletch_web/web/verify_browser.mjs) driving Google Chrome 159 (`--headless=new --enable-unsafe-webgpu --use-angle=metal`) over Node v26 built-in WebSocket CDP.
- Wasm32 release artifact (`--release --opt z`): `69,276` bytes, `0` imports, `fnv1a=5837910777572736257`, `peak=0.354`, `gpu=249v3/1194i3/3c3/512v2/2c2`.
- Live Chrome 159 results (zero console errors, zero warnings):
  - `webgpu`: `frames=4`, `centerColorBuckets=607` (lit PBR checkerboard cube, metallic brass torus, 2D HUD)
  - `webgl2`: `frames=5`, `centerColorBuckets=597` (matching WebGPU output)
  - `canvas2d`: `frames=6`, `centerColorBuckets=5` (2D software fallback)
- Two real WebGPU defects were caught and fixed during live testing in `pkg/fletch_web/web/bridge.mjs`: `@group(0) @binding(0)` collision (split `WGSL_3D`/`WGSL_2D` modules) and reserved WGSL keyword `smooth` renamed to `smoothness`.

## 4. Remaining Gaps: High-ROI vs. Deliberately Skipped

### High-ROI Gaps Worth Closing (M10+)

1. **Interactive Wasm32 runtime (`fletch_web`):** Expose full immediate-mode `Draw` / `Draw3D` / `Input` / `Time` / `Audio` layers over the existing `400B` command buffer so entire games (including `nebula_drift` and `star_runner`) compile and run directly in Chrome/Firefox/Safari instead of a fixed host demo.
2. **3D visual fidelity:** Shadow maps (single directional cascaded/basic PCF), MSAA render targets, mipmaps, skyboxes/cubemaps + split-sum or prefiltered IBL, and GPU instanced drawing (`draw_mesh_instanced`).
3. **glTF 2.0 animation & skinning:** Parse `skins`, `joints`, `weights`, and `animations` channels in `model.blood` plus linear-blend skinning vertex paths (the #1 missing asset feature for real indie 3D games).
4. **Full Wayland desktop presentation:** Complete `xdg-shell` + `wl_seat` + `xkbcommon` interactive window lifecycle in `pkg/fletch_linux` (currently X11 has full swapchain/input handling while Wayland stops at display/surface wiring).
5. **Shader pipeline v2:** Texture/render-target sampling (`texture2d` bindings) and optional custom vertex stages so `pkg/shader` can drive real post-processing (bloom, CRT, chromatic aberration, water distortion) on `RenderTextureId` outputs across CPU, Metal, Vulkan, D3D11, and WebGPU.
6. **Typography & audio tail:** Multi-page/SDF TrueType atlases, UTF-8 font fallback & basic kerning/shaping; OGG Vorbis / MP3 streaming decode for existing game soundtracks.
7. **Mobile & touch:** iOS (Metal + UIKit, natural extension of `pkg/fletch_mac`) and Android (Vulkan + NativeActivity, natural extension of `pkg/fletch_linux`) plus touch/gesture events (`rgestures`).
8. **Hardware smoke verification:** Run interactive window/speaker/gamepad checks on physical Linux (Wayland/X11 + PipeWire + AMD/NVIDIA/Intel GPU) and Windows (physical D3D11 + WASAPI + XInput) hosts, plus Firefox/Safari WebGPU checks.

### Deliberately Skipped Low-ROI Raylib Surface

Still excluded by design to keep Fletch small, safe, and idiomatic to Blood:
- Legacy OpenGL 1.1 `rlgl` matrix/immediate-mode state machine.
- Obsolete/niche asset formats (`IQM`, `M3D`, `VOX`, `MOD`, `XM`, `PSD`, `PIC`).
- Cardboard VR stereo distortion.
- C manual memory/string utilities (`MemAlloc`, `TextSplit`, etc.) replaced by Blood `std`.

## 5. Recommended M10+ Sequencing

1. **M10 — Interactive Web Runtime & Shader Post-FX:** Wire `nebula_drift` onto `fletch_web` WebGPU/WebGL2 + add texture-sampling post-FX passes to `pkg/shader` / `shader_transpile.blood` so users can play Fletch games in a browser link.
2. **M11 — Modern 3D Rendering & Animation:** Directional shadow maps, skybox/IBL, instanced meshes, mipmaps/MSAA, and glTF 2.0 skeletal animation.
3. **M12 — Desktop Polish & Mobile Foundations:** Complete Wayland `xdg-shell` input/windowing, add SDF text + OGG Vorbis decoding, and stand up iOS/Android backend packages on shared Metal/Vulkan cores.

## 6. Key Structural Tradeoffs Caught in M9

- **Float32 trig hash divergence across GPUs:** `sin(dot(cell, vec2f(12.9898, 78.233))) * 43758.5453` produced 2,504 mismatched star pixels between CPU `libm` and Apple Metal (`159` px at `160x120`). Switching `NEBULA_BG_WGSL` to a small-domain rational `fract()` hash dropped parity drift to **9 pixels out of 307,200** (`0.0029%`) at `640x480`. Recommend documenting this as a house rule for cross-backend procedural shaders.
- **HLSL SM 5.0 scalar casts:** `pkg/shader`'s MSL emitter outputs C++ function-style casts (`float(x)`, `bool(x)`), which `D3DCompile` rejects; `shader_transpile.blood` rewrites both 1-arg vector and 1-arg scalar casts to `((T)(x))`.
- **Single-threaded `pkg/fletch_mac` vs. VM-only property tests:** Pure `std.Tape` property tests cannot run under `--asan` (which forces native execution); packages mixing native FFI parity tests and VM `std.Tape` tests need explicit `-k` filters when running `--asan` (as done for `examples/nebula_drift/` in `.github/workflows/ci.yml`).

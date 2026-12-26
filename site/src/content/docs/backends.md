---
title: Backends & Wasm32
description: Seven hardware targets sharing one pure-Blood core, GpuPassCanvas, AudioWorklet streaming, and zero-import Wasm32 ThinLTO builds.
section: Platform & Proof
order: 7
---

All OS, GPU, and audio FFI lives strictly in thin backend packages. Every one of the 7 packages declares `version: "0.1.0-beta.3"`, `caps: []`, and `test_caps: []` with zero `pkg/audio` dependency (`pkg/fletch_web` is a pure library with zero `ffi:`). Native C/Obj-C shims build cleanly across desktop/mobile targets (with `-Wall -Wextra`, dropping `-Werror` from shipped `package.blood` manifests for consumer compiler-version tolerance) and run under ASan where supported.

## Adding a Backend (`v0.1.0-beta.3`)

```sh
# macOS (Metal + CoreAudio)
blood pkg add github:jonathanperis/fletch@v0.1.0-beta.3 --path pkg/fletch_mac --allow-ffi
# Linux (Vulkan 1.0 + shaderc + Wayland/X11 + Pulse/ALSA)
blood pkg add github:jonathanperis/fletch@v0.1.0-beta.3 --path pkg/fletch_linux --allow-ffi
# Windows (D3D11 + WASAPI + XInput)
blood pkg add github:jonathanperis/fletch@v0.1.0-beta.3 --path pkg/fletch_win --allow-ffi
# iOS (staticlib linked by Xcode host)
blood pkg add github:jonathanperis/fletch@v0.1.0-beta.3 --path pkg/fletch_ios --allow-ffi
# Android (NDK Vulkan host)
blood pkg add github:jonathanperis/fletch@v0.1.0-beta.3 --path pkg/fletch_android --allow-ffi
# Wasm32 (pure library, zero JS host imports, zero --allow-ffi)
blood pkg add github:jonathanperis/fletch@v0.1.0-beta.3 --path pkg/fletch_web
```

- **iOS & Android host linking:** `pkg/fletch_ios` emits a staticlib (`--emit staticlib --emit-header`); compile and link `ios/fletch_ios.m` inside your Xcode project against `Metal`, `UIKit`, `QuartzCore`, `GameController`, `AudioToolbox`, and `Foundation`. Likewise, compile `android/fletch_android.c` in your Android NDK Gradle/CMake build (`aarch64-linux-android28+`) with Vulkan and `shaderc`.
- **Wasm32 JS runtime:** Vendor `pkg/fletch_web/web/bridge.mjs` and `pkg/fletch_web/web/audio_worklet.js` alongside your `.wasm` artifact. Showcase demo exports live separately in `examples/fletch_web_demo/`.

## Target Matrix

| Package | OS / Host | Graphics API | Audio | Input | Verified In CI |
|---|---|---|---|---|---|
| `pkg/fletch` | Headless | Pure-Blood RGBA8 + ZO depth + 2×2 MSAA + CPU WGSL | `Headless.Audio` | Synthetic / `FRPL` | macOS · Linux · Windows |
| `pkg/fletch_mac` | macOS arm64 | Metal (`CAMetalLayer`, 3-slot ring, MSL 3.x) | CoreAudio `AudioQueue` | `NSEvent` + `GameController` | `macos-15` + ASan |
| `pkg/fletch_ios` | iOS arm64 / Sim | Metal (`UIKit`, `CAMetalLayer`, MSL 3.x) | CoreAudio `AudioQueue` | `UITouch` (10) + `GCController` | `iphoneos`/`sim` staticlib + ASan |
| `pkg/fletch_linux` | Linux x64 | Vulkan 1.0 + `shaderc` (Wayland/X11 swapchain) | PulseAudio / ALSA thread | `xdg-shell` / `X11` + `evdev` | `ubuntu-24.04` Lavapipe + Weston ASan |
| `pkg/fletch_android` | Android arm64 | Vulkan 1.0/1.1 + `shaderc` (NDK) | `AAudio` ring callback | `AMotionEvent` + `AKeyEvent` | NDK C23 object + Lavapipe ASan |
| `pkg/fletch_win` | Windows x64 | Direct3D 11 (WARP fallback, HLSL 5.0) | WASAPI event buffer | Win32 + XInput | `windows-2022` WARP |
| `pkg/fletch_web` | Wasm32 | WebGPU · WebGL2 · Canvas2D | `AudioWorklet` (fallback node) | DOM KB/Mouse/Touch/Gamepad | ThinLTO + `verify.mjs` (Chrome 159 manual) |

All 6 hardware GPU backends implement identical `PbrMaterialMaps` shading with dedicated per-map samplers, Cook-Torrance GGX / clearcoat / wrap-SSS (`ShadingModel3D`, `Material3DExt`), distance + height fog (`Fog3D`), 16 local lights (`LightRig` + `ExtraLights3D`), 2-cascade CSM / PCSS soft shadows (`CsmShadowConfig`, `begin_shadow_cascade_3d`), custom 3D vertex/fragment WGSL shaders (`Shader3DId` across MSL, GLSL 450, HLSL 5.0, WGSL, and GLSL ES 3.00), procedural skybox IBL, GPU instancing, blend/scissor modes, and all 15 `PostFxKind` presets (including AgX tonemapping, Dual-Kawase bloom, depth-aware Tilt-Shift DoF, SSAO + contact shadows, volumetric mist, AMD FidelityFX CAS sharpen, and depth-aware SSR). Linear HDR `RGBA16F` render targets, readable `Depth32F` textures, automatic mip regeneration, and `4×` MSAA offscreen render targets are supported on all 5 native GPU backends (with HDR/depth fallback and `2×2` supersampled resolve in `Headless.Software`, and HDR/depth support on WebGPU and WebGL2 with `RGBA8` fallback where float color attachments are unavailable).

## Zero-Import Wasm32 Architecture (`pkg/fletch_web`)

`fletch_web.GpuPassCanvas` records compact GPU command streams (`WebUniforms3D` 400B, `WebEnvShadowUniforms` 144B, `WebSkyboxUniforms` 80B, `WebInstance3D` 80B, `WebPostFxCmd` 64B, `WebRtDesc` 32B) with zero CPU rasterizer or shader compiler linked in.

The browser host (`pkg/fletch_web/web/bridge.mjs` + `audio_worklet.js`):

- Instantiates every `.wasm` module with `{}` (**literally 0 imports**).
- Runs WebGPU by default, with seamless WebGL2 fallback and Canvas2D fallback on basic scenes.
- Supports dynamic growable GPU staging buffers (plus sanitized `limits` overrides), opt-in `GpuPassCanvasLite` (excluding `Shader3DSlotMap` to reclaim Wasm32 footprint), GPU compressed texture uploads (`BC3`/`BC7`/`ASTC4x4` with `sRGB` variants), upload-once retained `GpuMeshId` caching with in-place `update_mesh_gpu`, and opt-in `createWebHostHelpers()` (`fetchBytes`, `storageGet`/`Set`/`Remove`, `urlParams`, `clipboardReadText`/`WriteText`, `openUrl`, `attachFileDrop`, `downloadBlob`).
- Streams stereo `f32` audio through a 16,384-frame `AudioWorklet` ring buffer with graceful `AudioBufferSourceNode` fallback.

## Building Zero-Import Wasm32 Releases

Release Wasm32 uses LLVM ThinLTO and requires **matching Clang and LLD major versions** (e.g., `clang 23` + `lld 23`):

```sh
export PATH="$HOME/.blood/bin:/opt/homebrew/opt/llvm/bin:/opt/homebrew/opt/lld/bin:/opt/homebrew/bin:$PATH"

BLOOD_CC=clang BLOOD_WASM_LD=wasm-ld \
  blood build fletch_web_demo.root \
    --target wasm32-unknown-unknown --emit cdylib --release --opt z \
    -o /tmp/fletch_web.wasm

BLOOD_CC=clang BLOOD_WASM_LD=wasm-ld \
  blood build nebula_drift_web.root \
    --target wasm32-unknown-unknown --emit cdylib --release --opt z \
    -o /tmp/nebula_drift_web.wasm

BLOOD_CC=clang BLOOD_WASM_LD=wasm-ld \
  blood build terra_bot_web.root \
    --target wasm32-unknown-unknown --emit cdylib --release --opt z \
    -o /tmp/terra_bot_web.wasm

node pkg/fletch_web/web/verify.mjs /tmp/fletch_web.wasm \
  --nebula /tmp/nebula_drift_web.wasm \
  --terra /tmp/terra_bot_web.wasm
```

To rebuild all 3 Wasm modules plus JS bridge files for this documentation site, run:

```sh
./scripts/build-site-wasm.sh
```

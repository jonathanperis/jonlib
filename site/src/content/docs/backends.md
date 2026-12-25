---
title: Backends & Wasm32
description: Seven hardware targets sharing one pure-Blood core, GpuPassCanvas, AudioWorklet streaming, and zero-import Wasm32 ThinLTO builds.
section: Platform & Proof
order: 7
---

All OS, GPU, and audio FFI lives strictly in thin backend packages. `pkg/fletch` and `pkg/fletch_web` stay `caps: []`. Every native C/Obj-C shim compiles clean under `-std=c23 -Wall -Wextra -Werror` and runs under ASan where supported.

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

All 6 hardware GPU backends implement identical `PbrMaterialMaps` shading with dedicated per-map samplers, 3×3 PCF shadows, procedural skybox IBL, GPU instancing, blend/scissor modes, and all 7 `PostFxKind` presets. Automatic mip regeneration and `4×` MSAA offscreen render targets are supported on all 5 native GPU backends (with `2×2` supersampled resolve in `Headless.Software`).

## Zero-Import Wasm32 Architecture (`pkg/fletch_web`)

`fletch_web.GpuPassCanvas` records compact GPU command streams (`WebUniforms3D` 400B, `WebEnvShadowUniforms` 144B, `WebSkyboxUniforms` 80B, `WebInstance3D` 80B, `WebPostFxCmd` 64B, `WebRtDesc` 32B) with zero CPU rasterizer or shader compiler linked in.

The browser host (`pkg/fletch_web/web/bridge.mjs` + `audio_worklet.js`):

- Instantiates every `.wasm` module with `{}` (**literally 0 imports**).
- Runs WebGPU by default, with seamless WebGL2 fallback and Canvas2D fallback on basic scenes.
- Streams stereo `f32` audio through a 16,384-frame `AudioWorklet` ring buffer with graceful `AudioBufferSourceNode` fallback.

## Building Zero-Import Wasm32 Releases

Release Wasm32 uses LLVM ThinLTO and requires **matching Clang and LLD major versions** (e.g., `clang 23` + `lld 23`):

```sh
export PATH="$HOME/.blood/bin:/opt/homebrew/opt/llvm/bin:/opt/homebrew/opt/lld/bin:/opt/homebrew/bin:$PATH"

BLOOD_CC=clang BLOOD_WASM_LD=wasm-ld \
  blood build fletch_web.root \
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

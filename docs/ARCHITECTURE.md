# Jonlib Architecture (Blood Reboot)

Status: active — ground-up design for `jonlib` on **Blood `0.0.22`**.

## 1. Thesis: Raylib Ergonomics, Native to Blood

Raylib's magic is small, readable, immediate-mode ergonomics — **not** global mutable singletons, deprecated macOS OpenGL 3.3, or long-tail asset codecs (IQM, M3D, XM/MOD).

Blood `0.0.22` already ships production-quality pure-Blood building blocks:
- **`math`** (`caps: []`, zero-alloc `@repr(C)` `Vec2/3/4`, `Mat4`, `Quat`, `Aabb`, `Ray`, right-handed GL `[-1,1]` & Metal/Vulkan/WGSL `[0,1]` projections).
- **`color`** (`caps: []`, color spaces & conversions).
- **`image`** (`caps: []`, pure-Blood PNG/JPEG/GIF/WebP/BMP/QOI/PPM decode/encode, 8 resamplers, SIMD `image.diff`).
- **`audio`** (zero-alloc DSP, WAV codec, polyphase resampler, FFT, ring buffers — no OS output device yet).
- **`gpu`** (typestate `service Gpu`, linear handles, `Gpu.Sim` — no hardware driver yet).
- **`objc` & `abi`** (`@derive(abi.C, abi.Metal, abi.Wgsl, abi.Hlsl)`, Darwin Obj-C ARC interop).

`jonlib` fills the actual missing layer in Blood's ecosystem:
1. Immediate-mode 2D (+ focused 3D) drawing batcher & API.
2. Pure-Blood **software rasterizer** for deterministic headless `blood test` + `image.diff` golden frames.
3. Thin OS game-loop window, input (keyboard/mouse/gamepad), **Metal** (macOS first), and **CoreAudio** hardware bridges.

## 2. Blood Language Design Choices

| Raylib C Concept | Jonlib (Blood `0.0.22`) Pattern | Why |
|---|---|---|
| Global `CORE`, `RLGL`, `AUDIO` singletons | `service` + `layer` + `provide` (plus explicit structs `Framebuffer`, `Batcher`, `Mixer` underneath) | Blood has no mutable globals; static `service` dispatch keeps Raylib call-style ergonomics, auto-tears down resources LIFO, and enables `Headless.Software` tests |
| `Texture2D`, `Shader`, `Font`, `Sound` structs | `@derive(Copy)` generational IDs (`id: u32, gen: u32, width: u32, height: u32, ...`) backed by internal slotmap | Putting handles inside ordinary `Vec`, `Map`, and game state stays ergonomic (no forced `Vec.new_linear` everywhere); generation checks catch dangling reuse |
| `SetTraceLogCallback`, `AttachAudioStreamProcessor` | Blood `service` hooks (`TraceLog`, `AudioProcessor`) | Capturing closures are second-class in Blood `0.0.22` (Ownership Rule 15 unbuilt) |
| Polymorphic backend pointers | Tagged `enum` or static `service`/`layer` dispatch | Blood has no `dyn` trait objects or associated types |
| Unchecked release arithmetic | Checked default + `@overflow(wrap)` only on intentional hashes/wraps; `@budget(max_heap_allocs: 0)` on hot-loop test wrappers | Safety without sacrificing frame-loop performance |

## 3. Package & Capability Boundary

```text
pkg/
  jonlib/          # pure Blood, caps: [], zero FFI
    core.blood     # Rgba, Rect/RectF, Camera2D, TextureId, Key, MouseButton, Input/Time/Draw services
    batch.blood    # zero-alloc @repr(C) 20-byte Vertex2D & index/DrawCmd batcher
    shapes.blood   # Raylib-feel 2D primitives & collision helpers
    text.blood     # embedded 8x8 ASCII bitmap font
    textures.blood # generational TextureSlotMap + CPU Image helpers over pkg/image
    ttf.blood      # pure-Blood TTF parser (head/maxp/hhea/hmtx/cmap 4+12/loca/glyf/kern) + shelf atlas
    audio.blood    # pure-Blood generational SoundSlotMap, WAV decoder, zero-alloc stereo Mixer, Audio service
    software.blood # pure-Blood RGBA8 Framebuffer + Headless.Software renderer
    jonlib_tests.blood
  jonlib_mac/      # macOS AppKit/CAMetalLayer + Metal 2D + CoreAudio AudioQueue thin .m shim (caps: [.Fs] via pkg/audio)
    mac/jonlib_mac.{h,m}
    mac_ffi.blood  # @derive(abi.C, abi.Metal) structs + MacSys extern service
    renderer.blood # Offscreen & Window layers
    audio_mac.blood # CoreAudio layer + pkg/audio WAV bridge
    jonlib_mac_tests.blood
  jonlib_linux/    # (M5) Wayland/X11 + wgpu/Vulkan + Pulse/ALSA
  jonlib_web/      # (M5) Wasm32 + WebGPU + WebAudio
examples/
  hello_frame/     # M0/M1 headless software demo
  hello_mac/       # M2/M3 interactive macOS Metal + CoreAudio demo
```

**Rule:** `pkg/jonlib` stays strictly `caps: []` with zero C/Obj-C FFI so unit tests, golden-frame tests, and Wasm32 software builds remain instant, deterministic, and portable. All OS/GPU/audio FFI lives in platform packages (`pkg/jonlib_mac`, etc.) with minimal audited `ffi` blocks and `--asan` coverage.

## 4. Dual Rendering Architecture

- **Headless Software (`Headless.Software`):** Pure-Blood RGBA8 `Framebuffer` (compatible with `pkg/image` `png_encode` and SIMD `image.diff`). Runs everywhere in `blood test` without a window or GPU driver.
- **Native Hardware (`jonlib_mac` → Metal first):** Matches Blood's own `pkg/ui/mac/` build model (`.m` compiled with `-std=c23 -fobjc-arc` and Apple frameworks directly via `package.blood` — zero CMake). Shares `@repr(C)` vertex/uniform layouts via `@derive(abi.Metal)` and avoids deprecated macOS OpenGL 4.1.

## 5. Toolchain & Pre-Alpha Risk Policy

- `workspace.blood` pins `toolchain: "0.0.22"` — upgrade only intentionally at milestone boundaries via `blood toolchain use` + `blood pkg update`.
- Wasm32 release builds (`--opt 3`/`--opt z`) require ThinLTO and matching LLVM/LLD major versions (`brew install lld` when using Homebrew `clang 23`).
- Documented ownership checker gaps remain in `0.x`: keep FFI wrappers thin and run `--asan` on native shims.

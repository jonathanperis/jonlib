# Raylib v6.2 vs. Fletch + Blood v0.0.22 Parity Audit

> Baseline audited against `raysan5/raylib` tag `6.2` (`02566453880e06bec97f5b8160fa6fe1e98397ca`), `anomalyco/blood` release `v0.0.22` (`api-sigs.tar.gz`), and `fletch` commit `cf67498`.

## Summary Verdict

For **2D arcade and indie games on macOS**, Fletch + Blood `v0.0.22` already covers the hot core and outperforms Raylib `v6.2`'s OpenGL batcher on Metal 2D throughput (`50k`–`250k` sprites). Across **all 942 unique C functions in Raylib `v6.2`** (`827` non-obsolete functions after excluding `115` C memory/string helpers and OpenGL 1.1 `rlgl` relics), the combined stack sits at:

- **Ready today (Fletch + Blood std/pkg):** `303 / 827` (`36.6%`)
- **Ready + thin glue / partial:** `502 / 827` (`60.7%`)
- **True missing gaps:** `325 / 827` (`39.3%`)
- **Obsolete C / OpenGL 1.1 relics:** `115 / 942` (`12.2%`)

| Module | Total | Fletch | Blood `std`/pkg | Glue/Partial | Gap | Obsolete | Eff. Total | Ready % | +Glue % |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| `raymath` | 146 | 0 | 85 | 61 | 0 | 0 | 146 | 58.2% | 100.0% |
| `shapes` | 75 | 39 | 0 | 0 | 36 | 0 | 75 | 52.0% | 52.0% |
| `text` | 59 | 8 | 15 | 19 | 8 | 9 | 50 | 46.0% | 84.0% |
| `core` | 211 | 38 | 42 | 40 | 74 | 17 | 194 | 41.2% | 61.9% |
| `audio` | 66 | 10 | 7 | 10 | 35 | 4 | 62 | 27.4% | 43.5% |
| `textures` | 125 | 16 | 17 | 26 | 62 | 4 | 121 | 27.3% | 48.8% |
| `models` | 73 | 15 | 0 | 6 | 51 | 1 | 72 | 20.8% | 29.2% |
| `rcamera` | 14 | 2 | 0 | 0 | 12 | 0 | 14 | 14.3% | 14.3% |
| `rlgl` | 163 | 9 | 0 | 37 | 37 | 80 | 83 | 10.8% | 55.4% |
| `rgestures` | 10 | 0 | 0 | 0 | 10 | 0 | 10 | 0.0% | 0.0% |

*(8 duplicate `rgestures` declarations shared across `raylib.h` and `rgestures.h` are deduplicated.)*

## Companion Extras

- **`reasings.h` (28 fns):** Surpassed by Blood `pkg/motion` (18 easing curves, cubic Bezier, analytical critically-damped springs, flow paths).
- **`raygui.h` (61 fns):** Surpassed in widgets by Blood `pkg/ui` + `pkg/ui.kit` (separate Elm-style desktop/mobile window host, not overlaid on `fletch`'s Metal frame).
- **`rlights.h` (2 fns):** Single `DirLight` prior to M7; M7 upgrades to bounded 4-light `LightRig` (`Directional`, `Point`, `Spot`) + `Material3D` mapped from `pkg/materials`.

## Seven Key Nuances

1. **Blood `pkg/gpu` is `Gpu.Sim`-only** in `v0.0.22` — excellent typestate contracts, `LeaseTracker`, `FrameRing`, and `RowLayout`, with zero hardware Metal/Vulkan/D3D12/WebGPU drivers.
2. **Custom shaders & offscreen passes** (`RenderTexture2D`, `BlendMode`, `ScissorMode`, `pkg/shader` WGSL->CPU+MSL bridge) are addressed directly in **M6**.
3. **3D asset loading & multi-light PBR** (`.obj`, `.glb`, procedural meshes, ray collisions, `pkg/materials` shading) are addressed in **M7**.
4. **Audio streaming & live DSP** (`pkg/audio` and `pkg/flac` have zero OS playback): live speaker output stays in `fletch_mac`/`fletch_linux`, while **M7** adds pure-Blood `QOA` streaming music, `FLAC` clip decoding, live voice controls, and zero-alloc master DSP.
5. **Cross-platform hardware GPU** (Linux Vulkan 2D/3D rasterizer, WebGPU/WebGL2 browser backend, Windows Win32+D3D11+WASAPI) is scoped as **M8**.
6. **Input & window polish** (`get_char_pressed`, key repeat, pointer lock, fullscreen, window title/size, live screenshot, gamepads) lands across **M6** and **M7**.
7. **Texture & image depth:** Blood `pkg/image` covers 7 modern formats (PNG, JPEG, animated GIF, WebP, BMP, QOI, PPM) + SIMD 8-kernel resampling; **M6** adds GPU `update_texture`, `update_texture_rec`, `TextureFilter`, `TextureWrap`, 9-slice `NPatch`, and `pkg/noise` generators.

## Where Fletch + Blood v0.0.22 Already Surpasses Raylib v6.2

- **`pkg/color`:** Linear/sRGB/Rec709/PQ/HLG transfer curves, DisplayP3/Rec2020/ACEScg matrices, OKLCH, white balance, `.cube` 3D LUT grading.
- **`pkg/svg`:** Pure-Blood SVG parser and scanline rasterizer.
- **`pkg/noise`:** 2D/3D/4D Value, Perlin, Simplex, Worley/Cellular, Fbm/Turbulence/Ridged, Curl, Domain-Warp, and tileable periodic noise.
- **`pkg/audio` + `pkg/audio.sfx` + `pkg/flac`:** Polyphonic synths, Cytomic SVF & ZDF ladder filters, convolution reverb, BS.1770-4 LUFS/loop-seam QA.
- **`pkg/image`:** Native WebP encode/decode, animated `GifReader`, and `image.diff` golden-frame assertions.
- **`pkg/shader`:** Single WGSL fragment shader source running deterministically on CPU reference interpreter and emitted to MSL 3.x for Metal.
- **`pkg/abi`, `std.Tape`, `--prove`, Wasm32:** Compile-time C/Metal/WGSL struct layout verification, strictly `caps: []` pure core, deterministic `Headless.Software` CI, `@budget(max_heap_allocs: 0)` proofs, `31.6 KB` zero-import Wasm32 builds, and direct-to-Metal 2D ring staging faster than Raylib `v6.2` OpenGL.

## Positioning Strategy

Fletch is **Blood's native Raylib-ergonomic game and creative-coding runtime** — closing the high-ROI real-time game gaps while composing on Blood's zero-capability first-party packages and deliberately skipping low-ROI legacy C/`rlgl`/exotic-format bloat (`IQM`, `M3D`, `PSD`, `PIC`, `MOD`, `XM`, VR cardboard, 30+ legacy CPU pixel filters, manual `MemAlloc`/`MemFree`, and C string utilities).

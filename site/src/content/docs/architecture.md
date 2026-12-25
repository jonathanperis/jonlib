---
title: Architecture & Effects
description: Pure caps:[] core boundary, typed effects instead of mutable globals, generational handles, and the universal 400-byte PBR ABI.
section: Start
order: 2
---

Fletch is designed around one invariant: **the entire engine simulation, rendering graph, physics, terrain, AI, typography, and audio mixer stay strictly pure (`caps: []`, zero FFI).** Platform backends exist only as thin hardware bridges.

## First-Party Composition

Rather than reimplementing math, decoders, or DSP, `pkg/fletch` composes directly on Blood's built-in zero-alloc packages:

| Blood Package | Role in Fletch |
|---|---|
| `math` | `@repr(C)` `Vec2/3/4`, `Mat4`, `Quat`, `Aabb`, `Ray`, ZO `[0,1]` projections |
| `color` | Color spaces and conversions |
| `image` | Pure PNG/JPEG/GIF/WebP/BMP/QOI/PPM codecs, resamplers, SIMD `image.diff` |
| `shader` | WGSL fragment parser, CPU evaluator base, MSL 3.x emitter |
| `noise` | Deterministic Perlin, Simplex, and Cellular generators |
| `materials` | Calibrated OpenPBR 1.0 `MatSpec` catalog |
| `flac` | RFC 9639 lossless FLAC decoding |
| `audio` | Zero-alloc DSP primitives, WAV codec, polyphase resampling, FFT, ring buffers |
| `objc` / `abi` | `@derive(abi.C, abi.Metal, abi.Wgsl, abi.Hlsl)` layout verification |

## Effects Replace Mutable Globals

Blood has no ambient mutable globals. Fletch delivers immediate-mode ergonomics using `service` + `layer` + `provide`, backed by explicit structs (`Framebuffer`, `Batcher`, `Mixer`) underneath:

| Classic C Pattern | Fletch (Blood `0.0.22`) | Benefit |
|---|---|---|
| Global `CORE` / `RLGL` / `AUDIO` | `service` + `layer` + `provide` | Deterministic headless testing, LIFO teardown |
| Raw handles / pointers | `@derive(Copy)` generational IDs in slotmaps | Safe in `Vec`/game state, catches dangling reuse |
| Function pointer callbacks | `service` hooks (`Draw`, `Draw3D`, `Input`, `Time`, `Audio`, `ReplayControl`, `Collision3D`, `Collision2D`) | Works without stored capturing closures |
| Virtual backend vtables | Tagged `enum` / static `service` dispatch | Zero indirect-call overhead, zero `dyn` |
| Unchecked release math | Checked default + `@overflow(wrap)` + `--prove` | Memory/bounds safety without losing speed |

## Blood `0.0.22` Conventions Used Everywhere

- Explicit `pub`/`priv` visibility (`priv fn` for test-only helpers).
- No imports, no `::`, no `let mut`, no `as`, no `usize` — use dot paths, mutable `let`, `.to_u64()`/`.to_f32()`, and explicit integer widths.
- Leading-dot variants (`.Some(x)`, `.None`, `.Ok(x)`) and `is` checks (`if value is .Some(x) { ... }`), never `if let`.
- Fallible tail calls still require `?`.
- `@derive(Copy)` on small plain-data handles; borrow large structs via `view T`.
- Checked arithmetic is on even in `--release`. Performance kernels are verified free of runtime bounds checks using `blood profile <fn> --prove`.

## Universal Hardware ABI

Every GPU backend (`fletch_mac`, `fletch_ios`, `fletch_linux`, `fletch_android`, `fletch_win`, `fletch_web`) consumes the exact same binary uniform layout (named per backend, e.g., `MetalUniforms3D` / `WebUniforms3D` and `MetalSkyboxUniforms` / `WebSkyboxUniforms`, alongside shared `EnvShadowUniforms`):

| Struct | Size | Purpose |
|---|---:|---|
| `Vertex2D` | 20 B | Position, UV, RGBA8 color |
| `Vertex3D` | 36 B | Position, normal, UV, RGBA8 color |
| `DrawCmd` | 16 B | Batcher draw command header |
| `Instance3D` | 80 B | 4×4 model matrix + RGBA tint |
| `*SkyboxUniforms` | 80 B | Procedural skybox & horizon gradient |
| `EnvShadowUniforms` | 144 B | Light-space matrix, PCF flags, IBL sky/ground |
| `*Uniforms3D` | 400 B | MVP, camera + `pbr_flags`, material PBR, 4× `Light3D` |

`PbrMaterialMaps` packs its flags into unused lanes (`camera_pos[3]` and `mat_emissive[3]` `.w`, plus `l3_cone[2]` `.z`) so untextured vertex-lit draws keep their exact fast path when `pbr_flags == 0`.

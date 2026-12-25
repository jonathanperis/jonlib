# Jonlib

**Raylib's ergonomics, native to Blood.**

`jonlib` is a clean-slate reboot of Jonlib in **Blood `0.0.22`** (pinned in [workspace.blood](workspace.blood)). Instead of chasing a literal 500-symbol C Raylib 6.2 clone or fighting Bend 2's pure-functional constraints, `jonlib` builds the high-leverage game/graphics core *on top of* Blood's existing zero-alloc packages (`math`, `color`, `image`, `shader`, `noise`, `materials`, `flac`, `audio`, and `abi`).

> The previous Bend 2 implementation is preserved intact at git tag **`archive/bend2`**.

## Quick Start

```sh
export PATH="$HOME/.blood/bin:$PATH"
blood check
blood test
blood lint pkg/ examples/
blood run hello_frame.main
```

## Layout

- [workspace.blood](workspace.blood) — workspace root pinning Blood `0.0.22`
- [AGENTS.md](AGENTS.md) — rules, workflow, and Blood `0.0.22` idioms for contributors & agents
- [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md) — ground-up architecture specification
- [docs/ROADMAP.md](docs/ROADMAP.md) — milestones M0 → M9
- [docs/RAYLIB-PARITY-SPIKE.md](docs/RAYLIB-PARITY-SPIKE.md) — baseline Raylib `v6.2` parity audit & positioning strategy
- [docs/GAP-AUDIT-M9.md](docs/GAP-AUDIT-M9.md) — second gap audit: 5-target matrix, M5→M9 delta, and M10+ roadmap
- [pkg/jonlib/](pkg/jonlib/) — pure-Blood 2D/3D core, batchers, render targets, WGSL shader bridge + GLSL 450/HLSL 5.0 transpiler (`pkg/shader`), `rcamera`, shapes, textures (`pkg/noise`), bitmap + TrueType fonts, `.obj`/`.glb` 3D models, 4-light `LightRig` + `pkg/materials` PBR, `QOA`/`FLAC`/`WAV` streaming audio + zero-alloc DSP, gamepad state, and depth-buffered software framebuffer (`caps: []`, zero FFI)
- [pkg/jonlib_mac/](pkg/jonlib_mac/) — macOS AppKit window, input, `GameController`, Metal 2D/3D renderer (400B multi-light PBR, render targets, WGSL→MSL 3.x pipelines, 3-slot rings), and CoreAudio `AudioQueue` bridge (composing on `abi` and `audio`)
- [pkg/jonlib_web/](pkg/jonlib_web/) — freestanding zero-import Wasm32 `cdylib` (`abi.Wgsl`) + browser WebGPU/WebGL2/Canvas2D & WebAudio bridge (`verify_browser.mjs` Chrome 159 CDP verifier)
- [pkg/jonlib_linux/](pkg/jonlib_linux/) — Linux Wayland/X11 + live Vulkan 1.0/`shaderc` 2D/3D, custom WGSL shaders, `VkSwapchainKHR` blit presentation + Pulse/ALSA + `evdev` joystick backend (`abi.C`/`abi.Wgsl`)
- [pkg/jonlib_win/](pkg/jonlib_win/) — Windows Win32 + D3D11 (WARP fallback) HLSL 5.0 2D/3D + custom WGSL shaders (`D3DCompile`) + WASAPI + XInput backend (`abi.C`/`abi.Hlsl`)
- [examples/hello_frame/](examples/hello_frame/) — minimal runnable software-rendered frame demo
- [examples/hello_mac/](examples/hello_mac/) — interactive macOS Metal + CoreAudio window demo
- [examples/star_runner/](examples/star_runner/) — playable 3D+2D+audio mini-game proof with deterministic headless tests
- [examples/showcase/](examples/showcase/) — 21-scene stress suite (20 ported Bend/Raylib samples + `studio_m7` exercising `.glb`/`.obj`, OpenPBR `pkg/materials`, 3-light rig, `RenderTexture2D`, WGSL→MSL shader, `pkg/noise`, streaming `QOA`, live DSP, and gamepad input)
- [examples/nebula_drift/](examples/nebula_drift/) — flagship M9 3D game (`.obj` starfighter, simplex-noise heightmap canyon, 4-light PBR, WGSL aurora/starfield sky, `RenderTexture2D` PIP radar, `QOA` loop + live DSP toggle, gamepads, `100%` `--prove` loop proof)

## Platform Notes

- **macOS:** Live AppKit window + `CAMetalLayer` (VSync) + CoreAudio `AudioQueue` playback verified (`nebula_drift`, `star_runner`, `hello_mac`, and 20-scene `showcase` live smoke runs exit cleanly with `audio_live=true`), zero-mutex direct-to-Metal 2D ring staging, `image.diff` parity (`nebula_drift` `640x480`: `9/307,200` mismatched pixels), `--asan` coverage, and `250,000`-bunny `--release` benchmark (1M vertices, GPU-synced: `0.74 ms` physics, `16.17 ms` per-quad, `10.83 ms` / `92 fps` bulk vs. official Raylib `v6.2` `16.86 ms` / `59 fps`).
- **Wasm32:** Freestanding zero-import release ThinLTO builds verified in Node `v26.13.1` AND live Google Chrome 159 (`web/verify_browser.mjs`) across **WebGPU**, **WebGL2**, and **Canvas2D** with zero errors/warnings (`--opt z`: `69,276` B raw, `0` imports, `fnv1a=5837910777572736257`).
- **Linux:** C23 shim implements `__has_include` + ELF `.deplibs`-guarded Wayland, X11, live Vulkan 1.0 + `shaderc` GLSL 450 2D/3D rasterizer, custom WGSL shaders, `VkSurfaceKHR`/`VkSwapchainKHR` blit presentation (`xvfb-run` tested), PulseAudio, ALSA, and `evdev` joysticks, with targeted LSAN suppression (`ci/lsan_lavapipe.supp`) in [CI](.github/workflows/ci.yml).
- **Windows:** C11 shim implements Win32, D3D11 (`HARDWARE` → `WARP` fallback) HLSL 5.0 2D/3D multi-light PBR, custom WGSL shaders (`D3DCompile`), WASAPI, and XInput, tested on `windows-2022` in [CI](.github/workflows/ci.yml).

## License

See [LICENSE](LICENSE).

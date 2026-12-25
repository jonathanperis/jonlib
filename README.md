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
- [docs/ROADMAP.md](docs/ROADMAP.md) — milestones M0 → M13
- [docs/RAYLIB-PARITY-SPIKE.md](docs/RAYLIB-PARITY-SPIKE.md) — baseline Raylib `v6.2` parity audit & positioning strategy
- [docs/GAP-AUDIT-M9.md](docs/GAP-AUDIT-M9.md) — second gap audit: 5-target matrix, M5→M9 delta, and M10–M12 plan
- [docs/GAP-AUDIT-M12.md](docs/GAP-AUDIT-M12.md) — third gap audit: 7-target matrix, M9→M12 delta, and honest remaining boundaries
- [pkg/jonlib/](pkg/jonlib/) — pure-Blood 2D/3D core, batchers, render targets, WGSL shader bridge + CPU `sample_tex(uv)` evaluator + `PostFxPass` + GLSL 450/HLSL 5.0 transpiler (`pkg/shader`), `rcamera`, multi-touch `GestureDetector`, shapes, textures (`pkg/noise`, mipmaps), strict UTF-8 + multi-page/SDF TrueType fonts + `FontStack` + OpenType `GSUB`/`GPOS`/bidi/wrapped layout, `.obj`/`.glb` 3D models + glTF 2.0 skeletal animation/skinning, 4-light `LightRig` + `pkg/materials` PBR + 3×3 PCF shadows + skybox/IBL + GPU instancing, `QOA`/`FLAC`/`Ogg Vorbis I`/`MP3`/`WAV` streaming audio + 3D spatial audio + zero-alloc DSP, gamepad/touch state, and depth-buffered/4× MSAA software framebuffer (`caps: []`, zero FFI)
- [pkg/jonlib_mac/](pkg/jonlib_mac/) — macOS AppKit window, input, `GameController`, Metal 2D/3D renderer (400B multi-light PBR, shadows, IBL, instancing, mipmaps, 4× MSAA, post-FX, WGSL→MSL 3.x pipelines, 3-slot rings), and CoreAudio `AudioQueue` bridge (composing on `abi` and `audio`)
- [pkg/jonlib_web/](pkg/jonlib_web/) — freestanding zero-import Wasm32 `cdylib` (`abi.Wgsl`) + reusable `GpuCanvas` + browser WebGPU/WebGL2/Canvas2D & WebAudio bridge (`verify_browser.mjs` Chrome 159 CDP verifier)
- [pkg/jonlib_linux/](pkg/jonlib_linux/) — Linux Wayland (`xdg-shell` + `xkbcommon` + `wl_touch`)/X11 + live Vulkan 1.0/`shaderc` 2D/3D, custom WGSL/post-FX, shadows/IBL/instancing/MSAA, `VkSwapchainKHR` blit presentation + Pulse/ALSA + `evdev` joystick backend (`abi.C`/`abi.Wgsl`)
- [pkg/jonlib_win/](pkg/jonlib_win/) — Windows Win32 + D3D11 (WARP fallback) HLSL 5.0 2D/3D + custom WGSL/post-FX (`D3DCompile`) + shadows/IBL/instancing/MSAA + WASAPI + XInput backend (`abi.C`/`abi.Hlsl`)
- [pkg/jonlib_ios/](pkg/jonlib_ios/) — iOS UIKit + `CAMetalLayer` + full Metal 2D/3D/4-light PBR/shadows/IBL/instancing/MSAA/post-FX + ARC touch slots + `GCController` + `AudioQueue` (`ios-arm64` & `ios-sim-arm64` staticlibs verified)
- [pkg/jonlib_android/](pkg/jonlib_android/) — Android `ANativeWindow`/`AInputEvent`/`AAudio` + full Vulkan 1.0/1.1 + `shaderc` GLSL 450 2D/3D/4-light PBR/shadows/IBL/instancing/MSAA/post-FX encoder
- [examples/hello_frame/](examples/hello_frame/) — minimal runnable software-rendered frame demo
- [examples/hello_mac/](examples/hello_mac/) — interactive macOS Metal + CoreAudio window demo
- [examples/star_runner/](examples/star_runner/) — playable 3D+2D+audio mini-game proof with deterministic headless tests
- [examples/showcase/](examples/showcase/) — 21-scene stress suite (20 ported Bend/Raylib samples + `studio_m7`)
- [examples/nebula_core/](examples/nebula_core/) — shared pure-Blood Nebula Drift simulation & renderer (`caps: []`, `100%` `--prove` loop-proved)
- [examples/nebula_drift/](examples/nebula_drift/) — flagship native 3D game (`.obj` starfighter, simplex-noise heightmap canyon, 4-light PBR, WGSL aurora/starfield sky, `RenderTexture2D` PIP radar, `QOA` loop + live DSP toggle, gamepads)
- [examples/nebula_drift_web/](examples/nebula_drift_web/) — playable zero-import Wasm32 web build of Nebula Drift (`734,785` B `--opt z`)

## Platform Notes

- **macOS:** Live AppKit window + `CAMetalLayer` (VSync) + CoreAudio `AudioQueue` playback verified (`nebula_drift`, `star_runner`, `hello_mac`, and 20-scene `showcase` live smoke runs exit cleanly with `audio_live=true`), zero-mutex direct-to-Metal 2D ring staging, `image.diff` parity, `--asan` coverage (`17/17` `jonlib_mac`, `7/7` `showcase`, `1/1` `nebula_drift`), and `250,000`-bunny `--release` benchmark (`10.83 ms` / `92 fps` bulk vs. official Raylib `v6.2` `16.86 ms` / `59 fps`).
- **Wasm32:** Freestanding zero-import release ThinLTO builds verified in Node `v26.13.1` AND live Google Chrome 159 (`web/verify_browser.mjs`) across **WebGPU**, **WebGL2**, and **Canvas2D** with zero errors/warnings (`jonlib_web` `--opt z`: `69,936` B, `0` imports, `fnv1a=5837910777572736257`; playable `nebula_drift_web` `--opt z`: `734,785` B, `0` imports).
- **Linux:** C23 shim implements `__has_include` + ELF `.deplibs`-guarded Wayland (`xdg-shell` + `xkbcommon` + `wl_touch`, tested headless under `weston` in CI), X11 (`xvfb-run` swapchain tested), live Vulkan 1.0 + `shaderc` GLSL 450 2D/3D rasterizer, custom WGSL/post-FX, shadows/IBL/instancing/MSAA, PulseAudio, ALSA, and `evdev` joysticks, with targeted LSAN suppression (`ci/lsan_lavapipe.supp`) in [CI](.github/workflows/ci.yml).
- **Windows:** C11 shim implements Win32, D3D11 (`HARDWARE` → `WARP` fallback) HLSL 5.0 2D/3D multi-light PBR, custom WGSL/post-FX (`D3DCompile`), shadows/IBL/instancing/MSAA, WASAPI, and XInput, tested on `windows-2022` in [CI](.github/workflows/ci.yml).
- **iOS & Android:** `jonlib_ios` builds full Metal 2D/3D/PBR/shadows/IBL/instancing/MSAA/post-FX for `iphoneos`, `iphonesimulator`, and `macosx` (`-std=c23 -fobjc-arc -Wall -Wextra -Werror` zero warnings), passes `--asan` (`2/2`), produces `ios-arm64` (`439K`) and `ios-sim-arm64` (`437K`) staticlibs, and passes an ARM64 iOS Simulator link smoke check. `jonlib_android` builds the full Vulkan 1.0/1.1 + `shaderc` encoder cleanly as C23 (`-Wall -Wextra -Werror`) with Android NDK `ANativeWindow`/`VK_KHR_android_surface`/`AInputEvent`/`AAudio` guards.

## License

See [LICENSE](LICENSE).

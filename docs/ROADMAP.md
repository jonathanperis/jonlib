# Jonlib Roadmap

## M0 — Clean Reboot & Pure Seed *(Done)*
- Archive Bend 2 codebase at git tag `archive/bend2`.
- Pin Blood `0.0.22` in `workspace.blood`.
- Lock zero-capability dependencies (`math`, `color`, `image`) with BLAKE3 hashes in `package.lock`.
- Seed `pkg/jonlib` (`core.blood`, `software.blood`, `jonlib_tests.blood`) and `examples/hello_frame`.
- Green gate: `blood check`, `blood lint pkg/ examples/`, `blood test`, `blood run hello_frame.main`.

## M1 — Pure-Blood 2D Engine & Golden Frames *(Done)*
- Complete `service Draw` / `service Input` / `service Time` contracts matching Raylib ergonomics cleanly.
- Zero-alloc immediate-mode 2D batcher (`batch.blood`) storing `@repr(C)` colored/textured vertices + indices (`@budget(max_heap_allocs: 0)` verified in tests).
- Full 2D shapes & collisions (`shapes.blood`): rects (rounded/lines), circles/rings/sectors, triangles, polygons, lines/strips, Bezier/splines, `check_collision_*`.
- `Camera2D` world ↔ screen transforms (`get_screen_to_world_2d`, `get_world_to_screen_2d`) applied in both batcher and software rasterizer.
- Texture slotmap (`@derive(Copy)` generational `TextureId`) + CPU blitting/tinting/src-dst rects backed by `pkg/image`.
- Embedded 8×8 ASCII bitmap font (`text.blood`) for instant debug HUDs and text rendering without external font files.
- Deterministic `Headless.Software` rendering tests verified with `pkg/image` `image.diff` (and optional golden PNG snapshots).

## M2 — macOS Native Window, Input & Metal Renderer (`pkg/jonlib_mac`) *(Done)*
- Thin Obj-C ARC shim (`AppKit` window + `CAMetalLayer` + keyboard/mouse/resize/HiDPI/VSync events), following Blood's `pkg/ui/mac/` `package.blood` pattern.
- Metal renderer consuming M1's exact `@repr(C)` vertex/index batcher buffers via `@derive(abi.Metal)`.
- `provide { jonlib_mac.MacSys, jonlib_mac.Window(...) }` driving `window_should_close()`, `begin_drawing()`, `end_drawing()`, `is_key_down()`, `is_key_pressed()`, mouse deltas, and FPS timing.
- `--asan` smoke test covering native shim lifetime & teardown.

## M3 — TrueType Fonts & Live Audio Output *(Done)*
- Pure-Blood TTF parser & 4×4 supersampled quadratic Bezier rasterizer (`ttf.blood`, `caps: []`) + deterministic shelf RGBA8 glyph atlas (`FontAtlas`, `load_font_from_ttf`, `measure_text_ttf`, `draw_text_ttf`).
- Pure-Blood zero-alloc multi-voice stereo audio mixer (`audio.blood`, `caps: []`) + generational `SoundId`, RIFF/WAVE decoder, `service Audio`, and `Headless.Audio` test layer.
- Thin CoreAudio `AudioQueue` output bridge in `pkg/jonlib_mac` (`audio_mac.blood`, composing on Blood's `pkg/audio` WAV codec) with `--asan` pull-callback & lifecycle coverage.

## M4 — Focused 3D Core & Real Mini-Game Proof *(Next)*
- `Camera3D`, basic perspective/ortho projections (via `pkg/math`), procedural meshes (cube, sphere, plane, grid, billboard), basic lighting shader.
- Build one real playable mini-game inside `examples/` to prove ergonomics, zero-alloc frame budgets, and hot-path performance (`blood profile --prove` / `--static`).

## M5 — Portability (Linux & Wasm32)
- `pkg/jonlib_linux`: Wayland/X11 + Vulkan/wgpu + Pulse/ALSA.
- `pkg/jonlib_web`: Wasm32 + WebGPU + WebAudio (install matching `lld` for ThinLTO release builds).

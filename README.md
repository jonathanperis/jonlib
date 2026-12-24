# Jonlib

**Raylib's ergonomics, native to Blood.**

`jonlib` is a clean-slate reboot of Jonlib in **Blood `0.0.22`** (pinned in [workspace.blood](workspace.blood)). Instead of chasing a literal 500-symbol C Raylib 6.2 clone or fighting Bend 2's pure-functional constraints, `jonlib` builds the high-leverage game/graphics core *on top of* Blood's existing zero-alloc packages (`math`, `color`, `image`, and later `audio`, `gpu`, `objc`, `abi`).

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
- [docs/ROADMAP.md](docs/ROADMAP.md) — milestones M0 → M5
- [pkg/jonlib/](pkg/jonlib/) — pure-Blood core types, 2D batcher, shapes, textures, bitmap + TrueType fonts, audio mixer, and headless software framebuffer (`caps: []`, zero FFI)
- [pkg/jonlib_mac/](pkg/jonlib_mac/) — macOS AppKit window, input, Metal 2D renderer, and CoreAudio `AudioQueue` bridge (composing on `abi` and `audio`)
- [examples/hello_frame/](examples/hello_frame/) — minimal runnable software-rendered frame demo
- [examples/hello_mac/](examples/hello_mac/) — interactive macOS Metal + CoreAudio window demo

## License

See [LICENSE](LICENSE).

---
title: Getting Started
description: Install Blood 0.0.22, verify the workspace, render your first deterministic headless frame, and launch a native window.
section: Start
order: 1
---

Fletch is pinned to **Blood `0.0.22`** in `workspace.blood`. Its simulation and rendering core (`pkg/fletch`) is strictly pure (`caps: []`, zero FFI), so you can build, test, and verify deterministic frames anywhere without a window server or GPU driver.

## Requirements

- **Blood `0.0.22`** installed under `~/.blood/bin` (export `PATH="$HOME/.blood/bin:$PATH"`).
- Native target SDKs only when building hardware backends (macOS Xcode/Metal, Linux Vulkan + `shaderc` + Wayland/X11, Windows MSVC/D3D11, or LLVM/LLD matching majors for Wasm32 release ThinLTO).

## Add Fletch to Your Project (`v0.1.0-alpha.5`)

Pin both the pure core (`caps: []`) and your target backend to a SemVer tag on GitHub Releases:

```sh
export PATH="$HOME/.blood/bin:$PATH"
blood new my_game && cd my_game

# Pure simulation + software rasterizer (caps: [], zero FFI)
blood pkg add github:jonathanperis/fletch@v0.1.0-alpha.5 --path pkg/fletch
blood pkg add math
blood pkg add image

# Pure Wasm32 WebGPU/WebGL2 library (caps: [], zero --allow-ffi)
blood pkg add github:jonathanperis/fletch@v0.1.0-alpha.5 --path pkg/fletch_web

# Optional native backend (macOS Metal + CoreAudio example)
blood pkg add github:jonathanperis/fletch@v0.1.0-alpha.5 --path pkg/fletch_mac --allow-ffi

blood pkg lock && blood pkg fetch
```

All 7 `pkg/*` manifests declare `version: "0.1.0-alpha.5"`, `caps: []`, and `test_caps: []` with zero `pkg/audio` dependency (`pkg/fletch_web` also carries zero `ffi:`). See [Backends & Wasm32](/fletch/docs/backends/) for Linux, Windows, iOS, Android, and Wasm32 host notes.

## Clone & Verify (Engine Repo)

```sh
export PATH="$HOME/.blood/bin:$PATH"
git clone https://github.com/jonathanperis/fletch
cd fletch

blood pkg fetch
blood check
blood lint pkg/ examples/
blood test --skip-tag display
blood run hello_frame.main
```

Expected `hello_frame.main` output:

```text
fletch hello_frame: 128x96 RGBA8 draws=3 verts=760 png=1080B fnv1a=14484642444526898942
```

> Always pass explicit paths to `blood lint pkg/ examples/` so the linter skips `.blood/pkgs/`.

## Workspace Layout

```text
workspace.blood      # pins toolchain: "0.0.22" and workspace members
pkg/fletch/          # pure-Blood core (caps: [], zero FFI)
pkg/fletch_mac/      # macOS AppKit, Metal, CoreAudio, GameController
pkg/fletch_ios/      # iOS UIKit, Metal, AudioQueue, GCController
pkg/fletch_linux/    # Linux Wayland/X11, Vulkan 1.0 + shaderc, Pulse/ALSA, evdev
pkg/fletch_android/  # Android ANativeWindow, Vulkan 1.0/1.1, AAudio, AInputEvent
pkg/fletch_win/      # Windows Win32, D3D11 (WARP fallback), WASAPI, XInput
pkg/fletch_web/      # pure zero-ffi Wasm32 library (0 imports) + WebGPU/WebGL2/AudioWorklet
examples/            # hello_frame, hello_mac, star_runner, showcase, fletch_web_demo, nebula_*, terra_*
site/                # Astro marketing & canonical framework documentation source of truth
```

## Your First Headless Frame

This simplified excerpt mirrors `examples/hello_frame/main.blood`:

```blood
namespace hello_frame

pub fn main() -> u8 needs { std.sys.Stdio } {
    try {
        let result = provide { fletch.Headless.Software(128u32, 96u32) } {
            fletch.clear_background(fletch.SLATE)

            let sprite_img = fletch.gen_image_checked(
                16u32, 16u32, 4u32, 4u32, fletch.WHITE, fletch.SKYBLUE
            )
            let sprite = fletch.load_texture_from_image(sprite_img)

            fletch.draw_circle(38, 44, 12.0f32, fletch.GOLD)
            fletch.draw_texture_pro(
                sprite,
                fletch.RectF { x: 0.0f32, y: 0.0f32, w: 16.0f32, h: 16.0f32 },
                fletch.RectF { x: 92.0f32, y: 44.0f32, w: 18.0f32, h: 18.0f32 },
                math.Vec2.new(9.0f32, 9.0f32),
                20.0f32,
                fletch.RAYWHITE,
            )
            fletch.draw_text("FLETCH", 8, 6, 8, fletch.RAYWHITE)

            (fletch.Headless.snapshot_image(), fletch.Headless.checksum())
        }
        let png = fletch.image_encode_png(result.0)?
        std.sys.Stdio.write_out("png=${png.len()}B fnv1a=${result.1}\n")?
        0u8
    } catch {
        image.Error.Malformed | image.Error.Unsupported | image.Error.PixelLimit { .. } => 1u8,
        std.sys.IoError { .. } => 1u8,
    }
}
```

## Switching to a Native Window

Swap the `provide` block from `Headless.Software` to `fletch_mac.Window` + `fletch_mac.CoreAudio` (or `fletch_linux` / `fletch_win`). The drawing and simulation code stays identical:

```blood
provide {
    fletch_mac.MacSys,
    fletch_mac.Window("Fletch App", 640u32, 480u32),
    fletch_mac.CoreAudio(48000u32, false),
} {
    while !fletch.window_should_close() {
        fletch_mac.poll_events()
        fletch_mac.begin_drawing()
        let dt = fletch.get_frame_time()
        fletch.clear_background(fletch.SLATE)
        fletch.draw_text("LIVE METAL", 16, 16, 16, fletch.RAYWHITE)
        fletch_mac.end_drawing()
    }
}
```

Run the interactive examples directly:

```sh
blood run hello_mac.main
blood run star_runner.main
blood run nebula_drift.main
blood run terra_bot.main
```

## Discovering Live APIs

Never guess signatures from old docs. Query the pinned compiler directly:

```sh
blood map --sig 'fletch.NavMesh3D.*'
blood show --docs fletch.Cloth3D.step
```

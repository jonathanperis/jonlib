---
title: Rendering & Shaders
description: Immediate-mode 2D batching, 3D PBR lighting, PCF shadows, IBL, GPU instancing, WGSL transpilation, PostFX, models, LOD, UI, and fonts.
section: Core Engine
order: 3
---

All rendering primitives live in `pkg/fletch` and produce identical command streams for `Headless.Software`, Metal, Vulkan, D3D11, WebGPU, and WebGL2.

## Immediate-Mode 2D (`batch.blood`, `shapes.blood`, `textures.blood`)

- **Zero-alloc batcher:** Packs `@repr(C)` 20-byte `Vertex2D` quads/triangles + index stream and `DrawCmd` headers. On macOS Metal, the zero-mutex 3-slot ring staging fast path pushes **250,000 bunnies (1M vertices/frame) in `9.93 ms` (`100 fps`)**.
- **Primitives & collisions:** Rectangles (rounded/outlined), circles/rings/sectors, polygons, Bezier curves, gradients, ellipses, 9-slice `NPatchInfo`, and 2D collision checks.
- **Camera2D:** `get_screen_to_world_2d` / `get_world_to_screen_2d` applied consistently across batcher and software rasterizer.
- **Textures:** Generational `TextureId` slotmap with `update_texture`, `update_texture_rec`, `TextureFilter` (incl. `Trilinear` + automatic mip regen on the 5 native GPU backends and CPU software backend), `TextureWrap`, and `pkg/noise` procedural generators.
- **Render targets:** Nested offscreen `RenderTextureId` targets — LDR `RGBA8` and linear HDR `RGBA16F` (`load_render_texture_hdr`, `render_texture_is_hdr`) with readable `Depth32F` textures (`render_texture_depth`), `4×` MSAA + hardware depth resolve on the 5 native GPU backends, `2×2` supersampled software resolve in `Headless.Software`, `BlendMode` (`Alpha`, `Additive`, `Multiply`, `Premultiplied`), and pixel-space `begin_scissor_mode`/`end_scissor_mode`.

## Focused 3D & PBR (`render3d.blood`, `camera.blood`, `frustum.blood`)

- **Camera3D & `camera.blood`:** Right-handed ZO `[0,1]` projections, `Free`/`Orbital`/`FirstPerson`/`ThirdPerson` modes with gimbal clamp, and screen-to-world ray picking.
- **4-light `LightRig`, `ExtraLights3D` & PBR:** `Directional`, `Point`, and `Spot` lights (4 core + 12 extra = 16 local lights via `set_extra_lights_3d`), `Material3D` (mapped from `pkg/materials.MatSpec`), `PbrMaterialMaps` (`normal_map`, `metallic_roughness_map`, `emissive_map`) using cotangent TBN and dedicated per-map samplers, plus `ShadingModel3D` (`.BlinnPhong`, `.PbrGgx`, `.ClaySss`), `Material3DExt` (clearcoat + wrap-SSS + specular), and `Fog3D` (distance + height fog via `set_fog_3d`, `eval_pbr_ggx_fog_batch` kernel `12/0` loop-proved).
- **Shadows, IBL & Instancing:** 3×3 PCF directional shadow maps (`begin_shadow_pass_3d`/`end_shadow_pass_3d`), 2-cascade CSM + PCSS soft shadows (`CsmShadowConfig`, `begin_shadow_cascade_3d`, `sample_shadow_csm_pcss`), trig-free procedural `Skybox3D` + hemisphere/reflection IBL, and 80B `Instance3D` hardware instancing (`draw_mesh_instanced_3d`).
- **Retained static GPU meshes (`GpuMeshId`):** Upload geometry once via `load_mesh_gpu(mesh)` and draw single or instanced transforms via `draw_mesh_gpu` / `draw_mesh_gpu_instanced` with `is_mesh_gpu_valid` / `unload_mesh_gpu` across all 7 backends (bounds checked by proved kernel `validate_gpu_mesh_indices` `3/0`; `256,000` static + `51,200` shadow = **`307,200` tris/frame in `1.18 ms` / `850 fps`** on Apple M1 Metal `--release`, `1.16×` faster than streaming).
- **Frustum culling:** ZO `[0,1]` Gribb-Hartmann `Frustum3D` with `fletch.cull_boxes` (`5/0` proved, `0.070 ms` per 10,000 AABBs).

## WGSL Shaders & Post-FX (`shader_bridge.blood`, `shader_cpu.blood`, `shader_transpile.blood`, `postfx.blood`)

Write fragment shaders once in WGSL using Blood's `pkg/shader`. Codegen is **lazy** per backend — unused emitters are stripped by LLVM ThinLTO (shrinking `nebula_drift_web.wasm` by `-226 KB`).

- **CPU (`Headless.Software`):** Bounded recursive-descent evaluator supporting `sample_tex(uv)`, `sample_depth(uv)`, and `sample_shadow(uv)` (`draw_shader_texture_depth`).
- **Metal / iOS:** Native MSL 3.x pipelines with transitive texture/sampler argument threading (`texture(2)`/`sampler(2)` for `sample_shadow`).
- **Vulkan / Android:** Pure-Blood transpiler emits GLSL 450 (`std140`, `binding=4` for `sample_shadow`) compiled via `shaderc`.
- **D3D11:** Pure-Blood transpiler emits HLSL SM 5.0 (`cbuffer` explicit padding, `t2`/`s2` for `sample_shadow`) compiled via `D3DCompile`.
- **Custom 3D WGSL Shaders (`shader3d.blood`):** Bind vertex/fragment shaders directly onto `Draw3D` meshes via `load_shader_3d_wgsl` / `begin_shader_mode_3d` / `end_shader_mode_3d` / `set_shader_3d_*` (`Shader3DId`, `288 B` `Shader3DSceneUniforms`, `Shader3DSlotMap`). Ships 3 presets (`SHADER_3D_WATER_WGSL`, `SHADER_3D_FOLIAGE_WIND_WGSL`, `SHADER_3D_CLAY_STRATA_WGSL`), CPU evaluation, and 5 lazy emitters (`emit_msl_3d`, `emit_glsl450_3d`, `emit_hlsl50_3d`, `emit_wgsl_3d`, `emit_glsl300_3d`) with cross-API clip/shadow parity.
- **15 built-in `PostFxKind` presets + depth/HDR diorama stack:** `Passthrough`, `Bloom`, `CrtScanline`, `ChromaticAberration`, `VignetteGrade`, `WaterRipple`, `EdgeDetect`, `AgxTonemap` (`agx_tonemap_buffer` kernel `18/0` loop-proved), `DualKawaseDown` / `DualKawaseUp` (plus `DualKawaseBloomChain`), `TiltShiftDof`, `SsaoContactShadow`, `VolumetricMist`, `CasSharpen` (AMD FidelityFX CAS), and `Ssr` (depth-aware Screen-Space Reflections) via `draw_postfx` / `draw_postfx_depth`. Output clamps automatically widen to `65504.0` RGB on HDR targets.
- **Color space, render state & anisotropy:** Explicit `TextureColorSpace` (`.Srgb`/`.Linear` + `load_texture_srgb`, `srgb_rgba8_to_linear_batch` `18/0`), unified Cook-Torrance GGX diffuse parity across all 7 backends, `RenderState3D` (`begin_render_state_3d`/`end_render_state_3d`: `depth_test`, `depth_write`, `cull_mode`, 3D/`Shader3D` `BlendMode`), `1x`-`16x` anisotropic filtering, in-place `update_mesh_gpu`, `KHR_materials_emissive_strength`, and `EXT_meshopt_compression` + KTX2 v2 compressed textures (`meshopt_reconstruct_vertex_plane` `8/0`).

## Models & QEM LOD (`model.blood`, `lod.blood`)

- **`.obj` & binary glTF 2.0 `.glb`:** Loads meshes, PBR texture maps, `KHR_materials_clearcoat` & `KHR_materials_specular` extensions, morph targets (up to 16/primitive), weights, skins, and animations with fuzz-tested bounds checks.
- **Garland-Heckbert QEM (`lod.blood`):** Position-welded crack-free UV-seam edge collapse (`simplify_mesh_3d`) with `f64` symmetric quadrics, link-condition + duplicate-face guards, boundary preservation planes, and area-weighted `f64` normals. `lod_accumulate_quadrics` is `19/0` loop-proved. `LodGroup3D.select_lod` applies step-by-step upgrade/downgrade hysteresis.

## Immediate-Mode UI & Typography (`ui.blood`, `ui_studio.blood`, `ttf.blood`, `text_layout.blood`)

- **Zero-global Studio UI kit:** `UiContext` + `UiStyle` (`dark`/`light`/`cyber`) with first-class `UiFontMode` (`Bitmap`, `Ttf`, `Sdf`, `SdfGpu`) binding, full UTF-8 text entry, Gamepad D-pad/Stick/`A`/`B`/`LB`/`RB` focus ring navigation, and modal focus trapping (`ui_begin_modal`/`ui_end_modal`). Core widgets (`ui_panel`, `ui_label`, `ui_progress_bar`, `ui_button`, `ui_checkbox`, `ui_slider_f32`, `ui_stepper_i32`, `ui_textbox`, nested `ui_begin_scroll`/`ui_end_scroll`) pair with Studio widgets: `ui_dropdown`, `ui_tabs`, `ui_split_pane`, `ui_context_menu_trigger`/`ui_context_menu`, `ui_tooltip`/`ui_draw_pending_tooltip`, `ui_color_picker`, `ui_multiline_textbox`/`ui_multiline_textbox_clipboard` (`Ctrl/Cmd+C/X/V/A`), `ui_virtual_list` (`ui_compute_virtual_row_rects` kernel `5/0` proved, **`14.8 ns`/pass** over 100k rows), and `ui_outline_row`.
- **Typography:** Embedded 8×8 bitmap font, pure-Blood TrueType parser with 4×4 supersampled rasterization, strict UTF-8 decoder, multi-page & SDF atlases (`draw_text_sdf`), `FontStack` fallback, OpenType `GSUB` ligatures & `GPOS` kerning, combining-mark clustering, lightweight visual bidi + RTL bracket mirroring, word wrap, and `Left`/`Center`/`Right`/`Justify` alignment.

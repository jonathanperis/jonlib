# Third-party notices

Jonlib is an independent library written in Bend 2, inspired by raylib's design.
It is not affiliated with or endorsed by raylib or Bend's maintainers.
Jonmath is its separately importable mathematical module, adapting `raymath.h`.
Project-owned module names use the `ray*` → `jon*` convention; upstream names here
identify the original sources and their required attribution.

## raylib

- Author: Ramon Santamaria (@raysan5) and contributors.
- Version: 6.2, commit `02566453880e06bec97f5b8160fa6fe1e98397ca` (the pin).
  Jonlib was first adapted from 6.0 (commit
  `dbc56a87da87d973a9c5baa4e7438a9d20121d28`) and follows 6.2 since; code
  that 6.2 left unchanged is the same in both releases.
- Source: <https://github.com/raysan5/raylib>.
- License: zlib; retained verbatim in [LICENSES/raylib.txt](LICENSES/raylib.txt).
- Adaptations: the rectangle clipping/degenerate behavior, midpoint-circle,
  fixed-point line and edge-stepped triangle rasterization, and image
  compositing/integer alpha-blending, crop/extraction and fixed-point nearest
  resize algorithms in `jonlib.bend` are
  translated/adapted from `src/rtextures.c`, with Bend ownership and bounded
  recursion. These are modified implementations, not original raylib source.
- Subsequent adaptations include scaled/fractional image composition, vector
  drawing wrappers, outlines, thick lines, fan/strip and vertex-colored triangles,
  color/alpha transforms, checkerboards and quarter-turn rotations from
  `rtextures.c`. The scalar/vector/matrix/quaternion adaptations from `raymath.h`
  are implemented in `jonmath.bend` and shared with Jonlib through imports.
  Their scoped contracts and reference evidence are recorded in `docs/`.
- Pure collision queries in `jonlib.bend` and spline formulas in `src/spline.bend`
  adapt the same release's `rshapes.c`.
  Sphere/box predicates adapt `rmodels.c`; vector/matrix/quaternion operations adapt `raymath.h`.
  The `Camera.*` queries in `jonlib.bend` and `src/camera_span.bend` adapt
  `rcamera.h` and the camera/screen-space functions of `rcore.c`
  (copyright Christoph Wagner and Ramon Santamaria; zlib).
  General bilinear rotation, power-of-two canvases and channel extraction adapt
  `rtextures.c`; these remain modified Bend implementations with explicit profiles.
  `src/image_code.bend` adapts `ExportImageAsCode`, retaining the generated
  upstream banner and credits for exact text parity.
  `Surface.write_image` adapts `ExportImage` suffix selection from `rtextures.c`
  and `IsFileExtension`/`GetFileExtension` from `rcore.c`, using Bend-owned
  error results and the existing closed-handle file writers.
  `Image.Formatted.to_qoi` / `write_qoi` additionally adapt the QOI-specific
  original-format RGB888/RGBA8888 export gate from `rtextures.c`, with integer
  channel packing, retained unsupported owners and typed closed-handle IO.
  `Files.*` in `jonlib.bend` adapts the `rcore.c` path and file-data utilities;
  `src/image_code.bend` also retains the `ExportDataAsCode` banner/credits.
  `src/text.bend` (with `Text.*`, `Codepoint.*` and `UTF8.*` in `jonlib.bend`)
  adapts the text strings management and UTF-8 codepoint functions of
  `rtext.c`, keeping its static-buffer limits and returning owned values.
  `tools/text_probe.py` compiles those pinned rtext.c functions unaltered as a
  reference control.
  `src/fonts.bend` (with `Font.*`, `Draw.text*` and `Draw.fps` in
  `jonlib.bend`) adapts `rtext.c`'s `LoadFontDefault` glyph table (its
  `charsWidth` values unchanged), `LoadFontFromImage`, `GetGlyphIndex`, the
  text measurement and drawing functions and `DrawFPS`, and `rtextures.c`'s
  `ImageText*`/`ImageDrawText*`; `tools/font_probe.py` compiles `DrawFPS`'s
  pinned body unaltered (with `GetFPS()` replaced by a parameter) as a
  reference control.
  `src/input.bend`, `src/gestures.bend`, `src/automation.bend` and
  `src/core_state.bend` (with `Core.*`, `Input.*`, `Gestures.*` and
  `AutomationEventList.*` in `jonlib.bend`) adapt `CORE.Input`, automation
  events, frame timing and `GetFPS` from `rcore.c`, `PollInputEvents` and the
  cursor functions from `src/platforms/rcore_memory.c`, the key/char callbacks
  from `src/platforms/rcore_desktop_glfw.c`, and the gesture state machine of
  `src/rgestures.h` (copyright Ramon Santamaria and contributors; zlib), with
  explicit state and clock arguments. The desktop driver (`Desktop.*`,
  `Core.end_drawing_desktop` in `jonlib.bend`, the desktop polling of
  `src/input.bend` and `src/core_state.bend`) adapts `PollInputEvents` and the
  key, mouse button and cursor position callbacks of
  `src/platforms/rcore_desktop_glfw.c` (same author and license); the programs
  under `examples/` (`core_basic_window`, `core_input_keys`,
  `core_input_mouse`, `core_2d_camera`, `shapes_logo_raylib`,
  `textures_logo_raylib`, `shapes_basic_shapes`) are altered Bend ports of the
  raylib examples of the same names (copyright Ramon Santamaria; zlib/libpng).
  `src/dds.bend` adapts `rl_load_dds_from_memory` and `get_pixel_data_size`
  from `src/external/rltexgpu.h` (same author and zlib license) for DDS files,
  including DXT blocks and mipmap chains;   `src/gputex.bend` adapts the same
  file's `rl_load_ktx_from_memory`, `rl_load_pkm_from_memory`,
  `rl_load_pvr_from_memory` and `rl_load_astc_from_memory`. KTX and PVR report
  the header mip count and keep the first level raylib copies; PKM and ASTC
  are one level. `Surface.to_ktx` in `jonlib.bend` adapts `rl_save_ktx` from
  the same file: the 64-byte header and the file prefix of the allocated
  length. It does not copy past that allocation.
  `Image.Formatted.decode_pnm` adapts `LoadImageFromMemory`'s PNM component-to-format
  selection from `rtextures.c`, preserving grayscale/RGB888 in owned Bend storage.
  `Image.Formatted.decode_png` adapts the same source's lines 461–471 for native
  component-to-format 1/2/4/7 selection and implicit single-mip owned storage.
  Owned mipmap-chain generation in `jonlib.bend` adapts `ImageMipmaps` from
  `rtextures.c`, preserving sequential default resampling and dimension order.
  `src/blur.bend` adapts `ImageBlurGaussian` from the same source, retaining its
  sliding-window order, default iteration count and per-pass byte quantization.
  `src/convolution.bend` adapts `ImageKernelConvolution`, preserving flattened
  indexing and accumulation order while rejecting undefined alpha casts.
  `src/base64.bend` adapts the Base64 utilities in `rcore.c`, retaining native
  alphabet/padding and size conventions within the declared input profile.
  `src/checksum.bend` adapts `ComputeMD5` from `rcore.c`, retaining its constants,
  round order, padding and little-endian word layout. The CRC32 utility reuses
  the existing PNG recurrence with the reference initial/final complements.
  `src/sha.bend` adapts the same source's `ComputeSHA1` and `ComputeSHA256`,
  including the pinned SHA-256 padding-size behavior.
  `src/cellular.bend` also adapts `GenImageCellular`, retaining seed order and
  quantization while selecting capped integer squared distances before square root.
  `src/dither.bend` adapts the same source's Floyd-Steinberg dithering and raw
  16-bit packing; pixel-data sizing retains the pinned format table and edge rules.
  `src/formats.bend` adapts byte/integer `ImageFormat` and normalized pixel loading
  from the same pinned source, with owned logical-word storage and explicit byte export.
  `src/mesh.bend`, `src/shapes3d.bend` and the "Models" section of
  `jonlib.bend` adapt `rmodels.c`'s mesh generators (GenMeshPoly, Plane,
  Cube, Heightmap, Cubicmap), GenMeshTangents, GetMeshBoundingBox, the
  ExportMesh/ExportMeshAsCode text (retaining the generated upstream banners
  and credits for exact text parity), GetRayCollisionMesh,
  GetModelBoundingBox, the 3D shape drawing functions and `rcore.c`'s
  BeginMode3D/EndMode3D; `src/par_shapes.bend` adapts par_shapes (below).
  `src/mesh_draw.bend` and the same section adapt DrawMesh (its OpenGL 1.1
  branch), DrawModel(Ex), DrawModelWires(Ex), DrawBillboard(Rec, Pro), the
  material functions (LoadMaterialDefault, IsMaterialValid, UnloadMaterial,
  SetMaterialTexture, SetModelMeshMaterial, IsModelValid) and LoadModel,
  LoadOBJ, ProcessMaterialsOBJ and LoadMaterials; `src/obj.bend` adapts
  tinyobj_loader_c (below). `src/iqm.bend` adapts `rmodels.c`'s LoadIQM and
  LoadModelAnimationsIQM (Inter-Quake Model files), `src/vox.bend` its
  LoadVOX over vox_loader (below) and `src/m3d.bend` its LoadM3D and
  LoadModelAnimationsM3D over m3d.h (below).
- Reference testing: `tools/conformance.py` builds a separate raylib executable
  from a locally supplied checkout. Raylib is not linked into the Jonlib runner.
- API documentation: `api/reference.json`, generated `api/ledger.json` and
  `docs/api/` contain extracted/adapted declarations, fields and constant values
  from the pinned `raylib.h`, `raymath.h`, `rlgl.h`, `rcamera.h`, `rgestures.h`
  and `config.h`. These are Jonlib planning documents, not original upstream
  headers. Upstream authorship and the zlib notice above apply to those excerpts.

## stb_image_resize2

- Version 2.18, as vendored by the pinned raylib commit above; header authors
  Jeff Roberts (v2) and Jorge L Rodriguez; MIT notice copyright Sean Barrett.
- Source: <https://github.com/nothings/stb> and raylib's
  `src/external/stb_image_resize2.h` at the pinned revision.
- Jonlib selects the MIT alternative. The complete upstream dual-license notice
  is retained in [LICENSES/stb_image_resize2.txt](LICENSES/stb_image_resize2.txt).
- `src/resample.bend` adapts the default filters, rational phases, coefficient
  normalization/folding/packing, alpha pipeline, operation order and pass-cost
  table to owned Bend values. These are altered implementations. Original
  Jonlib code, including `src/resize_numeric.bend`, remains under zlib.
- `tools/resize_conformance.py` inserts observation-only logging into a local
  diagnostic copy of the pinned header. Kernel and whole-image reference probes
  additionally execute the unmodified upstream header and raylib library.

## stb_truetype and stb_rect_pack

- stb_truetype.h v1.26 and stb_rect_pack.h v1.01 by Sean Barrett and
  contributors, as vendored by the pinned raylib commit above in
  `src/external/`. Source: <https://github.com/nothings/stb>.
- Jonlib selects the MIT alternative; the complete dual-license notice is
  retained in [LICENSES/stb_truetype.txt](LICENSES/stb_truetype.txt).
- `src/truetype.bend` is an altered Bend adaptation of stb_truetype's font
  initialization, cmap lookup (formats 0, 4, 6, 12, 13), TrueType glyph
  shapes (simple and composite), metrics, curve flattening, edge sort,
  version-2 antialiasing rasterizer and line-only signed distance fields,
  with every read bounds-checked and undefined behavior refused.
  `src/font_data.bend` adapts stb_rect_pack's skyline bottom-left packer
  together with raylib's `LoadFontData`, `GenImageFontAtlas`,
  `LoadFontDataBDF` and `LoadBMFont` from `rtext.c` (zlib, above).
- `tools/ttf_probe.py` links the unmodified headers only through the pinned
  raylib reference library; no stb code is linked into the Bend candidate.

## FreeBSD qsort and heapsort (Apple Libc)

`src/font_data.bend` reproduces the order Apple's C library `qsort` gives
stb_rect_pack's rectangles by adapting the FreeBSD `qsort.c` and
`heapsort.c` algorithms as Apple's Libc ships them
(<https://github.com/apple-oss-distributions/Libc>, `stdlib/FreeBSD/`):
the introsort depth limit, pseudomedian selection, three-way partition,
bounded insertion sort and heapsort fallback. These are altered Bend
implementations; the BSD notices (copyright The Regents of the University of
California) are retained in [LICENSES/freebsd-sort.txt](LICENSES/freebsd-sort.txt).

## Test fonts

`tools/ttf_fonts.py` generates every TrueType font the `ttf` gate builds; the
gate also reads `anonymous_pro_bold.ttf` (Mark Simonson) and
`DotGothic16-Regular.ttf` (The DotGothic16 Project Authors), both under the
SIL Open Font License, in place from the pinned raylib checkout's
`examples/text/resources/` (see its `LICENSE.md`). No font file is
redistributed by Jonlib.

## raygui

`jongui.bend` is an altered Bend adaptation of raygui v5.1-dev
(`RAYGUI_VERSION` 5.1) by Ramon Santamaria (@raysan5), as raylib 6.2 ships
it beside its examples (`examples/*/raygui.h`, the same file in every
directory). zlib/libpng; the notice is retained in
[LICENSES/raygui.txt](LICENSES/raygui.txt). The delivered controls and their
gaps are in [docs/GUI.md](docs/GUI.md) and `api/jongui.json`.
`src/gui_icons.bend` is raygui's icon set (the `guiIcons` table: 512 icons of
16x16 bits), generated from the pinned checkout by `tools/gui_icons.py` and
marked as such; the `gui-icons` gate compares it with every copy of raygui.h
there. No raygui file is redistributed: the probes compile the pinned
checkout's copy with each example.

## reasings

`joneasings.bend` is an altered Bend adaptation of `reasings.h` by Ramon
Santamaria (@raysan5), after Robert Penner's easing equations, as pinned
raylib 6.2 ships it beside its examples (`examples/shapes/reasings.h`, the
same file as `examples/text/reasings.h` and as raylib 6.0's). reasings.h is
zlib/libpng, Copyright (c) 2015-2024 Ramon Santamaria; Robert Penner's
equations are under the BSD License, Copyright (c) 2001 Robert Penner. Both
notices are retained verbatim in [LICENSES/reasings.txt](LICENSES/reasings.txt).
No reasings file is redistributed: the probes compile the pinned checkout's
copy.

## rlights

`jonlights.bend` is an altered Bend adaptation of `rlights.h` by Victor Fisac
(@victorfisac) and Ramon Santamaria (@raysan5), as pinned raylib 6.2 ships it
beside its examples (`examples/shaders/rlights.h` and
`examples/models/rlights.h`, the same file, unchanged since raylib 6.0).
zlib/libpng, Copyright (c) 2017-2024 Victor Fisac and Ramon Santamaria; the
notice is retained verbatim in [LICENSES/rlights.txt](LICENSES/rlights.txt).
No rlights file is redistributed: the probes compile the pinned checkout's
copy.

## Example assets

`examples/textures_logo_raylib.bend` and the `examples` gate read
`raylib_logo.png` in place from the pinned raylib checkout's
`examples/textures/resources/` (the raylib logo, by Ramon Santamaria; its
`LICENSE.md` does not list it). No image file is redistributed by Jonlib.

## sdefl

- Author: Micha Mettke, copyright 2020-2023.
- Source: `src/external/sdefl.h` at the pinned raylib revision.
- Jonlib selects the MIT alternative, retained in [LICENSES/sdefl.txt](LICENSES/sdefl.txt).
- `src/sdeflate_huffman.bend` is an altered Bend adaptation of the native
  canonical-Huffman construction, with owned arrays and equivalent packed-key
  sorting. `src/sdeflate_lz.bend` adapts quality-8 hash-chain parsing, lazy matches,
  sequences and frequencies; `src/sdeflate.bend` adapts precode generation,
  dynamic/stored selection and raw block emission to owned Bend values.
- `tools/sdeflate_probe.py` adds observation-only hooks to a task-local header
  copy. Its complete compressed output must match actual linked `CompressData`
  before sequence/frequency observations are used as parity evidence.

## QOI

`src/qoi.bend` is an altered Bend adaptation of the codec in raylib's pinned
`src/external/qoi.h`, by Dominic Szablewski. It uses owned arrays and immutable
input bytes, bounds allocations to the checked image profile, normalizes RGB
to RGBA8 for Surface callers and preserves RGB888/RGBA8888 for formatted callers.
Its channel-aware encoder preserves native RGB/RGBA headers and opcode rules;
Surface encoding retains a four-channel header. The formatted adapter rejects
unsupported original formats, canonicalizes RGB alpha to opaque and emits
colorspace zero. Malformed streams are reported explicitly. QOI's MIT notice and license
are retained in [LICENSES/qoi.txt](LICENSES/qoi.txt). The standalone C implementation
is used only by reference tooling; it is not linked into Jonlib's implementation.

## PEP

`src/pep.bend` is an altered Bend adaptation of the codec in raylib's pinned
`src/external/pep.h`, by ENDESGA (2026, CC0). It uses owned arrays, bounds a
file to 65536 bytes and an image to 4096 pixels, and keeps the decompressed
pixel list with the caller. raylib's loader frees that buffer after publishing
it; this port does not. The CC0 notice is retained in
[LICENSES/pep.txt](LICENSES/pep.txt). The C header is used only by reference
tooling; it is not linked into Jonlib's implementation.

## stb_image and stb_image_write

`src/bmp.bend`, `src/tga.bend`, `src/pnm.bend`, `src/png.bend`, `src/psd.bend`,
`src/pic.bend`, `src/gif.bend`, `src/gif_lzw.bend`, `src/gif_animation.bend`,
`src/hdr.bend`, `src/jpeg.bend` and `src/jpeg_write.bend` are altered, bounded Bend
adaptations of the BMP/TGA readers and writers, the PNM/PNG/PSD/PIC/GIF/HDR/JPEG readers
and the JPEG writer
in pinned raylib's `src/external/stb_image.h` and `stb_image_write.h`, by Sean
Barrett and contributors. Jonlib selects their MIT alternative, retained in
[LICENSES/stb-image.txt](LICENSES/stb-image.txt). It uses owned arrays and explicit
byte validation, preserves the exercised native pixel/export rules, and rejects
unsupported or truncated inputs. The native headers are used only by reference
tooling; no stb implementation is linked into the Bend candidate.
`src/jpeg_write.bend` adapts `stbi_write_jpg_core` at quality 90 (4:2:0, scaled
quality 20). That function is Jon Olick's public-domain `jo_jpeg`.
The formatted TGA channel-aware writer adapts `stb_image_write.h` lines 532–603
and the raylib `ExportImage`/`LoadImageColors` routing, retaining its row-bounded
RLE scan and component ordering in owned Bend arrays.
The formatted TGA memory adapter preserves the altered reader's checked rules,
adapting `stb_image.h` lines 5739–5753 and 5905–5922 for native output channels.
Indexed output uses palette depth independently of input index width; integer
packing retains native gray/gray-alpha/expanded RGB/RGBA output.
The formatted BMP memory adapter preserves the altered reader's checked rules,
adapting `stb_image.h` lines 5422–5443, 5482–5515, 5584–5591, 5707–5710 and
5728–5730 with raylib `rtextures.c` lines 461–471. Effective alpha-mask layout
retains native RGB/RGBA metadata independently of source bit depth or alpha
repair; integer packing preserves exact component bytes in owned Bend arrays.
The PNM formatted-memory adapter retains the altered `src/pnm.bend` reader's
checked header/byte/size rules and little-endian 16-to-8-bit reduction, adapting
`stb_image.h`'s `stbi__pnm_load` and `stbi__convert_16_to_8` behavior with integer
packing. It preserves native grayscale/RGB888 output rather than source depth.
The PNG formatted-memory adapter retains the altered `src/png.bend` reader's
checked domain, adapting `stb_image.h` lines 5119–5234 and 5284–5286 for native
component metadata, structural tRNS promotion and sticky palette channels across
later PLTE. Lines 1190–1203 and 1260–1273 supply final 16-to-8-bit high-byte
reduction after full-width transparency comparison; lines 4993–4994 and
5222–5223 retain the disabled CgBI conversion defaults. Integer packing exposes
exact grayscale/gray-alpha/RGB/RGBA bytes in owned Bend storage.
`tools/png_format_probe.py` executes the pinned unmodified reader only as an
independent native reference; its admission checks and observation protocol do
not link native PNG code into the Bend implementation.
The PIC formatted-memory adapter retains the altered `src/pic.bend` reader's
checked domain, adapting `stb_image.h` lines 6390–6416 and 6500–6538 with raylib
`rtextures.c` lines 461–471. The union of every validated packet channel mask
retains native RGB/RGBA metadata independently of output opacity or selected
input-sample totals. Integer repacking reuses owned Bend storage. The unmodified
native reader is only a reference; independently admitted complete inputs avoid
its failed-decode null-source conversion path.
The dedicated PIC file adapter reuses that unchanged checked decoder through
the existing bounded Base IO reader. Its file reference tooling additionally
anchors unmodified raylib `rtextures.c` file dispatch and `rcore.c` reads/token
selection; no native code is linked into the Bend implementation.
The upstream Softimage PIC reader credits Tom Seddon.
The upstream GIF reader credits Jean-Marc Lienher, with simplification by stb.
The upstream Radiance RGBE HDR reader credits Nicolas Schulz.

`src/inflate.bend` adapts the canonical DEFLATE decoding rules from the same
stb header to bounded owned output and tail-recursive extraction. Its raw API
also retains the observed empty-stored-block completion rule of raylib's
`DecompressData`. Native sinfl, stb and zlib are reference tooling only.

`src/png_encode.bend` and `src/deflate.bend` adapt the default PNG filter heuristic,
quality-8 zlib compressor, stored fallback and checksums from the same pinned
`stb_image_write.h`, with owned Bend input/dictionary arrays and byte lists.
The retained stb MIT notice applies to these altered implementations too.

## dr_wav

`src/wav.bend` and `src/wav_adpcm.bend` are altered Bend adaptations of
`drwav_init_memory` (container detection and the RIFF, RIFX, Wave64, RF64 and
AIFF/AIFC chunk walks, including `drwav_aiff_extented_to_s64`) and
`drwav_read_pcm_frames_s16` (PCM, 32- and 64-bit float, a-law, mu-law, MS
ADPCM and IMA ADPCM, including dr_wav's conversion, coefficient, adaptation,
index and step tables) from pinned raylib's `src/external/dr_wav.h` by David
Reid, and `Wave.to_wav` reproduces its RIFF writer's header. dr_wav is
public domain or MIT No Attribution; Jonlib uses the MIT-0 alternative,
retained in [LICENSES/dr_wav.txt](LICENSES/dr_wav.txt).
`Wave.*` in `jonlib.bend` adapts the Wave functions of raylib's `raudio.c`.

## dr_mp3 and minimp3

`src/mp3.bend` is an altered Bend adaptation of pinned raylib's
`src/external/dr_mp3.h` (dr_mp3 v0.7.4 by David Reid, whose decoder is
minimp3 by lieff): the frame header functions (`drmp3_hdr_*`), the search
for a frame (`drmp3d_match_frame`, `drmp3d_find_frame`), Layer III's side
information and bit reservoir (`drmp3_L3_read_side_info`,
`drmp3_L3_restore_reservoir`, `drmp3_L3_save_reservoir`), `drmp3_init`'s
tags (ID3v1, APE, ID3v2, the Xing/Info frame with LAME's delay and padding),
the buffered frame loop (`drmp3_decode_next_frame_ex__callbacks`) and the
frame count (`drmp3_get_pcm_frame_count`), with their bit rate tables.
`src/mp3_layer3.bend` adapts Layer III's scalefactors
(`drmp3_L3_read_scalefactors`, `drmp3_L3_ldexp_q2`,
`drmp3_L3_decode_scalefactors`), its Huffman-coded values
(`drmp3_L3_pow_43`, `drmp3_L3_huffman`), its stereo step
(`drmp3_L3_midside_stereo`, `drmp3_L3_intensity_stereo`,
`drmp3_L3_stereo_top_band`, `drmp3_L3_stereo_process`,
`drmp3_L3_intensity_stereo_band`), the first half of its filter bank
(`drmp3_L3_reorder`, `drmp3_L3_antialias`, `drmp3_L3_dct3_9`,
`drmp3_L3_imdct36`, `drmp3_L3_idct3`, `drmp3_L3_imdct12`,
`drmp3_L3_imdct_short`, `drmp3_L3_change_sign`, `drmp3_L3_imdct_gr`), the
synthesis filter (`drmp3d_DCT_II`, `drmp3d_synth_pair`, `drmp3d_synth`,
`drmp3d_synth_granule`, `drmp3d_scale_pcm`, in the SSE branches' order)
and the frame around them (`drmp3dec_decode_frame`). `src/mp3_layer12.bend`
adapts Layers I and II (`drmp3_L12_subband_alloc_table`,
`drmp3_L12_read_scale_info`, `drmp3_L12_read_scalefactors`,
`drmp3_L12_dequantize_granule`, `drmp3_L12_apply_scf_384`, with
`g_bitalloc_code_tab` and `g_deq_L12`). `src/mp3_stream.bend`
adapts the stream's reading and seeking
(`drmp3_decode_next_frame_ex__callbacks` with its samples,
`drmp3_read_pcm_frames_raw`, `drmp3_read_pcm_frames_s16`,
`drmp3_read_pcm_frames_f32`, `drmp3_s16_to_f32`,
`drmp3__full_read_and_close_f32`, `drmp3_reset`,
`drmp3_seek_to_start_of_stream`, `drmp3_seek_to_pcm_frame` and its brute
force, `drmp3_get_mp3_and_pcm_frame_count`). `src/mp3_tables.bend` is the
header's constant tables (scalefactor bands and partitions, `g_drmp3_pow43`, the
Huffman tables, `g_pan`, `g_aa`, `g_twid9`, `g_twid3`, `g_mdct_window`,
`g_sec`, `g_win`, and the float literals of `drmp3_L3_dct3_9` and
`drmp3d_DCT_II`), generated from its text by `tools/mp3_tables.py`. dr_mp3 is public domain or MIT No Attribution;
Jonlib uses the MIT-0 alternative, retained with minimp3's CC0 notice in
[LICENSES/dr_mp3.txt](LICENSES/dr_mp3.txt).

## miniaudio

`src/convert.bend`, `src/resampler.bend` and `src/lowpass.bend` are altered
Bend adaptations of the paths raylib's `WaveFormat` reaches through
`ma_convert_frames` in pinned raylib's `src/external/miniaudio.h` (miniaudio
v0.11.25 by David Reid; these paths are unchanged since v0.11.24, raylib 6.0's): `ma_data_converter` path selection, the u8/s16/f32
`ma_pcm_*` conversions, `ma_channel_converter` with the default channel maps
and rectangular weights, and `ma_linear_resampler` with its order-4
`ma_lpf`/`ma_biquad` low-pass filter. The filter coefficients use Jonlib's own
fixed-point sine bracket instead of libm `sin`. `src/mixer.bend` adapts the
same resampler as a stream, as raudio's audio buffers run it
(`ma_linear_resampler_process_pcm_frames_f32`, `ma_linear_resampler_set_rate`
and the first-order `ma_lpf1` a data converter's resampler has; its
coefficient uses a fixed-point bracket of `exp` in `src/lowpass.bend`),
under raudio.c's reading and mixing of a static buffer (`AudioDevice.*` and
`Sound.*` in `jonlib.bend` adapt raudio.c's device and Sound functions).
miniaudio is public domain or MIT No Attribution; Jonlib uses the MIT-0
alternative, retained in [LICENSES/miniaudio.txt](LICENSES/miniaudio.txt).

## msf_gif

`src/msf_gif.bend` is an altered Bend adaptation of `msf_gif_begin`,
`msf_gif_frame` and `msf_gif_end` (frame cooking with its ordered dither,
the local palette and the LZW writer) from msf_gif.h 2.2 by Miles Fogle, as
pinned raylib ships it beside its examples (`examples/core/msf_gif.h`). It
follows the header's scalar loop with the library's defaults and refuses
the frames the C code writes past its buffer. msf_gif is MIT or public
domain; Jonlib uses the MIT alternative, retained with its notice in
[LICENSES/msf_gif.txt](LICENSES/msf_gif.txt).

## stb_vorbis

`src/vorbis_codebook.bend`, `src/vorbis_ogg.bend`,
`src/vorbis_setup.bend` and `src/vorbis_maps.bend` are altered Bend
adaptations of parts of stb_vorbis v1.22 by Sean Barrett and contributors,
as pinned raylib vendors it in `src/external/stb_vorbis.c`. The third and
the fourth are `start_decoder`'s reading of the three headers (the
identification and comment headers; the setup header's codebooks with
their lookups, its floors with `point_compare`'s order and `neighbors`,
its residues, mappings and modes). `src/vorbis_tables.bend` is
`init_blocksize`'s tables (`compute_twiddle_factors`, `compute_window`,
`compute_bitreverse`); their sines and cosines are Jonmath's binary64 ones,
which the LGPL module below provides. `src/vorbis_decode.bend` is the
decoding of a codebook's symbols and vectors (the `DECODE_RAW` and `DECODE`
macros, `codebook_decode_scalar_raw`, `codebook_decode_start`,
`codebook_decode`, `codebook_decode_step`). `src/vorbis_mdct.bend` is
`inverse_mdct` with its loops, and `src/vorbis_residue.bend` is
`decode_residue`, `residue_decode` and
`codebook_decode_deinterleave_repeat`. `src/vorbis_floor.bend` is
`do_floor` and `draw_line`, and `src/vorbis_db.bend` is stb_vorbis's
`inverse_db_table` (the Vorbis I specification's), generated from the
source's text by `tools/vorbis_db_table.py`. `src/vorbis_packet.bend` is
`vorbis_decode_packet` (`vorbis_decode_initial`,
`vorbis_decode_packet_rest` and `predict_point`), and
`src/vorbis_frame.bend` is `get_window`, `vorbis_finish_frame`,
`vorbis_pump_first_frame`, `stb_vorbis_open_memory`,
`stb_vorbis_get_frame_float` and
`stb_vorbis_get_samples_short_interleaved` with
`convert_channels_short_interleaved` and `FAST_SCALED_FLOAT_TO_INT`.
`src/vorbis_length.bend` is `stb_vorbis_stream_length_in_samples` with
`vorbis_find_page`, `crc32_init` and `crc32_update`. The second is
how the decoder reads its data: bytes (`get8`, `get32`, `getn`, `skip`,
`set_file_offset`), Ogg
pages (`capture_pattern`, `start_page_no_capturepattern`, `start_page`),
packets (`start_packet`, `maybe_start_packet`, `next_segment`,
`get8_packet_raw`, `get8_packet`, `get32_packet`, `flush_packet`) and bits
(`get_bits`, `prep_huffman`). The first is the codebook builders: `compute_codewords`,
`compute_sorted_huffman`, `compute_accelerated_huffman`, `ilog`,
`bit_reverse`, `float32_unpack` and `lookup1_values` (answered by integer
arithmetic where stb_vorbis's float estimate is sure). They are the first
parts of an Ogg Vorbis decoder, which is behind Jonlib's waves and sounds
(`Wave.decode_for`) and not yet behind its music.
`tools/vorbis_codebook_probe.py`, `tools/vorbis_ogg_probe.py`,
`tools/vorbis_setup_probe.py`, `tools/vorbis_tables_probe.py`,
`tools/vorbis_decode_probe.py`, `tools/vorbis_mdct_probe.py`,
`tools/vorbis_residue_probe.py`, `tools/vorbis_floor_probe.py`,
`tools/vorbis_packet_probe.py`, `tools/vorbis_frame_probe.py`,
`tools/vorbis_length_probe.py` and
`tools/reference/stb_vorbis_lookup1/exhaustive.c` (and
`tools/vorbis_wave_probe.py`, through raylib's `raudio.c`) include the unmodified
file in their reference programs only; no stb code is linked into the Bend
candidate. stb_vorbis is MIT or public domain; Jonlib uses the MIT
alternative, retained with its notice in
[LICENSES/stb_vorbis.txt](LICENSES/stb_vorbis.txt).


## jar_xm

`src/xm_module.bend`, `src/xm_pitch.bend`, `src/xm_sample.bend`,
`src/xm_player.bend` and `src/xm_mixer.bend` are altered Bend adaptations
of parts of jar_xm.h
v0.3.1 (libxm by Romain "Artefact2" Dalmaso with Dan Spencer, repackaged by
Joshua Adam Reisenauer, with later changes by m4ntr0n1c), as pinned raylib
vendors it in `src/external/jar_xm.h`: the reading of a module
(`jar_xm_create_context_safe`, `jar_xm_check_sanity_preload`,
`jar_xm_get_memory_needed_for_context`, `jar_xm_load_module` and
`jar_xm_check_sanity_postload`). `src/xm_pitch.bend` is its periods and
frequencies (`jar_xm_linear_period`, `jar_xm_linear_frequency`,
`jar_xm_amiga_period`, `jar_xm_amiga_frequency`, `jar_xm_period`,
`jar_xm_frequency`), `jar_xm_waveform`, `jar_xm_envelope_lerp` and
`jar_xm_envelope_tick`, and `src/xm_sample.bend` is
`jar_xm_next_of_sample`. `src/xm_player.bend` is the player's rows and
ticks (`jar_xm_row`, `jar_xm_tick`, `jar_xm_handle_note_and_instrument`,
`jar_xm_trigger_note`, `jar_xm_envelopes`, the vibrato, tremolo, arpeggio
and slide functions), `jar_xm_reset` and `jar_xm_get_remaining_samples`,
and `src/xm_mixer.bend` is `jar_xm_mixdown` and
`jar_xm_generate_samples`. `tools/xm_module_probe.py`,
`tools/xm_pitch_probe.py`, `tools/xm_sample_probe.py`,
`tools/xm_player_probe.py` and `tools/xm_mixer_probe.py` include the
unmodified file in their reference programs only, and
`tools/xm_music_probe.py` has it as raudio.c includes it; no jar_xm code
is linked into the Bend candidate. jar_xm is under the WTFPL, version 2, retained
with its notice in [LICENSES/jar_xm.txt](LICENSES/jar_xm.txt).

## jar_mod

`src/mod.bend` is an altered Bend adaptation of jar_mod.h v0.01 (Jean-Francois
DEL NERO's HxCMOD, adapted by Joshua Adam Reisenauer), as pinned raylib
vendors it in `src/external/jar_mod.h`: its period table (`jar_mod_init`),
`jar_mod_load`, `getnote`, `worknote`, `workeffect`, `jar_mod_fillbuffer`
and `jar_mod_max_samples`. `tools/mod_probe.py` includes the unmodified file
in its reference program only; no jar_mod code is linked into the Bend
candidate. jar_mod is under the WTFPL, version 2, retained with its notice in
[LICENSES/jar_mod.txt](LICENSES/jar_mod.txt).

## QOA

`src/qoa.bend` is an altered Bend adaptation of `qoa_decode` and `qoa_encode`
(its LMS filter, scalefactor search and tables) from pinned raylib's
`src/external/qoa.h`, by Dominic Szablewski. It uses U32 two's-complement
words for C ints and refuses files qoa.h would decode past its buffers. QOA's
MIT notice and license are retained in [LICENSES/qoa.txt](LICENSES/qoa.txt).

## rlsw

`src/frame.bend` is an altered Bend adaptation of pinned raylib's
`src/external/rlsw.h` 1.6, the OpenGL 1.1-style software renderer by Le Juez
Victor (reviewed by Ramon Santamaria): its matrix stacks and products, vertex
transform, face culling, polygon and line clipping (with the scissor),
projection, axis-aligned quad, triangle and line rasterizers, texel readers,
nearest and bilinear texture sampling, SRC_ALPHA/ONE_MINUS_SRC_ALPHA
blending, scissored clears, framebuffer objects and object pools, scalar and
uncontracted, refusing its undefined float-to-int and uint8 conversions and
out-of-bounds reads. It also adapts the rlgl.h OpenGL 1.1 immediate path and
texture/framebuffer calls that drive rlsw; `src/shapes.bend` adapts the
`rshapes.c` shape functions and `src/textures.bend` the `rtextures.c` texture
drawing and rlsw's translate/rotate/scale matrices (raylib, zlib notice
above). `src/frame_font.bend` holds `rtext.c`'s
`defaultFontData` bitmap unchanged (raylib, zlib). rlsw's MIT notice and
license are retained in [LICENSES/rlsw.txt](LICENSES/rlsw.txt).

## par_shapes

- Author: Philip Rideout. Source: <https://github.com/prideout/par>, as
  vendored by the pinned raylib commit in `src/external/par_shapes.h`.
- License: MIT; the notice is retained in [LICENSES/par_shapes.txt](LICENSES/par_shapes.txt).
- `src/par_shapes.bend` is an altered Bend adaptation of its parametric
  sphere, hemisphere and torus generators, `par_shapes_weld` (grid sort, point
  welding and condensing), `par_shapes_compute_normals` and
  `par_shapes_remove_degenerate`, used by `GenMeshSphere`,
  `GenMeshHemiSphere` and `GenMeshTorus`. The qsort it calls is modeled as
  glibc's stable merge sort.

## tinyobj_loader_c

- Author: Syoyo Fujita and many contributors. Source:
  <https://github.com/syoyo/tinyobjloader-c>, as vendored by the pinned raylib
  commit in `src/external/tinyobj_loader_c.h` (with raylib's local changes).
- License: MIT; the notice is retained in
  [LICENSES/tinyobj_loader_c.txt](LICENSES/tinyobj_loader_c.txt).
- `src/obj.bend` is an altered Bend adaptation of its OBJ line splitting,
  `parseLine`, `tryParseDouble` (evaluated with Jonlib's checked binary64
  helpers), `my_atoi`, `fixIndex`, triangulation, the djb2 material hash table,
  the MTL parser (`tinyobj_parse_and_index_mtl_file`, `dynamic_fgets` line
  semantics) and the shape construction, used by `Model.load_for` and
  `Material.load_materials_for`.

## cgltf

- Author: Johannes Kuhlmann. Source: <https://github.com/jkuhlmann/cgltf>,
  version 1.15 as vendored by the pinned raylib commit in
  `src/external/cgltf.h`.
- License: MIT; the notice is retained in
  [LICENSES/cgltf.txt](LICENSES/cgltf.txt).
- `src/gltf_anim.bend` adapts raylib's `LoadBoneInfoGLTF`, `GetPoseAtTimeGLTF`,
  `LoadModelAnimationsGLTF` and `BuildPoseFromParentJoints` over the same
  cgltf layout (accessors, node transforms), with the notices kept in the file.
- `src/gltf.bend` is an altered Bend adaptation of what raylib's `LoadGLTF`
  uses from it for a binary glTF file: the container layout checked by
  `cgltf_parse`, `cgltf_parse_attribute_type`, the accessor stride and
  offsets, and `cgltf_node_transform_local` / `cgltf_node_transform_world`
  in their binary32 order, used by `Model.load_for`. The JSON reader
  (`src/json.bend`) and the decimal conversion (`src/strtod.bend`) are
  original and replace cgltf's jsmn tokenizer and its call to `atof`.

## vox_loader

- Author: Johann Nadalutti. Source: vox_loader v1.04, as vendored by the
  pinned raylib commit in `src/external/vox_loader.h`.
- License: MIT; the notice is retained in [LICENSES/vox_loader.txt](LICENSES/vox_loader.txt).
- `src/vox.bend` is an altered Bend adaptation of `Vox_LoadFromMemory` (the
  MagicaVoxel chunks it reads, with raylib 6.2's bounds checks, the voxel array as one array instead of
  16x16x16 chunks, and `Vox_Build_Voxel`'s faces in its order), used with
  `rmodels.c`'s `LoadVOX` by `LoadModel` for `.vox` files.

## Model 3D (m3d.h)

- Author: bzt. Source: <https://gitlab.com/bztsrc/model3d>, as vendored by
  the pinned raylib commit in `src/external/m3d.h`.
- License: MIT; the notice is retained in [LICENSES/m3d.txt](LICENSES/m3d.txt).
- `src/m3d.bend` is an altered Bend adaptation of the binary importer
  (`m3d_load`: the container, the header and the color map, texture map,
  vertex, bone, material, mesh and action chunks) and of `m3d_pose` (the
  approximated NLERP it credits to Arseny Kapoulkine and the inverse square
  root it credits to John Carmack), used with `rmodels.c`'s `LoadM3D` and
  `LoadModelAnimationsM3D`. Its stb_image copy, exporter, ASCII variant,
  voxels, shapes and procedural surfaces are not adapted.

## Arm numerical routines

The glibc `sinf`/`cosf` kernel in `src/sincosf.bend` and its C model
`tools/reference/glibc_sinf/model.c` (with the exhaustive check beside it,
used by `tools/glibc_sinf.py`, `tools/sincosf_probe.py` and
`tools/trig_probe.py`) adapt `math/sinf.c`, `math/cosf.c`, `math/sincosf.h`
and `math/sincosf_data.c` (as glibc 2.39/2.41 ship them on x86_64) from
[Arm optimized-routines at 47597821aaa52e9c055caf1ecf8f3aecfd751cd9](https://github.com/ARM-software/optimized-routines/tree/47597821aaa52e9c055caf1ecf8f3aecfd751cd9).
`src/power.bend`, the C models in `tools/spline_cubic_probe.py` and
`tools/reference/glibc_pow2` (and that kernel's arithmetic in
`tools/pow2_probe.py`) adapt
`math/powf.c`, `math/powf_log2_data.c` and `math/exp2f_data.c` (as glibc 2.39
ships them on x86_64) at the same revision, for `powf(x, 2)` and `powf(x, 3)`
on [-0, 1] and for `powf(2, y)`, which is `exp2f(y)`, with `|y| < 126` (glibc
2.39 and 2.41). `src/power.bend` also adapts `math/expf.c`, `math/logf.c`
and `math/logf_data.c` at that revision (`expf` for `|x| < 87`, `logf` for
positive normal `x`), as do the C model in `tools/reference/glibc_explog`
and the arithmetic in `tools/explog_probe.py`.
`src/power64.bend` and the C model in `tools/reference/glibc_pow` (with its
exhaustive check, used by `tools/glibc_pow.py` and
`tools/pow_third_probe.py`) adapt `math/pow.c`, `math/pow_log_data.c` and
`math/exp_data.c` (as glibc 2.39 ships them on x86_64) at the same
revision, for `(float) pow((double) x, (double) (1.0f/3.0f))`, the cube
root of stb_truetype's cubic solver.
These are altered Bend/tooling implementations, limited to the documented
sinf/cosf and power profiles. Jonlib selects the upstream MIT alternative; source copyright
notices and the selected license are retained in [LICENSES/arm-math.txt](LICENSES/arm-math.txt).

## Arctangent numerical references

- The Apple-profile mathematical polynomial, coefficient values and numerical
  boundary rules are documented by Eric Postpischil (July 2007) in
  [Apple Libm atan2f.s at 17a5f9daa3f5679f7536b26f133b40cc078753c3](https://github.com/apple-oss-distributions/Libm/blob/17a5f9daa3f5679f7536b26f133b40cc078753c3/Source/Intel/atan2f.s).
  `src/angle.bend` independently evaluates that mathematical specification using
  original Bend argument reduction and integer-limb arithmetic. No assembly
  implementation is copied or included.
- The GNU float atan/atan2 profile and independent C control adapt the Sun
  algorithms in glibc 2.39, revision `ef321e23c20eebc6d6fb4044425c00e6df27b05f`,
  `sysdeps/ieee754/flt-32/s_atanf.c` and `e_atan2f.c`. Their explicit permissive
  grant is retained in [LICENSES/sun-math.txt](LICENSES/sun-math.txt). These are
  altered implementations; floating-point exception-state behavior is outside
  the current numeric profile.

## Modern finite arctangent kernel

`src/modern_angle.bend` is an altered private Bend adaptation of the complete
finite-input RN-even scalar algorithm in
[glibc 2.41 e_atan2f.c](https://github.com/bminor/glibc/blob/74f59e9271cbb4071671e5a474e7d4f1622b186f/sysdeps/ieee754/flt-32/e_atan2f.c),
Copyright (c) 2022–2024 Alexei Sibidanov and Paul Zimmermann. The original file
identifies CORE-MATH revision `7835c5d`; this abbreviation is not an independently
verified full commit ID. The verified glibc release pin is
`74f59e9271cbb4071671e5a474e7d4f1622b186f`, Git blob
`82a0151293cda9cf89d6a18b6f8b35d4fdaeddd4`, SHA-256
`96f9c81b6e870c256cc0757f6d88f5290ed35db8d5b640b9e757d6feca96ae38`.

The complete MIT notice is retained in the Bend file, the tooling original and
adaptation, and [LICENSES/core-math-atan2f.txt](LICENSES/core-math-atan2f.txt).
`tools/reference/modern_atan2f_glibc241.c` is the unmodified pinned source;
`modern_atan2f_adapted.c` adds observation-only branch/intermediate traces and a
finite-input boundary for reference tooling; both are compiled only by
`tools/angle_kernel_probe.py` as the native oracle. Neither C
implementation is linked into the Bend candidate. No glibc LGPL testcase table
is copied; controls are independently generated. See [the private contract](docs/MODERN-ANGLE.md).

## Correctly rounded arcsine kernel

`src/asin.bend` is an altered Bend adaptation of the correctly rounded binary32
arcsine in
[glibc 2.41 e_asinf.c](https://github.com/bminor/glibc/blob/74f59e9271cbb4071671e5a474e7d4f1622b186f/sysdeps/ieee754/flt-32/e_asinf.c),
Copyright (c) 2023–2024 Alexei Sibidanov, copied there from CORE-MATH
`src/binary32/asin/asinf.c` (revision `bc385c2`, abbreviated in the source).
Pin: glibc release commit `74f59e9271cbb4071671e5a474e7d4f1622b186f`, Git blob
`944bf6f5ce0b4138fb2f7d2c479ac46fff3ea7e4`, SHA-256
`8b34f085bb2a64a15c75212ec4a0cc3a2eddc7d35583bf2c5921257158339061`. The MIT
notice is retained in the Bend file and
[LICENSES/core-math-asinf.txt](LICENSES/core-math-asinf.txt); the unmodified
source is `tools/reference/core_math/glibc241_e_asinf.c` (reference tooling).
`src/binary64_sqrt.bend` (its binary64 square root) is original.

Reference tooling only, never linked into Jonlib: the unmodified CORE-MATH
`asinf.c` and `tan.c` (`tools/reference/core_math`, commit
`a6509c5bee5e66e56d9e474e2996ac3c379fed0c`, MIT, by Alexei Sibidanov and by
Paul Zimmermann and Tom Hubrecht) are the correctly rounded oracles of
`tools/libm_survey.py`; hashes are listed in the same license file. glibc
2.39's LGPL `e_asinf.c` and `s_tan.c` are adapted separately, in the LGPL
modules below.

## glibc LGPL modules: binary64 tan/sin/cos/acos and binary32 asinf/tanf (LGPL-2.1+)

`src/lgpl/tan.bend` and `src/lgpl/tan_table.bend` are an altered Bend
adaptation of the IBM Accurate Mathematical Library's binary64 `tan` as
shipped in glibc 2.39 (`sysdeps/ieee754/dbl-64/s_tan.c` with `utan.h`,
`utan.tbl`, `dla.h`, `mydefs.h`, `branred.c` and `branred.h`, release commit
`ef321e23c20eebc6d6fb4044425c00e6df27b05f`), written by International Business
Machines Corp., Copyright (C) 2001-2024 Free Software Foundation, Inc. glibc
2.41 (commit `74f59e9271cbb4071671e5a474e7d4f1622b186f`) ships the same files,
differing only in the copyright year.

`src/lgpl/asin.bend` is an altered Bend adaptation of glibc 2.39's binary32
`asinf` (`sysdeps/ieee754/flt-32/e_asinf.c`, same commit): Sun Microsystems'
`e_asin.c`, Copyright (C) 1993 Sun Microsystems, Inc. (permission notice
retained), with single-precision modifications Copyright (C) 2001 Stephen L.
Moshier distributed under LGPL-2.1-or-later. Its change notice records the
Bend rewrite, the uncontracted F32 order and the refused NaN results.

`src/lgpl/tanf.bend` is an altered Bend adaptation of glibc 2.39's binary32
`tanf` (`sysdeps/ieee754/flt-32/s_tanf.c` and `k_tanf.c`, same commit; pinned
copies in `tools/reference/glibc239`): Sun Microsystems' `s_tan.c` and
`k_tan.c` converted to float by Ian Lance Taylor (Cygnus Support), Copyright
(C) 1993 Sun Microsystems, Inc. (permission notice retained), with glibc's
`rem_pio2f` (the `s_sincosf.h` reduction and its split into two binary32
parts), which is LGPL-2.1-or-later. Its change notice records the Bend
rewrite, the binary32 order of every operation, the unfused reduction and
the refused non-finite arguments. `tools/reference/glibc_tanf/model.c` is the
same arithmetic in C under the same notices.

`src/lgpl/sin.bend` and its table `src/lgpl/sin_table.bend` are an altered
Bend adaptation of glibc 2.39's binary64 `sin` and `cos`
(`sysdeps/ieee754/dbl-64/s_sin.c`, `usncs.h` and `sincostab.c`, same commit;
pinned copies in `tools/reference/glibc239`, with the `branred.c` of the
tangent): the IBM Accurate Mathematical Library, written by International
Business Machines Corp., Copyright (C) 2001-2024 Free Software Foundation,
Inc., LGPL-2.1-or-later. Their change notices record the Bend rewrite, every
double operation through Jonlib's exact binary64 helpers in the source's
order, the `__sin_fma`/`__cos_fma` builds' FMA contraction made explicit, the
table as binary64 words and the refused non-finite arguments.
`tools/reference/glibc_sin/model.c` is the same arithmetic in C under the
same notices.

`src/lgpl/acos.bend` and its tables `src/lgpl/acos_table.bend` are an
altered Bend adaptation of glibc 2.39's binary64 `acos`
(`sysdeps/ieee754/dbl-64/e_asin.c`, `uasncs.h`, `asincos.tbl`, `root.tbl`
and `powtwo.tbl`, same commit; pinned copies in `tools/reference/glibc239`):
the IBM Accurate Mathematical Library, written by International Business
Machines Corp., Copyright (C) 2001-2024 Free Software Foundation, Inc.,
LGPL-2.1-or-later. Their change notices record the Bend rewrite, every
double operation through Jonlib's exact binary64 helpers, the
`__ieee754_acos_fma` build's FMA contraction made explicit, the tables as
binary64 words in the order `acos` reads them, and the refused arguments
(outside [-1, 1] and non-finite). `tools/reference/glibc_acos/model.c` is
the same arithmetic in C under the same notices.

These eight Bend files are licensed under
the **GNU Lesser General Public License, version 2.1 or (at your option) any
later version**, whose text is in [LICENSES/lgpl-2.1.txt](LICENSES/lgpl-2.1.txt);
each carries the original notices and a dated change notice (for the tangent:
written in Bend, every double operation through Jonlib's exact binary64
helpers in the source's order, the `__tan_fma` build's FMA contraction made
explicit, errno/flags/rounding modes out of contract). They are the only LGPL
files of Jonlib: Jonmath imports them as separate modules for `M.Libm.tan`,
`M.Libm.tanf`, `M.Libm.sin64`, `M.Libm.cos64`, `M.Libm.acos64` and the
`Glibc239Libm` profile of `M.Libm.asin`; `src/shapes.bend` directly imports
`src/lgpl/asin.bend` for the `asinf` of `DrawCircleSectorLinesEx`, and
`src/stb_cubic.bend` directly imports `src/lgpl/acos.bend` and
`src/lgpl/sin.bend` for `stbtt_GetGlyphSDF`. The rest of Jonlib and Jonmath
source files stay under the zlib license (and `patches/` under Apache-2.0).
However, because all eight top-level modules (`jonlib.bend`, `jonmath.bend`,
`jongui.bend`, `joneasings.bend`, `jonlights.bend`, `jonlgl.bend`,
`joncamera.bend`, `jongestures.bend`) import `jonmath.bend` directly or
transitively and Bend 2 compiles whole programs from source without dynamic
linking, any combined work importing any top-level Jonlib module carries
LGPL-2.1+ section 6 obligations and must let its users replace or modify these
modules; the Bend sources are the preferred form for modification.

Reference tooling, never part of the library: the unmodified glibc 2.39
sources in `tools/reference/glibc239` (SHA-256 recorded in
[docs/PERSPECTIVE.md](docs/PERSPECTIVE.md), for `s_sin.c`, `sincostab.c` and
`usncs.h` in [docs/MATH.md](docs/MATH.md) with their LGPL-2.1+ model
`tools/reference/glibc_sin/model.c` built by `tools/glibc_sin.py`, for
`e_asin.c`, `uasncs.h`, `asincos.tbl`, `root.tbl` and `powtwo.tbl` there too
with their LGPL-2.1+ model `tools/reference/glibc_acos/model.c` (and its
`sample.c`, `variants.c` and `run_sample.sh`) built by
`tools/glibc_acos.py`, and, for
the `sinf`/`cosf` files
`s_sinf.c`, `s_cosf.c`, `s_sincosf.h`, `sincosf_poly.h` and
`s_sincosf_data.c`, in [docs/SINCOSF.md](docs/SINCOSF.md); Jonlib's
`sinf`/`cosf` kernel is written from Arm's MIT-licensed originals, not from
these LGPL copies) and
`tools/reference/glibc_tan/model.c`, an LGPL-2.1+ explicit-operation C model of
the same function with its own change notice, built by `tools/glibc_tan.py`
and the survey in `tools/reference/glibc_tan`; their build shims are original
(zlib).

## stb_perlin

`src/perlin.bend` is an altered Bend adaptation of stb_perlin.h v0.5 from pinned
raylib, Copyright (c) 2017 Sean Barrett, with fractal/seed contributions by Jack
Mott and Jordan Peck. Jonlib selects the MIT alternative retained in
[LICENSES/stb-perlin.txt](LICENSES/stb-perlin.txt). The original lookup tables
are packed into U32 words; arithmetic uses explicit reference profiles.

## rprand

`src/random.bend` is an altered Bend adaptation of pinned raylib's
`src/external/rprand.h` (rprand 1.1; 1.1 only adds `rprand_get_value_raw`,
which raylib does not call), Copyright (c) 2023 Ramon Santamaria.
Its SplitMix64 initialization and Xoshiro128** stepping preserve the reference
sequence. The zlib/libpng notice and David Blackman/Sebastiano Vigna algorithm
dedications are retained in [LICENSES/rprand.txt](LICENSES/rprand.txt).

## Bend

Jonlib uses the Bend language and Base library, provided by HigherOrderCO and
contributors under Apache-2.0. No Bend3D implementation or demo assets are vendored.

The compiler overlay in `patches/bend-metal-dispatch.patch` adapts Bend's
`bend2/comp.ts` and includes an original regression test and local-spec ignore
entry. It is based on `a3efe8a3801f423827424227172eed9802c5e6cb` (Bend 2.0.39) and is distributed
under **Apache-2.0**, including its modifications. The original copyright is
2026 HigherOrderCO; the modifications were authored for Jonathan Peris's Jonlib
project in 2026. The modified compiler carries a change notice.

`patches/bend-os-effects.patch` adds path, directory and process effects to
Bend's base library under the same license: nine foreign defs in
`bend2/base.bend` (which carries its own change notice), their C and
JavaScript sources in `bend2/effs/` (`path_*`, `dir_*`, `process_path`,
`process_shell`) and the tests `tests/io/path_dir.bend` and
`tests/io/cwd_process.bend`, authored for Jonlib in 2026 in the style of
Bend's `File.*` effects and offered to Bend as a proposal
([patches/bend-os-effects.md](patches/bend-os-effects.md)). Upstream
`Process.run` (a program, arguments, captured output and a timeout) is left
as Bend 2.0.39 ships it. The shell effect Jonlib uses for `OpenURL` is
`Process.shell`.

`patches/bend-apple-clang.patch` changes `bend2/main.ts` so Apple clang 17
and newer compile the CPU lane with `-fno-stack-check`. That compiler's
Darwin stack probe otherwise aborts while a `preserve_none` function still
holds an argument in the probe's scratch register. The file carries a change
notice. Same Apache-2.0 terms.

`patches/bend-js-constant.patch` changes `bend2/comp.ts` so a nullary def
whose body is a pure constructor literal is one shared JavaScript value,
matching the C lane's `STAT_IMG` copy. The file carries a change notice.
Same Apache-2.0 terms.

The upstream license is retained verbatim in [LICENSES/bend.txt](LICENSES/bend.txt).
No upstream NOTICE file was present at the base revision. These patches are not
an upstream-approved Bend release. See [patches/README.md](patches/README.md) for
provenance and application instructions. Distributions containing Bend runtime
artifacts must also retain their applicable Apache-2.0 notices.

## Sun float acosf

`src/inverse_trig.bend` is an altered Bend adaptation of the Sun float `acosf`
as shipped in glibc 2.39 (`sysdeps/ieee754/flt-32/e_acosf.c`, commit
`ef321e23c20eebc6d6fb4044425c00e6df27b05f`), keeping its constants, branches
and operation order. `tools/reference/acos_sources/sun_e_acosf.c` is the exact
original (SHA-256 `60a8c9b2d14409971adc930bfa386014230e3c7e21a8cd1fdc8178128800d8ba`),
compiled only by reference tooling. Its Sun notice is retained there and in
[LICENSES/sun-math.txt](LICENSES/sun-math.txt). glibc 2.39's `e_asinf.c`, whose
single-precision modifications are LGPL-2.1+, is adapted separately in
`src/lgpl/asin.bend` (above).

## Native angle qualification source controls

`tools/reference/angle_sources/sun_e_atan2f.c` and `sun_s_atanf.c` are exact
Sun-permission originals from glibc 2.39 commit
`ef321e23c20eebc6d6fb4044425c00e6df27b05f`. Their original notices and the existing
[Sun notice](LICENSES/sun-math.txt) are retained. The modern reference remains the
unchanged MIT file identified above. Qualification metadata and rational audit
helpers are original tooling; none is linked into the Bend library.

The independently derived Apple control facts cite the pinned July 2007 source,
its author and SHA-256 in the manifest. This slice does not redistribute that
source or the local assembly adaptation because a covering license was not
verified. See [qualification provenance](docs/ANGLES.md).

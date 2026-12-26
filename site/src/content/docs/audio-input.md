---
title: Audio, Input & Replays
description: Pure-Blood audio codecs (WAV/QOA/FLAC/Ogg/MP3), procedural SFX, 3D spatial voices, zero-alloc DSP, multi-touch gestures, and deterministic FRPL replays.
section: Core Engine
order: 6
---

Fletch handles decoding, mixing, spatialization, DSP effects, input gestures, and binary replay recording in pure Blood (`caps: []`). OS backends only drain stereo `f32` buffers and forward raw events.

## Audio Codecs & Procedural SFX (`audio.blood`, `qoa.blood`, `ogg_vorbis.blood`, `mp3.blood`, `sfx.blood`)

- **5 pure-Blood codecs:**
  - `WAV` pure-Blood PCM / IEEE-float decoder (`audio.blood`)
  - `FLAC` via Blood's RFC 9639 `pkg/flac`
  - `QOA` encoder & zero-alloc streaming frame decoder (`qoa.blood`)
  - `Ogg Vorbis I` streaming decoder with Floor 1, Residue 0/1/2, FFT IMDCT (`ogg_vorbis.blood`)
  - `MPEG-1/2/2.5 Layer III` MP3 decoder with bit reservoir & ID3 skipping (`mp3.blood`)
- **Arcade SFX (`sfx.blood`):** Deterministic 8-preset synthesizer (`Laser`, `Jump`, `Coin`, `Explosion`, `Powerup`, `Hit`, `Blip`, `Alarm`) with ADSR, pitch sweep, vibrato, and xorshift64* noise.
- **Handles:** Generational `SoundId` and `MusicId` (backed by `Mixer.music: Vec<MusicSlot>`) inside `SoundSlotMap`.

## 3D Spatial Audio & Master DSP (`spatial_audio.blood`, `audio.blood`)

- **Spatialization:** `AttenuationModel` (`None`/`Linear`/`Inverse`/`Exponential`), `AudioListener3D`, `AudioSource3D`, equal-power stereo panning, Doppler pitch scaling, and zero-alloc per-voice occlusion one-pole LPF.
- **Zero-alloc master DSP chain:** `Gain`, `LowPass`, `HighPass`, `Delay`, Freeverb/Schroeder stereo `Reverb` (4 combs + 2 allpasses per channel, denormal flush), quadrature LFO `Chorus`, and Padé `SoftClip`.
- **Measured throughput (Apple M1 `--release`):**
  - 8 spatial 3D voices + QOA streaming (`48,128` frames): **`1.972 ms` (`508.5×` realtime)**
  - `Reverb` + `Chorus` + `SoftClip` armed (`48,128` frames): **`4.023 ms` (`249.3×` realtime)**

## Input, Desktop OS Services & Multi-Touch Gestures (`core.blood`, `platform.blood`, `gestures.blood`)

`service Input` plus pure-core `Clipboard`, `FileDialog`, and `Shell` services unify desktop, mobile, and browser integration without global state (isolated in per-OS `Platform` layers and deterministic `fletch.Headless.Platform` for tests):

- Keyboard (`is_key_down`, `is_key_pressed`, repeat, full valid Unicode scalar ring, `text_input()`, `ImeComposition`, `KeyModifiers`, `is_shortcut_pressed`)
- Mouse (position, delta, buttons, wheel, hide/lock) & drag-and-drop (`dropped_files()`, live on macOS `NSDraggingDestination`, Windows `WM_DROPFILES`, and Web `attachFileDrop`)
- Native OS services: UTF-8 `Clipboard` (`get_text`/`set_text`), `FileDialog` (`open_file`/`save_file` with sanitized extension filters), and `Shell` (scheme-allowlisted `open_url` + validated `app_data_dir`)
- Gamepads (`GameController` macOS/iOS, `evdev` Linux, `XInput` Windows, Gamepad API Web)
- Multi-touch up to `MAX_TOUCH_POINTS` (10) across all 7 backends
- Pure-Blood `GestureDetector` emitting `Tap`, `DoubleTap`, `Hold`, `Drag`, `SwipeRight`, `SwipeLeft`, `SwipeUp`, `SwipeDown`, `PinchIn`, and `PinchOut`

## Deterministic Binary Replays (`replay.blood`)

Record and play back exact input streams using the little-endian **`"FRPL"` v1** wire format (`20 + 44 × N` bytes, `MAX_REPLAY_FRAMES = 65536`, strict length/NaN/version checks):

- `InputRecorder` captures per-frame input snapshots
- `InputReplay.to_bytes` / `from_bytes` (`0.012 ms` / `0.013 ms` for 1,000 frames)
- `Headless.Replay` replays sessions identically across CPU architectures and verifies bit-exact state hashes and framebuffer checksums (used in CI on both `nebula_core` and `terra_core`).

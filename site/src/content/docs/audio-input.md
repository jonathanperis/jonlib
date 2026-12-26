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
  - `MPEG-1/2/2.5 Layer III` MP3 streaming (`Mp3Stream`, `load_music_mp3`) & clip decoder with bit reservoir, Xing/LAME priming/padding trim, and ID3 skipping (`mp3.blood`)
- **Arcade SFX (`sfx.blood`):** Deterministic 8-preset synthesizer (`Laser`, `Jump`, `Coin`, `Explosion`, `Powerup`, `Hit`, `Blip`, `Alarm`) with ADSR, pitch sweep, vibrato, and xorshift64* noise.
- **Sub-buses, ducking, multi-stem sync & seamless crossfade:** `Music`/`Sfx`/`Ambience` sub-bus gains, `AudioDuckMode` (`Off`, `Manual`, `AutoOnSfx`), sample-accurate loop points with persisted QOA crossfade state, equal-power BGM crossfade, atomic frame-0 aligned `play_music_sync(ids: [MusicId])` for layered stems, and proved kernel `audio_apply_bus_gain_ramp_stereo` (`9/0`).
- **Handles:** Generational `SoundId` and `MusicId` (backed by `Mixer.music: Vec<MusicSlot>`) inside `SoundSlotMap`.

## 3D Spatial Audio & Master DSP (`spatial_audio.blood`, `audio.blood`)

- **Spatialization:** `AttenuationModel` (`None`/`Linear`/`Inverse`/`Exponential`), `AudioListener3D`, `AudioSource3D`, equal-power stereo panning, Doppler pitch scaling, and zero-alloc per-voice occlusion one-pole LPF.
- **Zero-alloc master DSP chain:** `Gain`, `LowPass`, `HighPass`, `Delay`, Freeverb/Schroeder stereo `Reverb` (4 combs + 2 allpasses per channel, denormal flush), quadrature LFO `Chorus`, and Padé `SoftClip`.
- **Measured throughput (Apple M1 `--release`):**
  - 8 spatial 3D voices + QOA streaming (`48,128` frames): **`1.972 ms` (`508.5×` realtime)**
  - `Reverb` + `Chorus` + `SoftClip` armed (`48,128` frames): **`4.023 ms` (`249.3×` realtime)**

## Input, Desktop OS Services & Multi-Touch Gestures (`core.blood`, `platform.blood`, `gestures.blood`)

`service Input` plus pure-core `Clipboard`, `FileDialog`, and `Shell` services unify desktop, mobile, and browser integration without global state (isolated in per-OS `Platform` layers and deterministic `fletch.Headless.Platform` for tests):

- Keyboard (`82` keys incl. navigation & punctuation, `is_key_down`, `is_key_pressed`, repeat, full valid Unicode scalar ring, `text_input()`, `ImeComposition`, `KeyModifiers` with `AltGr`-safe `primary_shortcut()`, physical-key editing shortcuts)
- Mouse (position, delta, buttons, wheel, hide/lock, 11-shape `MouseCursor` via `set_mouse_cursor`) & drag-and-drop (`dropped_files()`, live on macOS `NSDraggingDestination`, Linux X11 `Xdnd`, Windows `WM_DROPFILES`, and Web `attachFileDrop`)
- Native OS services & portable window lifecycle: UTF-8 `Clipboard` (`get_text`/`set_text`), non-blocking async `FileDialog` (Linux XDG Desktop Portal worker thread / `kdialog` / `zenity` fallback, macOS `NSOpenPanel`/`NSSavePanel`, Windows `GetOpenFileNameW`/`GetSaveFileNameW` with sanitized extension filters), `Shell` (scheme-allowlisted `open_url` + validated `app_data_dir`), `backing_scale()`, `is_window_resized()`, and close interception (`is_close_requested()` / `cancel_window_close()`)
- Gamepads (`GameController` macOS/iOS, `evdev` Linux, `XInput` Windows, 4-pad Gamepad API Web) with cross-OS rumble/haptics via `set_gamepad_vibration(pad, left_motor, right_motor, duration_sec)` (`XInputSetState`, `evdev FF_RUMBLE`, `CoreHaptics`, Web `vibrationActuator`, Android stub)
- Multi-touch up to `MAX_TOUCH_POINTS` (10) across all 7 backends
- Pure-Blood `GestureDetector` emitting `Tap`, `DoubleTap`, `Hold`, `Drag`, `SwipeRight`, `SwipeLeft`, `SwipeUp`, `SwipeDown`, `PinchIn`, and `PinchOut`

## Deterministic Binary Replays (`replay.blood`)

Record and play back exact input streams using the little-endian **`"FRPL"` v1** wire format (`20 + 44 × N` bytes, `MAX_REPLAY_FRAMES = 65536`, strict length/NaN/version checks):

- `InputRecorder` captures per-frame input snapshots
- `InputReplay.to_bytes` / `from_bytes` (`0.012 ms` / `0.013 ms` for 1,000 frames)
- `Headless.Replay` replays sessions identically across CPU architectures and verifies bit-exact state hashes and framebuffer checksums (used in CI on both `nebula_core` and `terra_core`).

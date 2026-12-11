# audioEngine — Architecture (Stage 0 baseline)

This document captures the architecture review from the master brief and the
Stage 0 (Project Foundation) decisions. It is the living reference for module
boundaries and the dependency graph.

## 1. Products

1. **audioEngine Framework** (`engine/`) — C++20, `ae::`, no Qt, no public Skia.
2. **audioEngine Designer** (`designer/`) — Qt Widgets; Qt isolated here only.
3. **audioEngine SDK** — public headers, CMake integration, templates, examples.
4. **audioEngine AI System** (`ai/`) — provider-independent, optional.

## 2. Dependency direction (strict)

```
third_party (Skia, Qt, VST3 SDK, image/LLM providers)
		▲
engine/  (ae_core → audio → midi, dsp, gfx, gui, assets, plugin, app, project)
		▲
designer/ + ai/   (Qt + providers live only at this layer)
```

Rules:
- `engine/` MUST NOT link Qt.
- Skia types MUST NOT appear in public GUI headers (hidden behind `ae::gfx`).
- DSP and Plugin MUST NOT depend on GUI.
- No allocation / locks / I/O / GUI in the real-time `process()` callback.
- AI is optional; SDK builds and runs with no provider configured.

## 3. Engine module graph

```
Core        (no deps)
Utilities   (Core)
Platform    (Core)            Windows backend
Audio       (Core)
MIDI        (Core)
DSP         (Core)            independent of Audio/GUI
Graphics    (Core, Platform)  wraps Skia privately
Assets      (Core, Graphics)
GUI         (Core, Graphics, Assets)
Plugin      (Core, Audio, DSP, MIDI)
Application (Core, Graphics, GUI, Platform)
Project     (Core)            .aep / .aeui serialization
formats/VST3(Plugin, Project) adapter only
```

## 4. Stage 0 deliverables

- Root `CMakeLists.txt` (C++20, MSVC warnings, `AE_*` options).
- `CMakePresets.json` (Ninja + MSVC, x64 debug/release).
- `ae_core` module: `Version`, `Log`, `Export` macro, public umbrella header.
- `ae_core_smoke` test wired to CTest.
- Full §16 directory skeleton (only non-empty modules added to build).
- Toolchain verified: CMake 4.3.1, Ninja 1.13.2, MSVC 14.52 (VS 2026 bundled).

### Build directory
- In-source build dir: `E:/b/audioEngine/build/<preset>` (short ASCII path, no
  path-length issues). Source and build are separated by the `build/` subdir.

### Static / shared library model
- `AE_BUILD_SHARED` option (OFF = static default, ON = shared).
- `Export.h` is the single canonical visibility pattern for all modules:
  - Static: `AE_STATIC` defined (PUBLIC on each target) -> no linkage marks.
  - Shared: `AE_SHARED` defined -> export while building, import when consumed.
  - Per-module `AE_<MODULE>_API` macros (AE_CORE_API, AE_AUDIO_API, ...).
- Both static and shared builds verified green (build + CTest) in Stage 0.

## 5. M1.1 — Types & Strings (approved)

- `Types.h` — fixed-width aliases (`i8..u64`, `f32/f64`), `kPi/kTwoPi/kEpsilon`.
- `String.h` — `ae::String` (Trim/Split/ToLower/StartsWith/EndsWith),
  `ParseNumber<T>`, `ToString<T>`. Header-only.
- `tests/test_string.cpp` — `ae_core_test_string`.

### SDK ABI policy
See `documentation/abi-policy.md`. Summary: shared-library builds suppress MSVC
C4251 in a controlled way (only our targets, only when `AE_BUILD_SHARED=ON`) and
assume a compatible MSVC toolset/STL/CRT with a consistent runtime library. No
arbitrary cross-compiler ABI guarantee; no PIMPL in `ae::String`.

## 6. M1.2 — Containers

- `Array.h` — `ae::Array<T>`: value-semantics dynamic array (backed by
  `std::vector`). push/pop/insert/erase/removeAll/indexOf/contains/iteration.
  General-purpose; not for the RT audio thread.
- `SmallVector.h` — `ae::SmallVector<T,N>`: inline storage for the first N
  elements, spills to heap beyond N. Minimal RT-friendly API
  (push_back/emplace_back/pop_back/operator[]/iteration). No heap allocation
  while `size() <= N`.
- `tests/test_containers.cpp` — `ae_core_test_containers`.
- Both containers header-only; `Core.h` umbrella updated.
- Verified green in both static and shared builds (3/3 CTest).

## 7. M1.3 — Filesystem abstraction

- `Result.h` — `ae::Result<T,E=Error>` + `ae::Error` + `Result<void>` +
  `Ok()`. The recoverable-failure path of the hybrid error model.
  Header-only.
- `Path.h` / `src/Path.cpp` — `ae::Path`: pure, cross-platform path
  manipulation (no syscalls). Normalizes separators, understands Windows
  drive/UNC roots and POSIX roots. Factories/queries/composition
  (Child/WithExtension/WithFilename), `ToString(style)`. RT-safe (no I/O).
- `File.h` / `src/File.cpp` — `ae::File`: the ONLY Core type doing filesystem
  syscalls (thin `<filesystem>` wrapper). Existence/type, create/list dirs,
  read/write text+bytes, remove/copy/rename, cwd, temp dir. Returns `Result`.
  NOT real-time safe.
- `tests/test_filesystem.cpp` — `ae_core_test_filesystem`.
- `Export.h` gained `AE_PLATFORM_*` detection; `String` gained `Reserve`.
- Verified green in both static and shared builds (4/4 CTest).

## 8. M1.4 — Threading primitives

- `Thread.h` (header-only): `SpinLock` + `SpinLockGuard` (RT-friendly),
  `Thread` (joinable std::thread wrapper with Start/Join/Detach),
  `Semaphore` (mutex+cv), `Mutex`/`LockGuard`/`UniqueLock` aliases.
- RT guidance documented: prefer SpinLock/atomics on the audio thread.
- `tests/test_thread.cpp` — `ae_core_test_thread`.
- Verified green in both static and shared builds (5/5 CTest).

## 9. M1.5 — Logging

- Redesigned `Log` (Log.h/Log.cpp): global atomic level filter, pluggable
  `LogSink` interface, `StderrSink` (default), `RingLogSink` (lock-free,
  fixed-capacity, RT-safe producer + drain), `WriteRT` for the audio thread.
  Legacy `Log::Info/Warn/Error` preserved.
- `tests/test_log.cpp` — `ae_core_test_log`.
- Verified green in both static and shared builds (6/6 CTest).

## 10. M1.6 — Memory utilities

- `Memory.h` (header-only except Arena): `AlignedAlloc/AlignedFree` +
  `AlignedDeleter`, `ScopeGuard`/`MakeScopeGuard`, `Arena` (bump allocator,
  O(1), no per-object free, address-aligned).
- `tests/test_memory.cpp` — `ae_core_test_memory`.
- Verified green in both static and shared builds (7/7 CTest).

## 11. M1 status: COMPLETE

All M1 Core components implemented, tested, documented, and verified green in
both static and shared builds (7/7 CTest). Core remains independent of
Audio/DSP/MIDI/Graphics/GUI/Skia/Qt/Plugin/Designer.

## 12. M2 Audio module (in progress)

`engine/Audio` depends ONLY on `ae::core` (per the module graph). It contains
the real-time audio foundation.

### 12.1 M2.1 sample formats + AudioBuffer (COMPLETE)

- `include/ae/audio/Sample.h` — canonical internal sample type `ae::Sample`
  (= `f32`), nominal range [-1, 1]. Pure, allocation-free, RT-safe conversions:
  `ClampSample`, `SampleToInt16`/`Int16ToSample`, `SampleToInt24`/`Int24ToSample`
  (24-bit stored in `i32`), `SampleToInt32`/`Int32ToSample`. Float->int clamps
  to avoid wraparound; no dithering/noise shaping (that belongs in DSP).
- `include/ae/audio/AudioBuffer.h` — `AudioBuffer<T>` planar (channel-major)
  multi-channel buffer, the container that flows through `process()`.
  Storage is allocated once (constructor / `SetSize`) and reused; processing
  methods (`Clear`, `ClearChannel`, `CopyFrom`, `AddFrom`, `ApplyGain`,
  `GetChannel`, `operator()`) are `noexcept` and allocation/lock/IO-free.
  `AudioBufferF = AudioBuffer<Sample>` is the canonical engine buffer.
- `include/ae/audio/Audio.h` — module umbrella.
- `src/Audio.cpp` — anchor TU (module is header-only for now).
- Tests: `test_buffer.cpp` (`ae_audio_test_buffer`), `test_sample.cpp`
  (`ae_audio_test_sample`). Verified green in both static and shared builds
  (9/9 CTest total).

RT contract for this module: no allocation, locks, I/O, GUI, or exceptions in
any buffer processing method. Allocation (SetSize) is a setup-time operation.

### 12.2 M2.2 real-time callback contract (COMPLETE)

- `include/ae/audio/IAudioProcessor.h` — the RT audio node interface.
  - `ProcessSpec` — immutable stream config fixed at `Prepare()`: sample rate,
    channel count, max block size. `Valid()` guards against zero values.
  - `IAudioProcessor` — pure virtual `Prepare(spec)` (off RT thread, allocate
    here), `Process(AudioBufferF&) noexcept` (RT thread, in-place, no alloc),
    `Reset() noexcept` (off RT thread). Marking `Process` noexcept makes any
    allocation/throw/lock a terminate-on-violation programmer error.
- No new compiled code (pure interface). Test: `test_processor.cpp`
  (`ae_audio_test_processor`) exercises spec validation, the
  Prepare/Process/Reset lifecycle, gain-in-place, and polymorphic dispatch.
- Verified green in both static and shared builds (10/10 CTest total).

### 12.3 M2.3 audio chain (COMPLETE)

- `include/ae/audio/AudioChain.h` — `AudioChain : IAudioProcessor` runs a fixed
  ordered sequence of processor nodes on one `AudioBufferF`. Minimal graph
  building block.
  - `Process()` iterates nodes in order, `noexcept`, allocation/lock/IO-free.
  - `Prepare()`/`Reset()` fan out to all nodes.
  - `AddNode`/`RemoveAll`/`NumNodes` are setup-time only (may allocate; off the
    audio thread). The chain does not own nodes; the caller keeps them alive.
  - Because a chain is itself an `IAudioProcessor`, chains nest (verified).
- Test: `test_chain.cpp` (`ae_audio_test_chain`) — ordering, empty-chain
  identity, removeAll, and nested-chain dispatch.
- Verified green in both static and shared builds (11/11 CTest total).

### 12.4 M2.4 audio device abstraction (COMPLETE)

- `include/ae/audio/IAudioDevice.h` — platform-neutral audio endpoint contract.
  - `DeviceConfig` — sample rate, channel count, block size, input/output flag.
  - `AudioCallback = std::function<void(AudioBufferF&)>` — invoked by the
    device on the RT thread; the buffer is device-owned scratch valid only for
    the call.
  - `IAudioDevice` — pure virtual `Open`/`Start`/`Stop`/`Close`/`IsRunning`/
    `Config`. All control methods are off the RT thread.
  - KEY BOUNDARY: this interface contains NO OS calls, so the Audio module stays
    dependent only on Core. Concrete backends (WASAPI/ASIO/CoreAudio/ALSA) are
    implemented in the Platform module and bound at runtime.
- Test: `test_device.cpp` (`ae_audio_test_device`) — a `FakeDevice` models the
  lifecycle and pumps a buffer through a callback wired to an `AudioChain`,
  proving a backend can drive the engine.
- Verified green in both static and shared builds (12/12 CTest total).

### 12.5 M2.5 source/sink helpers (COMPLETE)

- `include/ae/audio/SourceSink.h` — edge-of-chain building blocks.
  - `AudioSource` — pure virtual `Render(AudioBufferF&) noexcept` returning
    frames produced (0 = exhausted). `SilenceSource` is a fallback producer.
  - `AudioSink` — pure virtual `Push(const AudioBufferF&) noexcept`.
    `PeakMeter` computes per-channel absolute peak (RT-safe; its internal
    `std::vector` only grows, so steady-state Push is allocation-free).
- Test: `test_sourcesink.cpp` (`ae_audio_test_sourcesink`) — silence
  production, peak metering (incl. abs of negatives + out-of-range query), and
  a custom ramp source feeding the meter.
- Verified green in both static and shared builds (13/13 CTest total).

## 13. M2 status: COMPLETE

The Audio module (M2.1-M2.5) is implemented, tested, documented, and verified
green in both static and shared builds (13/13 CTest). It provides: sample
formats + conversions, the planar `AudioBuffer`, the RT `IAudioProcessor`
contract, `AudioChain` (nestable), the platform-neutral `IAudioDevice`
abstraction (backends deferred to Platform), and source/sink helpers. Audio
depends ONLY on Core; all RT-path methods are allocation/lock/IO/throw-free.

## 14. M3 DSP module (in progress)

`engine/DSP` depends only on Core (and the standard library). It provides the
signal-processing building blocks used by the Audio engine and plugins.

### 14.1 M3.1 math + one-pole + oscillator (COMPLETE)

- `include/ae/dsp/Math.h` — pure inline helpers: `Clamp`, `Lerp`,
  `MidiNoteToFreq`/`FreqToMidiNote` (A4=69=440 Hz), `DbToGain`/`GainToDb`,
  and `FastPow2` (bit-level 2^x approximation for pitch envelopes).
- `include/ae/dsp/OnePole.h` — `OnePoleLowpass`: first-order recursive
  lowpass. Coefficient derived from cutoff/sample-rate in `Prepare()`/
  `SetCutoff()`; `Process()` is a single multiply-add, allocation-free.
- `include/ae/dsp/Oscillator.h` — `SineOscillator`: 2nd-order sine recurrence
  (no per-sample `sin()`); `Prepare`/`SetFrequency`/`Reset`; RT-safe.
- `include/ae/dsp/DSP.h` — module umbrella. `src/DSP.cpp` — anchor TU.
- Tests: `test_math.cpp`, `test_filters.cpp`, `test_oscillator.cpp`
  (frequency via zero-crossings, amplitude, step response, attenuation).
- Verified green in both static and shared builds (16/16 CTest total).

RT contract: all DSP `Process`/`Set*` methods are allocation/lock/IO/throw-free;
configuration (sample rate, cutoff, frequency) is set in `Prepare`/`Set*`.

### 14.2 M3.2 biquad + ADSR (COMPLETE)

- `include/ae/dsp/Biquad.h` — `Biquad` second-order IIR (RBJ cookbook):
  `BiquadType` = Lowpass/Highpass/Bandpass/Notch/Allpass. Transposed
  direct-form-II; coefficients recomputed in `Prepare`/`SetType`/`SetFrequency`/
  `SetQ`. `Process()` is one multiply-add chain, allocation-free.
- `include/ae/dsp/Adsr.h` — `Adsr` linear envelope with stages
  Idle/Attack/Decay/Sustain/Release. `GateOn`/`GateOff`, segment times in
  seconds (converted to per-sample increments). Uses a 1e-4 snap epsilon so
  float accumulation reliably reaches exact 0/1 boundaries (avoids denormals).
  Tolerates set-before-Prepare (guards zero sample rate).
- Tests: `test_biquad.cpp` (pass/stop-band gain per type via steady-state
  sine), `test_adsr.cpp` (A/D/S stages, release to idle, retrigger).
- Verified green in both static and shared builds (18/18 CTest total).

### 14.3 M3.3 oscillators, noise, LFO (COMPLETE)

- `include/ae/dsp/Oscillators.h` — `PolyOscillator` with `Waveform` =
  Saw/Square/Triangle, band-limited via `PolyBlep` (polynomial band-limited
  step) to suppress aliasing at the discontinuity. Phase-accumulator based so
  pitch changes instantly (no wavetable crossfade). Triangle = leaky-integrated
  band-limited square, rescaled. `Process()` allocation-free.
- `include/ae/dsp/Noise.h` — `WhiteNoise` (xorshift32, deterministic, uniform
  [-1,1]), `PinkNoise` (Paul Kellet 7-tap economy filter, ~-3 dB/oct), `Lfo`
  (sine recurrence, bipolar `Process()` / unipolar `ProcessUnipolar()`).
- Tests: `test_oscillators.cpp` (range + zero-crossing frequency),
  `test_noise.cpp` (range, determinism, LFO swing).
- Verified green in both static and shared builds (20/20 CTest total).

### 14.4 M3.4 delay and reverb (COMPLETE)

- `include/ae/dsp/Delay.h` — `DelayLine` (circular buffer sized `maxDelay+1`,
  `Prepare`/`Read`/`Write`/`Process`/`Clear`, allocation-free) and `Delay`
  (feedback delay: `d = Read(delaySamples_); Write(x + feedback_*d); return d`).
  Delay time set in seconds, converted to integer tap at `Prepare`/`SetDelayTime`.
- `include/ae/dsp/Reverb.h` — Freeverb-style `Reverb`: 8 feedback comb filters
  (dampened) in parallel into 4 allpass filters in series, stereo-spread via the
  Freeverb offset table. `Prepare` preallocates all buffers; `Process` is
  allocation-free and RT-safe.
- Tests: `test_delay.cpp` — `TestDelayLine` (tap alignment: impulse emerges after
  exactly D samples), `TestDelayFeedback` (feedback decay), `TestReverbTail`
  (finite, bounded output tail).
- Verified green in both static and shared builds (21/21 CTest total).

### 14.5 M3.5 state-variable filter, Moog ladder, waveshaper (COMPLETE)

- `include/ae/dsp/Filters.h` — `StateVariableFilter` (Chamberlin topology;
  simultaneous lowpass/bandpass/highpass from one cutoff, clamped for stability
  below fs/6) and `MoogLadder` (4-stage one-pole cascade with saturating
  feedback, classic Moog response). Both allocation-free, RT-safe.
- `include/ae/dsp/Waveshaper.h` — `Waveshaper` with `Shape` = SoftClip (tanh),
  HardClip, CubicFold; `SetDrive` input gain. No internal oversampling (callers
  oversample externally for alias control). Allocation-free, RT-safe.
- Tests: `test_filters2.cpp` (SV LP/HP/BP response, Moog bounded + LP rolloff,
  waveshaper bounded/hard-clip/nonlinear).
- Verified green in both static and shared builds (22/22 CTest total).

**M3 DSP module is now COMPLETE** (M3.1–M3.5): math, one-pole, sine
oscillator, biquad, ADSR, polyBLEP oscillators, noise/LFO, delay, reverb,
state-variable + Moog ladder filters, waveshaper.

### 14.6 M4.1 graphics foundation (COMPLETE)

- New module `engine/Graphics` (`ae::gfx`), depends on Core only.
- `include/ae/gfx/Geometry.h` — `Color` (RGBA8, `Rgb`/`Transparent`, equality)
  and `Rect` (float x/y/w/h, `Contains` with left/top inclusive and
  right/bottom exclusive, `Right`/`Bottom`/`IsEmpty`). Skia-independent.
- `include/ae/gfx/Surface.h` — headless RGBA8 `Surface` (`Resize`/`Clear`/
  `GetPixel`). Identical public API in both modes.
- **Skia sourcing decision:** Skia is ON by default via a pinned prebuilt
  fetch (`AE_SKIA_FETCH=ON`): macOS (arm64/x64) and Linux (x64) download a
  SHA256-pinned Aseprite Skia m124 release zip at configure time into
  `_deps/skia/`; any download failure falls back to the CPU renderer with a
  warning (configure never hard-fails). Windows has no pinned fetch — the
  available prebuilt is built `/MT` (static CRT), incompatible with our
  `/MD` + Qt — so Windows uses the CPU fallback unless `AE_SKIA_DIR` points
  at a user-built `/MD` Skia. `AE_SKIA_DIR` (manual) always takes precedence
  over the fetch; `AE_SKIA_FETCH=OFF` disables fetching entirely. Rationale:
  building Skia from source needs gn/ninja/depot_tools and is multi-GB/slow —
  wrong default for incremental milestones and CI. Pinned prebuilt is
  reproducible and fast; isolating it behind `ae_gfx` keeps the choice
  reversible for the SDK release. Note: the prebuilt's bundled zlib exports
  only Chrome-prefixed (`Cr_z_`) symbols while freetype references the plain
  names, so fetched builds compile `SkiaZlibShim.cpp` forwarding the four
  inflate entry points.
- Tests: `test_geometry.cpp` (color equality, rect containment, surface
  resize/clear/getpixel + out-of-bounds).
- Verified green in both static and shared builds (23/23 CTest total).

### 14.7 M4.2 canvas display list and image container (COMPLETE)

- `include/ae/gfx/Canvas.h` — retained-mode `Canvas` recording a display list
  of `DrawCommand`s (`FillRect`/`FillCircle`/`DrawLine`, `ShapeKind`
  Rect/Circle/Line). `Begin()` resets the list. Skia-independent; this is the
  canonical drawing description the GUI runtime and Skia backend consume. Not
  RT-safe (UI/setup thread only).
- `include/ae/gfx/Image.h` — `Image` RGBA8 container (`Resize`/`Width`/`Height`/
  `Pixels`) plus `DecodePng` static (returns false in the CPU fallback; wired to
  Skia when `AE_SKIA_DIR` is set). Currency for the AI image pipeline + GUI.
- Tests: `test_canvas.cpp` (command recording, begin-clears, image dims +
  decode stub).
- Verified green in both static and shared builds (24/24 CTest total).

### 14.8 M4.3 extended canvas commands + Skia replay bridge (COMPLETE)

- `Canvas.h` extended: `ShapeKind` now Rect/RoundRect/Circle/Line/
  LinearGradient/Text; `FillStyle` enum; `DrawCommand` gained `cornerRadius`,
  `color2` (gradient end), `fontSize`, `text`. New recording methods
  `FillRoundRect`, `FillLinearGradient`, `DrawText`.
- `include/ae/gfx/SkiaBackend.h` + `src/Graphics.cpp` — `ReplayToSkia(canvas,
  skCanvas)` translates a display list into a `SkCanvas`. Always declared;
  returns false in the CPU fallback. Full replay wired when `AE_SKIA_DIR` set.
  `SkCanvas*` passed as `void*` so engine code never includes Skia headers.
- Tests: `test_canvas.cpp` extended (roundrect/gradient/text recording + replay
  stub).
- Verified green in both static and shared builds (24/24 CTest total).

### 14.9 M5.1 GUI runtime foundation (COMPLETE)

- New module `engine/GUI` (`ae::gui`), depends on Core + Graphics. **No Qt
  linkage** by design (Qt is Designer-only).
- `include/ae/gui/Widget.h` — `Widget` base: retained tree, parent-relative
  `bounds_`, `Layout` (virtual, recurses to children), `Paint(gfx::Canvas&)`
  (virtual), `AddChild`/`Children` (parent owns child lifetime), `MarkDirty`/
  `IsDirty`.
- `include/ae/gui/Widgets.h` — `Panel` (solid background container) and
  `Label` (single line of text) as minimal composeable building blocks.
- UI-thread only, NOT RT-safe; produces `ae::gfx` display lists consumed by the
  Skia backend or tests.
- Tests: `test_widget.cpp` (tree+layout, paint→display list, dirty flag).
- Verified green in both static and shared builds (25/25 CTest total).

### 14.10 End-to-end workflow & project model (DESIGN LOCKED)

Product/experience decisions confirmed with the user:

- **Designer = standalone Qt desktop app** (the only Qt code). It is the central
  hub: create project, set plugin identity/formats/targets, connect AI image
  providers (user's own keys), generate/edit UI, build & export. Not embedded in
  an IDE; works identically on Windows/macOS/Linux.
- **Project file = `.aeproj`, JSON** (diff-friendly, easy parse/validate),
  versioned with explicit migration hooks. Holds plugin metadata, format flags,
  the AEUIS (structured UI IR), parameter definitions, build/export config. The
  single source of truth; everything else is generated from it.
- **AI pipeline:** prompt + reference image → AI model → transparent PNG →
  decomposition stage → **AEUIS** (real widgets + parameter bindings, never a
  flat image) → stored in `.aeproj` → Designer renders AEUIS as live editable
  widgets. Generated code is reviewable and compiled before "success".
- **IDE export = CMake core + IDE shims (both).** Designer emits one portable
  CMake project, then generates a thin VS 2026 `.sln` (Windows) or Xcode
  project (macOS) over it. CMake stays the source of truth; IDEs are optional
  front-ends, preserving cross-platform portability.
- **Designer flow = generate + open IDE.** Primary path hands off to VS 2026 /
  Xcode for deep debugging and custom DSP; headless build retained internally.
- Two working modes: Designer-only (no IDE) and Designer → IDE.

### 14.11 M5.3 knob, theme, linear layout (COMPLETE)

- `include/ae/gui/Controls.h` — added `Knob` (rotary, vertical/horizontal drag
  with adjustable sensitivity, 270-degree indicator arc). Parameter-bound like
  Slider/Button.
- `include/ae/gui/Theme.h` — `Theme` value type (background/panel/track/fill/
  knob/text/accent colors + fontSize/cornerRadius) for consistent, AI-recolorable
  styling.
- `include/ae/gui/Layout.h` — `LinearLayout` (Horizontal/Vertical, optional
  gap) stacking children edge-to-edge along the main axis, full cross axis.
- Tests: `test_layout.cpp` (knob drag/paint, horizontal+vertical layout math,
  theme defaults).
- Verified green in both static and shared builds (27/27 CTest total).

### 14.12 M6.1 plugin engine foundation (COMPLETE)

- New module `engine/Plugin` (`ae::plugin`), depends on Core + Audio.
- `PluginDescription.h` — plugin identity (name/vendor/version/bundleId/uniqueId)
  + `PluginFormat` bitmask (Vst3/AudioUnit/Aax/Clap/Standalone) with `HasFormat`.
- `PluginParameter.h` — automatable parameter with normalized [0,1] + real-world
  range and `ToReal`/`ToNormalized` mapping.
- `PluginProcessor.h` — `IPluginProcessor` extends `IAudioProcessor` with
  `SetParameter`/`GetParameter`/`NumParameters` (RT-safe: set = plain store).
- `GainPlugin.h` — reference stereo gain plugin (one dB parameter), the template
  the Designer / AI generator emit. Process() allocation-free, noexcept.
- `Vst3Wrapper.h` + `src/Plugin.cpp` — `CanBuildVst3()` gate. **VST3 is
  OPTIONAL** via `AE_VST3_SDK_DIR`; when set, `AE_PLUGIN_HAS_VST3` is defined
  and the real factory/controller/processor compile (SDK entry points isolated
  in src, never in public headers). Without it, a stub keeps the module green.
- `CanBuildVst3` is exported with `AE_PLUGIN_API` (required for shared builds).
- Tests: `test_plugin.cpp` (formats, parameter mapping, gain process at 0/-60 dB,
  description, VST3 gate).
- Verified green in both static and shared builds (28/28 CTest total).

### 14.13 M6.2 VST3 build pipeline / bundle layout (COMPLETE)

- `Bundle.h` — `BundleKind` enum (Vst3/Clap/AudioUnit/Aax/Standalone) and
  `BundleLayout` struct (kind / bundleName / entryPath / outputDir) with a
  static `BundleLayout::For(PluginDescription, BundleKind, osName, arch)` that
  resolves the platform-correct bundle tree:
  - VST3 (win): `Contents/x86_64-win/<name>.vst3`
  - VST3 (mac): `Contents/MacOS/<name>`
  - Clap: `<name>.clap`; AudioUnit: `.component`; AAX/Standalone likewise.
  - `BundleLayout` is exported with `AE_PLUGIN_API` (shared-build symbol).
- `cmake/AEPlugin.cmake` — `ae_add_plugin(target [FORMATS ...] [PLUGIN_NAME ...])`
  packaging helper. Emits the bundle skeleton directories + a `bundle.manifest`
  via a POST_BUILD step and exports `AE_PLUGIN_BUNDLE_ROOT` to the parent scope.
  Real VST3 binary placement is gated on `AE_VST3_SDK_DIR` (optional-SDK seam,
  consistent with M4 Skia / M6.1 VST3). Wired into `Plugin/CMakeLists.txt` via
  `list(APPEND CMAKE_MODULE_PATH ...)` + `include(AEPlugin)`.
- Tests: `test_bundle.cpp` (VST3 Windows/macOS, Clap, AudioUnit layouts).
- Verified green in both static and shared builds (29/29 CTest total).

### 14.14 M6.3 plugin registry + export validation (COMPLETE)

- `PluginRegistry.h` — SDK-independent catalogue of plugin factories. The seam a
  host / Designer / AI generator walks: `Register(desc, factory)` (uniqueId must
  be unique), `NumPlugins`, `DescriptionAt`, `FindById`, `CreateAt`,
  `CreateById`. Factories are `std::function<unique_ptr<IPluginProcessor>()>`;
  the registry owns only factories, callers own the processors. Setup-thread
  only (never RT). Exported with `AE_PLUGIN_API` (shared-build symbol).
- `ExportValidation.h` + impl in `src/Plugin.cpp` — `ValidateExport(desc[, params])`
  gate the build pipeline / Designer call before packaging. `ExportIssue` enum
  (MissingName/Vendor/BundleId, BadUniqueId≠4 chars, NoFormats, NoOutputs,
  NoParameters, EmptyParameterName, BadParameterRange, BadParameterDefault) +
  `ExportReport` (ok + issues) + `ToString(ExportIssue)` for UI/logging. Pure,
  allocation-light, no SDK dependency.
- **Decision:** M6.3 is intentionally SDK-free. The "real VST3 factory" wiring
  cannot be compiled/tested without the VST3 SDK present, so adding it would
  violate the build-gated / meaningful-test discipline. The registry + validator
  are what the host/Designer/AI actually need to enumerate, instantiate, and
  validate plugins, and they stay 100% testable. Real VST3 entry-point wiring
  remains isolated behind `AE_PLUGIN_HAS_VST3` (activated only when
  `AE_VST3_SDK_DIR` is supplied) — see M6.1/M6.2.
- Both `PluginRegistry` and `ExportReport`/`ValidateExport`/`ToString` exported
  with `AE_PLUGIN_API` (caught & fixed a shared-only LNK2019, the recurring
  export-macro gotcha).
- Tests: `test_registry.cpp` (register/duplicate-reject/enumerate/find/create by
  index+id, empty-factory reject, clear; validation pass + each failure mode).
- Verified green in both static and shared builds (30/30 CTest total). **M6
  Plugin Engine declared feature-complete.**

### 14.15 M7.1 JSON DOM (Core) (COMPLETE)

- New `ae/core/Json.h` + `src/Json.cpp` — dependency-free JSON DOM for the
  `.aeproj` project file (M7) and other structured text. Full RFC 8259 grammar:
  null / bool / number (double) / string / array / object. Objects preserve
  insertion order (vector of key/value pairs) for stable, diff-friendly output.
- API: typed constructors + `Json::Array()`/`Json::Object()` factories; `Is*()`
  guards + `As*()` accessors; `PushBack`/`At`/`Size` (array); `Set`/`Find`/
  `Members` (object, overwrite keeps position); `Dump(pretty)` (compact default,
  4-space pretty mode); strict `Json::Parse` returning `Result<Json>` with the
  byte offset of the first error.
- Serializer: integers printed without decimal point, finite non-ints via
  `%.17g`; string escaping (`\" \\ \b \f \n \r \t`, `\u00xx` for control chars).
  Parser: full escape + `\u` (BMP, UTF-8 encoded) support, strict trailing-data
  rejection.
- `Json` exported with `AE_CORE_API` (class-level covers static `Parse`).
- Added to `Core.h` umbrella; `Json.cpp` added to both static/shared source lists.
- Tests: `test_json.cpp` (scalars, escapes + round-trip, arrays, objects +
  insertion/overwrite order, nested, pretty + round-trip, error cases).
- Verified green in both static and shared builds (31/31 CTest total).

### 14.16 M7.2 .aeproj project model (COMPLETE)

- New module `engine/Project` (`ae::project`), depends on Core + Plugin.
- `Project.h` — the single source of truth (§14.10). Holds a
  `plugin::PluginDescription` (identity + format targets + io) and a
  `ProjectBuildConfig` (format="CMake", ideTarget="vs2026"|"xcode"|"none",
  headlessBuild). `version` is the schema version (`kCurrentVersion = 1`).
- Serialization: `ToJson()` (pure) emits a versioned object
  `{version, description{...formats:[...]}, build{...}}`; `FromJson(json)`
  parses with defaults for missing fields, ignores unknown fields
  (forward-compatible), and runs `Migrate()` hooks forward when an older
  schema is loaded. Formats serialize as an array of strings
  (`["vst3","clap",...]`) for readability/diff-friendliness.
- File I/O: `Load(path)` / `Save(path)` go through `ae::File`
  (Save uses pretty 4-space Dump for diff-friendly `.aeproj`). Not RT-safe.
- `Project` exported with `AE_PROJECT_API`. Added `add_subdirectory(engine/Project)`
  to the root (after Plugin).
- Tests: `test_project.cpp` (full round-trip, JSON shape, defaults + unknown-field
  tolerance, non-object error, real temp-file save/load + missing-file failure).
- Verified green in both static and shared builds (32/32 CTest total).

### 14.17 M7.3 AEUIS intermediate representation (COMPLETE)

- New `ae/project/AeuIS.h` + impl in `src/Project.cpp` — the structured UI IR the
  AI pipeline produces and the Designer renders as live widgets (§14.10). NEVER a
  flat image: every node is a real widget.
- `AeuNodeKind` (Panel/Label/Slider/Button/Knob — mirrors M5 GUI widgets);
  `AeuNode` holds layout rect (x/y/w/h), style (background/foreground 0xAARRGGBB,
  fontSize, text), an optional `parameterIndex` binding (-1 = unbound), and
  children. `AeuTree` wraps a root node + `CountNodes()` (recursive).
- Serialization: `AeuNode::ToJson`/`FromJson` (kind as string, numeric fields,
  nested `children` array); `AeuTree::ToJson`/`FromJson`. Pure, UI/setup-thread
  only, no rendering here — the Designer/AI code walks the tree to build the live
  `gui::Widget` tree and bind parameters.
- `AeuNode` + `AeuTree` exported with `AE_PROJECT_API` (caught & fixed a
  shared-only LNK2019 on `AeuNode::ToJson`, the recurring export-macro gotcha).
  `AeuIS.h` added to the `Project.h` umbrella.
- Tests extended in `test_project.cpp`: AEU round-trip (panel + knob w/ binding +
  label), node count, non-object + bad-children errors.
- Verified green in both static and shared builds (32/32 CTest total). **M7
  Project System declared feature-complete** (project model + JSON + AEUIS).

### 14.18 M8.1 Designer core (Qt-free) + Qt seam (COMPLETE)

- New opt-in module `designer/` (root `add_subdirectory(designer)` guarded by
  `AE_BUILD_DESIGNER`, default **OFF**) so the engine itself never links Qt.
- `ae_designer_core` — 100% Qt-free (depends on Core + Project + GUI + Graphics),
  always built when the module is enabled, fully unit-tested.
  `DesignerController`: `NewProject(name)` (fresh project + default panel AEUIS),
  `LoadProject`/`SaveProject` (.aeproj with the AEUIS nested under the `aeu`
  key), `BuildWidgetTree()` (walks the AEUIS and builds a live `gui::Widget` tree
  — Panel/Label/Slider/Button/Knob — binding parameter-bound controls to an
  internal `gui::ValueParameter` store by index). Controller owns the tree.
  Accessors `GetProject()`/`GetAeu()` (named to avoid colliding with the `Project`
  type).
- **Qt seam (optional-SDK pattern):** `find_package(Qt6 QUIET COMPONENTS Widgets)`.
  When Qt6 is found, `ae_designer_app` (the only Qt TU, `app/main.cpp`) is built;
  otherwise it is skipped cleanly with a status message and the core still builds.
  Mirrors the Skia/VST3 seams — the build stays green with or without Qt.
- `AE_DESIGNER_API` added to `Export.h`; `DesignerController` exported.
- Tests: `test_controller.cpp` (new project, build-from-AEUIS with knob binding +
  label, rebuild replaces tree, unbound control, save/load round-trip + missing
  file). Qt-free.
- Verified green in both static and shared builds: **33/33 with Designer ON**,
  **32/32 engine-only (Designer OFF, default)**.

### 14.19 M9.1 AI pipeline seams (COMPLETE)

- New module `engine/AI` (`ae::ai`), depends on Core + Graphics + Project.
  SDK-independent seams only — real providers/decomposers (network, vision
  models) are isolated in src and gated behind optional SDK vars (Skia/VST3
  pattern), so the pipeline is fully testable with fakes.
- `ImageProvider.h` — `IImageProvider` (async-by-contract `Generate(request)` ->
  encoded PNG bytes; `Name()`), `GenerationRequest` (prompt/model/transparent/
  optional reference PNG), `GenerationResult` (pngBytes/model). The engine sees
  only the interface; users plug in their own model+keys at runtime (Designer).
- `UiDecomposer.h` — `IUiDecomposer` (`Decompose(gfx::Image, DecomposeHint)` ->
  `AeuTree`, NEVER a flat image), `DecomposeHint` (maxNodes/preferKnobs), and a
  deterministic `DefaultHeuristicDecomposer` (grid of parameter-bound knobs sized
  to the image, each node binding its own param slot; model-free reference impl).
- `AE_AI_API` added to `Export.h`; both interfaces + the default decomposer
  exported. `AI.h` umbrella. `add_subdirectory(engine/AI)` added to the root.
- Tests: `test_pipeline.cpp` (fake provider contract + empty-prompt error, grid
  decompose 3x3=9 knobs + bounds checks, slider mode, invalid-image error, full
  prompt->provider->decompose->AEUIS pipeline with fakes).
- Verified green in both static and shared builds (33/33 CTest total).

### 14.20 M9.2 AI orchestrator (COMPLETE)

- New `AiPipeline` (`ae::ai`) ties the M9.1 seams into the single call the
  product is built around (§14.10): `prompt (+ ref image) -> IImageProvider ->
  PNG -> decode -> IUiDecomposer -> AEUIS`. Qt-free, SDK-independent; the heart
  of "describe it, get a working plugin UI".
- The PNG -> `gfx::Image` decode step is itself a seam (`Decoder =
  std::function<Result<gfx::Image>(const std::vector<u8>&)>`) defaulting to
  `gfx::Image::DecodePng` (stub without Skia). Tests inject a fake decoder, so
  the whole pipeline runs green with no network, model, or codec.
- `GenerateUi(req)` validates the prompt, generates the PNG, decodes, decomposes,
  then sanity-checks the AEUIS (non-empty, unique parameter bindings; unbound
  nodes with parameterIndex < 0 are allowed). Returns `PipelineResult { AeuTree,
  model, pngBytes }` or the first `Error` (empty prompt / provider error / empty
  PNG / decode failure / invalid image / empty UI / duplicate binding).
- `AE_AI_API` on `AiPipeline` (shared-build symbol export). `AI.h` umbrella
  includes `AiPipeline.h`. `AiPipeline.cpp` added to `ae_ai`.
- Tests: `test_orchestrator.cpp` (fake provider + fake decoder + real
  DefaultHeuristicDecomposer): happy path (4 knobs, model + png propagated,
  prompt reached provider), empty-prompt rejection, provider-error propagation,
  empty-PNG rejection, decode-failure propagation.
- Verified green in both static and shared builds (34/34 CTest total).

### 14.21 M9.3 AI -> Designer bridge (COMPLETE)

- Closes the product loop (§14.10): `prompt -> AiPipeline -> AEUIS ->
  DesignerController -> live widget tree -> .aeproj`. Qt-free, model-free,
  fully integration-tested.
- `DesignerController::SetAeu(const AeuTree&)` added as the bridge entry point:
  replaces the current AEUIS with a generated one (discards any built tree);
  `BuildWidgetTree()` then realizes it as live, parameter-bound widgets. The
  designer core stays dependency-clean (Core + Project + GUI + Graphics) - it
  does NOT depend on AI; the AI->Designer wiring is exercised by the test, which
  links both `ae::ai` and `ae::designer`.
- The generated AEUIS round-trips through `.aeproj`: a pipeline-produced tree
  saved and reloaded into a fresh controller rebuilds the same widgets/bindings.
- Tests: `designer/tests/test_bridge.cpp` (real `AiPipeline` with fake provider +
  fake decoder + real `DefaultHeuristicDecomposer` feeding the designer): 6-knob
  prompt -> 6 bound knob widgets, save/reload round-trip (4 knobs), and
  empty-prompt-produces-no-tree. Registered only when `AE_BUILD_DESIGNER=ON`.
- Verified green: Designer-ON static 36/36, Designer-ON shared 36/36; engine-only
  default reset to static 34/34.

### 14.22 M10.1 generation session / variation library (COMPLETE)

- New `GenerationSession` + `Variation` (`ae::ai`) - the user-facing flow (§14.10):
  describe a plugin, generate interface variations, pick one to keep. Qt-free,
  SDK-independent; drives the M9.2 `AiPipeline` and retains every produced
  variation.
- `Variation` is plain data: `id`, `prompt`, `model`, the decomposed `AeuTree`,
  and the generated PNG bytes (preview/caching). The session owns a library of
  variations, a selected variation, and a monotonically increasing id space
  (`NextId()` = max existing + 1, continues across Load).
- API: `Generate(prompt, model) -> Result<u32>` (runs the pipeline, stores the
  variation, returns its id), `Select/Find/Selected`, `Remove` (clears selection
  if the removed one was selected), `NumVariations/VariationAt`.
- Persistence: `Save/Load` a `.aigen` JSON manifest (schema-versioned; variations
  array with id/prompt/model/aeu/png). PNG bytes are stored as a numeric array so
  the manifest is portable and diff-friendly. Load replaces the library, clears
  selection, and sets `nextId_` from the max loaded id.
- `AE_AI_API` on `GenerationSession`; `GenerationSession.cpp` added to `ae_ai`;
  `AI.h` umbrella includes it. Depends only on Core + gfx + project (via the
  pipeline), no new module deps.
- Tests: `test_session.cpp` (real `AiPipeline` with fakes): generate/select
  (ids 1,2; next 3; prompt + AEUIS retained; miss keeps selection; empty prompt
  stores nothing), remove (selection cleared), and `.aigen` save/load round-trip
  (3 variations, ids continue at 4, select after load, missing manifest fails).
- Verified green in both static and shared builds (35/35 CTest total).

### 14.23 M10.2 export bundle (COMPLETE)

- New `ExportBundle::Export(ExportRequest) -> Result<ExportManifest>` (Project
  module, `AE_PROJECT_API`) - the bridge from the AI/Designer flow to the
  build/export stage (§14.10): an approved design (Project + generated AEUIS)
  becomes a ready-to-build project skeleton on disk.
- Validation gate first: runs `plugin::ValidateExport(description)` (M6.3) and
  rejects an empty interface (widget count <= root). On failure NOTHING is
  written; the returned Error lists the human-readable issues.
- Emits, under `<outputDir>/`: `<name>.aeproj` (project + AEUIS, single source of
  truth), `CMakeLists.txt` (generated build: `ae_add_plugin(...)` with
  name/vendor/bundleId/uniqueId/formats/inputs/outputs/aeproj),
  `cmake/ae_plugin.cmake` (IDE shim include so projects open before the SDK path
  is set), and `assets/manifest.json` (widget inventory: count, root size,
  top-level kinds). `ExportManifest` returns all written paths + widget count.
- No new module deps (Project already links Plugin); depends only on Core +
  Plugin. Uses `ae::File` (not RT-safe). `ExportBundle.cpp` added to `ae_project`.
- Note: `ae::Result` operator bool is TRUE on success - error checks use
  `if (auto r = ...; !r) return Error(r.Error());`.
- Tests: `test_export.cpp` - full bundle write (all 4 files exist, project
  round-trips AEUIS, CMake mentions plugin + CLAP, manifest widgetCount), and the
  validation gate (bad identity + empty UI rejected, nothing written on failure).
- Verified green in both static and shared builds (36/36 CTest total).

### 14.24 M10.3 full platform flow (COMPLETE)

- One Qt-free, model-free integration test (`designer/tests/test_fullflow.cpp`)
  that exercises the entire product loop (§14.10) end to end:
  `prompt -> GenerationSession/AiPipeline (fake provider + fake decoder + real
  DefaultHeuristicDecomposer) -> AEUIS -> DesignerController.SetAeu +
  BuildWidgetTree -> live widgets -> ExportBundle.Export -> on-disk skeleton ->
  reload the exported .aeproj into a fresh Designer and rebuild`.
- Asserts the whole chain: 6-knob variation generated + selected, 6 bound knob
  widgets realized, export writes project+cmake with widgetCount = 6 knobs +
  root, and the reloaded project rebuilds the same 6 widgets / 6 bindings.
- Registered only when `AE_BUILD_DESIGNER=ON` (spans AI + Designer + Project);
  links `ae::designer ae::ai ae::project`. No Qt, no network, no codec.
- First post-build ctest run showed a one-off `ae_designer_test_controller`
  failure (file-lock race immediately after linking); two clean re-runs were
  green - not a code defect.
- Verified green: Designer-ON static 39/39, Designer-ON shared 39/39; engine-only
  default reset to static 36/36.

### 14.25 M11.1 format adapter registry + export skeleton reconciliation (COMPLETE)

- New `FormatAdapterRegistry` + `FormatAdapter` (Plugin module, `AE_PLUGIN_API`):
  maps each `PluginFormat` (VST3/AU/AAX/CLAP/Standalone) to its `BundleKind`,
  display name, and `sdkAvailable` (driven by the optional-SDK seam - only VST3,
  via the existing `CanBuildVst3()`/`AE_PLUGIN_HAS_VST3`). API: `All()` (stable
  order), `Find`, `IsBuildable`, `BundleName(pluginName, fmt)` (reuses
  `BundleLayout::For`), `BundleKindFor`. SDK-free, allocation-light.
- Reconciled the M10.2 export skeleton to the REAL `ae_add_plugin` contract
  (`engine/Plugin/cmake/AEPlugin.cmake`): the generated `CMakeLists.txt` now
  emits `ae_add_plugin(<slug> PLUGIN_NAME <name> VENDOR .. BUNDLE_ID ..
  UNIQUE_ID .. FORMATS <lowercase tokens>)` - target-first, lowercase formats -
  instead of the earlier NAME/INPUTS/OUTPUTS/AEPROJ form that never matched.
  The `cmake/ae_plugin.cmake` shim is kept as an optional pre-SDK stub include.
- Asset manifest (`assets/manifest.json`) now carries a `formats` array from the
  registry: `{ format, bundle (e.g. "Gain.vst3"), buildable }` per selected
  format, so the Designer/CI knows what can be packaged for real vs. skeleton.
- `FormatAdapterRegistry.h` added to the `Plugin.h` umbrella and `Plugin.cpp`.
  No new module deps. `AEPlugin.cmake` packaging itself is unchanged (already
  target + FORMATS based); only the generated skeleton was brought in line.
- Tests: extended `test_registry.cpp` (`TestFormatAdapterRegistry`: adapter
  count/order, find/bundle-kind, per-format bundle names, buildable tracks the
  SDK seam, AAX never buildable) and `test_export.cpp` (lowercase `clap` token +
  `PLUGIN_NAME`, manifest `formats` array length).
- Verified green in both static and shared builds (36/36 CTest total).

### 14.26 M11.2 build manifest + ae_add_plugin argument completeness (COMPLETE)

- Refactored `engine/Plugin/cmake/AEPlugin.cmake` into testable pure helpers plus
  the `ae_add_plugin` entry point:
  - `ae_plugin_bundle_name(<fmt> <name> <out>)` - per-format bundle file name
    (`vst3→.vst3`, `clap→.clap`, `au→.component`, `aax→.aaxplugin`,
    `standalone→<name>`).
  - `ae_plugin_format_buildable(<fmt> <out>)` - ON only when a real SDK seam
    exists (currently VST3 via `AE_VST3_SDK_DIR`); all others skeleton-only.
  - `ae_plugin_build_manifest(<name> <target> <formats> <out>)` - pure JSON
    builder for the aggregate build manifest.
  - `ae_add_plugin(<target> [FORMATS ...] [PLUGIN_NAME] [VENDOR] [BUNDLE_ID]
    [UNIQUE_ID])` now consumes the full identity metadata and writes a
    configure-time `<build>/bundles/build-manifest.json` (plugin, target,
    vendor, bundleId, uniqueId, vst3Sdk, and a per-format
    `{format,bundle,buildable}` array) in addition to the per-format
    `bundle.manifest` skeleton (now including vendor/bundleId/uniqueId/buildable).
    The real VST3 copy remains gated behind `AE_VST3_SDK_DIR`.
- New script-mode test `engine/Plugin/tests/cmake/test_aeplugin.cmake` (+ tiny
  `tests/cmake/project` mini-project and `dummy.c`) registered as CTest
  `ae_plugin_test_aeplugin`: asserts the pure helpers and drives a full
  `ae_add_plugin` configure of the mini-project, then validates the emitted
  `build-manifest.json` (target, formats, bundleId) via `file(READ)`/`string(FIND)`.
  Runs with only `cmake` (no SDK), so it is always addable.
- No C++ code or module deps changed; packaging logic only. Verified green across
  static (37/37), shared (37/37), and Designer-ON (40/40) CTest; cache reset to
  static default.

### 14.27 M11.3 VST3 module entry wiring behind AE_PLUGIN_HAS_VST3 (COMPLETE)

- New `Vst3Module` + `kVst3EntrySymbol` (`engine/Plugin/include/ae/plugin/
  Vst3Module.h`, `AE_PLUGIN_API`): the SDK-independent description of a packaged
  VST3 binary - `bundleName`, `entryPath`, `entrySymbol` (always
  `"GetPluginFactory"`). `Vst3Module::For(desc, osName, arch)` reuses
  `BundleLayout::For(BundleKind::Vst3)` so the module descriptor and the bundle
  layout can never disagree.
- New exported C entry point `aevst3_get_plugin_factory()` (declared in
  `Vst3Module.h`, defined in `Plugin.cpp`): the one symbol a VST3 host resolves.
  It returns an opaque `void*` (the host casts back to `IPluginFactory*`) so no
  VST3 SDK header leaks into public headers. Compiled to the real factory only
  under `AE_PLUGIN_HAS_VST3`; otherwise a stub returning `nullptr`. Exported with
  `AE_VST3_EXPORT` (`__declspec(dllexport)` on Win, default visibility elsewhere).
- `Vst3Module.h` added to the `Plugin.h` umbrella. No new module deps; the VST3
  dependency stays fully optional and enclosed in `src`.
- Tests: extended `test_registry.cpp` (`TestVst3Module`: win/mac module
  descriptors, entry symbol literal, module/bundle agreement, null factory
  without the SDK).
- Verified green across static (37/37), shared (37/37 - the exported symbol
  links cleanly), and Designer-ON (40/40; the one `ae_designer_test_controller`
  failure was the known transient file-lock race and passed on re-run). Cache
  reset to static default (37/37).

### 14.28 M11.4 uniform module entry descriptor for all formats (COMPLETE)

- New `ModuleEntry` + `ModuleEntryRegistry` (`engine/Plugin/include/ae/plugin/
  ModuleEntry.h`, `AE_PLUGIN_API`): generalizes the M11.3 `Vst3Module` to every
  format. `ModuleEntry{format, bundleName, entryPath, entrySymbol, buildable}`
  with `HasEntrySymbol()` (false for AudioUnit/Standalone, which are referenced
  or launched rather than symbol-resolved).
  - `EntrySymbolFor(format)` - canonical exported symbol per format:
    VST3→`GetPluginFactory`, CLAP→`clap_entry`, AAX→`CreateEffect`,
    AudioUnit/Standalone→none.
  - `For(desc, format, osName, arch)` - builds the descriptor, reusing
    `FormatAdapterRegistry` (bundle kind + buildability) and `BundleLayout::For`
    so bundle/entry paths always match the packaging layout.
  - `ForAllFormats(desc, osName, arch)` - descriptors for the formats the plugin
    declares, in stable `FormatAdapterRegistry` order.
- No SDK headers involved; `buildable` mirrors the optional-SDK seam (only VST3
  possibly true). Added to the `Plugin.h` umbrella. No new module deps.
- Tests: extended `test_registry.cpp` (`TestModuleEntry`: per-format entry
  symbols, VST3/CLAP/AU descriptors, AU has no symbol, None→empty, and
  `ForAllFormats` honours declared formats in stable order).
- Verified green across static (37/37), shared (37/37), and Designer-ON (40/40);
  cache reset to static default (37/37).

### 14.29 M11.5 module entry metadata in the export asset manifest (COMPLETE)

- `ExportBundle` asset manifest (`assets/manifest.json`) per-format entries now
  carry the host-loadable module entry metadata from `ModuleEntryRegistry`
  (M11.4): each format object gains `entryPath`, `entrySymbol`, and
  `hasEntrySymbol` alongside the existing `format`/`bundle`/`buildable`. An
  exported project therefore tells a host/CI exactly which symbol to resolve
  (e.g. VST3 `GetPluginFactory` at `Contents/x86_64-win/<name>.vst3`) or that
  the format is launched/referenced rather than symbol-resolved (AudioUnit,
  Standalone).
- Implementation: `ExportBundle.cpp` includes `ModuleEntry.h` and, inside the
  existing `FormatAdapterRegistry` loop, builds a `ModuleEntry` per declared
  format (`win`/`x86_64`) and serializes the new fields. No new module deps; the
  Project module already links Plugin.
- Tests: extended `test_export.cpp` to assert the VST3 manifest entry's
  `entrySymbol == "GetPluginFactory"`, `entryPath` contains `<name>.vst3`, and
  `hasEntrySymbol` is true.
- Verified green across static (37/37), shared (37/37), and Designer-ON (40/40);
  cache reset to static default (37/37). M11 packaging/export milestone set is
  now feature-complete (11.1-11.5).

### 14.30 M12 — Qt-free Designer view-model export (COMPLETE)

The designer core (§14.19) renders an `AeuTree` whose child rects are
**relative to their parent**, which is awkward for a renderer that wants a flat
display list. M12 adds a Qt-free, UI-agnostic **view-model** that flattens the
tree into absolute coordinates — the clean seam the optional Qt app (§14.20)
binds to without re-deriving layout.

- New `designer/include/ae/designer/DesignerViewModel.h` + `src/DesignerViewModel.cpp`:
  - `ViewItemKind` (Panel/Label/Slider/Button/Knob) mirroring `AeuNodeKind`.
  - `ViewItem` — one renderable: stable pre-order `id` (0=root), `parentId`
  (kNoParent for root), kind, **absolute** `x/y/w/h`, background/foreground
  (0xAARRGGBB), font size, text, parameterIndex, depth, and `ToJson`.
  - `DesignerViewModel::BuildFromAeu(const AeuTree&)` — pre-order flatten that
  **accumulates offsets** so each item's rect is absolute; also counts bound
  controls (`BoundCount`, parameterIndex != kUnbound). `Items()`, `Count()`,
  `Width()/Height()` (root size), `ToJson()`, `kVersion=1`.
- Semantics: parent always precedes children (pre-order), root at index 0 with
  absolute (0,0,w,h); a child at relative (cx,cy) under a parent at absolute
  (px,py) yields absolute (px+cx, py+cy) — nested two-level offset accumulation
  verified. Empty tree -> count 0, bound 0, valid empty JSON.
- Pure logic, no Qt/GUI/I/O; UI-thread only (not RT). Self-contained (only
  `AeuTree` + `ae::Json`), so it is trivially unit-testable and reusable by any
  renderer (Qt app, software rasterizer, or the AI visual-diff pipeline).
- Tests: new `designer/tests/test_viewmodel.cpp` (`ae_designer_test_viewmodel`)
  — `TestViewModelStructure` (nested absolute coords + pre-order parent-before-
  child + kind mapping + BoundCount=1), `TestViewModelJson` (version/kind-name/
  absolute coords/boundCount round-trip), `TestEmptyAndFlat` (empty + single flat
  node). Wired in `designer/CMakeLists.txt` (source in both SHARED/STATIC lib;
  test target under `if(AE_BUILD_TESTS)`).
- Verified: static/shared default **37/37**, Designer-ON **41/41** (+1).

### 14.31 M12 (cont.) — DesignerController view-model accessor (COMPLETE)

Wires the M12 view-model (§14.30) into the Qt-free designer core so callers get
the renderer-agnostic snapshot directly from the controller instead of rebuilding
it from the AEUIS by hand.

- `DesignerController::BuildViewModel()` — lazily builds and **caches** a
  `DesignerViewModel` from the current AEUIS; returns a stable `const&`. The
  cache is invalidated (`viewModelDirty_ = true`) on every AEUIS-replacing call:
  `NewProject`, `SetAeu`, and `LoadProject`. Rebuild happens in place (same
  object, refreshed contents), so references stay valid across rebuilds.
- Header includes `DesignerViewModel.h`; new private members `viewModel_` +
  `viewModelDirty_`. Pure C++ (no Qt); UI-thread only, not RT — consistent with
  the rest of the controller.
- Tests: extended `test_controller.cpp` with `TestBuildViewModel` — verifies
  count/viewport/bound-count, root parentId, absolute child coords, that the
  accessor is cached (same reference), and that `SetAeu` invalidates so the next
  call reflects the new child (3 items).
- Verified: static default **37/37**, Designer-ON **41/41**; cache reset to
  static default (37/37).

### 14.32 M13 — Distribution packager / final packaging manifest (COMPLETE)

The final integration/packaging milestone. Ties the whole product loop (§14.10)
into one shippable summary: the **distribution manifest**. Where M10.2
(ExportBundle) writes the buildable project skeleton and M11.5 enriched the
asset manifest with per-format entry metadata, M13 rolls an already-exported
bundle plus the SDK-independent per-format module entry descriptors (M11.4) into
a single top-level `distribution.json` a build server / CI / the Qt app reads to
know exactly what was produced and how a host loads each packaged format.

- New `engine/Project/include/ae/project/DistributionManifest.h` +
  `src/DistributionManifest.cpp`:
  - `DistributionPackager::BuildManifest(ExportManifest, Project, os, arch)` —
    builds the JSON in memory (no I/O): `generator`, `version` (kVersion=1),
    `plugin` identity (name/vendor/bundleId/uniqueId), `formats[]` (per the
    stable `ModuleEntryRegistry::ForAllFormats` order: format name, bundle,
    entryPath, entrySymbol, hasEntrySymbol, buildable), `widgetCount`,
    `target` ("os/arch"), and `artifacts[]` (the four bundle files by name).
  - `DistributionPackager::Pack(...)` — calls BuildManifest, writes
    `<outputDir>/distribution.json`, and returns a `DistributionManifest`
    summary { manifestFile, outputDir, formatCount, buildableCount, widgetCount }.
  - Pure data in / one JSON file out; no SDK dependency (entry metadata from
    ModuleEntryRegistry, not real format wrappers). UI/setup-thread, NOT RT.
- Layering respected: lives in Project (depends on Core + Plugin); does not pull
  in the Designer view-model (Designer sits above Project). The Qt app / CI can
  read both the asset manifest (M11.5) and distribution.json (M13).
- Build wiring: `DistributionManifest.cpp` added to `ae_project` (SHARED + STATIC)
  in `engine/Project/CMakeLists.txt`; new `ae_project_test_distribution`.
- Tests: new `tests/test_distribution.cpp` — `TestPackWritesManifest` (export →
  pack → verify distribution.json exists, formatCount=2, widgetCount carried,
  buildableCount=0 without SDK, version, identity name, target "win/x86_64",
  4 artifacts, 2 formats, VST3 entry symbol/hasEntrySymbol/buildable) and
  `TestBuildManifestInMemory` (BuildManifest yields target "mac/arm64" without
  touching Pack).
- Verified: static default **38/38** (+1), shared **38/38**, Designer-ON
  **42/42** (+1); cache reset to static default (38/38).

### 14.33 M13.1 — End-to-end packaging flow integration test (COMPLETE)

Adds a single Qt-free integration test that exercises the **entire** product
loop through the final packaging gate, proving the full "describe it, get a
shippable packaged plugin project" promise in one run:

  prompt -> GenerationSession (fake provider + fake decoder + real
  DefaultHeuristicDecomposer) -> AEUIS
         -> DesignerController (SetAeu + BuildWidgetTree + BuildViewModel)
         -> ExportBundle.Export (skeleton + asset manifest)
         -> DistributionPackager.Pack (top-level distribution.json)

- New `designer/tests/test_distribute_flow.cpp`
  (`ae_designer_test_distribute_flow`, links ae::designer + ae::ai + ae::project):
  generates a 6-knob variation, builds the live widget tree (6 bound knobs),
  checks the M12 view-model (count 7 = 6 + root, bound 6), exports the bundle
  (widgetCount 7), then packs the distribution (formatCount 2 = vst3+clap,
  widgetCount carried, valid distribution.json with identity + 2 formats).
  Cleans up its temp dir; no Qt, no real format SDK.
- Wired in `designer/CMakeLists.txt` under `if(AE_BUILD_TESTS)`.
- Verified: static default **38/38**, Designer-ON **43/43** (+1); cache reset to
  static default (38/38).

### 14.34 M13.2 — SDK install + CMake package export (COMPLETE)

Hardening: packages the engine modules as a reusable, redistributable SDK so
downstream projects consume audioEngine exactly like a vended framework
(`find_package(ae CONFIG)` + `ae::core` etc.), not just from the source tree.

- Top-level `CMakeLists.txt` gains a guarded `AE_INSTALL_SDK` (default ON) block:
  - Installs the 8 engine module targets (`ae_core ae_audio ae_dsp ae_gfx ae_gui
    ae_plugin ae_project ae_ai`) to `lib`/`bin`, with `EXPORT_NAME` set so the
    exported names are `ae::core`, `ae::audio`, ... (matching the in-tree
    `ae::<mod>` aliases) rather than `ae::ae_<mod>`.
  - `ae_build_flags` (INTERFACE, linked PUBLIC by every module) is added to the
    export set so the exported link interface resolves.
  - Installs each module's `include/` tree to `include/`, the plugin packaging
    helper `AEPlugin.cmake` to `lib/cmake/ae`, and generates + installs
    `aeConfig.cmake` + `aeConfigVersion.cmake` (SameMajorVersion) +
    `aeTargets.cmake`.
- New `cmake/AeInstallConsumer.cmake` — script-mode (`cmake -P`) driver for the
  automated `ae_install_consumer` ctest: installs to a temp prefix, configures +
  builds + runs a tiny `find_package(ae CONFIG)` consumer linking `ae::core` +
  `ae::project` (prints a Path filename + Project name). Passes `ae_DIR` and
  `CMAKE_PREFIX_PATH` explicitly (prefix search alone is unreliable from script
  context), and for shared builds copies installed DLLs next to the consumer exe
  so the loader resolves them (fixes 0xc0000135).
- Why EXPORT_NAME + explicit ae_DIR: the raw export namespaces targets
  `ae::ae_<mod>`; EXPORT_NAME restores the friendly `ae::<mod>`; explicit ae_DIR
  avoids the flaky prefix-only lookup. Both are documented in-line.
- Verified: static default **39/39** (+1), shared **39/39** (incl. shared-DLL
  consumer), Designer-ON **44/44** (+1); cache reset to static default (39/39).
  The install-consumer test adds ~6s (full install + nested cmake).

**Milestone status:** M0 ✅ M1 ✅ M2 ✅ M3 ✅ M4 ✅ M5 ✅ M6 ✅ M7 ✅
M8 🔵 (8.1 ✅) M9 ✅ M10 ✅ M11 ✅ (11.1-11.5) M12 ✅ M13 ✅ (13.1 flow, 13.2
SDK install/export). The SDK is now end-to-end verified AND redistributable via
find_package; remaining work is optional hardening (Qt app, real format SDK).

### 14.35 M13.3 — CPack SDK packaging (COMPLETE)

Final hardening: wraps the install tree into redistributable archives so the SDK
ships as a single download, not just an install prefix.

- Top-level `CMakeLists.txt` gains CPack config (inside the `AE_INSTALL_SDK`
  block): `CPACK_PACKAGE_NAME`/`VERSION` (from `PROJECT_VERSION`)/`VENDOR`/
  summary/install-dir, `CPACK_GENERATOR "TGZ;ZIP"`, `CPACK_PACKAGE_FILE_NAME
  audioEngine-<version>-<system>`, and `include(CPack)`. `cpack` produces
  `audioEngine-<ver>-<platform>.{zip,tgz}` from the installable file set.
- New `cmake/AePackageSdk.cmake` — script-mode (`cmake -P`) driver for the
  automated `ae_package_sdk` ctest: derives `cpack.exe` as a sibling of
  `cmake.exe`, runs `cpack -B <tmp> <build>/CPackConfig.cmake` into a temp dir,
  then `file(GLOB_RECURSE)` asserts ≥1 `audioEngine-*` archive was produced.
  Archives are binary, so the test asserts existence (not contents) and cleans
  the temp dir on rerun.
- Gotcha: `cpack` is a distinct executable (not `cmake --config`); the config
  file is a positional arg and `-B` sets the output dir — invoking via `cmake`
  fails with "unknown argument"/"is a file, not a directory". Both are fixed by
  resolving `cpack.exe` next to `cmake.exe` and passing the config positionally.
- Verified: static default **40/40** (+1), shared **40/40**, Designer-ON
  **45/45** (+1); cache reset to static default (40/40). `ae_package_sdk` adds
  ~3s (full install + dual archive generation).

**Milestone status:** M0 ✅ M1 ✅ M2 ✅ M3 ✅ M4 ✅ M5 ✅ M6 ✅ M7 ✅
M8 🔵 (8.1 ✅) M9 ✅ M10 ✅ M11 ✅ (11.1-11.5) M12 ✅ M13 ✅ (13.1 flow, 13.2
SDK install/export, 13.3 CPack packaging). The SDK is end-to-end verified,
redistributable via find_package, AND shippable as zip/tgz archives; remaining
work is optional hardening (Qt app, real format SDK).

### 14.36 M14 — Qt Designer desktop app (COMPLETE)

The product's face: a real, integrated Qt6 desktop app replacing the M8.1
placeholder. ChatGPT-style shell with THREE ribbons, all driven by the Qt-free
core (ae::designer / ae::ai / ae::project) — Qt is confined to `designer/app/`.

- **Qt toolchain**: Qt 6.8.3 (msvc2022_64) installed to `D:\L.O.G\ui` via
  `aqtinstall`. The app is gated behind `find_package(Qt6 QUIET COMPONENTS
  Widgets)`; pass `-DCMAKE_PREFIX_PATH=<qt prefix>` to build it. Without Qt the
  app + its test auto-skip and the engine core stays 100% Qt-free (static default
  unchanged at 40/40).
- **Three ribbons** (`MainWindow`, a `QSplitter` of three panes):
  1. **Designer** — a chat column (`QTextEdit` log + `QLineEdit` prompt +
     Generate button) wired to a real `GenerationSession` (offline
     `LocalStubProvider` behind the `IImageProvider` seam + heuristic
     decomposer, so the chat produces variations with NO network/model), a
     variation `QListWidget`, and a `PreviewCanvas` that QPainter-renders the
     Qt-free `DesignerViewModel` (the "actual generated result").
  2. **Settings** — a `QFormLayout` editing the `PluginDescription`
     (name/vendor/version/bundleId/uniqueId + read-only formats), Apply writes
     into the project, and Export calls `ExportBundle::Export` to emit a build
     skeleton.
  3. **Assets** — an IconMode `QListWidget` of `AssetThumbnail`s, one per
     non-root AEUIS element (the segmented building blocks the AI models cut out
     of the approved design).
- **New app files**: `app/MainWindow.{h,cpp}`, `app/PreviewCanvas.{h,cpp}`,
  `app/AssetThumbnail.{h,cpp}`, slimmed `app/main.cpp`. CMake uses
  `qt_standard_project_setup()` + `qt_add_executable` with AUTOMOC.
- **Headless test** `ae_designer_test_qt_app` (`tests/test_qt_app.cpp`): forces
  `QT_QPA_PLATFORM=offscreen`, constructs the real `MainWindow`, drives
  prompt→Generate→variation→assets programmatically, asserts all three ribbons
  populate. The test's `ENVIRONMENT` prepends the Qt `bin` dir to PATH (derived
  from `Qt6_DIR/../../..`) so the Qt DLLs resolve under ctest.
- **Gotcha (fixed)**: switching `AE_BUILD_SHARED` in an existing build dir leaves
  the previous shared import-libs in the install step — `cmake --install` then
  installs `ae_core.lib` as an *import* lib (→ consumer `0xc0000135` DLL-not-
  found). A full rebuild in the target config is required before install-based
  tests are valid. Confirmed by `dumpbin /all` showing the `.lib` referencing
  `ae_core.dll`.
- Verified: static default **40/40** (Qt app auto-skips), Designer-ON + Qt
  **46/46** (+ae_designer_test_qt_app), shared + Designer-ON + Qt **46/46**;
  cache reset to static default (40/40). The GUI app launches and stays running.

**Milestone status:** M0 ✅ M1 ✅ M2 ✅ M3 ✅ M4 ✅ M5 ✅ M6 ✅ M7 ✅
M8 ✅ (8.1 core, 14 Qt app) M9 ✅ M10 ✅ M11 ✅ (11.1-11.5) M12 ✅ M13 ✅ (13.1
flow, 13.2 SDK install/export, 13.3 CPack) M14 ✅ (Qt Designer app). The platform
now has a working, integrated desktop UI; remaining work is optional (real format
SDK wiring, production AI provider keys).

### 14.37 M14 (redesign) — ChatGPT-style Designer shell

Reworked the Qt Designer app from a DAW/IDE-style three-ribbon layout into a
ChatGPT-like shell (dark theme, `#171717` sidebar / `#212121` main / `#10a37f`
accent):

- **Left sidebar** (`BuildSidebar`): a prominent `+ New Chat` button (resets the
  project + clears chat/variations) over a `WORKSPACE` nav of mutually-exclusive
  checkable buttons — **Designer**, **Plugin Setup**, **Assets** — that swap a
  centered `QStackedWidget` (`ShowPage`).
- **Designer page** (`BuildDesignerPage`): a scrollable conversation column
  (title, `PreviewCanvas`, read-only chat log, variations `QListWidget`) with a
  docked bottom composer pill — a rounded `QLineEdit` + green **Send** button
  wired to `OnGenerate` (also on `returnPressed`). Selecting a variation loads its
  decomposed AEUIS into the controller and refreshes preview + assets.
- **Plugin Setup page** (`BuildSetupPage`): a centered card `QFormLayout` editing
  the `PluginDescription` (name/vendor/version/bundleId/uniqueId + read-only
  formats) with Apply + Export.
- **Assets page** (`BuildAssetsPage`/`RefreshAssets`): a ChatGPT-style card grid
  (4-column `QHBoxLayout` rows) of `AssetThumbnail`s, one per non-root AEUIS
  element, rebuilt whenever the approved design changes.
- **Test update** (`ae_designer_test_qt_app`): drives the composer by locating the
  prompt `QLineEdit` via its placeholder, `processEvents`, clicks **Send**,
  selects the generated variation, then asserts the Assets page produced
  `AssetThumbnail` cards (≥1). Uses `QApplication::processEvents()` around the
  click/select so queued widget events settle before assertions.
- Verified: static default **40/40** (Qt app auto-skips), Designer-ON + Qt
  **46/46**. The redesigned app launches and stays running.

### 14.38 M15.1 — Fal.ai image provider (BYOK) behind the pipeline seam

A concrete `IImageProvider` that drives the user's own Fal.ai account to turn a
prompt into a transparent PNG, which the existing `AiPipeline` decomposes into an
AEUIS. Network-free by construction: it formats the real Fal.ai REST request and
parses the JSON response, but performs I/O only through a new `IHttpClient` seam,
so the whole adapter is unit-tested with a fake transport and the default build
stays offline-safe.

- **New seams / types** (`engine/AI/include/ae/ai/`):
  - `HttpClient.h` — `IHttpClient` (one `Execute(HttpRequest) -> Result<HttpResponse>`),
    `HttpRequest` (method/url/ordered headers/body), `HttpResponse` (status/body).
  - `FalImageProvider.h/.cpp` — `FalProviderConfig` (apiKey, modelId default
    `openai/gpt-image-2`, baseUrl, timeoutMs) with `Validate()` returning a typed
    error on missing/malformed key; `FalImageProvider` with `Generate`,
    `ValidateCredentials` (health check via the same seam), and `BuildRequest`
    (public so tests assert formatting without a transport).
- **BYOK / credential safety**: the API key lives only in `FalProviderConfig`
  (runtime/user settings); it is never written to `.aeproj` / `.aigen`. `Validate()`
  rejects an empty or whitespace-containing key before any I/O.
- **Domain gatekeeper (pre-flight, 0 credits)**: `IsPluginUiPrompt()` accepts
  strong audio/plugin intent (plugin, synth, eq, compressor, reverb, knob, fader,
  meter, …), rejects obvious off-topic subjects (landscape, forest, mountain,
  portrait, food, …), and otherwise requires an explicit UI word. Off-topic
  prompts return `"Off-topic prompt: please describe an audio plugin UI"` with
  **no HTTP call**. `FramePluginUiPrompt()` appends front-panel framing tokens
  (knobs/faders/meters, clean orthographic front view) while preserving intent.
- **Request/response**: `BuildRequest` POSTs to `<baseUrl>/<modelId>` with
  `Authorization: Key <apiKey>`, `Content-Type: application/json`, and a JSON body
  `{prompt, output_format:"png", image_size:{width,height}}`. `Generate` parses
  `images[0].url` (the seam returns the image bytes; a real impl fetches the URL),
  and surfaces `error`/`detail` payloads and non-2xx statuses as typed errors.
- **Integration**: `FalImageProvider` plugs into the unchanged `AiPipeline` /
  `GenerationSession`, so a user-configured key drives the existing
  prompt → PNG → decomposer → AEUIS → `.aeproj` flow. The Designer keeps its
  offline `LocalStubProvider` by default; Fal is selected by passing the provider
  + a real `IHttpClient` when a key is configured.
- **Tests** (`ae_ai_test_fal`, `tests/test_fal.cpp`): missing/malformed key (0 HTTP),
  off-topic rejection (0 HTTP), gatekeeper + framing, request header/payload
  formatting, response parsing (success / error payload / non-2xx / garbage / no
  images / transport failure), `ValidateCredentials` (200 / 401 / missing key), and
  an end-to-end `GenerationSession` run through the real pipeline + decomposer with
  the mocked seam.
- Verified: static default **41/41** (+ae_ai_test_fal), Designer-ON + Qt **47/47**.

### 14.39 M15.2 — AI Provider (BYOK) Designer page
- **UI**: A 4th sidebar entry **AI Provider** (after Assets) swaps in a centered
  white card (max 560px, `#f7f7f8` on `#d9d9e0`) with a `QFormLayout`: **API Key**
  (password echo, never persisted), **Model** (default `openai/gpt-image-2`),
  **Base URL** (default `https://queue.fal.run`), a **Status** label, and two
  buttons — **Connect** (green `#10a37f`) and **Test Key** (outlined).
- **QtHttpClient** (`app/MainWindow.cpp`, anonymous to the app): a synchronous
  `ai::IHttpClient` backed by `QNetworkAccessManager` + `QEventLoop`, applying
  `config_timeoutMs`. Qt confined to `app/`; links `Qt6::Network`.
- **Connect**: reads the form, builds a `FalProviderConfig`, `Validate()`s it
  (missing/malformed key → red status, no swap), then constructs `QtHttpClient` +
  `FalImageProvider` and rebuilds the `AiPipeline` (with `DefaultHeuristicDecomposer`
  + Resize-360×240 decoder) and `GenerationSession`, flipping the Designer chat from
  the offline stub to real Fal.ai generation. **Test Key** runs `ValidateCredentials`
  against a throwaway client and reports accepted/rejected without changing state.
  The API key lives only in runtime widgets/config — never in `.aeproj`/`.aigen`.
- **Tests**: `ae_designer_test_qt_app` now also asserts the **AI Provider** nav
  button and the **Connect** button exist. Verified static **41/41**, Designer-ON +
  Qt **47/47** (the controller test is a known transient file-lock flake; green on
  rerun).

### 14.40 M15.3 — Fal.ai queue protocol + real PNG download; shared prompt guard
- **Queue protocol** (`FalImageProvider::Generate`): Fal.ai is an ASYNC queue, so
  the provider now does the full flow through the `IHttpClient` seam —
  1. **Submit** `POST <baseUrl>/<model>` → `202 {status_url, response_url}`.
  2. **Poll** `status_url` up to `maxPolls` until `status == COMPLETED`
     (`FAILED`/`ERROR` → typed error; timeout → typed error).
  3. **Fetch** `response_url` → `{images[0].url}` (a synchronous submit that
     already returns `images` is also accepted).
  4. **Download** the image URL → the actual PNG bytes (previously the URL text
     itself was stored — now the real bytes are fetched). This is what makes a
     connected key produce a real image the decomposer can turn into an AEUIS.
- **Shared guard** (`PromptGuard.h/.cpp`): `IsPluginUiPrompt()` +
  `FramePluginUiPrompt()` moved out of the Fal adapter into a vendor-neutral TU so
  every current/future provider shares one domain gatekeeper (off-topic rejection
  with 0 HTTP calls) and one front-panel framing. The Fal adapter keeps its thin
  `BuildRequest`/`ValidateCredentials`.
- **Model note**: any Fal-hosted model id works by typing it in the Model field,
  e.g. `openai/gpt-image-2/edit` (an OpenAI model *delivered by Fal.ai* — not a
  separate OpenAI integration). The Designer default Model is
  `openai/gpt-image-2/edit`.
- **Tests** (`ae_ai_test_fal`, updated): the fake transport now serves the full
  multi-step queue (submit/poll/response/image) and asserts **4 HTTP calls** for a
  valid prompt, byte-for-byte PNG download, no-images/transport/401 failures, and
  the end-to-end `GenerationSession` run. Verified static **41/41**, Designer-ON +
  Qt **47/47**.

### 14.41 M15.4 — Designer Size Presets module + ratio-shaped concept preview
- **Window state**: the Designer opens **maximized** (`setWindowState(WindowMaximized)` in `main.cpp`, before the first `show()`), so the launch window uses the full screen width/height and every panel lays out against that viewport.
- **Plugin UI Dimension module** (Designer page, right of the preview): a card titled *Plugin UI Dimension* holding the 9 exact pixel presets as **compact visual boxes** (`RatioBox` tiles reflowed by `FlowLayout`, registered in a `QButtonGroup` with explicit ids 0..8 so selection is id-based):
  `400 × 400 (1:1)`, `472 × 272 (~16:9)`, `355 × 639 (~5:9)`,
  `300 × 400 (3:4)`, `640 × 480 (4:3)`, `720 × 450 (16:10)`,
  `873 × 465 (~15:8)`, `930 × 401 (~21:9)`, `1160 × 398 (~21:9)`.
  Labels carry no plugin-type/genre names — they are the literal
  `W × H (ratio)` strings. Each tile is a single rounded rectangle (2px radius,
  no fill) **sized to the preset's real aspect ratio** — tall presets read as
  tall boxes, wide presets as wide boxes — with the preset name in bold
  light-gray centered inside; the selected tile gets a thicker accent border and
  accent-tinted text. Tiles reflow to the card width so the panel adapts when the
  window is resized. **Custom** is a title above the W × H fields (a checkable
  button with id 9, not a tile); clicking it enables manual entry. Selecting any
  preset immediately writes that preset's exact dimensions into the W/H fields
  (read-only while a preset is active), updates `selectedRatio_`, and reshapes
  the center preview to that ratio. This drives the
  gpt-image-2 **custom image size** path — any chosen or manually entered aspect
  ratio is honored. The preview canvas has no fixed size: it expands with the
  window and scales/letterboxes the design viewport instead of cropping it.
- **Concept preview** (`PreviewCanvas::SetAspectConcept`): before the first
  generation the center shows a single neutral frame (no decomposed "black
  boxes") whose shape tracks the chosen ratio; selecting a preset or editing the
  custom W×H reshapes it live. The frame is a single 1px rounded outline (2px
  radius, no fill) with the exact `W × H` label centered in gray, so the active
  preset is clearly visible in the center. The canvas paints no backdrop in
  concept mode, so the frame sits directly on the white page. The old *"Describe
  your plugin. Generate a UI."* title was removed. After the first Generate the
  preview switches back to the real decomposed view-model (`hasGenerated_`).
- **Ratio-aware decode**: a shared `RatioDecoder(w,h)` produces the decoded image
  at the selected ratio, so the decomposer's root panel (and the preview) take
  that shape; the offline stub and the real Fal/gpt-image-2 path stay consistent.
  `OnGenerate` re-applies the active ratio to the pipeline decoder before each
  run; `OnConnectProvider` builds the Fal pipeline with the current ratio.
- No core/AI API changes — purely Designer-side. Verified Designer-ON + Qt
  **47/47** (smoke test #42 still green); `ae_designer_test_qt_app` now also
  asserts the 10 visual preset boxes, their exact labels, the Custom tile's
  lack of a fixed ratio, and the preset→W/H synchronization.

### 14.42 M15.5 — Variation carousel + per-project history persistence
- **Carousel layout**: the variation history is a horizontal `QListWidget` in
  `IconMode` (`LeftToRight` flow, no wrapping, horizontal scroll). Each entry is
  a true-ratio thumbnail drawn at **that variation's own plugin dimensions**
  (read from `Variation::tree.root.w/h`, falling back to the active ratio), so a
  640 × 480 variation reads as a 4:3 box and a 472 × 272 one as ~16:9. Captions
  show `#id  W × H`; the prompt is the tooltip.
- **Newest-first ordering**: `RebuildVariationList` inserts from the end of the
  library backwards, so the most recently generated variation is **leftmost** and
  older ones shift right. The `currentRowChanged` handler maps
  `row -> NumVariations()-1-row` before indexing the session.
- **Persistence**: the library is saved to a per-project `.aigen` JSON manifest
  (`GenerationSession::Save/Load`) at
  `<cwd>/<sanitized project name>.aigen`. `UpdateSessionPath()` recomputes the
  path (and is re-run on project rename in `OnSettingsChanged`), `LoadSession()`
  restores history during construction, and `SaveSession()` runs after every
  Generate. This makes the variation history survive an app restart, which it
  previously did not (the app never called Save/Load).

**Milestone status:** M0 ✅ M1 ✅ M2 ✅ M3 ✅ M4 ✅ M5 ✅ M6 ✅ M7 ✅
M8 ✅ (8.1 core, 14 Qt app) M9 ✅ M10 ✅ M11 ✅ (11.1-11.5) M12 ✅ M13 ✅ (13.1
flow, 13.2 SDK install/export, 13.3 CPack) M14 ✅ (Qt Designer app, ChatGPT-style
redesign) M15 ✅ (15.1 Fal.ai BYOK provider, 15.2 AI Provider page, 15.3 queue
protocol + real PNG download, 15.4 Plugin Ratios + ratio-shaped concept preview,
15.5 variation carousel + per-project history persistence).
The platform now has a working, integrated desktop
UI with a user-connectable real AI image provider (full async queue + image
download); remaining work is optional (real format SDK wiring, more models).

## 5. Key risks (tracked)

| Risk | Severity | Mitigation |
|---|---|---|
| Skia build integration | High | Pin prebuilt/FetchContent; isolate in `ae_gfx` |
| Qt isolation leakage | High | CMake: engine targets never link Qt; CI check |
| RT audio safety | High | RT-safe buffers; no locks/alloc in process() |
| Plugin SDK licensing | High | VST3 first; AAX/AU gated by agreements |
| AI UI decomposition | Med-High | AEUIS schema + validator; never ship flat image |
| Generated code validation | Med-High | Compile-before-success; API allowlist |
| Serialization versioning | Medium | Explicit version + migration hooks |

## 6. Next milestones

M1 Core → M2 Audio → M3 DSP → M4 Graphics → M5 GUI → M6 Plugin+VST3 →
M7 Project → M8 Designer → M9 AI → M10-12 AI Designer/Gen/Build → M13 Expansion.
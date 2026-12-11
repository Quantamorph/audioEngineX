# audioEngine Examples

Three small, buildable plugins that show how to write a plugin with the
audioEngine SDK — no Designer required:

| Example | What it shows |
|---|---|
| **Gain** (`Gain/`) | Stereo gain in dB with click-free smoothing (`ae::dsp::OnePoleLowpass`) |
| **Synth** (`Synth/`) | Monophonic sine voice (`ae::dsp::SineOscillator` + `ae::dsp::Adsr`) driven by MIDI notes |
| **EQ** (`EQ/`) | Stereo lowpass (`ae::dsp::Biquad`, RBJ cookbook) with Cutoff/Resonance parameters |

Each example is two files:

- `*Processor.h` — the DSP. Implements the `ae::plugin::IPluginProcessor`
  contract (`Prepare` / `Process` / `Reset` + parameter accessors) plus a
  zero-copy `ProcessBlock(inputs, outputs, ...)` core that the host entry
  points call directly.
- `PluginEntry.cpp` — declares the plugin identity (name, IDs, channel
  counts) and includes the shared scaffolding in `common/AeExampleEntry.h`,
  which provides the CLAP entry (params, state, note ports) and the VST3
  entry (RangeParameters, note events, getState/setState). The same header
  also provides a standalone console entry (WAV render, no DAW).

**To start your own plugin:** copy one example folder, replace the processor
header with your DSP, adjust the `AE_EX_*` macros in `PluginEntry.cpp`
(name, bundle/CLAP IDs, VST3 UID, channel counts), and build.

## Build

Standalone (builds the minimal engine subset from `../engine` plus the
examples):

```powershell
cd examples
cmake --preset windows-vs2026-x64-release
cmake --build --preset windows-vs2026-x64-release
```

or with Ninja (from a Visual Studio developer shell):

```powershell
cmake --preset windows-ninja-release -DAE_VST3_SDK_DIR=<path-to-vst3-sdk>
cmake --build --preset windows-ninja-release
```

- **CLAP always builds** (headers are vendored with the SDK).
- **VST3 builds when `-DAE_VST3_SDK_DIR=<sdk-root>` is set**; without it the
  `.vst3` target is skipped with a warning.
- **Standalone always builds**: a console app (`Gain.exe`, `Synth.exe`,
  `EQ.exe` in `bundles/`) that renders/processes WAV files —
  `<name> [input.wav] [output.wav]`, or a demo signal with no arguments.
  No DAW or audio device needed.
- Bundles land in `<build-dir>/bundles/` (`Gain.clap`, `Synth.clap`,
  `EQ.clap`, `Gain.vst3/` etc. when the VST3 SDK is configured, plus the
  standalone console apps).

The examples are also part of the main build (`AE_BUILD_EXAMPLES`, default
ON): `cmake --build build\windows-x64-debug` builds them there too, and
`ctest -R ae_examples` runs the processor tests (`tests/test_examples.cpp`)
and the standalone smoke tests (each console app renders a demo WAV).

## Notes

- AAX and AU entries are not included in the examples — the Designer export
  generates those (see `engine/Project/src/ExportBundle.cpp`).
- The examples process 32-bit float only and ignore sample-accurate event
  offsets (MIDI notes apply at block start) — fine for learning, worth
  fixing in a real product.

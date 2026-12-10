# audioEngine

**Build Audio Software. Build Your Own Technology.**

audioEngine is an independent C++20 audio development framework and AI-powered
plugin creation environment — a standalone alternative to JUCE + Projucer with
first-class AI-assisted plugin and interface generation.

- **Language:** C++20
- **Platform:** Windows x64 (initial)
- **Compiler:** MSVC
- **Build:** CMake + Ninja
- **IDE:** Visual Studio 2026
- **Graphics:** Skia (private to the Graphics/GUI modules)
- **Designer:** Qt (isolated under `designer/` only)
- **Namespace:** `ae::`

## Status

Stage 0 — Project Foundation. See `documentation/architecture.md`.

## Layout

```
audioEngine/
  CMakeLists.txt          root build (CMake is the source of truth)
  CMakePresets.json       windows-x64-debug / windows-x64-release (Ninja + MSVC)
  engine/                 the audioEngine Framework (no Qt, no public Skia)
	Core/                 ae_core: version, logging, export macros (+ smoke test)
  platforms/              OS backends (Windows first)
  formats/                plugin format adapters (VST3 first)
  designer/               Qt Designer app (opt-in, Qt isolated here)
  ai/                     AI orchestration + provider abstraction
  templates/ examples/ tests/ tools/ documentation/ third_party/
```

Only non-empty modules are wired into the build; the rest are placeholders to be
filled in later milestones.

## Configuring & building (Visual Studio 2026 Developer shell)

```bat
cmake --preset windows-x64-debug
cmake --build --preset windows-x64-debug
ctest --preset windows-x64-debug
```

`cmake`/`ninja` ship with Visual Studio 2026; run the commands from a
Developer Command Prompt, or open the folder in VS 2026 (Open Folder) which
detects `CMakePresets.json` automatically.
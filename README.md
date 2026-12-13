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

The Designer app needs Qt 6 (Widgets/Network/Svg). Point CMake at your Qt
install with `CMAKE_PREFIX_PATH` (or the `QT6_ROOT` environment variable),
e.g. `-DCMAKE_PREFIX_PATH=D:/Qt/6.8.3/msvc2022_64`. Without Qt the engine
still builds; only the Designer app is skipped.

## End-user delivery

End users should **not** build from source. Tagged releases (`v*`) are
built by `.github/workflows/release.yml` and published as GitHub Release
assets: the Windows installer (`audioEngineX-<version>-windows-x64-setup.exe`,
Inno Setup script in `packaging/windows/`), the Linux AppImage
(`audioEngineX-<version>-linux-x86_64.AppImage`, packaging in
`packaging/linux/`), the macOS DMG
(`audioEngineX-<version>-macos-arm64.dmg` — currently unsigned, so
Gatekeeper asks for right-click → Open on first launch), the CPack SDK
archives for hand-built plugin projects, and the source ZIP for
developers.

The installer bundles the Designer with its deployed Qt runtime, the
engine SDK and the Steinberg VST3 SDK 3.8.1 (`third_party/vst3sdk` in the
install tree; © Steinberg Media Technologies GmbH, GPLv3 — see
`LICENSE.txt` inside the SDK, source at
https://github.com/steinbergmedia/vst3sdk), so `.vst3` builds work out of
the box. The AAX SDK is never redistributed (Avid license) — users who
want `.aaxplugin` builds download it from Avid and set its path in Plugin
Setup. (Plugin Setup → VST3 SDK dir → Download... remains as a fallback
that fetches the SDK into the per-user data folder.)
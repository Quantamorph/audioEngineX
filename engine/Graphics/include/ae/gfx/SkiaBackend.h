#pragma once

// audioEngine Graphics - Skia backend bridge.
//
// ReplayCanvas replays a recorded ae::gfx::Canvas display list into a Skia
// SkCanvas. This translation unit is only meaningful when AE_GFX_HAS_SKIA is
// defined (CMake sets it when AE_SKIA_DIR is configured). The declaration is
// always present so call sites compile unchanged; without Skia, Replay is a
// no-op returning false.

#include <ae/core/Types.h>

namespace ae::gfx {

class Canvas;

// Replay the canvas display list onto a Skia surface. Returns true on success,
// false when Skia is unavailable. The SkCanvas pointer is an opaque
// `SkCanvas*` under AE_GFX_HAS_SKIA; callers include Skia headers to obtain it.
bool ReplayToSkia(const Canvas& canvas, void* skCanvas) noexcept;

} // namespace ae::gfx
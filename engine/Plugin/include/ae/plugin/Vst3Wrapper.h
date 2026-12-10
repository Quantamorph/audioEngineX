#pragma once

// audioEngine Plugin - VST3 wrapper bridge.
//
// When AE_PLUGIN_HAS_VST3 is defined (CMake sets it when the VST3 SDK is
// configured via AE_VST3_SDK_DIR), CanBuildVst3() returns true and the wrapper
// compiles the real VST3 factory/controller/processor. Without the SDK it is a
// stub returning false, so the engine builds green and the plugin model is
// fully testable. The actual SDK entry points are isolated in src (never in
// public headers), keeping the VST3 dependency optional and enclosed.

#include <ae/core/Export.h>
#include <ae/core/Types.h>

namespace ae::plugin {

// True when the VST3 SDK is available at build time.
[[nodiscard]] AE_PLUGIN_API bool CanBuildVst3() noexcept;

} // namespace ae::plugin
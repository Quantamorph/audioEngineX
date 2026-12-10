#pragma once

#include <ae/core/Export.h>

#include <string>
#include <string_view>

namespace ae {

// Compile-time SDK version, mirroring the project() version in root CMake.
struct Version {
	static constexpr int kMajor = 1;
	static constexpr int kMinor = 0;
	static constexpr int kPatch = 0;

	// e.g. "1.0.0"
	static AE_CORE_API std::string String();

	// e.g. "audioEngine 1.0.0 (Windows x64, MSVC)"
	static AE_CORE_API std::string Describe();
};

} // namespace ae
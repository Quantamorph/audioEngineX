#pragma once

// audioEngine Core - Path manipulation (pure, cross-platform, no syscalls).
//
// ae::Path is a value type that parses and composes filesystem paths using
// string operations only. It performs NO filesystem access, which keeps it
// usable on the real-time thread and fully unit-testable. Actual I/O lives in
// ae::File (File.h).
//
// Design: a path is stored in native form. Both '/' and '\\' are accepted as
// input separators and normalized to the platform separator on construction.
// Windows drive letters and UNC roots are understood; on POSIX a leading '/'
// is the root.

#include <ae/core/Export.h>
#include <ae/core/String.h>
#include <ae/core/Types.h>

#include <vector>

namespace ae {

enum class PathStyle { Native, Windows, Posix };

class AE_CORE_API Path {
public:
	Path() = default;
	Path(std::string_view native);
	Path(const char* native) : Path(std::string_view(native)) {}
	Path(const std::string& native) : Path(std::string_view(native)) {}
	Path(const String& native) : Path(std::string_view(native.Std())) {}

	// -- factories --
	static Path FromSeparated(const String& native, char sep);

	// -- queries --
	[[nodiscard]] const String& Native() const noexcept { return native_; }
	[[nodiscard]] bool Empty() const noexcept { return native_.Empty(); }
	[[nodiscard]] bool IsAbsolute() const;
	[[nodiscard]] bool HasRoot() const;
	[[nodiscard]] String Root() const;          // e.g. "C:\\" or "/" or "" 
	[[nodiscard]] String Parent() const;         // everything before last separator
	[[nodiscard]] String Filename() const;       // last component (may include ext)
	[[nodiscard]] String Stem() const;           // filename without extension
	[[nodiscard]] String Extension() const;      // includes leading '.', or empty
	[[nodiscard]] std::vector<String> Elements() const; // components (no root)

	// -- composition (returns new Path) --
	[[nodiscard]] Path Child(const String& relative) const;
	[[nodiscard]] Path WithExtension(const String& ext) const;
	[[nodiscard]] Path WithFilename(const String& name) const;

	// -- comparison / conversion --
	[[nodiscard]] String ToString(PathStyle style = PathStyle::Native) const;
	[[nodiscard]] bool operator==(const Path& o) const;
	[[nodiscard]] bool operator!=(const Path& o) const { return !(*this == o); }

	// Case-insensitive equality (useful on Windows).
	[[nodiscard]] bool EqualsIgnoringCase(const Path& o) const;

	// -- separator helpers (public: generally useful) --
	static bool IsSep(char c) noexcept;
	static char NormSep(char c) noexcept;

private:
	String native_;
};

} // namespace ae
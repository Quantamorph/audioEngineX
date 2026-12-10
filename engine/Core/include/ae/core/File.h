#pragma once

// audioEngine Core - filesystem facade.
//
// ae::File is the ONLY Core type that performs filesystem syscalls. It is a
// thin, cross-platform wrapper over the C++17 <filesystem> facilities, returning
// ae::Result for recoverable failures. It is NOT real-time safe (do not call from
// the audio callback); use it at load/save time and on the message thread.
//
// Paths are accepted as ae::Path (preferred) or UTF-8 std::string_view.

#include <ae/core/Export.h>
#include <ae/core/Path.h>
#include <ae/core/Result.h>
#include <ae/core/String.h>
#include <ae/core/Types.h>

#include <string_view>
#include <vector>

namespace ae {

enum class FileType { None, Regular, Directory, Other };

struct FileInfo {
	Path path;
	FileType type = FileType::None;
	u64 size = 0;
	bool exists = false;
};

// Result aliases for filesystem operations.
template <typename T> using FileResult = Result<T>;

class AE_CORE_API File {
public:
	// -- existence / type --
	static bool Exists(const Path& p);
	static FileResult<FileInfo> Info(const Path& p);
	static bool IsDirectory(const Path& p);

	// -- directories --
	static Result<void> CreateDirectories(const Path& p); // recursive, ok if exists
	static FileResult<std::vector<Path>> ListDirectory(const Path& p);

	// -- files: read/write (whole-file; not for huge assets) --
	static FileResult<String> ReadAllText(const Path& p);
	static Result<void> WriteAllText(const Path& p, std::string_view text);
	static FileResult<std::vector<u8>> ReadAllBytes(const Path& p);
	static Result<void> WriteAllBytes(const Path& p, const std::vector<u8>& data);

	// -- mutation --
	static Result<void> Remove(const Path& p);            // file or empty dir
	static Result<void> RemoveAll(const Path& p);         // recursive
	static Result<void> Copy(const Path& from, const Path& to);
	static Result<void> Rename(const Path& from, const Path& to);

	// -- working directory --
	static FileResult<Path> CurrentWorkingDirectory();
	static Result<void> SetCurrentWorkingDirectory(const Path& p);

	// -- temp --
	static FileResult<Path> TempDirectory();
};

} // namespace ae
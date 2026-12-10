#include <ae/core/File.h>

#include <filesystem>
#include <fstream>
#include <iterator>
#include <system_error>

namespace ae {
namespace {

namespace fs = std::filesystem;

Error MakeError(const char* what, const std::error_code& ec) {
	return Error(String(std::string(what) + ": " + ec.message()),
				 ec.value());
}

FileType ToFileType(fs::file_type t) {
	switch (t) {
		case fs::file_type::none: return FileType::None;
		case fs::file_type::regular: return FileType::Regular;
		case fs::file_type::directory: return FileType::Directory;
		default: return FileType::Other;
	}
}

fs::path ToStd(const Path& p) { return fs::path(p.Native().Std()); }

} // namespace

bool File::Exists(const Path& p) {
	std::error_code ec;
	return fs::exists(ToStd(p), ec);
}

FileResult<FileInfo> File::Info(const Path& p) {
	std::error_code ec;
	const fs::path sp = ToStd(p);
	if (!fs::exists(sp, ec))
		return Error(String("path does not exist"), 2);
	FileInfo info;
	info.path = p;
	info.exists = true;
	info.type = ToFileType(fs::status(sp, ec).type());
	if (ec) return MakeError("status", ec);
	if (info.type == FileType::Regular)
		info.size = static_cast<u64>(fs::file_size(sp, ec));
	if (ec) return MakeError("file_size", ec);
	return info;
}

bool File::IsDirectory(const Path& p) {
	std::error_code ec;
	return fs::is_directory(ToStd(p), ec);
}

Result<void> File::CreateDirectories(const Path& p) {
	std::error_code ec;
	fs::create_directories(ToStd(p), ec);
	if (ec) return MakeError("create_directories", ec);
	return Ok();
}

FileResult<std::vector<Path>> File::ListDirectory(const Path& p) {
	std::error_code ec;
	std::vector<Path> out;
	for (const auto& entry : fs::directory_iterator(ToStd(p), ec))
		out.emplace_back(Path(entry.path().string()));
	if (ec) return MakeError("directory_iterator", ec);
	return out;
}

FileResult<String> File::ReadAllText(const Path& p) {
	std::error_code ec;
	std::ifstream in(ToStd(p), std::ios::binary);
	if (!in) return Error(String("cannot open for read"), 1);
	std::string data((std::istreambuf_iterator<char>(in)),
					 std::istreambuf_iterator<char>());
	if (in.bad()) return Error(String("read error"), 3);
	return String(std::move(data));
}

Result<void> File::WriteAllText(const Path& p, std::string_view text) {
	std::ofstream out(ToStd(p), std::ios::binary | std::ios::trunc);
	if (!out) return Error(String("cannot open for write"), 1);
	out.write(text.data(), static_cast<std::streamsize>(text.size()));
	if (!out) return Error(String("write error"), 3);
	return Ok();
}

FileResult<std::vector<u8>> File::ReadAllBytes(const Path& p) {
	std::ifstream in(ToStd(p), std::ios::binary);
	if (!in) return Error(String("cannot open for read"), 1);
	std::vector<u8> data((std::istreambuf_iterator<char>(in)),
						 std::istreambuf_iterator<char>());
	if (in.bad()) return Error(String("read error"), 3);
	return data;
}

Result<void> File::WriteAllBytes(const Path& p, const std::vector<u8>& data) {
	std::ofstream out(ToStd(p), std::ios::binary | std::ios::trunc);
	if (!out) return Error(String("cannot open for write"), 1);
	out.write(reinterpret_cast<const char*>(data.data()),
			  static_cast<std::streamsize>(data.size()));
	if (!out) return Error(String("write error"), 3);
	return Ok();
}

Result<void> File::Remove(const Path& p) {
	std::error_code ec;
	fs::remove(ToStd(p), ec);
	if (ec) return MakeError("remove", ec);
	return Ok();
}

Result<void> File::RemoveAll(const Path& p) {
	std::error_code ec;
	fs::remove_all(ToStd(p), ec);
	if (ec) return MakeError("remove_all", ec);
	return Ok();
}

Result<void> File::Copy(const Path& from, const Path& to) {
	std::error_code ec;
	fs::copy(from.Native().Std(), to.Native().Std(),
			 fs::copy_options::overwrite_existing, ec);
	if (ec) return MakeError("copy", ec);
	return Ok();
}

Result<void> File::Rename(const Path& from, const Path& to) {
	std::error_code ec;
	fs::rename(ToStd(from), ToStd(to), ec);
	if (ec) return MakeError("rename", ec);
	return Ok();
}

FileResult<Path> File::CurrentWorkingDirectory() {
	std::error_code ec;
	const fs::path cwd = fs::current_path(ec);
	if (ec) return MakeError("current_path", ec);
	return Path(cwd.string());
}

Result<void> File::SetCurrentWorkingDirectory(const Path& p) {
	std::error_code ec;
	fs::current_path(ToStd(p), ec);
	if (ec) return MakeError("current_path", ec);
	return Ok();
}

FileResult<Path> File::TempDirectory() {
	std::error_code ec;
	const fs::path tmp = fs::temp_directory_path(ec);
	if (ec) return MakeError("temp_directory_path", ec);
	return Path(tmp.string());
}

} // namespace ae
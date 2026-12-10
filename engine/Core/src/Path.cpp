#include <ae/core/Path.h>

#include <algorithm>
#include <cctype>
#include <string>

namespace ae {
namespace {

constexpr char kWinSep = '\\';
constexpr char kPosixSep = '/';

char PlatformSep() {
#ifdef AE_PLATFORM_WINDOWS
	return kWinSep;
#else
	return kPosixSep;
#endif
}

bool IsWindowsAbs(const std::string& s) {
	if (s.size() >= 3 && std::isalpha(static_cast<unsigned char>(s[0])) &&
		s[1] == ':' && Path::IsSep(s[2]))
		return true;
	if (s.size() >= 2 && Path::IsSep(s[0]) && Path::IsSep(s[1]))
		return true;
	return false;
}

} // namespace

bool Path::IsSep(char c) noexcept { return c == '/' || c == '\\'; }

char Path::NormSep(char) noexcept { return PlatformSep(); }

Path::Path(std::string_view native) {
	std::string norm;
	norm.reserve(native.size());
	const char ps = PlatformSep();
	for (char c : native)
		norm.push_back(IsSep(c) ? ps : c);
	native_ = String(norm);
}

Path Path::FromSeparated(const String& native, char sep) {
	std::string norm;
	norm.reserve(native.Size());
	for (char c : native.Std())
		norm.push_back(c == '/' || c == '\\' ? sep : c);
	return Path(std::string_view(norm));
}

bool Path::HasRoot() const { return !Root().Empty(); }

String Path::Root() const {
	const std::string& s = native_.Std();
	if (s.empty()) return String();
	const char ps = PlatformSep();
	// UNC: leading two separators, e.g. \\server\share
	if (IsSep(s[0]) && s.size() >= 2 && IsSep(s[1])) {
		std::size_t i = 2;
		int comps = 0;
		while (i < s.size()) {
			if (IsSep(s[i]) && ++comps == 2)
				return String(s.substr(0, i + 1));
			++i;
		}
		return String(s);
	}
	// Drive letter.
	if (s.size() >= 2 && s[1] == ':') {
		if (s.size() >= 3 && IsSep(s[2]))
			return String(s.substr(0, 3));
		return String(s.substr(0, 2));
	}
	// POSIX root.
	if (IsSep(s[0]))
		return String(std::string(1, ps));
	return String();
}

bool Path::IsAbsolute() const {
	const std::string& s = native_.Std();
	if (s.empty()) return false;
	if (IsWindowsAbs(s)) return true;
	return IsSep(s[0]);
}

String Path::Parent() const {
	const std::string& s = native_.Std();
	const std::string root = Root().Std();
	std::size_t end = s.size();
	while (end > root.size() && IsSep(s[end - 1]))
		--end;
	if (end == 0) return String();
	const std::size_t last = s.find_last_of("/\\", end - 1);
	if (last == std::string::npos) return root;
	if (last < root.size()) return root;
	return String(s.substr(0, last));
}

String Path::Filename() const {
	const std::string& s = native_.Std();
	std::size_t end = s.size();
	while (end > 0 && IsSep(s[end - 1]))
		--end;
	if (end == 0) return String();
	const std::size_t last = s.find_last_of("/\\", end - 1);
	if (last == std::string::npos) return String(s.substr(0, end));
	return String(s.substr(last + 1, end - last - 1));
}

String Path::Stem() const {
	const std::string fn = Filename().Std();
	const std::size_t dot = fn.find_last_of('.');
	if (dot == std::string::npos || dot == 0) return String(fn);
	return String(fn.substr(0, dot));
}

String Path::Extension() const {
	const std::string fn = Filename().Std();
	const std::size_t dot = fn.find_last_of('.');
	if (dot == std::string::npos || dot == 0) return String();
	return String(fn.substr(dot));
}

std::vector<String> Path::Elements() const {
	std::vector<String> out;
	const std::string root = Root().Std();
	const std::string& s = native_.Std();
	std::string cur;
	for (std::size_t i = root.size(); i < s.size(); ++i) {
		const char c = s[i];
		if (IsSep(c)) {
			if (!cur.empty()) { out.emplace_back(cur); cur.clear(); }
		} else {
			cur.push_back(c);
		}
	}
	if (!cur.empty()) out.emplace_back(cur);
	return out;
}

Path Path::Child(const String& relative) const {
	if (relative.Empty()) return *this;
	Path rel(relative);
	if (rel.IsAbsolute()) return rel;
	std::string base = native_.Std();
	const char ps = PlatformSep();
	if (!base.empty() && !IsSep(base.back()))
		base.push_back(ps);
	base += relative.Std();
	return Path(std::string_view(base));
}

Path Path::WithExtension(const String& ext) const {
	std::string dir = Parent().Std();
	const char ps = PlatformSep();
	if (!dir.empty() && !IsSep(dir.back()))
		dir.push_back(ps);
	dir += Stem().Std();
	if (!ext.Empty() && ext.CStr()[0] != '.')
		dir.push_back('.');
	dir += ext.Std();
	return Path(std::string_view(dir));
}

Path Path::WithFilename(const String& name) const {
	std::string dir = Parent().Std();
	const char ps = PlatformSep();
	if (!dir.empty() && !IsSep(dir.back()))
		dir.push_back(ps);
	dir += name.Std();
	return Path(std::string_view(dir));
}

String Path::ToString(PathStyle style) const {
	if (style == PathStyle::Native) return native_;
	const char outSep = (style == PathStyle::Windows) ? kWinSep : kPosixSep;
	std::string out;
	const std::string& s = native_.Std();
	out.reserve(s.size());
	for (char c : s)
		out.push_back(IsSep(c) ? outSep : c);
	return String(out);
}

bool Path::operator==(const Path& o) const { return native_ == o.native_; }

bool Path::EqualsIgnoringCase(const Path& o) const {
	return native_.ToLower() == o.native_.ToLower();
}

} // namespace ae
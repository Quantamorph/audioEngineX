#include <ae/core/Version.h>

#include <sstream>

namespace ae {

std::string Version::String() {
	std::ostringstream os;
	os << kMajor << '.' << kMinor << '.' << kPatch;
	return os.str();
}

std::string Version::Describe() {
	std::ostringstream os;
	os << "audioEngine " << String();
#if defined(_WIN32)
	os << " (Windows";
#  if defined(_M_X64) || defined(__x86_64__)
	os << " x64";
#  endif
	os << ", MSVC)";
#else
	os << " (unknown platform)";
#endif
	return os.str();
}

} // namespace ae
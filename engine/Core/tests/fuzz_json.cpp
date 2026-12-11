// Fuzz harness for ae::Json (assessment #7).
//
// Two modes, selected at compile time:
// - AE_FUZZ_LIBFUZZER (Clang + AE_BUILD_FUZZERS=ON): LLVMFuzzerTestOneInput
//   is driven by libFuzzer; run the binary with a corpus directory.
// - Otherwise: a replay driver main() that feeds files (or stdin) through
//   the same entry point. Used as a CTest smoke test over the seed corpus
//   on every platform/compiler, and handy for reproducing CI crashes.
//
// The harness only asserts "does not crash": parse the input, and if it
// parses, serialize it back (compact + pretty) to exercise Dump too.

#include <ae/core/Json.h>

#include <cstddef>
#include <cstdint>
#include <string_view>

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
	const std::string_view text(reinterpret_cast<const char*>(data), size);
	auto r = ae::Json::Parse(text);
	if (r) {
		(void)r.Value().Dump();
		(void)r.Value().Dump(true);
	}
	return 0;
}

#ifndef AE_FUZZ_LIBFUZZER

#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <system_error>

namespace {

std::string ReadAll(const std::filesystem::path& p) {
	std::ifstream in(p, std::ios::binary);
	if (!in) return {};
	return std::string(std::istreambuf_iterator<char>(in),
					   std::istreambuf_iterator<char>());
}

void Run(const std::string& data) {
	(void)LLVMFuzzerTestOneInput(
		reinterpret_cast<const uint8_t*>(data.data()), data.size());
}

} // namespace

int main(int argc, char** argv) {
	if (argc < 2) {
		const std::string data((std::istreambuf_iterator<char>(std::cin)),
							   std::istreambuf_iterator<char>());
		Run(data);
		return 0;
	}
	for (int i = 1; i < argc; ++i) {
		const std::filesystem::path p(argv[i]);
		std::error_code ec;
		if (std::filesystem::is_directory(p, ec)) {
			for (const auto& e : std::filesystem::directory_iterator(p, ec)) {
				if (e.is_regular_file(ec)) Run(ReadAll(e.path()));
			}
		} else {
			Run(ReadAll(p));
		}
	}
	return 0;
}

#endif // AE_FUZZ_LIBFUZZER

// ae_core smoke test — returns non-zero on failure. Used by CTest.
#include <ae/core/Core.h>

#include <cstdio>
#include <string>

int main() {
	const std::string version = ae::Version::String();
	const std::string describe = ae::Version::Describe();

	ae::Log::Info("audioEngine Core smoke test");
	std::printf("version: %s\n", version.c_str());
	std::printf("describe: %s\n", describe.c_str());

	if (version != "1.0.0") {
		ae::Log::Error("unexpected version string");
		return 1;
	}
	if (describe.find("audioEngine") == std::string::npos) {
		ae::Log::Error("describe() missing product name");
		return 2;
	}

	ae::Log::Info("smoke test passed");
	return 0;
}
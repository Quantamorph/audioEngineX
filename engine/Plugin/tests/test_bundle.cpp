// M6.2 tests - bundle layout computation. Returns non-zero on failure.
#include <ae/plugin/Plugin.h>

#include <cstdio>
#include <string>

using namespace ae;

namespace {

int g_failures = 0;

void Check(bool cond, const char* what) {
	if (!cond) {
		std::printf("FAIL: %s\n", what);
		++g_failures;
	}
}

void TestVst3Windows() {
	plugin::PluginDescription d;
	d.name = "Gain";
	auto b = plugin::BundleLayout::For(d, plugin::BundleKind::Vst3, "win", "x86_64");
	Check(b.bundleName == "Gain.vst3", "vst3 bundle name");
	Check(b.entryPath.Std().find("Contents/x86_64-win/Gain.vst3") != std::string::npos,
		  "vst3 win entry path");
}

void TestVst3Mac() {
	plugin::PluginDescription d;
	d.name = "Gain";
	auto b = plugin::BundleLayout::For(d, plugin::BundleKind::Vst3, "mac", "arm64");
	Check(b.entryPath == "Contents/MacOS/Gain", "vst3 mac entry path");
}

void TestClap() {
	plugin::PluginDescription d;
	d.name = "Gain";
	auto b = plugin::BundleLayout::For(d, plugin::BundleKind::Clap, "win", "x86_64");
	Check(b.bundleName == "Gain.clap", "clap name");
	Check(b.entryPath == "Gain.clap", "clap entry = bundle");
}

void TestAudioUnitMac() {
	plugin::PluginDescription d;
	d.name = "Gain";
	auto b = plugin::BundleLayout::For(d, plugin::BundleKind::AudioUnit, "mac", "arm64");
	Check(b.bundleName == "Gain.component", "au bundle name");
	Check(b.entryPath == "Contents/MacOS/Gain", "au entry path");
}

} // namespace

int main() {
	TestVst3Windows();
	TestVst3Mac();
	TestClap();
	TestAudioUnitMac();

	if (g_failures != 0) {
		std::printf("%d test(s) failed\n", g_failures);
		return 1;
	}
	std::printf("M6.2 bundle tests passed\n");
	return 0;
}
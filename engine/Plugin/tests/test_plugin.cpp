// M6.1 tests - plugin model + gain processor + vst3 gate. Returns non-zero on failure.
#include <ae/plugin/Plugin.h>

#include <cstdio>
#include <cmath>

using namespace ae;

namespace {

int g_failures = 0;

void Check(bool cond, const char* what) {
	if (!cond) {
		std::printf("FAIL: %s\n", what);
		++g_failures;
	}
}

void TestFormats() {
	using PF = plugin::PluginFormat;
	plugin::PluginDescription d;
	Check(d.HasFormat(PF::Vst3), "default has vst3");
	Check(d.HasFormat(PF::Clap), "default has clap");
	Check(!d.HasFormat(PF::Aax), "default no aax");

	d.formats = PF::AudioUnit | PF::Aax;
	Check(d.HasFormat(PF::AudioUnit) && d.HasFormat(PF::Aax), "custom formats");
	Check(!d.HasFormat(PF::Vst3), "vst3 removed");
}

void TestParameterMapping() {
	plugin::PluginParameter p;
	p.minValue = -60.0f;
	p.maxValue = 0.0f;
	Check(std::fabs(p.ToReal(0.0f) - (-60.0f)) < 0.001f, "norm 0 -> min");
	Check(std::fabs(p.ToReal(1.0f) - 0.0f) < 0.001f, "norm 1 -> max");
	Check(std::fabs(p.ToReal(0.5f) - (-30.0f)) < 0.001f, "norm 0.5 -> mid");
	Check(std::fabs(p.ToNormalized(-30.0f) - 0.5f) < 0.001f, "real mid -> 0.5");
}

void TestGainProcess() {
	plugin::GainPlugin g;
	ProcessSpec spec;
	spec.sampleRate = 48000;
	spec.numChannels = 2;
	spec.maxBlockSize = 64;
	g.Prepare(spec);

	Check(g.NumParameters() == 1, "one param");

	// Unity-ish: default 0.5 -> -30 dB (very quiet). Set to max (0 dB).
	Check(g.SetParameter(0, 1.0f), "set gain max");
	Check(std::fabs(g.GetParameter(0) - 1.0f) < 0.001f, "get gain");

	AudioBufferF buf(2, 4);
	for (usize c = 0; c < 2; ++c)
		for (usize i = 0; i < 4; ++i) buf(c, i) = 0.5f;

	g.Process(buf);
	// 0 dB => linear 1.0 => unchanged.
	Check(std::fabs(buf(0, 0) - 0.5f) < 0.001f, "0dB unity");

	// -60 dB => near silence.
	Check(g.SetParameter(0, 0.0f), "set gain min");
	g.Process(buf);
	Check(std::fabs(buf(0, 0)) < 0.001f, "-60dB near silent");

	// Out of range index rejected.
	Check(!g.SetParameter(5, 0.5f), "bad index rejected");
	Check(!g.SetParameter(-1, 0.5f), "negative index rejected");
}

void TestDescription() {
	plugin::GainPlugin g;
	auto d = g.MakeDescription();
	Check(d.name == "Gain", "desc name");
	Check(d.bundleId == "com.audioengine.gain", "bundle id");
	Check(d.HasFormat(plugin::PluginFormat::Vst3), "desc format");
}

void TestVst3Gate() {
	// The gate tracks whether the SDK was configured for this build
	// (CI provides one via AE_VST3_SDK_DIR; local builds may not).
#if defined(AE_PLUGIN_HAS_VST3)
	Check(plugin::CanBuildVst3(), "vst3 gate true with sdk");
#else
	Check(!plugin::CanBuildVst3(), "vst3 gate false without sdk");
#endif
}

} // namespace

int main() {
	TestFormats();
	TestParameterMapping();
	TestGainProcess();
	TestDescription();
	TestVst3Gate();

	if (g_failures != 0) {
		std::printf("%d test(s) failed\n", g_failures);
		return 1;
	}
	std::printf("M6.1 plugin tests passed\n");
	return 0;
}
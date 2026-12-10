// M3.1 tests - one-pole lowpass. Returns non-zero on failure.
#include <ae/dsp/DSP.h>

#include <cstdio>

using namespace ae;

namespace {

int g_failures = 0;

void Check(bool cond, const char* what) {
	if (!cond) {
		std::printf("FAIL: %s\n", what);
		++g_failures;
	}
}

void TestSmoothing() {
	dsp::OnePoleLowpass lp;
	lp.Prepare(48000.0f, 1000.0f);

	// A step input should approach 1.0 monotonically without overshoot.
	lp.Reset();
	f32 prev = 0.0f;
	bool monotonic = true;
	for (int i = 0; i < 200; ++i) {
		const f32 y = lp.Process(1.0f);
		if (y < prev - 1e-6f) monotonic = false;
		if (y > 1.0f + 1e-6f) monotonic = false;
		prev = y;
	}
	Check(monotonic, "step response monotonic, no overshoot");
	Check(prev > 0.99f, "converges near 1.0");
}

void TestAttenuation() {
	// Low cutoff should strongly attenuate a high-frequency input.
	dsp::OnePoleLowpass lp;
	lp.Prepare(48000.0f, 100.0f); // 100 Hz cutoff
	lp.Reset();

	// Feed a 5 kHz sine; measure steady-state amplitude.
	const f32 w = 2.0f * static_cast<f32>(kPi) * 5000.0f / 48000.0f;
	f32 peak = 0.0f;
	for (int i = 0; i < 2000; ++i) {
		const f32 y = lp.Process(std::sin(w * static_cast<f32>(i)));
		if (i > 1000) peak = peak < (y < 0 ? -y : y) ? (y < 0 ? -y : y) : peak;
	}
	Check(peak < 0.1f, "high freq attenuated below 0.1");
}

void TestReset() {
	dsp::OnePoleLowpass lp;
	lp.Prepare(48000.0f, 1000.0f);
	for (int i = 0; i < 100; ++i) lp.Process(1.0f);
	lp.Reset();
	// After reset, the first step sample equals one coefficient (state was 0),
	// i.e. far below the settled value of 1.0.
	const f32 y = lp.Process(1.0f);
	Check(y < 0.5f, "reset clears state");
}

} // namespace

int main() {
	TestSmoothing();
	TestAttenuation();
	TestReset();

	if (g_failures != 0) {
		std::printf("%d test(s) failed\n", g_failures);
		return 1;
	}
	std::printf("M3.1 filter tests passed\n");
	return 0;
}
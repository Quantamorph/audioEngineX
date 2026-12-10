// M3.1 tests - sine oscillator. Returns non-zero on failure.
#include <ae/dsp/DSP.h>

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

void TestAmplitude() {
	dsp::SineOscillator osc;
	osc.Prepare(48000.0f, 440.0f);

	f32 peak = 0.0f;
	for (int i = 0; i < 4800; ++i) { // ~0.1 s, many cycles
		const f32 y = osc.Process();
		const f32 a = y < 0 ? -y : y;
		if (a > peak) peak = a;
	}
	Check(peak > 0.9f && peak < 1.1f, "oscillator amplitude ~1.0");
}

void TestFrequency() {
	// Count zero crossings to estimate frequency of a 100 Hz tone over 0.5 s.
	dsp::SineOscillator osc;
	osc.Prepare(48000.0f, 100.0f);

	const int N = 24000; // 0.5 s
	int crossings = 0;
	f32 prev = osc.Process();
	for (int i = 1; i < N; ++i) {
		const f32 y = osc.Process();
		if ((prev < 0.0f && y >= 0.0f) || (prev >= 0.0f && y < 0.0f))
			++crossings;
		prev = y;
	}
	// 100 Hz over 0.5 s = 50 cycles = ~100 crossings (both directions).
	Check(crossings > 95 && crossings < 105, "zero-crossing freq ~100 Hz");
}

void TestReset() {
	dsp::SineOscillator osc;
	osc.Prepare(48000.0f, 440.0f);
	for (int i = 0; i < 1000; ++i) osc.Process();
	osc.Reset();
	const f32 y = osc.Process();
	Check(std::fabs(y) < 0.1f, "reset restarts near phase 0");
}

} // namespace

int main() {
	TestAmplitude();
	TestFrequency();
	TestReset();

	if (g_failures != 0) {
		std::printf("%d test(s) failed\n", g_failures);
		return 1;
	}
	std::printf("M3.1 oscillator tests passed\n");
	return 0;
}
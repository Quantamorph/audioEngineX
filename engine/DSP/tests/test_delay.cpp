// M3.4 tests - delay + reverb. Returns non-zero on failure.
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

void TestDelayLine() {
	dsp::DelayLine line;
	line.Prepare(8); // max delay 8
	// Feed 1..5, no read yet should be 0 for the first `delay` reads.
	for (int i = 1; i <= 5; ++i) {
		const f32 out = line.Process(static_cast<f32>(i), 3);
		// delayed by 3: i=1->0, i=2->0, i=3->0, i=4->1, i=5->2
		const f32 expect = i <= 3 ? 0.0f : static_cast<f32>(i - 3);
		if (out != expect) {
			std::printf("  delay i=%d out=%.1f expect=%.1f\n", i, out, expect);
			Check(false, "delay line tap");
		}
	}
	Check(true, "delay line tap sequence");
}

void TestDelayFeedback() {
	dsp::Delay dly;
	dly.Prepare(48000.0f, 0.01f, 0.5f); // 480 samples, 50% feedback
	dly.Clear();

	// Impulse in; output should be 0 for 480 samples then appear.
	const std::size_t D = 480;
	bool firstHalfSilent = true;
	for (std::size_t i = 0; i < D; ++i)
		if (dly.Process(i == 0 ? 1.0f : 0.0f) != 0.0f) firstHalfSilent = false;
	Check(firstHalfSilent, "delay silent before tap time");

	// After exactly D samples of zeros the delayed impulse emerges.
	f32 atTap = dly.Process(0.0f);
	Check(atTap > 0.9f, "impulse emerges at tap time");
}

void TestReverbTail() {
	dsp::Reverb verb;
	verb.Prepare(44100.0f);
	verb.Clear();

	// Impulse in; reverb should produce a decaying non-zero tail.
	verb.Process(1.0f);
	f32 earlyPeak = 0.0f;
	for (int i = 0; i < 2000; ++i) {
		const f32 y = verb.Process(0.0f);
		if (std::fabs(y) > earlyPeak) earlyPeak = std::fabs(y);
	}
	Check(earlyPeak > 0.0f, "reverb produces output");

	f32 latePeak = 0.0f;
	for (int i = 0; i < 20000; ++i) {
		const f32 y = verb.Process(0.0f);
		if (std::fabs(y) > latePeak) latePeak = std::fabs(y);
	}
	Check(latePeak < earlyPeak, "reverb tail decays");
	Check(latePeak < 1.0f, "reverb stable (bounded)");
}

} // namespace

int main() {
	TestDelayLine();
	TestDelayFeedback();
	TestReverbTail();

	if (g_failures != 0) {
		std::printf("%d test(s) failed\n", g_failures);
		return 1;
	}
	std::printf("M3.4 delay/reverb tests passed\n");
	return 0;
}
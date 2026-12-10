// M3.3 tests - noise + LFO. Returns non-zero on failure.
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

void TestWhiteNoiseRange() {
	dsp::WhiteNoise n;
	n.Prepare(12345u);
	f32 mn = 1.0f, mx = -1.0f;
	for (int i = 0; i < 10000; ++i) {
		const f32 y = n.Process();
		mn = y < mn ? y : mn;
		mx = y > mx ? y : mx;
	}
	Check(mn >= -1.0f && mn < -0.9f, "white near -1 min");
	Check(mx <= 1.0f && mx > 0.9f, "white near +1 max");
}

void TestWhiteDeterministic() {
	dsp::WhiteNoise a, b;
	a.Prepare(999u);
	b.Prepare(999u);
	bool identical = true;
	for (int i = 0; i < 1000; ++i)
		if (a.Process() != b.Process()) identical = false;
	Check(identical, "same seed -> same sequence");
}

void TestPinkRange() {
	dsp::PinkNoise n;
	n.Prepare(77u);
	f32 mn = 1.0f, mx = -1.0f;
	for (int i = 0; i < 20000; ++i) {
		const f32 y = n.Process();
		mn = y < mn ? y : mn;
		mx = y > mx ? y : mx;
	}
	Check(mn < 0.0f && mx > 0.0f, "pink has both signs");
	Check(mn > -3.0f && mx < 3.0f, "pink bounded");
}

void TestLfoBipolar() {
	dsp::Lfo lfo;
	lfo.Prepare(48000.0f, 2.0f); // 2 Hz
	f32 mn = 1.0f, mx = -1.0f;
	for (int i = 0; i < 48000; ++i) { // 1 s = 2 cycles
		const f32 y = lfo.Process();
		mn = y < mn ? y : mn;
		mx = y > mx ? y : mx;
	}
	Check(mn < -0.5f && mx > 0.5f, "lfo bipolar swings");
	Check(mn > -1.1f && mx < 1.1f, "lfo bounded");
}

void TestLfoUnipolar() {
	dsp::Lfo lfo;
	lfo.Prepare(48000.0f, 2.0f);
	f32 mn = 1.0f, mx = -1.0f;
	for (int i = 0; i < 48000; ++i) {
		const f32 y = lfo.ProcessUnipolar();
		mn = y < mn ? y : mn;
		mx = y > mx ? y : mx;
	}
	Check(mn > -0.1f && mn < 0.3f, "unipolar low end");
	Check(mx > 0.7f && mx < 1.1f, "unipolar high end");
}

} // namespace

int main() {
	TestWhiteNoiseRange();
	TestWhiteDeterministic();
	TestPinkRange();
	TestLfoBipolar();
	TestLfoUnipolar();

	if (g_failures != 0) {
		std::printf("%d test(s) failed\n", g_failures);
		return 1;
	}
	std::printf("M3.3 noise/lfo tests passed\n");
	return 0;
}
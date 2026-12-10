// M3.3 tests - PolyBLEP oscillators. Returns non-zero on failure.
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

void TestSawRange() {
	dsp::PolyOscillator osc;
	osc.Prepare(48000.0f, 440.0f);
	osc.SetWaveform(dsp::Waveform::Saw);

	f32 mn = 1.0f, mx = -1.0f;
	for (int i = 0; i < 4800; ++i) {
		const f32 y = osc.Process();
		mn = y < mn ? y : mn;
		mx = y > mx ? y : mx;
	}
	Check(mn > -1.2f && mn < -0.9f, "saw near -1 min");
	Check(mx > 0.9f && mx < 1.2f, "saw near +1 max");
}

void TestSquareBipolar() {
	dsp::PolyOscillator osc;
	osc.Prepare(48000.0f, 440.0f);
	osc.SetWaveform(dsp::Waveform::Square);

	int positive = 0, negative = 0;
	for (int i = 0; i < 4800; ++i) {
		const f32 y = osc.Process();
		if (y > 0.5f) ++positive;
		else if (y < -0.5f) ++negative;
	}
	Check(positive > 100 && negative > 100, "square has both halves");
}

void TestTriangleRange() {
	dsp::PolyOscillator osc;
	osc.Prepare(48000.0f, 440.0f);
	osc.SetWaveform(dsp::Waveform::Triangle);

	f32 mn = 1.0f, mx = -1.0f;
	for (int i = 0; i < 9600; ++i) { // let leaky integrator settle
		const f32 y = osc.Process();
		if (i > 2400) {
			mn = y < mn ? y : mn;
			mx = y > mx ? y : mx;
		}
	}
	Check(mn < -0.3f && mx > 0.3f, "triangle has swing");
	Check(mn > -2.0f && mx < 2.0f, "triangle bounded");
}

void TestFrequency() {
	dsp::PolyOscillator osc;
	osc.Prepare(48000.0f, 100.0f);
	osc.SetWaveform(dsp::Waveform::Saw);
	const int N = 24000; // 0.5 s
	int crossings = 0;
	f32 prev = osc.Process();
	for (int i = 1; i < N; ++i) {
		const f32 y = osc.Process();
		if ((prev < 0.0f && y >= 0.0f) || (prev >= 0.0f && y < 0.0f)) ++crossings;
		prev = y;
	}
	Check(crossings > 95 && crossings < 105, "saw freq ~100 Hz");
}

} // namespace

int main() {
	TestSawRange();
	TestSquareBipolar();
	TestTriangleRange();
	TestFrequency();

	if (g_failures != 0) {
		std::printf("%d test(s) failed\n", g_failures);
		return 1;
	}
	std::printf("M3.3 oscillator tests passed\n");
	return 0;
}
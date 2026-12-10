// M3.1 tests - DSP math utilities. Returns non-zero on failure.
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

void TestClampLerp() {
	Check(dsp::Clamp(5.0f, 0.0f, 1.0f) == 1.0f, "clamp high");
	Check(dsp::Clamp(-5.0f, 0.0f, 1.0f) == 0.0f, "clamp low");
	Check(dsp::Clamp(0.5f, 0.0f, 1.0f) == 0.5f, "clamp in range");
	Check(dsp::Lerp(0.0f, 10.0f, 0.5f) == 5.0f, "lerp mid");
	Check(dsp::Lerp(2.0f, 4.0f, 0.0f) == 2.0f, "lerp t=0");
}

void TestMidiFreq() {
	Check(dsp::MidiNoteToFreq(69.0) > 439.9 && dsp::MidiNoteToFreq(69.0) < 440.1, "A4=440");
	Check(dsp::MidiNoteToFreq(57.0) > 219.9 && dsp::MidiNoteToFreq(57.0) < 220.1, "A3=220");
	const f64 back = dsp::FreqToMidiNote(440.0);
	Check(back > 68.9 && back < 69.1, "freq->note roundtrip");
}

void TestDbGain() {
	const f64 g = dsp::DbToGain(0.0);
	Check(g > 0.999 && g < 1.001, "0 dB = unity");
	const f64 g6 = dsp::DbToGain(6.0);
	Check(g6 > 1.99 && g6 < 2.01, "+6 dB ~ 2x");
	const f64 db = dsp::GainToDb(2.0);
	Check(db > 5.9 && db < 6.1, "2x ~ +6 dB");
}

void TestFastPow2() {
	const f32 p0 = dsp::FastPow2(0.0f);
	Check(p0 > 0.99f && p0 < 1.01f, "2^0 = 1");
	const f32 p1 = dsp::FastPow2(1.0f);
	Check(p1 > 1.9f && p1 < 2.1f, "2^1 = 2");
	const f32 ph = dsp::FastPow2(0.5f);
	Check(ph > 1.3f && ph < 1.5f, "2^0.5 ~ 1.414");
}

} // namespace

int main() {
	TestClampLerp();
	TestMidiFreq();
	TestDbGain();
	TestFastPow2();

	if (g_failures != 0) {
		std::printf("%d test(s) failed\n", g_failures);
		return 1;
	}
	std::printf("M3.1 math tests passed\n");
	return 0;
}
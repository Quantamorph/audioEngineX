// M3.2 tests - biquad filter. Returns non-zero on failure.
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

f32 MeasureGain(dsp::Biquad& bq, f32 freq, f32 sampleRate) {
	bq.Reset();
	const f32 w = 2.0f * static_cast<f32>(kPi) * freq / sampleRate;
	f32 peak = 0.0f;
	for (int i = 0; i < 4000; ++i) {
		const f32 y = bq.Process(std::sin(w * static_cast<f32>(i)));
		if (i > 2000) {
			const f32 a = y < 0 ? -y : y;
			if (a > peak) peak = a;
		}
	}
	return peak;
}

void TestLowpass() {
	const f32 sr = 48000.0f;
	dsp::Biquad lp;
	lp.Prepare(sr, dsp::BiquadType::Lowpass, 1000.0f, 0.707f);

	const f32 pass = MeasureGain(lp, 100.0f, sr);   // well below cutoff
	const f32 stop = MeasureGain(lp, 10000.0f, sr); // well above cutoff
	Check(pass > 0.8f, "lowpass passes low freq");
	Check(stop < 0.2f, "lowpass attenuates high freq");
}

void TestHighpass() {
	const f32 sr = 48000.0f;
	dsp::Biquad hp;
	hp.Prepare(sr, dsp::BiquadType::Highpass, 1000.0f, 0.707f);

	const f32 stop = MeasureGain(hp, 100.0f, sr);
	const f32 pass = MeasureGain(hp, 10000.0f, sr);
	Check(stop < 0.2f, "highpass attenuates low freq");
	Check(pass > 0.8f, "highpass passes high freq");
}

void TestBandpass() {
	const f32 sr = 48000.0f;
	dsp::Biquad bp;
	bp.Prepare(sr, dsp::BiquadType::Bandpass, 1000.0f, 2.0f);

	const f32 center = MeasureGain(bp, 1000.0f, sr);
	const f32 off = MeasureGain(bp, 8000.0f, sr);
	Check(center > 0.8f, "bandpass passes center");
	Check(off < 0.3f, "bandpass attenuates off-center");
}

void TestNotch() {
	const f32 sr = 48000.0f;
	dsp::Biquad notch;
	notch.Prepare(sr, dsp::BiquadType::Notch, 1000.0f, 2.0f);

	const f32 atCenter = MeasureGain(notch, 1000.0f, sr);
	const f32 away = MeasureGain(notch, 4000.0f, sr);
	Check(atCenter < 0.2f, "notch rejects center");
	Check(away > 0.8f, "notch passes away");
}

} // namespace

int main() {
	TestLowpass();
	TestHighpass();
	TestBandpass();
	TestNotch();

	if (g_failures != 0) {
		std::printf("%d test(s) failed\n", g_failures);
		return 1;
	}
	std::printf("M3.2 biquad tests passed\n");
	return 0;
}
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

void TestPeaking() {
	const f32 sr = 48000.0f;
	dsp::Biquad peak;
	peak.Prepare(sr, dsp::BiquadType::Peaking, 1000.0f, 1.0f, 6.0f);

	const f32 center = MeasureGain(peak, 1000.0f, sr);
	const f32 away = MeasureGain(peak, 100.0f, sr);
	// +6 dB at the center frequency = linear 1.995.
	Check(center > 1.7f && center < 2.3f, "peaking boosts center by ~6 dB");
	Check(away > 0.9f && away < 1.1f, "peaking leaves far frequencies at unity");
	// MagnitudeResponse agrees with the measured gain.
	const f32 mag = peak.MagnitudeResponse(1000.0f);
	Check(mag > 1.8f && mag < 2.2f, "peaking MagnitudeResponse at center");
	Check(peak.GainDb() == 6.0f, "peaking GainDb stored");

	// Negative gain dips instead of boosting.
	peak.SetGainDb(-6.0f);
	const f32 dip = MeasureGain(peak, 1000.0f, sr);
	Check(dip > 0.4f && dip < 0.65f, "peaking -6 dB dips at center");
}

void TestShelves() {
	const f32 sr = 48000.0f;

	dsp::Biquad low;
	low.Prepare(sr, dsp::BiquadType::LowShelf, 1000.0f, 1.0f, 6.0f);
	const f32 lowBoost = MeasureGain(low, 100.0f, sr);
	const f32 lowPass = MeasureGain(low, 10000.0f, sr);
	Check(lowBoost > 1.7f && lowBoost < 2.3f, "lowshelf boosts lows by ~6 dB");
	Check(lowPass > 0.9f && lowPass < 1.1f, "lowshelf leaves highs at unity");

	dsp::Biquad high;
	high.Prepare(sr, dsp::BiquadType::HighShelf, 1000.0f, 1.0f, 6.0f);
	const f32 highBoost = MeasureGain(high, 10000.0f, sr);
	const f32 highPass = MeasureGain(high, 100.0f, sr);
	Check(highBoost > 1.7f && highBoost < 2.3f, "highshelf boosts highs by ~6 dB");
	Check(highPass > 0.9f && highPass < 1.1f, "highshelf leaves lows at unity");

	// Shelf cut via SetGainDb after Prepare.
	high.SetGainDb(-6.0f);
	const f32 cut = high.MagnitudeResponse(10000.0f);
	Check(cut > 0.4f && cut < 0.65f, "highshelf -6 dB cuts highs (MagnitudeResponse)");
}

void TestMagnitudeResponse() {
	const f32 sr = 48000.0f;
	dsp::Biquad lp;
	lp.Prepare(sr, dsp::BiquadType::Lowpass, 1000.0f, 0.707f);
	// At cutoff a Butterworth lowpass is -3 dB (0.707); deep in the
	// passband it is unity; deep in the stopband it approaches zero.
	const f32 atCutoff = lp.MagnitudeResponse(1000.0f);
	const f32 pass = lp.MagnitudeResponse(100.0f);
	const f32 stop = lp.MagnitudeResponse(10000.0f);
	Check(atCutoff > 0.6f && atCutoff < 0.82f, "lowpass magnitude at cutoff ~0.707");
	Check(pass > 0.95f && pass < 1.05f, "lowpass magnitude in passband ~1");
	Check(stop < 0.1f, "lowpass magnitude in stopband ~0");
}

} // namespace

int main() {
	TestLowpass();
	TestHighpass();
	TestBandpass();
	TestNotch();
	TestPeaking();
	TestShelves();
	TestMagnitudeResponse();

	if (g_failures != 0) {
		std::printf("%d test(s) failed\n", g_failures);
		return 1;
	}
	std::printf("M3.2 biquad tests passed\n");
	return 0;
}
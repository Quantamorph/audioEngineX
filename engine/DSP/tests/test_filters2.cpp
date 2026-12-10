// M3.5 tests - state-variable filter, Moog ladder, waveshaper.
// Returns non-zero on failure.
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

void TestSVFilterLowpassAttenuatesHigh() {
	dsp::StateVariableFilter f;
	f.Prepare(48000.0f, 500.0f);
	f.SetMode(dsp::StateVariableFilter::Mode::Lowpass);

	// Low frequency sine should pass near unity.
	f.Reset();
	f32 lowPeak = 0.0f;
	for (int i = 0; i < 4000; ++i) {
		const f32 t = static_cast<f32>(i) / 48000.0f;
		const f32 y = f.Process(std::sin(2.0f * static_cast<f32>(kPi) * 100.0f * t));
		if (i > 2000) lowPeak = y > lowPeak ? y : lowPeak;
	}
	Check(lowPeak > 0.5f, "SV lowpass passes low freq");

	// High frequency sine should be attenuated.
	f.Reset();
	f32 highPeak = 0.0f;
	for (int i = 0; i < 4000; ++i) {
		const f32 t = static_cast<f32>(i) / 48000.0f;
		const f32 y = f.Process(std::sin(2.0f * static_cast<f32>(kPi) * 10000.0f * t));
		if (i > 2000) highPeak = y > highPeak ? y : highPeak;
	}
	Check(highPeak < lowPeak, "SV lowpass attenuates high freq");
}

void TestSVFilterBandpass() {
	dsp::StateVariableFilter f;
	f.Prepare(48000.0f, 1000.0f);
	f.SetMode(dsp::StateVariableFilter::Mode::Bandpass);
	f.Reset();
	f32 peak = 0.0f;
	for (int i = 0; i < 4000; ++i) {
		const f32 t = static_cast<f32>(i) / 48000.0f;
		const f32 y = f.Process(std::sin(2.0f * static_cast<f32>(kPi) * 1000.0f * t));
		if (i > 2000) peak = y > peak ? y : peak;
	}
	Check(peak > 0.1f, "SV bandpass passes center freq");
}

void TestMoogResonanceBounded() {
	dsp::MoogLadder m;
	m.Prepare(48000.0f, 800.0f);
	m.SetResonance(4.0f);
	bool bounded = true;
	for (int i = 0; i < 20000; ++i) {
		const f32 y = m.Process((i % 100 == 0) ? 1.0f : 0.0f);
		if (!std::isfinite(y) || y > 8.0f || y < -8.0f) bounded = false;
	}
	Check(bounded, "Moog ladder stays bounded at high resonance");
}

void TestMoogLowpassAttenuatesHigh() {
	dsp::MoogLadder m;
	m.Prepare(48000.0f, 400.0f);
	m.SetResonance(0.0f);
	m.Reset();
	f32 lowPeak = 0.0f;
	for (int i = 0; i < 4000; ++i) {
		const f32 t = static_cast<f32>(i) / 48000.0f;
		const f32 y = m.Process(std::sin(2.0f * static_cast<f32>(kPi) * 80.0f * t));
		if (i > 2000) lowPeak = y > lowPeak ? y : lowPeak;
	}
	m.Reset();
	f32 highPeak = 0.0f;
	for (int i = 0; i < 4000; ++i) {
		const f32 t = static_cast<f32>(i) / 48000.0f;
		const f32 y = m.Process(std::sin(2.0f * static_cast<f32>(kPi) * 12000.0f * t));
		if (i > 2000) highPeak = y > highPeak ? y : highPeak;
	}
	Check(highPeak < lowPeak, "Moog lowpass attenuates high freq");
}

void TestWaveshaperSoftClipBounded() {
	dsp::Waveshaper w;
	w.Prepare(48000.0f);
	w.SetShape(dsp::Shape::SoftClip);
	w.SetDrive(4.0f);
	bool bounded = true;
	for (int i = 0; i < 1000; ++i) {
		const f32 y = w.Process(10.0f);
		if (y > 1.0f || y < -1.0f) bounded = false;
	}
	Check(bounded, "soft clip bounded to [-1,1]");
}

void TestWaveshaperHardClip() {
	dsp::Waveshaper w;
	w.Prepare(48000.0f);
	w.SetShape(dsp::Shape::HardClip);
	w.SetDrive(1.0f);
	Check(w.Process(5.0f) == 1.0f, "hard clip +");
	Check(w.Process(-5.0f) == -1.0f, "hard clip -");
	Check(w.Process(0.3f) == 0.3f, "hard clip linear region");
}

void TestWaveshaperAddsHarmonics() {
	// A soft-clipped sine should deviate from the input (nonlinear).
	dsp::Waveshaper w;
	w.Prepare(48000.0f);
	w.SetShape(dsp::Shape::SoftClip);
	w.SetDrive(3.0f);
	bool differs = false;
	for (int i = 0; i < 200; ++i) {
		const f32 t = static_cast<f32>(i) / 48000.0f;
		const f32 x = std::sin(2.0f * static_cast<f32>(kPi) * 440.0f * t);
		const f32 y = w.Process(x);
		if (std::fabs(y - x) > 0.01f) differs = true;
	}
	Check(differs, "soft clip is nonlinear");
}

} // namespace

int main() {
	TestSVFilterLowpassAttenuatesHigh();
	TestSVFilterBandpass();
	TestMoogResonanceBounded();
	TestMoogLowpassAttenuatesHigh();
	TestWaveshaperSoftClipBounded();
	TestWaveshaperHardClip();
	TestWaveshaperAddsHarmonics();

	if (g_failures != 0) {
		std::printf("%d test(s) failed\n", g_failures);
		return 1;
	}
	std::printf("M3.5 filters/waveshaper tests passed\n");
	return 0;
}

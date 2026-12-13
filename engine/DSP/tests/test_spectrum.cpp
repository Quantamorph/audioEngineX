// Tests - FFT, spectrum analyzer, level meter. Returns non-zero on failure.
#include <ae/dsp/DSP.h>

#include <cmath>
#include <cstdio>
#include <vector>

using namespace ae;

namespace {

int g_failures = 0;

void Check(bool cond, const char* what) {
	if (!cond) {
		std::printf("FAIL: %s\n", what);
		++g_failures;
	}
}

bool Near(f32 a, f32 b, f32 tol) { return std::fabs(a - b) <= tol; }

// Sine of `amp` at `freq` rendered into buf (phase-continuous from 0).
void RenderSine(std::vector<f32>& buf, f32 freq, f32 amp, f32 sampleRate) {
	const f32 w = 2.0f * static_cast<f32>(kPi) * freq / sampleRate;
	for (usize i = 0; i < buf.size(); ++i)
		buf[i] = amp * std::sin(w * static_cast<f32>(i));
}

void TestFftSinePeak() {
	const i32 n = 1024;
	const f32 sr = 48000.0f;
	const i32 bin = 32; // exact bin: 32 * 48000 / 1024 = 1500 Hz
	const f32 freq = static_cast<f32>(bin) * sr / static_cast<f32>(n);
	std::vector<f32> samples(static_cast<usize>(n));
	RenderSine(samples, freq, 0.5f, sr);

	std::vector<f32> mags(static_cast<usize>(n / 2 + 1), 0.0f);
	dsp::MagnitudeSpectrum(samples.data(), n, mags.data());
	Check(Near(mags[static_cast<usize>(bin)], 0.5f, 0.02f),
		  "FFT magnitude at sine bin ~ amplitude");
	// Hann main lobe spreads to the immediate neighbours (~half amplitude);
	// bins further away must be near zero for an on-bin sine.
	f32 worstFar = 0.0f;
	for (i32 k = 0; k <= n / 2; ++k) {
		if (k >= bin - 2 && k <= bin + 2) continue;
		if (mags[static_cast<usize>(k)] > worstFar)
			worstFar = mags[static_cast<usize>(k)];
	}
	Check(worstFar < 0.02f, "FFT far bins near zero for on-bin sine");
	Check(mags[static_cast<usize>(bin - 1)] < mags[static_cast<usize>(bin)] &&
			  mags[static_cast<usize>(bin + 1)] <
				  mags[static_cast<usize>(bin)],
		  "FFT peak bin is the maximum");
}

void TestAnalyzerBands() {
	const f32 sr = 48000.0f;
	dsp::SpectrumAnalyzer an;
	an.Init(2048, sr);
	std::vector<f32> samples(8192);
	RenderSine(samples, 1000.0f, 0.5f, sr);
	an.Push(samples.data(), static_cast<i32>(samples.size()));
	an.Process();

	const i32 bands = 48;
	// Band containing 1 kHz (log scale 20..20000) must be the loudest and
	// read roughly -6 dB for a 0.5-amplitude sine.
	f32 bestDb = -90.0f;
	i32 bestBand = -1;
	for (i32 b = 0; b < bands; ++b) {
		const f32 db = an.BandLevelDb(b, bands);
		if (db > bestDb) {
			bestDb = db;
			bestBand = b;
		}
	}
	const f64 ratio = 20000.0 / 20.0;
	const i32 expectBand = static_cast<i32>(
		std::log(1000.0 / 20.0) / std::log(ratio) * bands);
	Check(bestBand == expectBand || bestBand == expectBand - 1 ||
			  bestBand == expectBand + 1,
		  "analyzer loudest band is the 1 kHz band");
	Check(bestDb > -12.0f && bestDb < -2.0f,
		  "analyzer 1 kHz band level ~ -6 dB for amp 0.5");
	// A band far below the sine (20-30 Hz region) stays quiet.
	Check(an.BandLevelDb(0, bands) < -30.0f, "analyzer low band quiet");
	// Silence reads the -90 dB floor.
	dsp::SpectrumAnalyzer silent;
	silent.Init(2048, sr);
	silent.Process();
	Check(silent.BandLevelDb(24, bands) <= -89.0f,
		  "analyzer silence reads -90 dB floor");
}

void TestLevelMeter() {
	dsp::LevelMeter meter;
	std::vector<f32> l(480, 0.5f);
	std::vector<f32> r(480, -0.25f);
	meter.PushStereo(l.data(), r.data(), static_cast<i32>(l.size()));
	meter.Process(1.0 / 60.0);
	Check(Near(meter.PeakL(), 0.5f, 0.001f), "meter peak L = 0.5");
	Check(Near(meter.PeakR(), 0.25f, 0.001f), "meter peak R = 0.25");
	// RMS display converges toward the block RMS (0.5 / 0.25) over frames.
	for (int i = 0; i < 60; ++i) {
		meter.PushStereo(l.data(), r.data(), static_cast<i32>(l.size()));
		meter.Process(1.0 / 60.0);
	}
	Check(Near(meter.RmsL(), 0.5f, 0.01f), "meter RMS L converges to 0.5");
	Check(Near(meter.RmsR(), 0.25f, 0.01f), "meter RMS R converges to 0.25");
	// Silence: peak decays (ballistics), never instantly to zero.
	meter.Process(1.0 / 60.0);
	Check(meter.PeakL() > 0.4f && meter.PeakL() < 0.5f,
		  "meter peak decays smoothly on silence");
	Check(Near(dsp::LevelMeter::ToDb(0.0f), -90.0f, 0.001f),
		  "meter ToDb(0) = -90 floor");
	Check(Near(dsp::LevelMeter::ToDb(1.0f), 0.0f, 0.001f), "meter ToDb(1) = 0");
	Check(Near(dsp::LevelMeter::ToDb(0.5f), -6.0206f, 0.001f),
		  "meter ToDb(0.5) ~ -6.02");
}

} // namespace

int main() {
	TestFftSinePeak();
	TestAnalyzerBands();
	TestLevelMeter();
	if (g_failures == 0) std::printf("test_spectrum: all passed\n");
	return g_failures == 0 ? 0 : 1;
}

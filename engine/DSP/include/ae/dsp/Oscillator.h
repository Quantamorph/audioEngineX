#pragma once

// audioEngine DSP - sine oscillator (wavetable-free, recursive).
//
// Generates a sine via a 2nd-order recurrence (no sin() per sample):
//   y[n] = 2*cos(w)*y[n-1] - y[n-2]
// RT-safe and allocation-free. Prepare() sets frequency/sample rate.

#include <ae/core/Types.h>

#include <cmath>

namespace ae::dsp {

class SineOscillator {
public:
	void Prepare(f32 sampleRate, f32 freqHz) noexcept {
		sampleRate_ = sampleRate;
		SetFrequency(freqHz);
		Reset();
	}

	void SetFrequency(f32 freqHz) noexcept {
		const f32 nyq = 0.5f * sampleRate_;
		freq_ = freqHz > 0.0f ? (freqHz < nyq ? freqHz : nyq) : 0.0f;
		const f32 w = 2.0f * static_cast<f32>(kPi) * freq_ / sampleRate_;
		coeff_ = 2.0f * std::cos(w);
	}

	[[nodiscard]] f32 Process() noexcept {
		const f32 out = y1_;
		const f32 next = coeff_ * y1_ - y2_;
		y2_ = y1_;
		y1_ = next;
		return out;
	}

	void Reset() noexcept {
		// Start at phase 0: y[-1]=sin(-w), y[0]=0 -> use small seed.
		y1_ = 0.0f;
		y2_ = -std::sin(2.0f * static_cast<f32>(kPi) * freq_ / sampleRate_);
	}

private:
	f32 sampleRate_ = 48000.0f;
	f32 freq_ = 440.0f;
	f32 coeff_ = 0.0f;
	f32 y1_ = 0.0f;
	f32 y2_ = 0.0f;
};

} // namespace ae::dsp
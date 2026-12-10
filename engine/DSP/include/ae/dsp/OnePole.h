#pragma once

// audioEngine DSP - one-pole lowpass filter.
//
// A first-order recursive filter: y[n] = a*x[n] + (1-a)*y[n-1].
// Smooth, cheap, RT-safe. Coefficient is derived from cutoff frequency and
// sample rate in Prepare(), so Process() is allocation-free.

#include <ae/core/Types.h>
#include <ae/dsp/Math.h>

#include <cmath>

namespace ae::dsp {

class OnePoleLowpass {
public:
	void Prepare(f32 sampleRate, f32 cutoffHz) noexcept {
		sampleRate_ = sampleRate;
		SetCutoff(cutoffHz);
		state_ = 0.0f;
	}

	// Update cutoff without resetting state (RT-safe, click-free-ish).
	void SetCutoff(f32 cutoffHz) noexcept {
		const f32 nyq = 0.5f * sampleRate_;
		const f32 fc = Clamp(cutoffHz, 1.0f, nyq - 1.0f);
		// a = 1 - exp(-2*pi*fc/fs)
		a_ = 1.0f - std::exp(-2.0f * static_cast<f32>(kTwoPi) * fc / sampleRate_);
	}

	[[nodiscard]] f32 Process(f32 x) noexcept {
		state_ += a_ * (x - state_);
		return state_;
	}

	void Reset() noexcept { state_ = 0.0f; }

private:
	f32 sampleRate_ = 48000.0f;
	f32 a_ = 0.0f;
	f32 state_ = 0.0f;
};

} // namespace ae::dsp
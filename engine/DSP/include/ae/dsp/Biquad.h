#pragma once

// audioEngine DSP - biquad filter (RBJ audio EQ cookbook).
//
// Second-order IIR with selectable type. Coefficients are computed in
// Prepare()/SetType()/SetParams() (off the RT thread or at control rate);
// Process() is a single transposed-direct-form-II step, allocation-free.
//
// Types: Lowpass, Highpass, Bandpass (constant 0 dB peak gain), Notch, Allpass.

#include <ae/core/Types.h>
#include <ae/dsp/Math.h>

#include <cmath>

namespace ae::dsp {

enum class BiquadType { Lowpass, Highpass, Bandpass, Notch, Allpass };

class Biquad {
public:
	void Prepare(f32 sampleRate, BiquadType type, f32 freqHz, f32 q) noexcept {
		sampleRate_ = sampleRate;
		type_ = type;
		q_ = q;
		SetFrequency(freqHz);
		Reset();
	}

	void SetType(BiquadType type) noexcept {
		type_ = type;
		UpdateCoeffs();
	}

	void SetFrequency(f32 freqHz) noexcept {
		const f32 nyq = 0.5f * sampleRate_;
		freq_ = Clamp(freqHz, 1.0f, nyq - 1.0f);
		UpdateCoeffs();
	}

	void SetQ(f32 q) noexcept {
		q_ = q > 0.0f ? q : 0.0001f;
		UpdateCoeffs();
	}

	[[nodiscard]] f32 Process(f32 x) noexcept {
		const f32 y = b0_ * x + z1_;
		z1_ = b1_ * x - a1_ * y + z2_;
		z2_ = b2_ * x - a2_ * y;
		return y;
	}

	void Reset() noexcept { z1_ = 0.0f; z2_ = 0.0f; }

private:
	void UpdateCoeffs() noexcept {
		const f32 w0 = 2.0f * static_cast<f32>(kPi) * freq_ / sampleRate_;
		const f32 cw = std::cos(w0);
		const f32 sw = std::sin(w0);
		const f32 alpha = sw / (2.0f * q_);
		const f32 a0 = 1.0f + alpha;
		const f32 inv = 1.0f / a0;

		switch (type_) {
		case BiquadType::Lowpass:
			b0_ = (1.0f - cw) * 0.5f * inv;
			b1_ = (1.0f - cw) * inv;
			b2_ = b0_;
			break;
		case BiquadType::Highpass:
			b0_ = (1.0f + cw) * 0.5f * inv;
			b1_ = -(1.0f + cw) * inv;
			b2_ = b0_;
			break;
		case BiquadType::Bandpass:
			b0_ = alpha * inv;
			b1_ = 0.0f;
			b2_ = -alpha * inv;
			break;
		case BiquadType::Notch:
			b0_ = inv;
			b1_ = -2.0f * cw * inv;
			b2_ = inv;
			break;
		case BiquadType::Allpass:
			b0_ = (1.0f - alpha) * inv;
			b1_ = -2.0f * cw * inv;
			b2_ = (1.0f + alpha) * inv;
			break;
		}
		a1_ = -2.0f * cw * inv;
		a2_ = (1.0f - alpha) * inv;
	}

	f32 sampleRate_ = 48000.0f;
	BiquadType type_ = BiquadType::Lowpass;
	f32 freq_ = 1000.0f;
	f32 q_ = 0.707f;

	f32 b0_ = 1.0f, b1_ = 0.0f, b2_ = 0.0f;
	f32 a1_ = 0.0f, a2_ = 0.0f;
	f32 z1_ = 0.0f, z2_ = 0.0f;
};

} // namespace ae::dsp
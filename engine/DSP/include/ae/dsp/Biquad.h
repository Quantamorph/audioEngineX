#pragma once

// audioEngine DSP - biquad filter (RBJ audio EQ cookbook).
//
// Second-order IIR with selectable type. Coefficients are computed in
// Prepare()/SetType()/SetParams() (off the RT thread or at control rate);
// Process() is a single transposed-direct-form-II step, allocation-free.
//
// Types: Lowpass, Highpass, Bandpass (constant 0 dB peak gain), Notch,
// Allpass, Peaking, LowShelf, HighShelf. Peaking/shelf types use the gain
// (dB) set via Prepare(..., gainDb) / SetGainDb(); for shelf types the Q
// argument is the RBJ shelf slope S (clamped to [0.1, 2], 1 = maximally
// smooth transition). MagnitudeResponse() evaluates |H(e^jw)| from the
// current coefficients - use it to draw EQ curves in plugin editors.

#include <ae/core/Types.h>
#include <ae/dsp/Math.h>

#include <cmath>

namespace ae::dsp {

enum class BiquadType { Lowpass, Highpass, Bandpass, Notch, Allpass, Peaking, LowShelf, HighShelf };

class Biquad {
public:
	void Prepare(f32 sampleRate, BiquadType type, f32 freqHz, f32 q,
				 f32 gainDb = 0.0f) noexcept {
		sampleRate_ = sampleRate;
		type_ = type;
		q_ = q;
		gainDb_ = gainDb;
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

	// Peak/shelf gain in dB (ignored by the non-gain types). Recomputes
	// coefficients; call at control rate, never per-sample.
	void SetGainDb(f32 gainDb) noexcept {
		gainDb_ = gainDb;
		UpdateCoeffs();
	}

	[[nodiscard]] f32 GainDb() const noexcept { return gainDb_; }
	[[nodiscard]] f32 Frequency() const noexcept { return freq_; }
	[[nodiscard]] f32 Q() const noexcept { return q_; }
	[[nodiscard]] BiquadType Type() const noexcept { return type_; }

	// Linear magnitude |H(e^jw)| at freqHz from the current coefficients
	// (1.0 = unity). Allocation-free; safe to call from editor/UI code to
	// draw the summed response curve of a band cascade.
	[[nodiscard]] f32 MagnitudeResponse(f32 freqHz) const noexcept {
		const f32 w = 2.0f * static_cast<f32>(kPi) * freqHz / sampleRate_;
		const f32 c1 = std::cos(w);
		const f32 s1 = std::sin(w);
		const f32 c2 = std::cos(2.0f * w);
		const f32 s2 = std::sin(2.0f * w);
		// e^-jw = c1 - i*s1; e^-2jw = c2 - i*s2.
		const f32 numRe = b0_ + b1_ * c1 + b2_ * c2;
		const f32 numIm = -(b1_ * s1 + b2_ * s2);
		const f32 denRe = 1.0f + a1_ * c1 + a2_ * c2;
		const f32 denIm = -(a1_ * s1 + a2_ * s2);
		const f32 denSq = denRe * denRe + denIm * denIm;
		if (denSq <= 0.0f) return 0.0f;
		const f32 magSq = (numRe * numRe + numIm * numIm) / denSq;
		return std::sqrt(magSq);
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
	// RBJ gain factor for peaking/shelf types: A = 10^(dBgain/40).
	const f32 bigA = std::pow(10.0f, gainDb_ / 40.0f);
	// Shelf slope S (RBJ): the Q argument, clamped to its sane range.
	const f32 shelfS = Clamp(q_, 0.1f, 2.0f);
	const f32 shelfTerm =
		(bigA + 1.0f / bigA) * (1.0f / shelfS - 1.0f) + 2.0f;
	const f32 shelfAlpha =
		(sw * 0.5f) * std::sqrt(shelfTerm > 0.0f ? shelfTerm : 0.0f);
	const f32 sqrtA = std::sqrt(bigA);
	f32 a0 = 1.0f + alpha;
	f32 inv = 1.0f / a0;
	// Peaking/shelf cases below normalize their own a-coefficients.
	bool customA = false;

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
		case BiquadType::Peaking:
			b0_ = 1.0f + alpha * bigA;
			b1_ = -2.0f * cw;
			b2_ = 1.0f - alpha * bigA;
			a0 = 1.0f + alpha / bigA;
			a1_ = -2.0f * cw;
			a2_ = 1.0f - alpha / bigA;
			customA = true;
			break;
		case BiquadType::LowShelf:
			b0_ = bigA * ((bigA + 1.0f) - (bigA - 1.0f) * cw +
						  2.0f * sqrtA * shelfAlpha);
			b1_ = 2.0f * bigA * ((bigA - 1.0f) - (bigA + 1.0f) * cw);
			b2_ = bigA * ((bigA + 1.0f) - (bigA - 1.0f) * cw -
						  2.0f * sqrtA * shelfAlpha);
			a0 = (bigA + 1.0f) + (bigA - 1.0f) * cw +
				 2.0f * sqrtA * shelfAlpha;
			a1_ = -2.0f * ((bigA - 1.0f) + (bigA + 1.0f) * cw);
			a2_ = (bigA + 1.0f) + (bigA - 1.0f) * cw -
				  2.0f * sqrtA * shelfAlpha;
			customA = true;
			break;
		case BiquadType::HighShelf:
			b0_ = bigA * ((bigA + 1.0f) + (bigA - 1.0f) * cw +
						  2.0f * sqrtA * shelfAlpha);
			b1_ = -2.0f * bigA * ((bigA - 1.0f) + (bigA + 1.0f) * cw);
			b2_ = bigA * ((bigA + 1.0f) + (bigA - 1.0f) * cw -
						  2.0f * sqrtA * shelfAlpha);
			a0 = (bigA + 1.0f) - (bigA - 1.0f) * cw +
				 2.0f * sqrtA * shelfAlpha;
			a1_ = 2.0f * ((bigA - 1.0f) - (bigA + 1.0f) * cw);
			a2_ = (bigA + 1.0f) - (bigA - 1.0f) * cw -
				  2.0f * sqrtA * shelfAlpha;
			customA = true;
			break;
		}
		if (customA) {
			const f32 norm = 1.0f / a0;
			b0_ *= norm;
			b1_ *= norm;
			b2_ *= norm;
			a1_ *= norm;
			a2_ *= norm;
		} else {
			a1_ = -2.0f * cw * inv;
			a2_ = (1.0f - alpha) * inv;
		}
	}

	f32 sampleRate_ = 48000.0f;
	BiquadType type_ = BiquadType::Lowpass;
	f32 freq_ = 1000.0f;
	f32 q_ = 0.707f;
	f32 gainDb_ = 0.0f;

	f32 b0_ = 1.0f, b1_ = 0.0f, b2_ = 0.0f;
	f32 a1_ = 0.0f, a2_ = 0.0f;
	f32 z1_ = 0.0f, z2_ = 0.0f;
};

} // namespace ae::dsp
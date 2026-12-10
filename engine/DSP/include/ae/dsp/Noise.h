#pragma once

// audioEngine DSP - noise generators and LFO.
//
// WhiteNoise: xorshift32 PRNG -> uniform [-1,1]. Deterministic, RT-safe,
// allocation-free. PinkNoise: Paul Kellet's 7-tap economy filter approximating
// -3 dB/octave. Lfo: unipolar/bipolar low-frequency oscillator reusing the
// sine recurrence, intended for control-rate modulation.

#include <ae/core/Types.h>
#include <ae/dsp/Math.h>

#include <cmath>

namespace ae::dsp {

class WhiteNoise {
public:
	void Prepare(u32 seed = 0x1234567u) noexcept { state_ = seed ? seed : 1u; }

	[[nodiscard]] f32 Process() noexcept {
		// xorshift32
		state_ ^= state_ << 13;
		state_ ^= state_ >> 17;
		state_ ^= state_ << 5;
		// Map to [-1,1).
		return static_cast<f32>(state_) / static_cast<f32>(0x80000000u) - 1.0f;
	}

	void Reset(u32 seed = 0x1234567u) noexcept { state_ = seed ? seed : 1u; }

private:
	u32 state_ = 1u;
};

class PinkNoise {
public:
	void Prepare(u32 seed = 0x1234567u) noexcept {
		w_ = seed ? seed : 1u;
		b0_ = b1_ = b2_ = b3_ = b4_ = b5_ = b6_ = 0.0f;
	}

	[[nodiscard]] f32 Process() noexcept {
		w_ ^= w_ << 13;
		w_ ^= w_ >> 17;
		w_ ^= w_ << 5;
		const f32 white = static_cast<f32>(w_) / static_cast<f32>(0x80000000u) - 1.0f;

		b0_ = 0.99886f * b0_ + white * 0.0555179f;
		b1_ = 0.99332f * b1_ + white * 0.0750759f;
		b2_ = 0.96900f * b2_ + white * 0.1538520f;
		b3_ = 0.86650f * b3_ + white * 0.3104856f;
		b4_ = 0.55000f * b4_ + white * 0.5329522f;
		b5_ = -0.7616f * b5_ - white * 0.0168980f;
		const f32 pink = b0_ + b1_ + b2_ + b3_ + b4_ + b5_ + b6_ + white * 0.5362f;
		b6_ = white * 0.115926f;
		return pink * 0.11f;
	}

	void Reset(u32 seed = 0x1234567u) noexcept { Prepare(seed); }

private:
	u32 w_ = 1u;
	f32 b0_ = 0, b1_ = 0, b2_ = 0, b3_ = 0, b4_ = 0, b5_ = 0, b6_ = 0;
};

class Lfo {
public:
	void Prepare(f32 sampleRate, f32 freqHz) noexcept {
		sampleRate_ = sampleRate > 0.0f ? sampleRate : 1.0f;
		SetFrequency(freqHz);
		Reset();
	}

	void SetFrequency(f32 freqHz) noexcept {
		freq_ = freqHz;
		const f32 w = 2.0f * static_cast<f32>(kPi) * freq_ / sampleRate_;
		coeff_ = 2.0f * std::cos(w);
		seed_ = -std::sin(w);
	}

	// bipolar in [-1,1]
	[[nodiscard]] f32 Process() noexcept {
		const f32 out = y1_;
		const f32 next = coeff_ * y1_ - y2_;
		y2_ = y1_;
		y1_ = next;
		return out;
	}

	// unipolar in [0,1]
	[[nodiscard]] f32 ProcessUnipolar() noexcept {
		return 0.5f * (Process() + 1.0f);
	}

	void Reset() noexcept { y1_ = 0.0f; y2_ = seed_; }

private:
	f32 sampleRate_ = 48000.0f;
	f32 freq_ = 1.0f;
	f32 coeff_ = 0.0f;
	f32 seed_ = 0.0f;
	f32 y1_ = 0.0f;
	f32 y2_ = 0.0f;
};

} // namespace ae::dsp
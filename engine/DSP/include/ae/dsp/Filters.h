#pragma once

// audioEngine DSP - state-variable filter and Moog ladder filter.
//
// StateVariableFilter: Chamberlin topology, one cutoff control yields lowpass,
// bandpass and highpass simultaneously. Stable for cutoff < fs/6 (clamped in
// Prepare/SetCutoff). Allocation-free, RT-safe.
//
// MoogLadder: 4-stage one-pole cascade with feedback, the classic Moog
// transistor-ladder response. tanh saturation in the feedback path for warmth.
// Allocation-free, RT-safe.

#include <ae/core/Types.h>
#include <ae/dsp/Math.h>

#include <cmath>

namespace ae::dsp {

class StateVariableFilter {
public:
	enum class Mode { Lowpass, Bandpass, Highpass };

	void Prepare(f32 sampleRate, f32 cutoffHz) noexcept {
		sampleRate_ = sampleRate;
		SetCutoff(cutoffHz);
		low_ = band_ = 0.0f;
	}

	void SetCutoff(f32 cutoffHz) noexcept {
		// Chamberlin stability: f < fs/6.
		const f32 maxF = 0.49f * sampleRate_ / 6.0f;
		const f32 fc = Clamp(cutoffHz, 1.0f, maxF);
		f_ = 2.0f * std::sin(static_cast<f32>(kPi) * fc / sampleRate_);
		q_ = 1.0f; // damping (1 = no resonance self-oscillation)
	}

	void SetResonance(f32 q) noexcept { q_ = Clamp(q, 0.5f, 4.0f); }

	void SetMode(Mode m) noexcept { mode_ = m; }

	[[nodiscard]] f32 Process(f32 x) noexcept {
		const f32 hp = x - low_ - q_ * band_;
		band_ += f_ * hp;
		low_ += f_ * band_;
		switch (mode_) {
			case Mode::Lowpass:  return low_;
			case Mode::Bandpass: return band_;
			case Mode::Highpass: return hp;
		}
		return low_;
	}

	void Reset() noexcept { low_ = band_ = 0.0f; }

private:
	f32 sampleRate_ = 48000.0f;
	f32 f_ = 0.0f;
	f32 q_ = 1.0f;
	f32 low_ = 0.0f;
	f32 band_ = 0.0f;
	Mode mode_ = Mode::Lowpass;
};

class MoogLadder {
public:
	void Prepare(f32 sampleRate, f32 cutoffHz) noexcept {
		sampleRate_ = sampleRate;
		SetCutoff(cutoffHz);
		s0_ = s1_ = s2_ = s3_ = 0.0f;
	}

	void SetCutoff(f32 cutoffHz) noexcept {
		const f32 nyq = 0.5f * sampleRate_;
		const f32 fc = Clamp(cutoffHz, 1.0f, nyq - 1.0f);
		// 2*pi*fc/fs mapped through tan for the one-pole cascade.
		g_ = std::tan(static_cast<f32>(kPi) * fc / sampleRate_);
		g_ = Clamp(g_, 0.0f, 1.0f);
	}

	void SetResonance(f32 res) noexcept { res_ = Clamp(res, 0.0f, 4.0f); }

	[[nodiscard]] f32 Process(f32 x) noexcept {
		// 4-stage one-pole lowpass cascade with saturating feedback.
		const f32 fb = res_ * 4.0f * (s3_ - 0.5f * x);
		const f32 input = x + fb;
		s0_ += g_ * (std::tanh(input) - s0_);
		s1_ += g_ * (s0_ - s1_);
		s2_ += g_ * (s1_ - s2_);
		s3_ += g_ * (s2_ - s3_);
		return s3_;
	}

	void Reset() noexcept { s0_ = s1_ = s2_ = s3_ = 0.0f; }

private:
	f32 sampleRate_ = 48000.0f;
	f32 g_ = 0.0f;
	f32 res_ = 0.0f;
	f32 s0_ = 0.0f, s1_ = 0.0f, s2_ = 0.0f, s3_ = 0.0f;
};

} // namespace ae::dsp
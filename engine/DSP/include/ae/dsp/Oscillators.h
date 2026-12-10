#pragma once

// audioEngine DSP - band-limited oscillators using PolyBLEP.
//
// Naive saw/square alias badly. PolyBLEP (polynomial band-limited step) removes
// most of the aliasing at the discontinuity with a cheap 2-tap correction.
// All oscillators are phase-accumulator based, RT-safe and allocation-free.
//
// Phase is normalized [0,1). Wavetables are intentionally avoided here so pitch
// can change instantly without crossfading.

#include <ae/core/Types.h>
#include <ae/dsp/Math.h>

namespace ae::dsp {

// PolyBLEP residual correction at phase t with step dt (canonical form).
[[nodiscard]] inline f32 PolyBlep(f32 t, f32 dt) noexcept {
	if (t < dt) {
		const f32 x = t / dt;
		return x + x - x * x - 1.0f;
	}
	if (t > 1.0f - dt) {
		const f32 x = t - (1.0f - dt);
		return x * x + x + x + 1.0f;
	}
	return 0.0f;
}

enum class Waveform { Saw, Square, Triangle };

class PolyOscillator {
public:
	void Prepare(f32 sampleRate, f32 freqHz) noexcept {
		sampleRate_ = sampleRate > 0.0f ? sampleRate : 1.0f;
		SetFrequency(freqHz);
		Reset();
	}

	void SetFrequency(f32 freqHz) noexcept {
		const f32 nyq = 0.5f * sampleRate_;
		freq_ = Clamp(freqHz, 0.0f, nyq - 1.0f);
		dt_ = freq_ / sampleRate_;
	}

	void SetWaveform(Waveform w) noexcept { wave_ = w; }

	[[nodiscard]] f32 Process() noexcept {
		f32 v = 0.0f;
		switch (wave_) {
		case Waveform::Saw: {
			v = 2.0f * phase_ - 1.0f;
			v -= PolyBlep(phase_, dt_);
			break;
		}
		case Waveform::Square: {
			v = phase_ < 0.5f ? 1.0f : -1.0f;
			v += PolyBlep(phase_, dt_);
			const f32 t2 = phase_ + 0.5f;
			v -= PolyBlep(t2 >= 1.0f ? t2 - 1.0f : t2, dt_);
			break;
		}
		case Waveform::Triangle: {
			// Band-limited square, then leaky integration -> triangle.
			f32 sq = phase_ < 0.5f ? 1.0f : -1.0f;
			sq += PolyBlep(phase_, dt_);
			const f32 t2 = phase_ + 0.5f;
			sq -= PolyBlep(t2 >= 1.0f ? t2 - 1.0f : t2, dt_);
			triState_ = triLeak_ * triState_ + sq * dt_;
			// Normalize: leaky integrator attenuates ~ (1-leak)/dt; rescale.
			v = triState_ * triNorm_;
			break;
		}
		}
		// Advance phase.
		phase_ += dt_;
		if (phase_ >= 1.0f) phase_ -= 1.0f;
		return v;
	}

	void Reset() noexcept { phase_ = 0.0f; triState_ = 0.0f; }

	[[nodiscard]] f32 Phase() const noexcept { return phase_; }

private:
	f32 sampleRate_ = 48000.0f;
	f32 freq_ = 440.0f;
	f32 dt_ = 0.0f;
	f32 phase_ = 0.0f;
	Waveform wave_ = Waveform::Saw;
	f32 triState_ = 0.0f;
	static constexpr f32 triLeak_ = 0.995f;
	f32 triNorm_ = 3.0f;
};

} // namespace ae::dsp
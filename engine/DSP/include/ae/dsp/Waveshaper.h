#pragma once

// audioEngine DSP - waveshaping distortion.
//
// Waveshaper applies a static nonlinearity to a signal to add harmonics.
// A few classic curves are provided (soft clip via tanh, hard clip, and a
// cubic foldback). Oversampling is intentionally NOT done here - callers who
// need alias control should oversample around the shaper. Allocation-free,
// RT-safe.

#include <ae/core/Types.h>
#include <ae/dsp/Math.h>

#include <cmath>

namespace ae::dsp {

enum class Shape { SoftClip, HardClip, CubicFold };

class Waveshaper {
public:
	void Prepare(f32 sampleRate) noexcept { sampleRate_ = sampleRate; (void)sampleRate_; }

	void SetShape(Shape s) noexcept { shape_ = s; }

	// Drive is a linear input gain applied before the nonlinearity (>= 1).
	void SetDrive(f32 drive) noexcept { drive_ = Clamp(drive, 0.0f, 64.0f); }

	[[nodiscard]] f32 Process(f32 x) noexcept {
		const f32 v = x * drive_;
		switch (shape_) {
			case Shape::SoftClip: return std::tanh(v);
			case Shape::HardClip: return Clamp(v, -1.0f, 1.0f);
			case Shape::CubicFold: {
				// x - x^3/3 style fold, clamped to [-1,1] output range.
				const f32 c = Clamp(v, -1.5f, 1.5f);
				return Clamp(1.5f * c - 0.5f * c * c * c, -1.0f, 1.0f);
			}
		}
		return v;
	}

private:
	f32 sampleRate_ = 48000.0f;
	f32 drive_ = 1.0f;
	Shape shape_ = Shape::SoftClip;
};

} // namespace ae::dsp
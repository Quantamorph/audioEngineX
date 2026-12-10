#pragma once

// audioEngine Audio - sample formats and conversions.
//
// audioEngine's canonical internal sample type is 32-bit float (ae::f32) in the
// nominal range [-1, 1]. These helpers convert between float and common
// integer PCM formats. All conversions are pure, allocation-free, and RT-safe.
//
// Convention: no dithering, no noise shaping here (those belong in DSP). Clamp
// on float->int to avoid wraparound on out-of-range input.

#include <ae/core/Types.h>

#include <algorithm>
#include <cmath>

namespace ae {

// Canonical floating-point sample type used throughout the engine.
using Sample = f32;

// Clamp a float sample to the nominal [-1, 1] range.
[[nodiscard]] inline Sample ClampSample(Sample s) noexcept {
	return std::min<Sample>(1.0f, std::max<Sample>(-1.0f, s));
}

// -- float <-> signed 16-bit PCM --
[[nodiscard]] inline i16 SampleToInt16(Sample s) noexcept {
	const Sample c = ClampSample(s);
	return static_cast<i16>(std::lround(c * 32767.0f));
}

[[nodiscard]] inline Sample Int16ToSample(i16 v) noexcept {
	return static_cast<Sample>(v) / 32768.0f;
}

// -- float <-> signed 24-bit PCM (stored in i32) --
[[nodiscard]] inline i32 SampleToInt24(Sample s) noexcept {
	const Sample c = ClampSample(s);
	return static_cast<i32>(std::lround(c * 8388607.0f));
}

[[nodiscard]] inline Sample Int24ToSample(i32 v) noexcept {
	return static_cast<Sample>(v) / 8388608.0f;
}

// -- float <-> signed 32-bit PCM --
[[nodiscard]] inline i32 SampleToInt32(Sample s) noexcept {
	const Sample c = ClampSample(s);
	return static_cast<i32>(std::llround(static_cast<f64>(c) * 2147483647.0));
}

[[nodiscard]] inline Sample Int32ToSample(i32 v) noexcept {
	return static_cast<Sample>(static_cast<f64>(v) / 2147483648.0);
}

} // namespace ae
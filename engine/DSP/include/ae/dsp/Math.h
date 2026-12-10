#pragma once

// audioEngine DSP - fundamental math utilities.
//
// Pure, inline, allocation-free helpers used across the DSP module. All are
// RT-safe (no allocation, no state, no exceptions) and templated on float type
// where it matters. Angles are radians unless noted.

#include <ae/core/Types.h>

#include <algorithm>
#include <cmath>
#include <cstring>

namespace ae::dsp {

// Clamp v into [lo, hi].
template <typename T>
[[nodiscard]] inline T Clamp(T v, T lo, T hi) noexcept {
	return v < lo ? lo : (hi < v ? hi : v);
}

// Linear interpolation between a and b by t in [0,1].
template <typename T>
[[nodiscard]] inline T Lerp(T a, T b, T t) noexcept {
	return a + (b - a) * t;
}

// Convert MIDI note number to frequency in Hz (A4 = 69 = 440 Hz).
[[nodiscard]] inline f64 MidiNoteToFreq(f64 note) noexcept {
	return 440.0 * std::pow(2.0, (note - 69.0) / 12.0);
}

// Convert frequency in Hz to MIDI note number.
[[nodiscard]] inline f64 FreqToMidiNote(f64 freq) noexcept {
	return 69.0 + 12.0 * std::log2(freq / 440.0);
}

// Convert decibels to linear amplitude.
[[nodiscard]] inline f64 DbToGain(f64 db) noexcept {
	return std::pow(10.0, db / 20.0);
}

// Convert linear amplitude to decibels.
[[nodiscard]] inline f64 GainToDb(f64 gain) noexcept {
	return 20.0 * std::log10(gain);
}

// Fast approximate power-of-two (2^x) via bit manipulation. x in [-126,127].
// Lower precision than std::pow but very fast; useful for pitch envelopes.
[[nodiscard]] inline f32 FastPow2(f32 x) noexcept {
	const i32 n = static_cast<i32>(x);
	const f32 frac = x - static_cast<f32>(n);
	// Polynomial approx of 2^frac on [0,1].
	const f32 p = 1.0f + frac * (0.6931472f + frac * (0.2402265f + frac * 0.0555041f));
	i32 bits = (n + 127) << 23;
	f32 result;
	std::memcpy(&result, &bits, sizeof(result));
	return result * p;
}

} // namespace ae::dsp
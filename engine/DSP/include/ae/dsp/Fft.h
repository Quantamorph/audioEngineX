#pragma once

// audioEngine DSP - radix-2 FFT (iterative Cooley-Tukey) + magnitude spectrum.
//
// FftTransform() is in-place on a power-of-two sized complex buffer.
// MagnitudeSpectrum() applies a Hann window and returns linear magnitudes
// scaled so a sine of amplitude A sitting exactly on a bin reads ~A at that
// bin. Both are GUI/analysis-rate helpers (spectrum analyzers, meters):
// never call them from the audio thread.

#include <ae/core/Types.h>

#include <cmath>
#include <complex>
#include <vector>

namespace ae::dsp {

// In-place iterative FFT. n must be a power of two (no-op otherwise).
inline void FftTransform(std::complex<f32>* data, i32 n) noexcept {
	if (!data || n < 2 || (n & (n - 1)) != 0) return;
	// Bit-reversal permutation.
	for (i32 i = 1, j = 0; i < n; ++i) {
		i32 bit = n >> 1;
		for (; j & bit; bit >>= 1) j ^= bit;
		j ^= bit;
		if (i < j) std::swap(data[i], data[j]);
	}
	// Butterfly stages.
	for (i32 len = 2; len <= n; len <<= 1) {
		const f32 ang = -6.283185307179586f / static_cast<f32>(len);
		const std::complex<f32> wlen(std::cos(ang), std::sin(ang));
		for (i32 i = 0; i < n; i += len) {
			std::complex<f32> w(1.0f, 0.0f);
			for (i32 j = 0; j < len / 2; ++j) {
				const std::complex<f32> u = data[i + j];
				const std::complex<f32> v = data[i + j + len / 2] * w;
				data[i + j] = u + v;
				data[i + j + len / 2] = u - v;
				w *= wlen;
			}
		}
	}
}

// Hann-windowed magnitude spectrum: magnitudes[k] for k in [0, n/2].
// n must be a power of two; magnitudes must hold n/2 + 1 floats.
inline void MagnitudeSpectrum(const f32* samples, i32 n, f32* magnitudes) {
	if (!samples || !magnitudes || n < 2 || (n & (n - 1)) != 0) return;
	std::vector<std::complex<f32>> buf(static_cast<usize>(n));
	f32 windowSum = 0.0f;
	for (i32 i = 0; i < n; ++i) {
		const f32 w = 0.5f - 0.5f * std::cos(6.283185307179586f *
											 static_cast<f32>(i) /
											 static_cast<f32>(n - 1));
		windowSum += w;
		buf[static_cast<usize>(i)] = std::complex<f32>(samples[i] * w, 0.0f);
	}
	FftTransform(buf.data(), n);
	const f32 scale = windowSum > 0.0f ? 2.0f / windowSum : 0.0f;
	for (i32 k = 0; k <= n / 2; ++k)
		magnitudes[k] = std::abs(buf[static_cast<usize>(k)]) * scale;
}

} // namespace ae::dsp

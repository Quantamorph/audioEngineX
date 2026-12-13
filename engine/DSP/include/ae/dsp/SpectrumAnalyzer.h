#pragma once

// audioEngine DSP - realtime spectrum analyzer for plugin editors.
//
// Threading model (the standard plugin pattern):
//   - Push() is called from the audio thread with mono samples. It only
//     writes into a lock-free ring buffer (overwrite-oldest); it never
//     allocates, locks, or runs the FFT.
//   - Process() is called from the GUI thread (e.g. once per repaint):
//     it snapshots the newest fftSize samples, runs the Hann-windowed FFT,
//     and applies per-bin smoothing + peak decay.
//   - BandLevelDb() then answers log-spaced band levels for drawing.
//
// Typical editor use: 48 log bands from 20 Hz to 20 kHz, drawn as a filled
// path behind the EQ response curve.

#include <ae/core/Types.h>
#include <ae/dsp/Fft.h>

#include <atomic>
#include <cmath>
#include <memory>
#include <vector>

namespace ae::dsp {

class SpectrumAnalyzer {
public:
	// fftSize must be a power of two (clamped to [256, 16384]); the ring
	// holds 4x fftSize samples so the GUI snapshot rarely races the writer.
	void Init(i32 fftSize = 2048, f64 sampleRate = 44100.0) {
		fftSize_ = 256;
		while (fftSize_ < fftSize && fftSize_ < 16384) fftSize_ <<= 1;
		sampleRate_ = sampleRate > 0.0 ? sampleRate : 44100.0;
		const usize ringSize = static_cast<usize>(fftSize_) * 4;
		ring_ = std::make_unique<std::atomic<f32>[]>(ringSize);
		for (usize i = 0; i < ringSize; ++i)
			ring_[i].store(0.0f, std::memory_order_relaxed);
		ringMask_ = ringSize - 1;
		writePos_.store(0, std::memory_order_relaxed);
		snapshot_.assign(static_cast<usize>(fftSize_), 0.0f);
		magnitudes_.assign(static_cast<usize>(fftSize_ / 2 + 1), 0.0f);
		smoothed_.assign(static_cast<usize>(fftSize_ / 2 + 1), 0.0f);
		peaks_.assign(static_cast<usize>(fftSize_ / 2 + 1), 0.0f);
	}

	void Reset() noexcept {
		writePos_.store(0, std::memory_order_relaxed);
		for (auto& s : smoothed_) s = 0.0f;
		for (auto& p : peaks_) p = 0.0f;
	}

	// Audio thread: append mono samples (mix stereo down before calling).
	void Push(const f32* samples, i32 count) noexcept {
		if (!samples || count <= 0 || !ring_) return;
		u64 pos = writePos_.load(std::memory_order_relaxed);
		for (i32 i = 0; i < count; ++i) {
			ring_[static_cast<usize>(pos & ringMask_)].store(
				samples[i], std::memory_order_relaxed);
			++pos;
		}
		writePos_.store(pos, std::memory_order_release);
	}

	// GUI thread: snapshot + FFT + smoothing. Call once per repaint.
	void Process() {
		if (fftSize_ <= 0 || !ring_) return;
		const u64 pos = writePos_.load(std::memory_order_acquire);
		const u64 avail = pos < static_cast<u64>(fftSize_)
							  ? pos
							  : static_cast<u64>(fftSize_);
		// Zero-pad the front when fewer than fftSize samples arrived yet.
		const i32 pad = fftSize_ - static_cast<i32>(avail);
		for (i32 i = 0; i < pad; ++i) snapshot_[static_cast<usize>(i)] = 0.0f;
		for (i32 i = 0; i < static_cast<i32>(avail); ++i) {
			const u64 idx = pos - avail + static_cast<u64>(i);
			snapshot_[static_cast<usize>(pad + i)] =
				ring_[static_cast<usize>(idx & ringMask_)].load(
					std::memory_order_relaxed);
		}
		MagnitudeSpectrum(snapshot_.data(), fftSize_, magnitudes_.data());
		// Per-bin ballistics: instant attack, exponential release; peaks
		// decay slowly (the classic spectrum-analyzer look).
		for (usize k = 0; k < smoothed_.size(); ++k) {
			const f32 mag = magnitudes_[k];
			f32& sm = smoothed_[k];
			sm = mag > sm ? mag : sm + (mag - sm) * 0.25f;
			f32& pk = peaks_[k];
			pk = mag > pk ? mag : pk * 0.985f;
		}
	}

	[[nodiscard]] i32 NumBins() const noexcept { return fftSize_ / 2 + 1; }
	[[nodiscard]] i32 FftSize() const noexcept { return fftSize_; }
	[[nodiscard]] f64 SampleRate() const noexcept { return sampleRate_; }

	// Smoothed linear magnitude of one FFT bin (0 when out of range).
	[[nodiscard]] f32 BinMagnitude(i32 bin) const noexcept {
		if (bin < 0 || static_cast<usize>(bin) >= smoothed_.size()) return 0.0f;
		return smoothed_[static_cast<usize>(bin)];
	}

	// Peak-hold linear magnitude of one FFT bin.
	[[nodiscard]] f32 BinPeak(i32 bin) const noexcept {
		if (bin < 0 || static_cast<usize>(bin) >= peaks_.size()) return 0.0f;
		return peaks_[static_cast<usize>(bin)];
	}

	// Level of log-spaced band `band` (of `numBands` between minFreq and
	// maxFreq) in dBFS: the strongest smoothed bin inside the band,
	// floored at -90 dB. Returns -90 dB when no bin falls in the band.
	[[nodiscard]] f32 BandLevelDb(i32 band, i32 numBands, f32 minFreq = 20.0f,
								  f32 maxFreq = 20000.0f) const noexcept {
		if (band < 0 || band >= numBands || numBands <= 0 || fftSize_ <= 0)
			return -90.0f;
		const f32 nyq = static_cast<f32>(0.5 * sampleRate_);
		const f32 hi = maxFreq < nyq ? maxFreq : nyq;
		const f32 lo = minFreq > 0.0f ? minFreq : 1.0f;
		if (hi <= lo) return -90.0f;
		const f64 ratio = static_cast<f64>(hi) / static_cast<f64>(lo);
		const f64 f0 = static_cast<f64>(lo) *
					   std::pow(ratio, static_cast<f64>(band) / numBands);
		const f64 f1 = static_cast<f64>(lo) *
					   std::pow(ratio, static_cast<f64>(band + 1) / numBands);
		const f64 binHz = sampleRate_ / static_cast<f64>(fftSize_);
		i32 b0 = static_cast<i32>(f0 / binHz);
		i32 b1 = static_cast<i32>(f1 / binHz);
		if (b1 <= b0) b1 = b0 + 1;
		if (b0 < 1) b0 = 1;
		const i32 maxBin = fftSize_ / 2;
		if (b1 > maxBin) b1 = maxBin;
		f32 best = 0.0f;
		for (i32 b = b0; b <= b1; ++b) {
			const f32 m = BinMagnitude(b);
			if (m > best) best = m;
		}
		if (best <= 1.0e-9f) return -90.0f;
		const f32 db = 20.0f * std::log10(best);
		return db < -90.0f ? -90.0f : db;
	}

private:
	i32 fftSize_ = 0;
	f64 sampleRate_ = 44100.0;
	std::unique_ptr<std::atomic<f32>[]> ring_;
	usize ringMask_ = 0;
	std::atomic<u64> writePos_{0};
	std::vector<f32> snapshot_;
	std::vector<f32> magnitudes_;
	std::vector<f32> smoothed_;
	std::vector<f32> peaks_;
};

} // namespace ae::dsp

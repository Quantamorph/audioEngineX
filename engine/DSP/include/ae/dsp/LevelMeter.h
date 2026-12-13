#pragma once

// audioEngine DSP - peak/RMS level meter for plugin editors.
//
// Threading model (same pattern as SpectrumAnalyzer):
//   - PushStereo()/PushMono() run on the audio thread: they only fold
//     samples into atomic accumulators (peak via CAS-max, mean square via
//     fetch_add). No allocation, no locks.
//   - Process() runs on the GUI thread (once per repaint): it exchanges
//     the accumulators, computes block peak/RMS, and applies display
//     ballistics (fast attack, exponential release for peak; smoothed
//     RMS). Pass the real frame dt for frame-rate-independent decay.
//   - PeakL()/RmsL()/... return the display values (linear, GUI-owned).
//
// This is a metering display, not a loudness measurement: for LUFS /
// true-peak see the BS.1770 notes in AGENTS.md (not built in yet).

#include <ae/core/Types.h>

#include <atomic>
#include <cmath>

namespace ae::dsp {

class LevelMeter {
public:
	void Reset() noexcept {
		peakAccumL_.store(0.0f, std::memory_order_relaxed);
		peakAccumR_.store(0.0f, std::memory_order_relaxed);
		sumSqL_.store(0.0, std::memory_order_relaxed);
		sumSqR_.store(0.0, std::memory_order_relaxed);
		count_.store(0, std::memory_order_relaxed);
		peakL_ = peakR_ = rmsL_ = rmsR_ = 0.0f;
	}

	// Audio thread. r may be nullptr for mono (both channels track l).
	void PushStereo(const f32* l, const f32* r, i32 count) noexcept {
		if (!l || count <= 0) return;
		f32 peakL = peakAccumL_.load(std::memory_order_relaxed);
		f32 peakR = peakAccumR_.load(std::memory_order_relaxed);
		f64 sumL = 0.0;
		f64 sumR = 0.0;
		for (i32 i = 0; i < count; ++i) {
			const f32 sl = l[i];
			const f32 sr = r ? r[i] : sl;
			const f32 al = sl < 0.0f ? -sl : sl;
			const f32 ar = sr < 0.0f ? -sr : sr;
			if (al > peakL) peakL = al;
			if (ar > peakR) peakR = ar;
			sumL += static_cast<f64>(sl) * sl;
			sumR += static_cast<f64>(sr) * sr;
		}
		// Publish block peak with a CAS-max loop (another block may have
		// raced us; keep the larger).
		f32 cur = peakAccumL_.load(std::memory_order_relaxed);
		while (peakL > cur &&
			   !peakAccumL_.compare_exchange_weak(cur, peakL,
												  std::memory_order_relaxed)) {
		}
		cur = peakAccumR_.load(std::memory_order_relaxed);
		while (peakR > cur &&
			   !peakAccumR_.compare_exchange_weak(cur, peakR,
												  std::memory_order_relaxed)) {
		}
		sumSqL_.fetch_add(sumL, std::memory_order_relaxed);
		sumSqR_.fetch_add(sumR, std::memory_order_relaxed);
		count_.fetch_add(static_cast<u64>(count), std::memory_order_relaxed);
	}

	void PushMono(const f32* samples, i32 count) noexcept {
		PushStereo(samples, nullptr, count);
	}

	// GUI thread: fold accumulators into display values with ballistics.
	// dtSeconds is the time since the last Process() call (default 1/60).
	void Process(f64 dtSeconds = 1.0 / 60.0) noexcept {
		const f32 peakL = peakAccumL_.exchange(0.0f, std::memory_order_relaxed);
		const f32 peakR = peakAccumR_.exchange(0.0f, std::memory_order_relaxed);
		const f64 sumL = sumSqL_.exchange(0.0, std::memory_order_relaxed);
		const f64 sumR = sumSqR_.exchange(0.0, std::memory_order_relaxed);
		const u64 n = count_.exchange(0, std::memory_order_relaxed);
		const f32 rmsL = n > 0 ? static_cast<f32>(std::sqrt(sumL / static_cast<f64>(n))) : 0.0f;
		const f32 rmsR = n > 0 ? static_cast<f32>(std::sqrt(sumR / static_cast<f64>(n))) : 0.0f;

		const f64 dt = dtSeconds > 0.0 ? dtSeconds : 1.0 / 60.0;
		// Peak: instant attack, ~300 ms release. RMS: ~150 ms smoothing.
		const f32 peakDecay = static_cast<f32>(std::exp(-dt / 0.3));
		const f32 rmsCoeff = static_cast<f32>(1.0 - std::exp(-dt / 0.15));
		peakL_ = peakL > peakL_ ? peakL : peakL_ * peakDecay;
		peakR_ = peakR > peakR_ ? peakR : peakR_ * peakDecay;
		rmsL_ += (rmsL - rmsL_) * rmsCoeff;
		rmsR_ += (rmsR - rmsR_) * rmsCoeff;
	}

	// Display values (linear). Read on the GUI thread after Process().
	[[nodiscard]] f32 PeakL() const noexcept { return peakL_; }
	[[nodiscard]] f32 PeakR() const noexcept { return peakR_; }
	[[nodiscard]] f32 RmsL() const noexcept { return rmsL_; }
	[[nodiscard]] f32 RmsR() const noexcept { return rmsR_; }

	// Linear -> dB, floored at -90 dB (silence reads -90, not -inf).
	[[nodiscard]] static f32 ToDb(f32 linear) noexcept {
		if (linear <= 1.0e-9f) return -90.0f;
		const f32 db = 20.0f * std::log10(linear);
		return db < -90.0f ? -90.0f : db;
	}

private:
	std::atomic<f32> peakAccumL_{0.0f};
	std::atomic<f32> peakAccumR_{0.0f};
	std::atomic<f64> sumSqL_{0.0};
	std::atomic<f64> sumSqR_{0.0};
	std::atomic<u64> count_{0};
	// Display values, GUI-thread owned.
	f32 peakL_ = 0.0f;
	f32 peakR_ = 0.0f;
	f32 rmsL_ = 0.0f;
	f32 rmsR_ = 0.0f;
};

} // namespace ae::dsp

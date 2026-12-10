#pragma once

// audioEngine DSP - Freeverb-style reverb (mono).
//
// 8 parallel comb filters (with damping) summed into 4 series allpass filters.
// All buffers allocated in Prepare(); Process() is allocation-free and RT-safe.
// This is the classic Schroeder/Moorer topology popularized by Freeverb.

#include <ae/core/Types.h>
#include <ae/dsp/Math.h>

#include <vector>

namespace ae::dsp {

class Reverb {
public:
	void Prepare(f32 sampleRate) noexcept {
		sampleRate_ = sampleRate > 0.0f ? sampleRate : 1.0f;
		// Comb delays (samples at 44.1k) scaled to this sample rate.
		static const f32 combTuning[8] = {1116, 1188, 1277, 1356, 1422, 1491, 1557, 1617};
		static const f32 allpassTuning[4] = {556, 441, 341, 225};
		const f32 scale = sampleRate_ / 44100.0f;

		combs_.clear();
		for (f32 t : combTuning) {
			Comb c;
			c.buffer.assign(static_cast<std::size_t>(t * scale) + 1, 0.0f);
			c.size = c.buffer.size();
			c.idx = 0;
			c.store = 0.0f;
			combs_.push_back(std::move(c));
		}
		allpasses_.clear();
		for (f32 t : allpassTuning) {
			AllPass a;
			a.buffer.assign(static_cast<std::size_t>(t * scale) + 1, 0.0f);
			a.size = a.buffer.size();
			a.idx = 0;
			allpasses_.push_back(std::move(a));
		}
		SetRoomSize(0.5f);
		SetDamp(0.2f);
	}

	void SetRoomSize(f32 v) noexcept { feedback_ = Clamp(v, 0.0f, 1.0f) * 0.28f + 0.7f; }
	void SetDamp(f32 v) noexcept { damp1_ = Clamp(v, 0.0f, 1.0f) * 0.4f; damp2_ = 1.0f - damp1_; }

	[[nodiscard]] f32 Process(f32 input) noexcept {
		f32 out = 0.0f;
		for (Comb& c : combs_) {
			const f32 y = c.buffer[c.idx];
			c.store = y * damp2_ + c.store * damp1_;
			c.buffer[c.idx] = input + c.store * feedback_;
			c.idx = (c.idx + 1) % c.size;
			out += y;
		}
		for (AllPass& a : allpasses_) {
			const f32 bufout = a.buffer[a.idx];
			const f32 y = -input + bufout;
			a.buffer[a.idx] = input + bufout * 0.5f;
			a.idx = (a.idx + 1) % a.size;
			input = y;
		}
		return out * 0.015f;
	}

	void Clear() noexcept {
		for (Comb& c : combs_) { std::fill(c.buffer.begin(), c.buffer.end(), 0.0f); c.idx = 0; c.store = 0.0f; }
		for (AllPass& a : allpasses_) { std::fill(a.buffer.begin(), a.buffer.end(), 0.0f); a.idx = 0; }
	}

private:
	struct Comb { std::vector<f32> buffer; std::size_t size = 0; std::size_t idx = 0; f32 store = 0.0f; };
	struct AllPass { std::vector<f32> buffer; std::size_t size = 0; std::size_t idx = 0; };

	std::vector<Comb> combs_;
	std::vector<AllPass> allpasses_;
	f32 sampleRate_ = 44100.0f;
	f32 feedback_ = 0.84f;
	f32 damp1_ = 0.2f;
	f32 damp2_ = 0.8f;
};

} // namespace ae::dsp
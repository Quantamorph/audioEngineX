#pragma once

// audioEngine DSP - delay line and reverb primitives.
//
// DelayLine: circular buffer with configurable max size (allocated in
// Prepare). Separate Read/Write allow feedback routing. Delay: single tap with
// feedback. Reverb: Freeverb-style comb+allpass bank. All RT-safe: Process()
// is allocation-free; buffers are sized once in Prepare().

#include <ae/core/Types.h>
#include <ae/dsp/Math.h>

#include <algorithm>
#include <vector>

namespace ae::dsp {

// Circular sample buffer. Max size fixed at Prepare(); read/write are O(1).
class DelayLine {
public:
	void Prepare(std::size_t maxDelaySamples) noexcept {
		size_ = maxDelaySamples + 1; // +1 so a full buffer is distinguishable
		buffer_.assign(size_, 0.0f);
		write_ = 0;
	}

	// Read the sample `delay` positions back from the write head (no advance).
	[[nodiscard]] f32 Read(std::size_t delay) const noexcept {
		if (size_ == 0) return 0.0f;
		if (delay >= size_) delay = size_ - 1;
		const std::size_t r = (write_ + size_ - delay) % size_;
		return buffer_[r];
	}

	// Write x at the head and advance.
	void Write(f32 x) noexcept {
		if (size_ == 0) return;
		buffer_[write_] = x;
		write_ = (write_ + 1) % size_;
	}

	// Convenience: write x, return sample delayed by `delay`.
	[[nodiscard]] f32 Process(f32 x, std::size_t delay) noexcept {
		const f32 out = Read(delay);
		Write(x);
		return out;
	}

	void Clear() noexcept {
		std::fill(buffer_.begin(), buffer_.end(), 0.0f);
		write_ = 0;
	}

	[[nodiscard]] std::size_t MaxDelay() const noexcept { return size_ ? size_ - 1 : 0; }

private:
	std::vector<f32> buffer_;
	std::size_t size_ = 0;
	std::size_t write_ = 0;
};

// Single-tap feedback delay. delayTime in seconds -> samples in Prepare.
class Delay {
public:
	void Prepare(f32 sampleRate, f32 delaySeconds, f32 feedback) noexcept {
		sampleRate_ = sampleRate;
		feedback_ = Clamp(feedback, 0.0f, 0.999f);
		const std::size_t n = static_cast<std::size_t>(delaySeconds * sampleRate) + 1;
		line_.Prepare(n);
		delaySamples_ = n > 1 ? n - 1 : 1;
	}

	void SetFeedback(f32 fb) noexcept { feedback_ = Clamp(fb, 0.0f, 0.999f); }
	void SetDelayTime(f32 sec) noexcept {
		const std::size_t n = static_cast<std::size_t>(sec * sampleRate_) + 1;
		if (n - 1 <= line_.MaxDelay()) delaySamples_ = n > 1 ? n - 1 : 1;
	}

	[[nodiscard]] f32 Process(f32 x) noexcept {
		const f32 d = line_.Read(delaySamples_);
		line_.Write(x + feedback_ * d);
		return d;
	}

	void Clear() noexcept { line_.Clear(); }

private:
	DelayLine line_;
	f32 sampleRate_ = 48000.0f;
	f32 feedback_ = 0.5f;
	std::size_t delaySamples_ = 0;
};

} // namespace ae::dsp
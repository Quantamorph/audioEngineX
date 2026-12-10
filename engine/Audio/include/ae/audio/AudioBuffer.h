#pragma once

// audioEngine Audio - multi-channel audio buffer.
//
// AudioBuffer<T> is the fundamental container that flows through the real-time
// process() callback. Design constraints (RT safety):
//   * Storage is allocated once (constructor / SetSize) and reused.
//   * No allocation, locking, or I/O in the processing methods.
//   * Channels are stored contiguously (planar), each in its own span.
//
// Layout: channel-major (planar). Channel c occupies [c*frames, (c+1)*frames).
// This matches typical per-channel DSP and SIMD-friendly access.

#include <ae/core/Types.h>
#include <ae/audio/Sample.h>

#include <algorithm>
#include <cstddef>
#include <vector>

namespace ae {

template <typename T>
class AudioBuffer {
public:
	AudioBuffer() = default;
	AudioBuffer(std::size_t channels, std::size_t frames)
		: channels_(channels), frames_(frames) {
		data_.assign(channels * frames, T{});
	}

	// Resize and zero the buffer. Allocates; call off the RT thread.
	void SetSize(std::size_t channels, std::size_t frames) {
		channels_ = channels;
		frames_ = frames;
		data_.assign(channels * frames, T{});
	}

	// -- info --
	[[nodiscard]] std::size_t NumChannels() const noexcept { return channels_; }
	[[nodiscard]] std::size_t NumFrames() const noexcept { return frames_; }
	[[nodiscard]] bool Empty() const noexcept { return frames_ == 0 || channels_ == 0; }

	// -- channel access (RT-safe) --
	[[nodiscard]] T* GetChannel(std::size_t c) noexcept {
		return data_.data() + c * frames_;
	}
	[[nodiscard]] const T* GetChannel(std::size_t c) const noexcept {
		return data_.data() + c * frames_;
	}

	// -- frame access (interleaved view helper, RT-safe) --
	[[nodiscard]] T& operator()(std::size_t channel, std::size_t frame) noexcept {
		return data_[channel * frames_ + frame];
	}
	[[nodiscard]] const T& operator()(std::size_t channel, std::size_t frame) const noexcept {
		return data_[channel * frames_ + frame];
	}

	// -- ops (RT-safe, no allocation) --
	void Clear() noexcept {
		std::fill(data_.begin(), data_.end(), T{});
	}

	void ClearChannel(std::size_t c) noexcept {
		std::fill(GetChannel(c), GetChannel(c) + frames_, T{});
	}

	// Copy `numFrames` from src into this buffer starting at frame 0.
	// Both buffers must have matching channel counts.
	void CopyFrom(const AudioBuffer& src, std::size_t numFrames) noexcept {
		const std::size_t n = std::min(numFrames, src.frames_);
		for (std::size_t c = 0; c < channels_; ++c)
			std::copy(src.GetChannel(c), src.GetChannel(c) + n, GetChannel(c));
	}

	// Add src into this buffer (mix), element-wise over numFrames.
	void AddFrom(const AudioBuffer& src, std::size_t numFrames) noexcept {
		const std::size_t n = std::min(numFrames, src.frames_);
		for (std::size_t c = 0; c < channels_; ++c) {
			T* dst = GetChannel(c);
			const T* s = src.GetChannel(c);
			for (std::size_t i = 0; i < n; ++i)
				dst[i] += s[i];
		}
	}

	// Apply a scalar gain to all samples.
	void ApplyGain(T gain) noexcept {
		for (T& v : data_)
			v *= gain;
	}

private:
	std::size_t channels_ = 0;
	std::size_t frames_ = 0;
	std::vector<T> data_;
};

// Canonical engine buffer type.
using AudioBufferF = AudioBuffer<Sample>;

} // namespace ae
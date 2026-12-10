#pragma once

// audioEngine Audio - source and sink helper layer.
//
// These are small, concrete building blocks that sit at the edges of a chain:
//   * AudioSource - produces frames into a buffer (e.g. a file/stream reader).
//   * AudioSink   - consumes frames from a buffer (e.g. a meter, recorder).
//
// Both are RT-safe: Render/Push are noexcept and allocation-free. Subclass and
// override the pure virtual to plug in real behavior (file I/O must happen in
// the subclass's setup, never in Render/Push).

#include <ae/core/Types.h>
#include <ae/audio/AudioBuffer.h>

#include <vector>

namespace ae {

// Produces audio into a caller-provided buffer.
class AudioSource {
public:
	virtual ~AudioSource() = default;

	// Fill `buffer` with up to buffer.NumFrames() frames starting at frame 0.
	// Returns the number of frames actually produced (0 = exhausted/silence).
	// RT thread: noexcept, no allocation.
	[[nodiscard]] virtual std::size_t Render(AudioBufferF& buffer) noexcept = 0;
};

// Consumes audio from a caller-provided buffer.
class AudioSink {
public:
	virtual ~AudioSink() = default;

	// Consume buffer.NumFrames() frames from frame 0.
	// RT thread: noexcept, no allocation.
	virtual void Push(const AudioBufferF& buffer) noexcept = 0;
};

// A source that outputs silence. Useful as a fallback/placeholder.
class SilenceSource final : public AudioSource {
public:
	[[nodiscard]] std::size_t Render(AudioBufferF& buffer) noexcept override {
		const std::size_t frames = buffer.NumFrames();
		buffer.Clear();
		return frames;
	}
};

// A sink that computes and holds the peak level per channel. RT-safe metering.
class PeakMeter final : public AudioSink {
public:
	void Push(const AudioBufferF& buffer) noexcept override {
		const std::size_t nch = buffer.NumChannels();
		// Resize (allocate) only if the channel count grew; steady state is
		// allocation-free on the RT thread.
		if (peaks_.size() != nch)
			peaks_.resize(nch, Sample(0));
		for (std::size_t c = 0; c < nch; ++c) {
			const Sample* ch = buffer.GetChannel(c);
			Sample peak = Sample(0);
			for (std::size_t i = 0; i < buffer.NumFrames(); ++i) {
				const Sample a = ch[i] < Sample(0) ? -ch[i] : ch[i];
				if (a > peak) peak = a;
			}
			peaks_[c] = peak;
		}
	}

	[[nodiscard]] Sample Peak(std::size_t channel) const noexcept {
		return channel < peaks_.size() ? peaks_[channel] : Sample(0);
	}
	[[nodiscard]] std::size_t NumChannels() const noexcept { return peaks_.size(); }

private:
	// peaks_ is mutated in Push (RT); assign reuses capacity after first call.
	std::vector<Sample> peaks_;
};

} // namespace ae
#pragma once

// audioEngine Audio - real-time process callback contract.
//
// IAudioProcessor is the interface every audio-producing/consuming node
// implements. The engine calls Process() on the real-time (audio) thread once
// per buffer.
//
// RT CONTRACT (mandatory):
//   * Process() MUST NOT allocate memory, take locks, perform I/O, touch the
//     filesystem, show GUI, or throw exceptions.
//   * All resources (buffers, scratch, state) MUST be prepared in Prepare().
//   * Process() is marked noexcept; a violation is a programmer error.
//
// Lifecycle:
//   Prepare(spec)  -> (engine allocates/derives buffers)   [off RT thread]
//   Process(buf)   -> repeated on the RT thread
//   Reset()        -> clear state between runs              [off RT thread]
//
// This header is pure abstraction: it depends only on Core types and the
// AudioBuffer container. No allocation happens here.

#include <ae/core/Types.h>
#include <ae/audio/AudioBuffer.h>

namespace ae {

// Immutable description of the audio stream configuration, fixed at Prepare().
struct ProcessSpec {
	u32 sampleRate = 48000;   // Hz
	u32 numChannels = 2;      // interleaved channel count of the stream
	u32 maxBlockSize = 512;   // maximum frames the engine will ever pass

	[[nodiscard]] bool Valid() const noexcept {
		return sampleRate > 0 && numChannels > 0 && maxBlockSize > 0;
	}
};

// Interface for a real-time audio processing node.
class IAudioProcessor {
public:
	virtual ~IAudioProcessor() = default;

	// Called once before the first Process(), and again if the spec changes.
	// Allocate/derive all buffers here. NOT called on the RT thread.
	virtual void Prepare(const ProcessSpec& spec) = 0;

	// Render `buffer` in place. Called on the RT thread. noexcept, no alloc.
	virtual void Process(AudioBufferF& buffer) noexcept = 0;

	// Reset internal state (e.g. between playback sessions). Off RT thread.
	virtual void Reset() noexcept = 0;
};

} // namespace ae
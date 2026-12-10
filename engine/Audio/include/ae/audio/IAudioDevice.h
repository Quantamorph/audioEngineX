#pragma once

// audioEngine Audio - platform-neutral audio device abstraction.
//
// IAudioDevice is the engine-facing contract for an audio endpoint (input or
// output). It is PURELY VIRTUAL: no OS calls live here, so the Audio module
// stays dependent only on Core. Concrete backends (WASAPI/ASIO/CoreAudio/ALSA)
// are implemented in the Platform module and bound at runtime.
//
// The device drives the engine: it invokes a client callback (typically the
// top of an AudioChain) once per buffer on the real-time thread.
//
// RT CONTRACT for the client callback:
//   * It runs on the audio thread and MUST be allocation/lock/IO/throw-free.
//   * The AudioBuffer passed in is device-owned scratch, valid only for the
//     duration of the call.
//
// Lifecycle:
//   Open(config) -> Start() -> [callback per buffer] -> Stop() -> Close()
// All control methods (Open/Start/Stop/Close) are called off the RT thread.

#include <ae/core/Types.h>
#include <ae/audio/AudioBuffer.h>

#include <functional>

namespace ae {

// Configuration for opening a device stream.
struct DeviceConfig {
	u32 sampleRate = 48000;    // Hz
	u32 numChannels = 2;       // channel count of the stream
	u32 blockSize = 512;       // frames per callback
	bool isInput = false;      // true = capture, false = playback
};

// Client callback invoked by the device on the RT thread. `buffer` holds
// numChannels x blockSize frames (input: filled by device; output: to fill).
using AudioCallback = std::function<void(AudioBufferF&)>;

// Engine-facing audio endpoint. Backend-agnostic; implemented in Platform.
class IAudioDevice {
public:
	virtual ~IAudioDevice() = default;

	// Open the stream with the given config. Allocates; off RT thread.
	// Returns false on failure (device busy, unsupported format, ...).
	virtual bool Open(const DeviceConfig& config) = 0;

	// Begin delivering callbacks on the RT thread. Off RT thread.
	virtual bool Start() = 0;

	// Stop delivering callbacks. Off RT thread. Safe to call when stopped.
	virtual void Stop() = 0;

	// Release all device resources. Off RT thread.
	virtual void Close() = 0;

	// True while the stream is running.
	[[nodiscard]] virtual bool IsRunning() const noexcept = 0;

	// The config this device was opened with (valid after a successful Open).
	[[nodiscard]] virtual DeviceConfig Config() const noexcept = 0;
};

} // namespace ae
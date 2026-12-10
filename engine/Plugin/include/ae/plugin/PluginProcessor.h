#pragma once

// audioEngine Plugin - parameter-activatable processor.
//
// IPluginProcessor extends the real-time IAudioProcessor with the ability to
// set a parameter by index (called off the RT thread, e.g. from the GUI or
// host automation). The RT Process() path stays allocation-free: a parameter
// set simply stores the new value; the audio thread reads it.
//
// RT CONTRACT: same as IAudioProcessor - Process() MUST NOT allocate, lock,
// do I/O, or throw. Parameter changes are plain atomic-ish stores of f32.

#include <ae/audio/IAudioProcessor.h>

namespace ae::plugin {

class IPluginProcessor : public IAudioProcessor {
public:
	// Set parameter `index` to normalized [0,1] value. Off RT thread.
	// Returns false if the index is out of range.
	virtual bool SetParameter(i32 index, f32 normalized) noexcept = 0;

	// Read current normalized value of parameter `index`. RT-safe read.
	[[nodiscard]] virtual f32 GetParameter(i32 index) const noexcept = 0;

	// Total parameter count.
	[[nodiscard]] virtual i32 NumParameters() const noexcept = 0;
};

} // namespace ae::plugin
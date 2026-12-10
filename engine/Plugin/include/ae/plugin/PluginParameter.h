#pragma once

// audioEngine Plugin - plugin parameter model.
//
// PluginParameter describes one automatable parameter with a normalized [0,1]
// range plus a real-world value range. The GUI binds to these and the host
// automates them. Plain value type; setup/UI-thread only (not RT).

#include <ae/core/String.h>
#include <ae/core/Types.h>

namespace ae::plugin {

struct PluginParameter {
	String name;
	String label;        // short display label
	String unit;         // e.g. "Hz", "dB", "%"

	f32 defaultValue = 0.0f; // normalized [0,1]
	f32 minValue = 0.0f;     // real-world min
	f32 maxValue = 1.0f;     // real-world max

	// Convert normalized [0,1] to real-world value.
	[[nodiscard]] f32 ToReal(f32 n) const noexcept {
		return minValue + (maxValue - minValue) * n;
	}
	// Convert real-world value to normalized [0,1].
	[[nodiscard]] f32 ToNormalized(f32 v) const noexcept {
		const f32 span = maxValue - minValue;
		return span <= 0.0f ? 0.0f : (v - minValue) / span;
	}
};

} // namespace ae::plugin
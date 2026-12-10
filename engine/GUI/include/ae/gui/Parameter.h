#pragma once

// audioEngine GUI runtime - parameter binding seam.
//
// IParameter is the abstract link between a GUI control and a value source
// (typically an audio processor parameter). The GUI reads the current value to
// paint and writes normalized [0,1] edits back. This keeps the GUI runtime
// independent of the audio engine: concrete bindings live in the engine layer.
//
// UI-thread only; not real-time safe. Implementations must be cheap.

#include <ae/core/Types.h>

namespace ae::gui {

class IParameter {
public:
	virtual ~IParameter() = default;

	// Current value normalized to [0,1].
	[[nodiscard]] virtual f32 GetNormalized() const noexcept = 0;

	// Set value from a normalized [0,1] edit.
	virtual void SetNormalized(f32 v) noexcept = 0;
};

// Simple in-memory parameter for tests and standalone use.
class ValueParameter final : public IParameter {
public:
	explicit ValueParameter(f32 initial = 0.0f) noexcept : value_(initial < 0.0f ? 0.0f : (initial > 1.0f ? 1.0f : initial)) {}

	[[nodiscard]] f32 GetNormalized() const noexcept override { return value_; }
	void SetNormalized(f32 v) noexcept override { value_ = v < 0.0f ? 0.0f : (v > 1.0f ? 1.0f : v); }

private:
	f32 value_ = 0.0f;
};

} // namespace ae::gui
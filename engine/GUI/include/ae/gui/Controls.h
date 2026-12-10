#pragma once

// audioEngine GUI runtime - interactive controls.
//
// Slider, Knob and Button are parameter-bound widgets. They hit-test pointer
// input against their bounds, translate it to a normalized edit, and write it
// through an IParameter. Painting emits the standard ae::gfx display list.
// UI-thread only; not real-time safe.

#include <ae/gfx/Canvas.h>
#include <ae/gui/Parameter.h>
#include <ae/gui/Widget.h>

#include <cmath>

namespace ae::gui {

// Base for parameter-bound controls: holds the binding + normalized value.
class ParameterWidget : public Widget {
public:
	void SetParameter(IParameter* p) noexcept { param_ = p; MarkDirty(); }
	[[nodiscard]] IParameter* Parameter() const noexcept { return param_; }

	[[nodiscard]] f32 Normalized() const noexcept {
		return param_ ? param_->GetNormalized() : 0.0f;
	}

	// Apply a normalized edit to the bound parameter.
	void ApplyNormalized(f32 v) noexcept {
		if (param_) param_->SetNormalized(v);
		MarkDirty();
	}

protected:
	IParameter* param_ = nullptr;
};

class Slider final : public ParameterWidget {
public:
	Slider(f32 minY, f32 maxY, const gfx::Color& track, const gfx::Color& fill) noexcept
		: minY_(minY), maxY_(maxY), track_(track), fill_(fill) {}

	// Vertical slider: y=minY_ is 0.0, y=maxY_ is 1.0. Returns true if handled.
	bool PointerDown(f32 x, f32 y) noexcept {
		if (!bounds_.Contains(x, y)) return false;
		ApplyNormalized(ToNorm(y));
		dragging_ = true;
		return true;
	}
	bool PointerMove(f32 x, f32 y) noexcept {
		if (!dragging_) return false;
		(void)x;
		ApplyNormalized(ToNorm(y));
		return true;
	}
	void PointerUp() noexcept { dragging_ = false; }

	void Paint(gfx::Canvas& canvas) const override {
		canvas.FillRect(bounds_, track_);
		const f32 n = Normalized();
		const f32 fy = maxY_ - n * (maxY_ - minY_);
		canvas.FillRect(gfx::Rect(bounds_.x, fy, bounds_.w, minY_ + (bounds_.h) - fy), fill_);
		Widget::Paint(canvas);
	}

private:
	[[nodiscard]] f32 ToNorm(f32 y) const noexcept {
		const f32 span = maxY_ - minY_;
		if (span <= 0.0f) return 0.0f;
		f32 n = (maxY_ - y) / span;
		return n < 0.0f ? 0.0f : (n > 1.0f ? 1.0f : n);
	}

	f32 minY_ = 0.0f;
	f32 maxY_ = 1.0f;
	gfx::Color track_;
	gfx::Color fill_;
	bool dragging_ = false;
};

class Button final : public ParameterWidget {
public:
	explicit Button(const gfx::Color& c) noexcept : color_(c) {}

	bool PointerDown(f32 x, f32 y) noexcept {
		if (!bounds_.Contains(x, y)) return false;
		pressed_ = true;
		return true;
	}
	void PointerUp() noexcept {
		if (pressed_) {
			pressed_ = false;
			ApplyNormalized(Normalized() >= 0.5f ? 0.0f : 1.0f); // toggle
		}
	}
	[[nodiscard]] bool IsPressed() const noexcept { return pressed_; }

	void Paint(gfx::Canvas& canvas) const override {
		canvas.FillRect(bounds_, color_);
		Widget::Paint(canvas);
	}

private:
	gfx::Color color_;
	bool pressed_ = false;
};

// Rotary knob. Drag vertically (or horizontally) to change the bound value.
// The value indicator sweeps the lower 270-degree arc.
class Knob final : public ParameterWidget {
public:
	Knob(const gfx::Color& ring, const gfx::Color& indicator) noexcept
		: ring_(ring), indicator_(indicator) {}

	bool PointerDown(f32 x, f32 y) noexcept {
		if (!bounds_.Contains(x, y)) return false;
		dragging_ = true;
		lastY_ = y;
		lastX_ = x;
		return true;
	}
	bool PointerMove(f32 x, f32 y) noexcept {
		if (!dragging_) return false;
		// Upward / rightward drag increases value.
		const f32 dy = lastY_ - y;
		const f32 dx = x - lastX_;
		const f32 delta = (dy + dx) * sensitivity_;
		lastY_ = y;
		lastX_ = x;
		ApplyNormalized(Normalized() + delta);
		return true;
	}
	void PointerUp() noexcept { dragging_ = false; }

	void SetSensitivity(f32 s) noexcept { sensitivity_ = s; }

	void Paint(gfx::Canvas& canvas) const override {
		const f32 cx = bounds_.x + bounds_.w * 0.5f;
		const f32 cy = bounds_.y + bounds_.h * 0.5f;
		const f32 r = (bounds_.w < bounds_.h ? bounds_.w : bounds_.h) * 0.5f;
		canvas.FillCircle(cx, cy, r, ring_);
		// Indicator dot position on a 270-degree arc (135deg..405deg).
		const f32 n = Normalized();
		const f32 ang = static_cast<f32>(kPi) * (0.75f + 1.5f * n);
		const f32 ix = cx + std::cos(ang) * r * 0.7f;
		const f32 iy = cy + std::sin(ang) * r * 0.7f;
		canvas.FillCircle(ix, iy, r * 0.25f, indicator_);
		Widget::Paint(canvas);
	}

private:
	gfx::Color ring_;
	gfx::Color indicator_;
	f32 sensitivity_ = 0.005f;
	bool dragging_ = false;
	f32 lastY_ = 0.0f;
	f32 lastX_ = 0.0f;
};

} // namespace ae::gui
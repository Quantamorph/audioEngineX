#pragma once

// audioEngine GUI runtime - concrete leaf/container widgets.
//
// Panel is a simple container that paints a solid background and lays out its
// children into its own bounds. Label paints a single line of text. Both are
// minimal building blocks the Designer and plugin UI compose from.

#include <ae/gfx/Canvas.h>
#include <ae/gui/Widget.h>

namespace ae::gui {

class Panel : public Widget {
public:
	explicit Panel(gfx::Color bg) noexcept : bg_(bg) {}

	void SetBackground(const gfx::Color& c) noexcept { bg_ = c; MarkDirty(); }

	void Paint(gfx::Canvas& canvas) const override {
		canvas.FillRect(bounds_, bg_);
		Widget::Paint(canvas);
	}

private:
	gfx::Color bg_;
};

class Label : public Widget {
public:
	Label(const char* text, f32 fontSize, const gfx::Color& c) noexcept
		: text_(text), fontSize_(fontSize), color_(c) {}

	void SetText(const char* t) noexcept { text_ = t; MarkDirty(); }

	void Paint(gfx::Canvas& canvas) const override {
		canvas.DrawText(bounds_.x, bounds_.y + fontSize_, text_, fontSize_, color_);
		Widget::Paint(canvas);
	}

private:
	const char* text_ = "";
	f32 fontSize_ = 12.0f;
	gfx::Color color_;
};

} // namespace ae::gui
#pragma once

// audioEngine GUI runtime - widget base and retained tree.
//
// Widget is the root of the custom, Qt-free GUI runtime. It forms a retained
// tree of widgets; each widget has a layout bounds (relative to its parent)
// and paints itself into an ae::gfx::Canvas display list. The runtime is
// CPU/Skia-agnostic at this layer: it produces a display list that the Skia
// backend (or tests) consume.
//
// This layer is UI-thread only and NOT real-time safe. It never talks to the
// audio thread directly; parameter binding happens through the engine layer.

#include <ae/core/Types.h>
#include <ae/gfx/Canvas.h>
#include <ae/gfx/Geometry.h>

#include <vector>

namespace ae::gui {

class Widget {
public:
	Widget() = default;
	virtual ~Widget() = default;

	Widget(const Widget&) = delete;
	Widget& operator=(const Widget&) = delete;

	// Absolute bounds, computed during the layout pass (parent-relative input).
	[[nodiscard]] const gfx::Rect& Bounds() const noexcept { return bounds_; }

	// Mark this widget (and ancestors) as needing a layout + repaint.
	void MarkDirty() noexcept { dirty_ = true; }
	[[nodiscard]] bool IsDirty() const noexcept { return dirty_; }

	// Layout this widget and its children into the given parent-relative rect.
	// Default: adopt the rect and lay out children with the same rect.
	virtual void Layout(const gfx::Rect& r) noexcept {
		bounds_ = r;
		for (auto* c : children_) c->Layout(r);
		dirty_ = false;
	}

	// Paint this widget and children into the display list.
	virtual void Paint(gfx::Canvas& canvas) const {
		for (const auto* c : children_) c->Paint(canvas);
	}

	// Child management. Widgets are owned by their parent (raw pointers in a
	// vector; parent owns lifetime).
	Widget* AddChild(Widget* child) noexcept {
		if (child) children_.push_back(child);
		return child;
	}
	[[nodiscard]] const std::vector<Widget*>& Children() const noexcept { return children_; }

protected:
	gfx::Rect bounds_;
	std::vector<Widget*> children_;
	bool dirty_ = true;
};

} // namespace ae::gui
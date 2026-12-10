#pragma once

// audioEngine GUI runtime - linear layout container.
//
// LinearLayout stacks child widgets horizontally or vertically within its own
// bounds, optionally with a gap between them. Children are laid out edge to
// edge along the main axis and stretched to the full cross axis. UI-thread
// only; not real-time safe.

#include <ae/gfx/Geometry.h>
#include <ae/gui/Widget.h>

#include <vector>

namespace ae::gui {

class LinearLayout final : public Widget {
public:
	enum class Direction : u8 { Horizontal, Vertical };

	explicit LinearLayout(Direction dir, f32 gap = 0.0f) noexcept : dir_(dir), gap_(gap) {}

	void SetGap(f32 g) noexcept { gap_ = g; }

	void Layout(const gfx::Rect& r) noexcept override {
		bounds_ = r;
		const usize n = children_.size();
		if (n == 0) { dirty_ = false; return; }

		if (dir_ == Direction::Horizontal) {
			const f32 totalGap = gap_ * static_cast<f32>(n - 1);
			const f32 childW = (r.w - totalGap) / static_cast<f32>(n);
			f32 x = r.x;
			for (auto* c : children_) {
				c->Layout(gfx::Rect(x, r.y, childW, r.h));
				x += childW + gap_;
			}
		} else {
			const f32 totalGap = gap_ * static_cast<f32>(n - 1);
			const f32 childH = (r.h - totalGap) / static_cast<f32>(n);
			f32 y = r.y;
			for (auto* c : children_) {
				c->Layout(gfx::Rect(r.x, y, r.w, childH));
				y += childH + gap_;
			}
		}
		dirty_ = false;
	}

private:
	Direction dir_ = Direction::Vertical;
	f32 gap_ = 0.0f;
};

} // namespace ae::gui
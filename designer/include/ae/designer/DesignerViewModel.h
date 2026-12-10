#pragma once

// audioEngine Designer - Qt-free view-model export (M12).
//
// The view-model is the RENDERER-AGNOSTIC snapshot the Qt desktop app (or any
// preview/host) binds to: a FLAT, pre-order list of items with ABSOLUTE pixel
// rectangles, resolved style, text, and parameter bindings. It is produced from
// the AEUIS by the designer core and never depends on Qt, so it is fully unit-
// testable and gives the optional Qt app a clean, stable contract to render.
//
// Why flatten? The AEUIS stores each node's rect RELATIVE to its parent. A
// renderer (Qt widgets, a canvas, an accessibility tree, a hit-tester) wants
// absolute coordinates and a stable id/parent map. BuildFromAeu walks the tree
// once, accumulating offsets, and emits that flat form. UI/setup-thread only;
// NOT real-time safe. Pure data; serializes to JSON (.aeuiv view-model).

#include <ae/core/Export.h>
#include <ae/core/Json.h>
#include <ae/core/String.h>
#include <ae/core/Types.h>
#include <ae/project/AeuIS.h>

#include <vector>

namespace ae::designer {

// Mirrors AeuNodeKind so a renderer can switch without including the AEUIS.
enum class ViewItemKind : u32 { Panel, Label, Slider, Button, Knob };

// One flattened, absolutely-positioned view item.
struct AE_DESIGNER_API ViewItem {
	u32 id = 0;          // stable pre-order index (0 = root)
	i32 parentId = -1;   // -1 for the root item
	ViewItemKind kind = ViewItemKind::Panel;

	// Absolute pixel rect within the design viewport.
	f32 x = 0.0f, y = 0.0f, w = 0.0f, h = 0.0f;

	// Resolved style.
	u32 background = 0xFF202020u; // 0xAARRGGBB
	u32 foreground = 0xFFFFFFFFu;
	f32 fontSize = 12.0f;
	String text;                  // Label text / Button caption

	i32 parameterIndex = -1;      // plugin parameter binding, -1 = unbound
	u32 depth = 0;                // nesting depth (root = 0)

	[[nodiscard]] Json ToJson() const;
};

// The flat snapshot a renderer binds to.
class AE_DESIGNER_API DesignerViewModel {
public:
	// Build a view-model from an AEUIS. The root AEUIS node becomes item 0 with
	// an absolute rect at (0,0); children accumulate their parent's offset.
	[[nodiscard]] static DesignerViewModel BuildFromAeu(const AeuTree& aeu);

	// Items in pre-order (parent always precedes its children).
	[[nodiscard]] const std::vector<ViewItem>& Items() const noexcept { return items_; }
	[[nodiscard]] u32 Count() const noexcept {
		return static_cast<u32>(items_.size());
	}

	// Design viewport size (root item's width/height).
	[[nodiscard]] f32 Width() const noexcept { return width_; }
	[[nodiscard]] f32 Height() const noexcept { return height_; }

	// Number of parameter-bound items (slider/knob/button with a binding).
	[[nodiscard]] u32 BoundCount() const noexcept { return boundCount_; }

	// Serialize to a JSON document: { version, width, height, boundCount, items }.
	[[nodiscard]] Json ToJson() const;

	// The view-model schema version (bumped on layout/field changes).
	static constexpr u32 kVersion = 1;

private:
	std::vector<ViewItem> items_;
	f32 width_ = 0.0f;
	f32 height_ = 0.0f;
	u32 boundCount_ = 0;

	void AddNode(const AeuNode& n, i32 parentId, u32 depth,
				 f32 offsetX, f32 offsetY, u32& nextId);
};

} // namespace ae::designer
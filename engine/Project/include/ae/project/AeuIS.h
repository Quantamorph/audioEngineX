#pragma once

// audioEngine Project - AEUIS (Audio Engine UI Schema) intermediate representation.
//
// AEUIS is the structured UI IR the AI pipeline produces (PNG -> decomposition ->
// AEUIS) and the Designer renders as live, editable widgets (§14.10). It is
// NEVER a flat image: every node is a real widget with a type, layout rect,
// style, and an optional binding to a plugin parameter by index. The whole tree
// serializes to/from the .aeproj JSON (M7.1/7.2).
//
// Node kinds mirror the GUI runtime widgets (M5): Panel/Label/Slider/Button/Knob.
// AEUIS is a pure data model (UI/setup-thread only, not RT, no rendering here);
// the Designer/AI code walks it to build the live gui::Widget tree.

#include <ae/core/Json.h>
#include <ae/core/Result.h>
#include <ae/core/String.h>
#include <ae/core/Types.h>

#include <vector>

namespace ae {

enum class AeuNodeKind : u32 {
	Panel,   // container / background
	Label,   // static text
	Slider,  // parameter-bound horizontal slider
	Button,  // momentary / toggle
	Knob,    // parameter-bound rotary knob
	Image,   // static sliced-image asset (decoration/meter/LED/background)
};

struct AE_PROJECT_API AeuNode {
	AeuNodeKind kind = AeuNodeKind::Panel;

	// Layout rect (pixel bounds within the parent).
	f32 x = 0.0f, y = 0.0f, w = 0.0f, h = 0.0f;

	// Style.
	u32 background = 0xFF202020u; // 0xAARRGGBB
	u32 foreground = 0xFFFFFFFFu;
	f32 fontSize = 12.0f;
	String text;                  // Label text / Button caption

	// Parameter binding (by plugin parameter index). -1 = unbound.
	i32 parameterIndex = -1;

	// Parameter range (Knob/Slider only; mirrors plugin::PluginParameter).
	// defaultValue is normalized [0,1]; min/max/step are real-world values.
	f32 minValue = 0.0f;
	f32 maxValue = 1.0f;
	f32 defaultValue = 0.5f;
	f32 stepValue = 0.0f; // 0 = continuous
	String unit;          // e.g. "Hz", "dB", "%"

	// Optional sliced-image rendering (manifest import workflow): asset
	// path relative to the project/bundle root (e.g.
	// "UI Generation/Custom Ui Elements/time_knob.png") and the rotation
	// pivot relative to this node's (x,y) origin. Empty path = vector
	// rendering. pivot < 0 = node center.
	String imagePath;
	f32 pivotX = -1.0f;
	f32 pivotY = -1.0f;

	[[nodiscard]] f32 ToReal(f32 n) const noexcept {
		return minValue + (maxValue - minValue) * n;
	}
	[[nodiscard]] f32 ToNormalized(f32 v) const noexcept {
		const f32 span = maxValue - minValue;
		return span <= 0.0f ? 0.0f : (v - minValue) / span;
	}

	// Children (panels/containers).
	std::vector<AeuNode> children;

	// --- serialization ---
	[[nodiscard]] Json ToJson() const;
	static Result<AeuNode> FromJson(const Json& json);
};

class AE_PROJECT_API AeuTree {
public:
	// Root node (usually a Panel spanning the plugin viewport).
	AeuNode root;

	[[nodiscard]] Json ToJson() const { return root.ToJson(); }
	static Result<AeuTree> FromJson(const Json& json);

	// Count all nodes (root + descendants). Useful for validation/metrics.
	[[nodiscard]] u32 CountNodes() const noexcept;

private:
	static void CountNodesImpl(const AeuNode& n, u32& out) noexcept;
};

} // namespace ae
#pragma once

// audioEngine Graphics - retained drawing canvas.
//
// Canvas records a display-list of vector drawing commands (filled rects,
// circles, lines) into a flat buffer. This is Skia-independent and is the
// canonical drawing description the GUI runtime and the Skia backend consume.
// Recording allocates (it is a setup/UI-thread operation), so Canvas is NOT
// real-time safe; the audio thread never touches it.

#include <ae/core/Types.h>
#include <ae/gfx/Geometry.h>

#include <vector>

namespace ae::gfx {

enum class ShapeKind : u8 { Rect, RoundRect, Circle, Line, LinearGradient, Text };

enum class FillStyle : u8 { Solid, LinearGradient };

struct DrawCommand {
	ShapeKind kind = ShapeKind::Rect;
	Color color = Color::Transparent();
	Rect bounds;        // Rect/RoundRect/Circle/gradient/text bounding box
	f32 x0 = 0.0f;      // Line start / gradient start
	f32 y0 = 0.0f;
	f32 x1 = 0.0f;      // Line end / gradient end
	f32 y1 = 0.0f;
	f32 strokeWidth = 1.0f;
	f32 cornerRadius = 0.0f;   // RoundRect
	Color color2 = Color::Transparent(); // gradient end color
	f32 fontSize = 12.0f;      // Text
	const char* text = nullptr; // Text (points to caller-owned storage; copy if
								// the string must outlive the call)
};

class Canvas {
public:
	// Retained-mode recording. Clears any previous display list.
	void Begin() noexcept { commands_.clear(); }

	void FillRect(const Rect& r, const Color& c) noexcept {
		DrawCommand cmd;
		cmd.kind = ShapeKind::Rect;
		cmd.bounds = r;
		cmd.color = c;
		commands_.push_back(cmd);
	}

	void FillCircle(f32 cx, f32 cy, f32 radius, const Color& c) noexcept {
		DrawCommand cmd;
		cmd.kind = ShapeKind::Circle;
		cmd.bounds = Rect(cx - radius, cy - radius, radius * 2.0f, radius * 2.0f);
		cmd.color = c;
		commands_.push_back(cmd);
	}

	void DrawLine(f32 x0, f32 y0, f32 x1, f32 y1, const Color& c, f32 strokeWidth = 1.0f) noexcept {
		DrawCommand cmd;
		cmd.kind = ShapeKind::Line;
		cmd.x0 = x0;
		cmd.y0 = y0;
		cmd.x1 = x1;
		cmd.y1 = y1;
		cmd.color = c;
		cmd.strokeWidth = strokeWidth;
		commands_.push_back(cmd);
	}

	void FillRoundRect(const Rect& r, f32 cornerRadius, const Color& c) noexcept {
		DrawCommand cmd;
		cmd.kind = ShapeKind::RoundRect;
		cmd.bounds = r;
		cmd.cornerRadius = cornerRadius;
		cmd.color = c;
		commands_.push_back(cmd);
	}

	void FillLinearGradient(f32 x0, f32 y0, f32 x1, f32 y1, const Color& from, const Color& to) noexcept {
		DrawCommand cmd;
		cmd.kind = ShapeKind::LinearGradient;
		cmd.x0 = x0;
		cmd.y0 = y0;
		cmd.x1 = x1;
		cmd.y1 = y1;
		cmd.bounds = Rect(x0, y0, x1 - x0, y1 - y0);
		cmd.color = from;
		cmd.color2 = to;
		commands_.push_back(cmd);
	}

	void DrawText(f32 x, f32 y, const char* text, f32 fontSize, const Color& c) noexcept {
		DrawCommand cmd;
		cmd.kind = ShapeKind::Text;
		cmd.x0 = x;
		cmd.y0 = y;
		cmd.text = text;
		cmd.fontSize = fontSize;
		cmd.color = c;
		commands_.push_back(cmd);
	}

	[[nodiscard]] usize CommandCount() const noexcept { return commands_.size(); }
	[[nodiscard]] bool Empty() const noexcept { return commands_.empty(); }
	[[nodiscard]] const std::vector<DrawCommand>& Commands() const noexcept { return commands_; }

private:
	std::vector<DrawCommand> commands_;
};

} // namespace ae::gfx
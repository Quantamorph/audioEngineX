#pragma once

// audioEngine Graphics - basic geometry and color primitives.
//
// These are intentionally Skia-independent so that the rest of the engine
// (and tests) can reason about layout/colors without pulling in the graphics
// backend. The Skia-backed surface lives in Surface.h and is only compiled
// when AE_GFX_HAS_SKIA is defined.

#include <ae/core/Types.h>

namespace ae::gfx {

struct Color {
	u8 r = 0;
	u8 g = 0;
	u8 b = 0;
	u8 a = 255;

	constexpr Color() noexcept = default;
	constexpr Color(u8 r_, u8 g_, u8 b_, u8 a_ = 255) noexcept
		: r(r_), g(g_), b(b_), a(a_) {}

	[[nodiscard]] static constexpr Color Rgb(u8 r_, u8 g_, u8 b_) noexcept {
		return Color(r_, g_, b_, 255);
	}
	[[nodiscard]] static constexpr Color Transparent() noexcept {
		return Color(0, 0, 0, 0);
	}

	[[nodiscard]] constexpr bool operator==(const Color& o) const noexcept {
		return r == o.r && g == o.g && b == o.b && a == o.a;
	}
	[[nodiscard]] constexpr bool operator!=(const Color& o) const noexcept {
		return !(*this == o);
	}
};

struct Point {
	f32 x = 0.0f;
	f32 y = 0.0f;

	constexpr Point() noexcept = default;
	constexpr Point(f32 x_, f32 y_) noexcept : x(x_), y(y_) {}

	[[nodiscard]] constexpr bool operator==(const Point& o) const noexcept {
		return x == o.x && y == o.y;
	}
	[[nodiscard]] constexpr bool operator!=(const Point& o) const noexcept {
		return !(*this == o);
	}
};

struct Rect {
	f32 x = 0.0f;
	f32 y = 0.0f;
	f32 w = 0.0f;
	f32 h = 0.0f;

	constexpr Rect() noexcept = default;
	constexpr Rect(f32 x_, f32 y_, f32 w_, f32 h_) noexcept
		: x(x_), y(y_), w(w_), h(h_) {}

	[[nodiscard]] constexpr f32 Right() const noexcept { return x + w; }
	[[nodiscard]] constexpr f32 Bottom() const noexcept { return y + h; }
	[[nodiscard]] constexpr bool Contains(f32 px, f32 py) const noexcept {
		return px >= x && px < x + w && py >= y && py < y + h;
	}
	[[nodiscard]] constexpr bool IsEmpty() const noexcept { return w <= 0.0f || h <= 0.0f; }
};

} // namespace ae::gfx
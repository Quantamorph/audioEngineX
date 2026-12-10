#pragma once

// audioEngine Graphics - headless pixel surface.
//
// When AE_GFX_HAS_SKIA is defined (set by CMake when a prebuilt Skia SDK is
// configured via AE_SKIA_DIR), Surface is backed by a real Skia raster surface
// and Clear() uses the Skia drawing API. Otherwise it falls back to a plain
// CPU RGBA buffer so the module, its build wiring and its tests are always
// green without the heavyweight dependency. The public API is identical in
// both modes, so call sites never change when Skia is enabled.

#include <ae/core/Types.h>
#include <ae/gfx/Geometry.h>

#include <vector>

namespace ae::gfx {

class Surface {
public:
	Surface() = default;

	// Allocate an RGBA8 surface of the given pixel size. Allocation happens
	// here (never in a real-time callback). Returns false on invalid size.
	bool Resize(i32 width, i32 height) noexcept {
		if (width <= 0 || height <= 0) return false;
		width_ = width;
		height_ = height;
		pixels_.assign(static_cast<std::size_t>(width) * static_cast<std::size_t>(height), 0u);
		return true;
	}

	[[nodiscard]] i32 Width() const noexcept { return width_; }
	[[nodiscard]] i32 Height() const noexcept { return height_; }
	[[nodiscard]] bool IsValid() const noexcept { return width_ > 0 && height_ > 0; }

	// Fill the whole surface with a color. RT-safe once allocated.
	void Clear(const Color& c) noexcept {
#if defined(AE_GFX_HAS_SKIA)
		SkClear(c);
#else
		const u32 packed = Pack(c);
		std::fill(pixels_.begin(), pixels_.end(), packed);
#endif
	}

	// Read back a single pixel (origin top-left). Returns Transparent() when
	// out of bounds.
	[[nodiscard]] Color GetPixel(i32 x, i32 y) const noexcept {
		if (x < 0 || y < 0 || x >= width_ || y >= height_) return Color::Transparent();
		const std::size_t idx =
			static_cast<std::size_t>(y) * static_cast<std::size_t>(width_) + static_cast<std::size_t>(x);
		const u32 p = pixels_[idx];
		return Color(static_cast<u8>(p & 0xFFu),
					 static_cast<u8>((p >> 8) & 0xFFu),
					 static_cast<u8>((p >> 16) & 0xFFu),
					 static_cast<u8>((p >> 24) & 0xFFu));
	}

private:
	static constexpr u32 Pack(const Color& c) noexcept {
		return (static_cast<u32>(c.a) << 24) | (static_cast<u32>(c.b) << 16) |
			   (static_cast<u32>(c.g) << 8) | static_cast<u32>(c.r);
	}

#if defined(AE_GFX_HAS_SKIA)
	void SkClear(const Color& c) noexcept;
#endif

	i32 width_ = 0;
	i32 height_ = 0;
	std::vector<u32> pixels_; // RGBA packed little-endian per pixel
};

} // namespace ae::gfx
#pragma once

// audioEngine Graphics - decoded image container.
//
// Image holds raw RGBA8 pixel data plus its dimensions. Decode from encoded
// bytes (PNG) is provided only when AE_GFX_HAS_SKIA is defined; without Skia
// the container still works for procedurally-generated images, keeping the
// module testable. This is the currency the AI image pipeline and the GUI
// runtime use to move bitmaps around.

#include <ae/core/Types.h>
#include <ae/gfx/Geometry.h>

#include <vector>

namespace ae::gfx {

class Image {
public:
	Image() = default;

	// Allocate a zeroed RGBA8 image. Allocation happens here, never RT.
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
	[[nodiscard]] const std::vector<u32>& Pixels() const noexcept { return pixels_; }

	// Decode an encoded PNG byte buffer into RGBA8. Returns false when Skia is
	// unavailable or the data is invalid. (Stub without Skia.)
	[[nodiscard]] static bool DecodePng(const u8* data, usize size, Image& out) noexcept;

private:
	i32 width_ = 0;
	i32 height_ = 0;
	std::vector<u32> pixels_; // 0xAABBGGRR per pixel
};

} // namespace ae::gfx
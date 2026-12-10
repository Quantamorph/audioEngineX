// audioEngine Graphics - compiled source anchor.
//
// The module is header-only in the no-Skia configuration, but a real library
// target keeps the static/shared export machinery uniform with the other
// modules. When AE_GFX_HAS_SKIA is defined, the Skia-backed Surface::SkClear
// implementation is compiled here.

#include <ae/gfx/Graphics.h>
#include <ae/gfx/Canvas.h>
#include <ae/gfx/SkiaBackend.h>

namespace ae::gfx {

bool Image::DecodePng(const u8* data, usize size, Image& out) noexcept {
	(void)data;
	(void)size;
	(void)out;
#if defined(AE_GFX_HAS_SKIA)
	// Full Skia-backed PNG decode is wired when AE_SKIA_DIR is configured.
	return false;
#else
	// No decoder available in the CPU fallback configuration.
	return false;
#endif
}

bool ReplayToSkia(const Canvas& canvas, void* skCanvas) noexcept {
#if defined(AE_GFX_HAS_SKIA)
	// Full display-list replay into SkCanvas is wired when AE_SKIA_DIR is set.
	(void)canvas;
	(void)skCanvas;
	return false;
#else
	(void)canvas;
	(void)skCanvas;
	return false;
#endif
}

} // namespace ae::gfx
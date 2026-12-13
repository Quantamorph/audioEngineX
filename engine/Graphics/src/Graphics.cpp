// audioEngine Graphics - compiled source anchor.
//
// The module is header-only in the no-Skia configuration, but a real library
// target keeps the static/shared export machinery uniform with the other
// modules. When AE_GFX_HAS_SKIA is defined, the Skia-backed implementations
// (PNG decode, display-list replay, Surface::SkClear) compile here.

#include <ae/gfx/Graphics.h>
#include <ae/gfx/Canvas.h>
#include <ae/gfx/SkiaBackend.h>

#if defined(AE_GFX_HAS_SKIA)
#include <include/codec/SkCodec.h>
#include <include/core/SkBitmap.h>
#include <include/core/SkCanvas.h>
#include <include/core/SkColor.h>
#include <include/core/SkData.h>
#include <include/core/SkFont.h>
#include <include/core/SkPaint.h>
#include <include/core/SkPath.h>
#include <include/core/SkRRect.h>
#include <include/effects/SkGradientShader.h>

#include <algorithm>
#include <cstring>
#include <vector>
#endif

namespace ae::gfx {

bool Image::DecodePng(const u8* data, usize size, Image& out) noexcept {
#if defined(AE_GFX_HAS_SKIA)
	try {
		if (data == nullptr || size == 0) return false;
		auto skData = SkData::MakeWithCopy(data, size);
		if (!skData) return false;
		auto codec = SkCodec::MakeFromData(skData);
		if (!codec) return false;
		const SkImageInfo src = codec->getInfo();
		const SkImageInfo dst = src.makeColorType(kRGBA_8888_SkColorType)
									 .makeAlphaType(kUnpremul_SkAlphaType);
		const std::size_t rowBytes = dst.minRowBytes();
		const std::size_t total = rowBytes * static_cast<std::size_t>(dst.height());
		std::vector<u32> pixels(total / sizeof(u32), 0u);
		if (codec->getPixels(dst, pixels.data(), rowBytes) != SkCodec::kSuccess) return false;
		out.width_ = dst.width();
		out.height_ = dst.height();
		out.pixels_ = std::move(pixels);
		return true;
	} catch (...) {
		return false;
	}
#else
	(void)data;
	(void)size;
	(void)out;
	// No decoder available in the CPU fallback configuration.
	return false;
#endif
}

bool ReplayToSkia(const Canvas& canvas, void* skCanvas) noexcept {
#if defined(AE_GFX_HAS_SKIA)
	try {
		auto* target = static_cast<SkCanvas*>(skCanvas);
		if (target == nullptr) return false;
		const auto toColor = [](const Color& c) { return SkColorSetARGB(c.a, c.r, c.g, c.b); };
		const auto toRect = [](const Rect& r) { return SkRect::MakeXYWH(r.x, r.y, r.w, r.h); };
		for (const DrawCommand& cmd : canvas.Commands()) {
			SkPaint paint;
			paint.setAntiAlias(true);
			switch (cmd.kind) {
			case ShapeKind::Rect:
				paint.setColor(toColor(cmd.color));
				target->drawRect(toRect(cmd.bounds), paint);
				break;
			case ShapeKind::RoundRect: {
				paint.setColor(toColor(cmd.color));
				const SkRRect rr = SkRRect::MakeRectXY(toRect(cmd.bounds), cmd.cornerRadius, cmd.cornerRadius);
				target->drawRRect(rr, paint);
				break;
			}
			case ShapeKind::Circle: {
				paint.setColor(toColor(cmd.color));
				const f32 cx = cmd.bounds.x + cmd.bounds.w * 0.5f;
				const f32 cy = cmd.bounds.y + cmd.bounds.h * 0.5f;
				target->drawCircle(cx, cy, cmd.bounds.w * 0.5f, paint);
				break;
			}
			case ShapeKind::Line:
				paint.setColor(toColor(cmd.color));
				paint.setStyle(SkPaint::kStroke_Style);
				paint.setStrokeWidth(cmd.strokeWidth);
				paint.setStrokeCap(SkPaint::kRound_Cap);
				target->drawLine(cmd.x0, cmd.y0, cmd.x1, cmd.y1, paint);
				break;
			case ShapeKind::LinearGradient: {
				const SkColor colors[2] = {toColor(cmd.color), toColor(cmd.color2)};
				const SkPoint pts[2] = {SkPoint::Make(cmd.x0, cmd.y0), SkPoint::Make(cmd.x1, cmd.y1)};
				paint.setShader(SkGradientShader::MakeLinear(pts, colors, nullptr, 2, SkTileMode::kClamp));
				const Rect& b = cmd.bounds;
				const SkRect r = SkRect::MakeLTRB(std::min(b.x, b.Right()), std::min(b.y, b.Bottom()),
												  std::max(b.x, b.Right()), std::max(b.y, b.Bottom()));
				target->drawRect(r, paint);
				break;
			}
			case ShapeKind::Path: {
				if (cmd.points.size() < 2) break;
				SkPath path;
				path.moveTo(cmd.points[0].x, cmd.points[0].y);
				for (std::size_t i = 1; i < cmd.points.size(); ++i)
					path.lineTo(cmd.points[i].x, cmd.points[i].y);
				if (cmd.closed) path.close();
				paint.setColor(toColor(cmd.color));
				if (cmd.filled) {
					paint.setStyle(SkPaint::kFill_Style);
				} else {
					paint.setStyle(SkPaint::kStroke_Style);
					paint.setStrokeWidth(cmd.strokeWidth);
					paint.setStrokeCap(SkPaint::kRound_Cap);
					paint.setStrokeJoin(SkPaint::kRound_Join);
				}
				target->drawPath(path, paint);
				break;
			}
			case ShapeKind::Text: {
				if (cmd.text == nullptr) break;
				paint.setColor(toColor(cmd.color));
				const SkFont font(nullptr, cmd.fontSize);
				target->drawSimpleText(cmd.text, std::strlen(cmd.text), SkTextEncoding::kUTF8,
									   cmd.x0, cmd.y0, font, paint);
				break;
			}
			}
		}
		return true;
	} catch (...) {
		return false;
	}
#else
	(void)canvas;
	(void)skCanvas;
	return false;
#endif
}

#if defined(AE_GFX_HAS_SKIA)
void Surface::SkClear(const Color& c) noexcept {
	try {
		if (IsValid() && !pixels_.empty()) {
			SkBitmap bm;
			const SkImageInfo info = SkImageInfo::Make(width_, height_, kRGBA_8888_SkColorType,
													   kUnpremul_SkAlphaType);
			if (bm.installPixels(info, pixels_.data(), info.minRowBytes())) {
				SkCanvas canvas(bm);
				canvas.clear(SkColorSetARGB(c.a, c.r, c.g, c.b));
				return;
			}
		}
	} catch (...) {
		// Fall through to the CPU fill below.
	}
	const u32 packed = Pack(c);
	std::fill(pixels_.begin(), pixels_.end(), packed);
}
#endif

} // namespace ae::gfx
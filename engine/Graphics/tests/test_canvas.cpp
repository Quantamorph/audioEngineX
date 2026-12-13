// M4.2 tests - canvas display list + image container. Returns non-zero on failure.
#include <ae/gfx/Graphics.h>

#include <cstdio>

#if defined(AE_GFX_HAS_SKIA)
#include <include/core/SkBitmap.h>
#include <include/core/SkCanvas.h>
#include <include/core/SkColor.h>
#endif

using namespace ae;

namespace {

int g_failures = 0;

void Check(bool cond, const char* what) {
	if (!cond) {
		std::printf("FAIL: %s\n", what);
		++g_failures;
	}
}

void TestCanvasRecords() {
	gfx::Canvas c;
	Check(c.Empty() && c.CommandCount() == 0, "starts empty");

	c.Begin();
	c.FillRect(gfx::Rect(1.0f, 2.0f, 3.0f, 4.0f), gfx::Color::Rgb(255, 0, 0));
	c.FillCircle(10.0f, 10.0f, 5.0f, gfx::Color::Rgb(0, 255, 0));
	c.DrawLine(0.0f, 0.0f, 100.0f, 100.0f, gfx::Color::Rgb(0, 0, 255), 2.0f);
	Check(c.CommandCount() == 3, "three commands");

	const auto& cmds = c.Commands();
	Check(cmds[0].kind == gfx::ShapeKind::Rect, "cmd0 rect");
	Check(cmds[0].color == gfx::Color(255, 0, 0, 255), "cmd0 color");
	Check(cmds[1].kind == gfx::ShapeKind::Circle, "cmd1 circle");
	Check(cmds[1].bounds.w == 10.0f && cmds[1].bounds.h == 10.0f, "circle bounds diameter");
	Check(cmds[2].kind == gfx::ShapeKind::Line, "cmd2 line");
	Check(cmds[2].strokeWidth == 2.0f, "line width");
	Check(cmds[2].x1 == 100.0f && cmds[2].y1 == 100.0f, "line end");
}

void TestCanvasBeginClears() {
	gfx::Canvas c;
	c.Begin();
	c.FillRect(gfx::Rect(0, 0, 1, 1), gfx::Color::Rgb(1, 1, 1));
	c.Begin();
	Check(c.Empty(), "begin clears previous list");
}

void TestCanvasExtendedCommands() {
	gfx::Canvas c;
	c.Begin();
	c.FillRoundRect(gfx::Rect(0, 0, 20, 10), 4.0f, gfx::Color::Rgb(9, 9, 9));
	c.FillLinearGradient(0.0f, 0.0f, 0.0f, 100.0f, gfx::Color::Rgb(255, 0, 0), gfx::Color::Rgb(0, 0, 255));
	static const char kLabel[] = "Gain";
	c.DrawText(5.0f, 5.0f, kLabel, 14.0f, gfx::Color::Rgb(200, 200, 200));
	Check(c.CommandCount() == 3, "three extended commands");

	const auto& cmds = c.Commands();
	Check(cmds[0].kind == gfx::ShapeKind::RoundRect, "roundrect kind");
	Check(cmds[0].cornerRadius == 4.0f, "corner radius");
	Check(cmds[1].kind == gfx::ShapeKind::LinearGradient, "gradient kind");
	Check(cmds[1].color == gfx::Color(255, 0, 0, 255) && cmds[1].color2 == gfx::Color(0, 0, 255, 255), "gradient colors");
	Check(cmds[2].kind == gfx::ShapeKind::Text, "text kind");
	Check(cmds[2].fontSize == 14.0f, "font size");
	Check(cmds[2].text != nullptr && cmds[2].text[0] == 'G', "text pointer");
}

void TestCanvasPath() {
	gfx::Canvas c;
	c.Begin();
	// Filled triangle (EQ-curve area fill shape) and stroked curve polyline.
	c.FillPath({gfx::Point(0.0f, 10.0f), gfx::Point(10.0f, 0.0f),
				gfx::Point(20.0f, 10.0f)},
			   gfx::Color::Rgb(255, 0, 0));
	c.StrokePath({gfx::Point(0.0f, 5.0f), gfx::Point(10.0f, 5.0f),
				  gfx::Point(20.0f, 5.0f)},
				 gfx::Color::Rgb(0, 0, 255), 2.0f);
	Check(c.CommandCount() == 2, "two path commands");

	const auto& cmds = c.Commands();
	Check(cmds[0].kind == gfx::ShapeKind::Path, "fill path kind");
	Check(cmds[0].filled && cmds[0].closed, "fill path is filled+closed");
	Check(cmds[0].points.size() == 3u, "fill path point count");
	Check(cmds[0].points[1] == gfx::Point(10.0f, 0.0f), "fill path apex point");
	Check(cmds[0].color == gfx::Color(255, 0, 0, 255), "fill path color");
	Check(cmds[1].kind == gfx::ShapeKind::Path, "stroke path kind");
	Check(!cmds[1].filled && !cmds[1].closed, "stroke path is open stroke");
	Check(cmds[1].strokeWidth == 2.0f, "stroke path width");
	Check(cmds[1].points.size() == 3u, "stroke path point count");

	// Degenerate paths record harmlessly (replay skips <2 points).
	c.Begin();
	c.FillPath({}, gfx::Color::Rgb(1, 1, 1));
	c.StrokePath({gfx::Point(1.0f, 1.0f)}, gfx::Color::Rgb(2, 2, 2));
	Check(c.CommandCount() == 2, "degenerate paths recorded");
}

void TestReplayStub() {
	gfx::Canvas c;
	c.Begin();
	c.FillRect(gfx::Rect(0, 0, 1, 1), gfx::Color::Rgb(1, 1, 1));
	Check(!gfx::ReplayToSkia(c, nullptr), "replay stub false without skia");
}

void TestImageContainer() {
	gfx::Image img;
	Check(!img.IsValid(), "default invalid");
	Check(img.Resize(8, 4), "resize ok");
	Check(img.IsValid() && img.Width() == 8 && img.Height() == 4, "dims");
	Check(img.Pixels().size() == 32u, "pixel count = w*h");
	Check(!img.Resize(-1, 4), "reject negative");

	const u8 bogus[4] = {0, 1, 2, 3};
	gfx::Image out;
	Check(!gfx::Image::DecodePng(bogus, 4, out), "decode stub returns false");
}

#if defined(AE_GFX_HAS_SKIA)
void TestSkiaDecodePng() {
	// Minimal valid 1x1 RGBA PNG (opaque red), stored zlib block.
	static const u8 kPng[] = {
		0x89, 0x50, 0x4E, 0x47, 0x0D, 0x0A, 0x1A, 0x0A, 0x00, 0x00, 0x00, 0x0D, 0x49, 0x48, 0x44, 0x52,
		0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x01, 0x08, 0x06, 0x00, 0x00, 0x00, 0x1F, 0x15, 0xC4,
		0x89, 0x00, 0x00, 0x00, 0x10, 0x49, 0x44, 0x41, 0x54, 0x78, 0x01, 0x01, 0x05, 0x00, 0xFA, 0xFF,
		0x00, 0xFF, 0x00, 0x00, 0xFF, 0x05, 0x00, 0x01, 0xFF, 0xFA, 0x5C, 0x88, 0xD1, 0x00, 0x00, 0x00,
		0x00, 0x49, 0x45, 0x4E, 0x44, 0xAE, 0x42, 0x60, 0x82};
	gfx::Image img;
	Check(gfx::Image::DecodePng(kPng, sizeof(kPng), img), "skia png decode ok");
	Check(img.IsValid() && img.Width() == 1 && img.Height() == 1, "skia png dims 1x1");
	Check(img.Pixels().size() == 1u, "skia png one pixel");
	Check(img.Pixels()[0] == 0xFF0000FFu, "skia png pixel opaque red");
}

void TestSkiaReplayAndClear() {
	SkBitmap bm;
	const SkImageInfo info = SkImageInfo::Make(16, 16, kRGBA_8888_SkColorType, kUnpremul_SkAlphaType);
	bm.allocPixels(info);
	Check(bm.getPixels() != nullptr, "skia bitmap alloc");
	SkCanvas canvas(bm);
	gfx::Canvas c;
	c.Begin();
	c.FillRect(gfx::Rect(2.0f, 2.0f, 4.0f, 4.0f), gfx::Color::Rgb(255, 0, 0));
	c.FillCircle(12.0f, 12.0f, 3.0f, gfx::Color::Rgb(0, 255, 0));
	Check(gfx::ReplayToSkia(c, &canvas), "skia replay ok");
	const SkColor red = bm.getColor(3, 3);
	Check(SkColorGetR(red) == 255 && SkColorGetG(red) == 0 && SkColorGetB(red) == 0, "skia rect pixel red");
	const SkColor green = bm.getColor(12, 12);
	Check(SkColorGetR(green) == 0 && SkColorGetG(green) == 255 && SkColorGetB(green) == 0, "skia circle pixel green");

	// Filled path: inside the triangle is painted, outside stays clear.
	gfx::Canvas pc;
	pc.Begin();
	pc.FillPath({gfx::Point(2.0f, 14.0f), gfx::Point(8.0f, 2.0f),
				 gfx::Point(14.0f, 14.0f)},
				gfx::Color::Rgb(0, 0, 255));
	Check(gfx::ReplayToSkia(pc, &canvas), "skia path replay ok");
	const SkColor blue = bm.getColor(8, 10);
	Check(SkColorGetB(blue) == 255 && SkColorGetR(blue) == 0, "skia path fill pixel blue");
	const SkColor outside = bm.getColor(1, 1);
	Check(SkColorGetB(outside) == 0, "skia path outside pixel untouched");

	// Surface::Clear goes through Skia and must round-trip via GetPixel.
	gfx::Surface surf;
	Check(surf.Resize(4, 4), "surface resize");
	surf.Clear(gfx::Color::Rgb(10, 20, 30));
	const gfx::Color px = surf.GetPixel(1, 1);
	Check(px.r == 10 && px.g == 20 && px.b == 30 && px.a == 255, "skia clear roundtrip");
}
#endif

} // namespace

int main() {
	TestCanvasRecords();
	TestCanvasBeginClears();
	TestCanvasExtendedCommands();
	TestCanvasPath();
	TestReplayStub();
	TestImageContainer();
#if defined(AE_GFX_HAS_SKIA)
	TestSkiaDecodePng();
	TestSkiaReplayAndClear();
#endif

	if (g_failures != 0) {
		std::printf("%d test(s) failed\n", g_failures);
		return 1;
	}
	std::printf("M4.2 canvas/image tests passed\n");
	return 0;
}
// M4.2 tests - canvas display list + image container. Returns non-zero on failure.
#include <ae/gfx/Graphics.h>

#include <cstdio>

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

} // namespace

int main() {
	TestCanvasRecords();
	TestCanvasBeginClears();
	TestCanvasExtendedCommands();
	TestReplayStub();
	TestImageContainer();

	if (g_failures != 0) {
		std::printf("%d test(s) failed\n", g_failures);
		return 1;
	}
	std::printf("M4.2 canvas/image tests passed\n");
	return 0;
}
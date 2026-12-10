// M4.1 tests - geometry + headless surface. Returns non-zero on failure.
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

void TestColorEquality() {
	Check(gfx::Color::Rgb(1, 2, 3) == gfx::Color(1, 2, 3, 255), "rgb == rgba opaque");
	Check(gfx::Color::Rgb(1, 2, 3) != gfx::Color(1, 2, 3, 0), "opaque != transparent");
	Check(gfx::Color::Transparent().a == 0, "transparent alpha");
}

void TestRectContains() {
	gfx::Rect r(10.0f, 20.0f, 30.0f, 40.0f);
	Check(r.Contains(10.0f, 20.0f), "top-left inclusive");
	Check(r.Contains(39.9f, 59.9f), "inside near bottom-right");
	Check(!r.Contains(40.0f, 60.0f), "right/bottom exclusive");
	Check(!r.Contains(9.0f, 30.0f), "left outside");
	Check(r.Right() == 40.0f && r.Bottom() == 60.0f, "right/bottom");
	Check(!r.IsEmpty(), "non-empty");
	Check(gfx::Rect().IsEmpty(), "default empty");
}

void TestSurfaceResizeAndClear() {
	gfx::Surface s;
	Check(!s.IsValid(), "default invalid");
	Check(s.Resize(4, 3), "resize ok");
	Check(s.IsValid() && s.Width() == 4 && s.Height() == 3, "dims");
	Check(!s.Resize(0, 5), "reject zero width");

	s.Clear(gfx::Color(10, 20, 30, 255));
	Check(s.GetPixel(0, 0) == gfx::Color(10, 20, 30, 255), "pixel 0,0");
	Check(s.GetPixel(3, 2) == gfx::Color(10, 20, 30, 255), "pixel 3,2");
	Check(s.GetPixel(-1, 0) == gfx::Color::Transparent(), "oob transparent");
	Check(s.GetPixel(4, 0) == gfx::Color::Transparent(), "oob right");
}

} // namespace

int main() {
	TestColorEquality();
	TestRectContains();
	TestSurfaceResizeAndClear();

	if (g_failures != 0) {
		std::printf("%d test(s) failed\n", g_failures);
		return 1;
	}
	std::printf("M4.1 graphics tests passed\n");
	return 0;
}
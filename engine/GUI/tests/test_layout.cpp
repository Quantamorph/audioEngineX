// M5.3 tests - knob, theme, linear layout. Returns non-zero on failure.
#include <ae/gui/GUI.h>

#include <cstdio>
#include <cmath>

using namespace ae;

namespace {

int g_failures = 0;

void Check(bool cond, const char* what) {
	if (!cond) {
		std::printf("FAIL: %s\n", what);
		++g_failures;
	}
}

void TestKnobDrag() {
	gui::ValueParameter param(0.5f);
	gui::Knob k(gfx::Color::Rgb(60, 60, 60), gfx::Color::Rgb(200, 100, 0));
	k.SetParameter(&param);
	k.Layout(gfx::Rect(0.0f, 0.0f, 40.0f, 40.0f));

	Check(k.PointerDown(20.0f, 20.0f), "down inside");
	const f32 before = param.GetNormalized();
	Check(k.PointerMove(20.0f, 10.0f), "move up handled");
	Check(param.GetNormalized() > before, "drag up increases");

	k.PointerUp();
	const f32 afterUp = param.GetNormalized();
	Check(!k.PointerMove(20.0f, 0.0f), "move ignored after up");
	Check(param.GetNormalized() == afterUp, "value frozen after up");

	Check(!k.PointerDown(-5.0f, 20.0f), "outside not handled");
}

void TestKnobPaint() {
	gui::ValueParameter param(0.3f);
	gui::Knob k(gfx::Color::Rgb(60, 60, 60), gfx::Color::Rgb(200, 100, 0));
	k.SetParameter(&param);
	k.Layout(gfx::Rect(0.0f, 0.0f, 40.0f, 40.0f));
	gfx::Canvas canvas;
	canvas.Begin();
	k.Paint(canvas);
	Check(canvas.CommandCount() == 2, "knob paints ring + indicator");
	Check(canvas.Commands()[0].kind == gfx::ShapeKind::Circle, "ring circle");
}

void TestLinearLayoutHorizontal() {
	gui::Panel a(gfx::Color::Rgb(255, 0, 0));
	gui::Panel b(gfx::Color::Rgb(0, 255, 0));
	gui::LinearLayout row(gui::LinearLayout::Direction::Horizontal, 10.0f);
	row.AddChild(&a);
	row.AddChild(&b);
	row.Layout(gfx::Rect(0.0f, 0.0f, 210.0f, 50.0f)); // 2 children, gap 10 => each 100

	Check(std::fabs(a.Bounds().w - 100.0f) < 0.01f, "child a width 100");
	Check(std::fabs(a.Bounds().x - 0.0f) < 0.01f, "child a x 0");
	Check(std::fabs(b.Bounds().x - 110.0f) < 0.01f, "child b x 110");
	Check(std::fabs(b.Bounds().w - 100.0f) < 0.01f, "child b width 100");
	Check(a.Bounds().h == 50.0f && b.Bounds().h == 50.0f, "full cross axis");
}

void TestLinearLayoutVertical() {
	gui::Panel a(gfx::Color::Rgb(1, 1, 1));
	gui::Panel b(gfx::Color::Rgb(2, 2, 2));
	gui::LinearLayout col(gui::LinearLayout::Direction::Vertical, 0.0f);
	col.AddChild(&a);
	col.AddChild(&b);
	col.Layout(gfx::Rect(0.0f, 0.0f, 80.0f, 100.0f)); // each 50 tall

	Check(std::fabs(a.Bounds().h - 50.0f) < 0.01f, "child a height 50");
	Check(std::fabs(b.Bounds().y - 50.0f) < 0.01f, "child b y 50");
	Check(a.Bounds().w == 80.0f, "full cross axis width");
}

void TestThemeDefaults() {
	gui::Theme t;
	Check(t.fontSize == 12.0f, "default font size");
	Check(t.text.a == 255, "text opaque");
}

} // namespace

int main() {
	TestKnobDrag();
	TestKnobPaint();
	TestLinearLayoutHorizontal();
	TestLinearLayoutVertical();
	TestThemeDefaults();

	if (g_failures != 0) {
		std::printf("%d test(s) failed\n", g_failures);
		return 1;
	}
	std::printf("M5.3 layout tests passed\n");
	return 0;
}
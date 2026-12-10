// M5.2 tests - parameter binding + interactive controls. Returns non-zero on failure.
#include <ae/gui/GUI.h>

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

void TestValueParameterClamps() {
	gui::ValueParameter p(0.5f);
	Check(p.GetNormalized() == 0.5f, "initial");
	p.SetNormalized(2.0f);
	Check(p.GetNormalized() == 1.0f, "clamp high");
	p.SetNormalized(-1.0f);
	Check(p.GetNormalized() == 0.0f, "clamp low");
}

void TestSliderHitAndEdit() {
	gui::ValueParameter param(0.0f);
	gui::Slider s(0.0f, 100.0f, gfx::Color::Rgb(30, 30, 30), gfx::Color::Rgb(200, 120, 0));
	s.SetParameter(&param);
	s.Layout(gfx::Rect(0.0f, 0.0f, 10.0f, 100.0f));

	Check(!s.PointerDown(5.0f, 50.0f) == false, "down inside handled");
	Check(param.GetNormalized() > 0.49f && param.GetNormalized() < 0.51f, "mid -> ~0.5");
	Check(s.PointerMove(5.0f, 0.0f), "move handled while dragging");
	Check(param.GetNormalized() > 0.99f, "top -> ~1.0");
	s.PointerUp();
	Check(!s.PointerMove(5.0f, 100.0f), "move ignored after up");

	// Outside bounds not handled.
	Check(!s.PointerDown(-1.0f, 50.0f), "outside not handled");
}

void TestButtonToggle() {
	gui::ValueParameter param(0.0f);
	gui::Button b(gfx::Color::Rgb(80, 80, 80));
	b.SetParameter(&param);
	b.Layout(gfx::Rect(0.0f, 0.0f, 20.0f, 20.0f));

	Check(b.PointerDown(10.0f, 10.0f), "down inside");
	Check(b.IsPressed(), "pressed");
	b.PointerUp();
	Check(!b.IsPressed(), "released");
	Check(param.GetNormalized() == 1.0f, "toggled on");

	b.PointerDown(10.0f, 10.0f);
	b.PointerUp();
	Check(param.GetNormalized() == 0.0f, "toggled off");

	Check(!b.PointerDown(99.0f, 99.0f), "outside not handled");
}

void TestSliderPaintEmitsCommands() {
	gui::ValueParameter param(0.3f);
	gui::Slider s(0.0f, 100.0f, gfx::Color::Rgb(10, 10, 10), gfx::Color::Rgb(90, 90, 200));
	s.SetParameter(&param);
	s.Layout(gfx::Rect(0.0f, 0.0f, 10.0f, 100.0f));
	gfx::Canvas canvas;
	canvas.Begin();
	s.Paint(canvas);
	Check(canvas.CommandCount() == 2, "slider paints track + fill");
}

} // namespace

int main() {
	TestValueParameterClamps();
	TestSliderHitAndEdit();
	TestButtonToggle();
	TestSliderPaintEmitsCommands();

	if (g_failures != 0) {
		std::printf("%d test(s) failed\n", g_failures);
		return 1;
	}
	std::printf("M5.2 controls tests passed\n");
	return 0;
}
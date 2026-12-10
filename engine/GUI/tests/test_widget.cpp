// M5.1 tests - widget tree, layout, paint. Returns non-zero on failure.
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

void TestWidgetTreeAndLayout() {
	gui::Panel root(gfx::Color::Rgb(10, 20, 30));
	gui::Label label("Hi", 14.0f, gfx::Color::Rgb(255, 255, 255));
	root.AddChild(&label);

	Check(root.Children().size() == 1, "one child");
	Check(root.IsDirty(), "root starts dirty");

	root.Layout(gfx::Rect(0.0f, 0.0f, 200.0f, 100.0f));
	Check(!root.IsDirty(), "root clean after layout");
	Check(root.Bounds().w == 200.0f && root.Bounds().h == 100.0f, "root bounds");
	Check(label.Bounds().w == 200.0f, "child inherits rect by default");
}

void TestPaintProducesDisplayList() {
	gui::Panel root(gfx::Color::Rgb(1, 2, 3));
	gui::Label label("Gain", 12.0f, gfx::Color::Rgb(9, 9, 9));
	root.AddChild(&label);
	root.Layout(gfx::Rect(0.0f, 0.0f, 50.0f, 20.0f));

	gfx::Canvas canvas;
	canvas.Begin();
	root.Paint(canvas);

	// Panel fills a rect, Label draws text => 2 commands.
	Check(canvas.CommandCount() == 2, "panel rect + label text");
	const auto& cmds = canvas.Commands();
	Check(cmds[0].kind == gfx::ShapeKind::Rect, "cmd0 panel rect");
	Check(cmds[0].color == gfx::Color(1, 2, 3, 255), "panel bg color");
	Check(cmds[1].kind == gfx::ShapeKind::Text, "cmd1 label text");
}

void TestMarkDirty() {
	gui::Panel p(gfx::Color::Rgb(0, 0, 0));
	p.Layout(gfx::Rect(0, 0, 1, 1));
	Check(!p.IsDirty(), "clean after layout");
	p.MarkDirty();
	Check(p.IsDirty(), "dirty after mark");
}

} // namespace

int main() {
	TestWidgetTreeAndLayout();
	TestPaintProducesDisplayList();
	TestMarkDirty();

	if (g_failures != 0) {
		std::printf("%d test(s) failed\n", g_failures);
		return 1;
	}
	std::printf("M5.1 widget tests passed\n");
	return 0;
}
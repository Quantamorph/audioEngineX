// M8.1 tests - Qt-free Designer core (project + AEUIS -> live widget tree).
#include <ae/designer/DesignerController.h>

#include <ae/core/File.h>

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

void TestNewProject() {
	designer::DesignerController c;
	c.NewProject("Gain");
	Check(c.GetProject().description.name == "Gain", "project name");
	Check(c.GetProject().description.vendor == "audioEngine", "default vendor");
	Check(c.GetAeu().root.kind == AeuNodeKind::Panel, "default root panel");
	Check(c.WidgetRoot() == nullptr, "no tree before build");
}

void TestBuildFromAeu() {
	designer::DesignerController c;
	c.NewProject("Gain");

	// Add a knob bound to param 0 and a label.
	AeuNode knob;
	knob.kind = AeuNodeKind::Knob;
	knob.x = 10.0f; knob.y = 10.0f; knob.w = 64.0f; knob.h = 64.0f;
	knob.parameterIndex = 0;
	c.GetAeu().root.children.push_back(knob);

	AeuNode label;
	label.kind = AeuNodeKind::Label;
	label.text = "Gain";
	c.GetAeu().root.children.push_back(label);

	gui::Widget* root = c.BuildWidgetTree();
	Check(root != nullptr, "tree built");
	Check(c.WidgetRoot() == root, "root accessor");
	Check(root->Children().size() == 2, "two children");
	Check(c.NumBindings() == 1, "one binding");

	// The knob child should be a parameter-bound Knob.
	gui::Widget* knobWidget = root->Children()[0];
	Check(dynamic_cast<gui::Knob*>(knobWidget) != nullptr, "knob widget type");
	Check(dynamic_cast<gui::ParameterWidget*>(knobWidget) != nullptr, "is param widget");
	auto* pw = static_cast<gui::ParameterWidget*>(knobWidget);
	Check(pw->Parameter() != nullptr, "knob bound to param");

	// Label child.
	Check(dynamic_cast<gui::Label*>(root->Children()[1]) != nullptr, "label widget type");

	// Rebuild replaces the tree (old one destroyed). Note: the new root
	// may reuse the freed allocation's address (glibc does), so pointer
	// inequality is not asserted - replacement is proven by WidgetRoot
	// tracking the returned pointer and the tree being rebuilt.
	gui::Widget* root2 = c.BuildWidgetTree();
	Check(root2 != nullptr, "rebuild new root");
	Check(c.WidgetRoot() == root2, "root updated");
	Check(root2->Children().size() == 2, "rebuilt tree has children");
}

void TestUnboundControl() {
	designer::DesignerController c;
	c.NewProject("X");
	AeuNode button;
	button.kind = AeuNodeKind::Button;
	button.parameterIndex = -1; // unbound
	c.GetAeu().root.children.push_back(button);

	c.BuildWidgetTree();
	Check(c.NumBindings() == 0, "unbound -> no binding");
	auto* pw = dynamic_cast<gui::ParameterWidget*>(c.WidgetRoot()->Children()[0]);
	Check(pw != nullptr && pw->Parameter() == nullptr, "button unbound");
}

void TestSaveLoadRoundTrip() {
	designer::DesignerController c;
	c.NewProject("Gain");
	AeuNode knob;
	knob.kind = AeuNodeKind::Knob;
	knob.parameterIndex = 0;
	c.GetAeu().root.children.push_back(knob);

	Path dir = File::TempDirectory().Value().Child("ae_designer_test");
	File::CreateDirectories(dir);
	Path file = dir.Child("proj.aeproj");

	Check(c.SaveProject(file).HasValue(), "save ok");

	designer::DesignerController c2;
	Check(c2.LoadProject(file).HasValue(), "load ok");
	Check(c2.GetProject().description.name == "Gain", "loaded name");
	Check(c2.GetAeu().root.children.size() == 1, "loaded aeu children");
	Check(c2.GetAeu().root.children[0].kind == AeuNodeKind::Knob, "loaded knob");
	Check(c2.GetAeu().root.children[0].parameterIndex == 0, "loaded binding");

	// Missing file fails gracefully.
	Path missing = dir.Child("nope.aeproj");
	Check(!c2.LoadProject(missing).HasValue(), "missing file fails");

	File::RemoveAll(dir);
}

void TestBuildViewModel() {
	designer::DesignerController c;
	c.NewProject("Gain");

	// A nested knob bound to param 0 under the default 400x300 panel.
	AeuNode knob;
	knob.kind = AeuNodeKind::Knob;
	knob.x = 10.0f; knob.y = 20.0f; knob.w = 64.0f; knob.h = 64.0f;
	knob.parameterIndex = 0;
	c.GetAeu().root.children.push_back(knob);

	const designer::DesignerViewModel& vm = c.BuildViewModel();
	Check(vm.Count() == 2, "vm root + knob");
	Check(vm.Width() == 400.0f && vm.Height() == 300.0f, "vm viewport");
	Check(vm.BoundCount() == 1, "vm one bound");
	Check(vm.Items()[0].parentId == -1, "vm root parent");
	Check(vm.Items()[1].kind == designer::ViewItemKind::Knob, "vm knob kind");
	Check(vm.Items()[1].x == 10.0f && vm.Items()[1].y == 20.0f, "vm abs coords");

	// Cached: same reference until the AEUIS changes.
	Check(&c.BuildViewModel() == &vm, "vm cached");

	// Mutating the AEUIS via SetAeu invalidates the cache; the view-model is
	// rebuilt in place (same object, refreshed contents).
	AeuTree replacement = c.GetAeu();
	AeuNode extra;
	extra.kind = AeuNodeKind::Label;
	extra.text = "Out";
	replacement.root.children.push_back(extra);
	c.SetAeu(replacement);

	const designer::DesignerViewModel& vm2 = c.BuildViewModel();
	Check(vm2.Count() == 3, "vm reflects new child");
	Check(vm.Count() == 3, "vm same object refreshed");
}

} // namespace

int main() {
	TestNewProject();
	TestBuildFromAeu();
	TestUnboundControl();
	TestSaveLoadRoundTrip();
	TestBuildViewModel();

	if (g_failures != 0) {
		std::printf("%d test(s) failed\n", g_failures);
		return 1;
	}
	std::printf("M8.1 designer core tests passed\n");
	return 0;
}
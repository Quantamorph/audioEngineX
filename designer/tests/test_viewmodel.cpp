// M12 tests - Qt-free Designer view-model export.
//
// Verifies the AEUIS -> flat view-model transform: absolute coordinates,
// pre-order ids/parents, style/text/binding carry-through, bound counting, and
// JSON serialization round-trip.
#include <ae/designer/DesignerViewModel.h>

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

AeuTree MakeNestedAeu() {
	// root Panel 400x300
	//   Label at (10,20) 100x20
	//   Panel at (30,40) 200x100
	//     Knob at (5,5) 40x40  bound to param 0
	//     Slider at (60,5) 120x20 bound to param 1
	AeuTree t;
	t.root.kind = AeuNodeKind::Panel;
	t.root.w = 400.0f;
	t.root.h = 300.0f;

	AeuNode label;
	label.kind = AeuNodeKind::Label;
	label.x = 10.0f; label.y = 20.0f; label.w = 100.0f; label.h = 20.0f;
	label.text = "Hello";
	t.root.children.push_back(label);

	AeuNode panel;
	panel.kind = AeuNodeKind::Panel;
	panel.x = 30.0f; panel.y = 40.0f; panel.w = 200.0f; panel.h = 100.0f;

	AeuNode knob;
	knob.kind = AeuNodeKind::Knob;
	knob.x = 5.0f; knob.y = 5.0f; knob.w = 40.0f; knob.h = 40.0f;
	knob.parameterIndex = 0;
	panel.children.push_back(knob);

	AeuNode slider;
	slider.kind = AeuNodeKind::Slider;
	slider.x = 60.0f; slider.y = 5.0f; slider.w = 120.0f; slider.h = 20.0f;
	slider.parameterIndex = 1;
	panel.children.push_back(slider);

	t.root.children.push_back(panel);
	return t;
}

void TestViewModelStructure() {
	AeuTree aeu = MakeNestedAeu();
	designer::DesignerViewModel vm = designer::DesignerViewModel::BuildFromAeu(aeu);

	// 5 items total: root, label, panel, knob, slider (pre-order).
	Check(vm.Count() == 5, "five items");
	Check(vm.Width() == 400.0f && vm.Height() == 300.0f, "viewport size");
	Check(vm.BoundCount() == 2, "two bound items (knob+slider)");

	const auto& items = vm.Items();

	// Root: id 0, no parent, panel at origin.
	Check(items[0].id == 0 && items[0].parentId == -1, "root id/parent");
	Check(items[0].kind == designer::ViewItemKind::Panel, "root is panel");
	Check(items[0].x == 0.0f && items[0].y == 0.0f, "root at origin");
	Check(items[0].depth == 0, "root depth 0");

	// Label: id 1, parent 0, absolute (10,20).
	Check(items[1].id == 1 && items[1].parentId == 0, "label id/parent");
	Check(items[1].kind == designer::ViewItemKind::Label, "label kind");
	Check(items[1].x == 10.0f && items[1].y == 20.0f, "label abs rect");
	Check(items[1].text == "Hello", "label text carried");

	// Panel: id 2, parent 0, absolute (30,40).
	Check(items[2].id == 2 && items[2].parentId == 0, "panel id/parent");
	Check(items[2].x == 30.0f && items[2].y == 40.0f, "panel abs rect");

	// Knob: id 3, parent 2, ABSOLUTE = parent(30,40)+local(5,5) = (35,45).
	Check(items[3].id == 3 && items[3].parentId == 2, "knob id/parent");
	Check(items[3].kind == designer::ViewItemKind::Knob, "knob kind");
	Check(items[3].x == 35.0f && items[3].y == 45.0f, "knob absolute coords");
	Check(items[3].parameterIndex == 0, "knob binding");
	Check(items[3].depth == 2, "knob depth 2");

	// Slider: id 4, parent 2, ABSOLUTE = (30+60,40+5) = (90,45).
	Check(items[4].id == 4 && items[4].parentId == 2, "slider id/parent");
	Check(items[4].x == 90.0f && items[4].y == 45.0f, "slider absolute coords");
	Check(items[4].parameterIndex == 1, "slider binding");

	// Pre-order invariant: every parent precedes its children.
	for (u32 i = 0; i < items.size(); ++i) {
		const i32 pid = items[i].parentId;
		if (pid >= 0) Check(static_cast<u32>(pid) < i, "parent precedes child");
	}
}

void TestViewModelJson() {
	AeuTree aeu = MakeNestedAeu();
	designer::DesignerViewModel vm = designer::DesignerViewModel::BuildFromAeu(aeu);

	Json j = vm.ToJson();
	Check(j.Find("version") != nullptr, "json has version");
	Check(j.Find("width") != nullptr, "json has width");
	const Json* items = j.Find("items");
	Check(items != nullptr && items->IsArray() && items->Size() == 5, "json has 5 items");

	// First item serializes its kind + absolute rect.
	const Json& first = items->At(0);
	Check(first.Find("id") != nullptr, "item has id");
	const Json* kind = first.Find("kind");
	Check(kind != nullptr && kind->IsString() && kind->AsString().Std() == "Panel",
		  "item kind serialized");

	// The dumped document re-parses.
	auto reparsed = Json::Parse(j.Dump(true).Std());
	Check(reparsed.HasValue(), "view-model json round-trips");
}

void TestEmptyAndFlat() {
	// A single-node tree yields exactly one item.
	AeuTree t;
	t.root.kind = AeuNodeKind::Panel;
	t.root.w = 100.0f;
	t.root.h = 50.0f;
	designer::DesignerViewModel vm = designer::DesignerViewModel::BuildFromAeu(t);
	Check(vm.Count() == 1, "single node -> one item");
	Check(vm.BoundCount() == 0, "no bindings");
	Check(vm.Items()[0].parentId == -1, "single root has no parent");
}

} // namespace

int main() {
	TestViewModelStructure();
	TestViewModelJson();
	TestEmptyAndFlat();

	if (g_failures != 0) {
		std::printf("%d test(s) failed\n", g_failures);
		return 1;
	}
	std::printf("M12 view-model tests passed\n");
	return 0;
}
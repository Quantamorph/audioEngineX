// M9.3 tests - AI -> Designer bridge.
//
// Proves the full product loop end to end, Qt-free and model-free:
//   prompt -> AiPipeline (fake provider + fake decoder + real decomposer)
//          -> AEUIS -> DesignerController -> live widget tree -> .aeproj on disk.
#include <ae/ai/AI.h>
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

// Fake provider: returns fixed PNG bytes, echoes the model.
class FakeProvider final : public ai::IImageProvider {
public:
	[[nodiscard]] const char* Name() const noexcept override { return "fake"; }
	Result<ai::GenerationResult> Generate(const ai::GenerationRequest& req) override {
		if (req.prompt.Empty()) return Error(String("empty prompt"));
		ai::GenerationResult r;
		r.model = req.model;
		r.pngBytes = { 0x89, 'P', 'N', 'G' };
		return r;
	}
};

void TestPromptToWidgets() {
	FakeProvider provider;
	ai::DefaultHeuristicDecomposer dec;
	ai::DecomposeHint hint;
	hint.maxNodes = 6; // -> 3x2 grid of knobs
	ai::AiPipeline pipe(provider, dec, hint);
	pipe.SetDecoder([](const std::vector<u8>&) -> Result<gfx::Image> {
		gfx::Image img;
		img.Resize(360, 240);
		return img;
	});

	ai::GenerationRequest req;
	req.prompt = "six-knob warm analog EQ";
	req.model = "ideogram-4-transparent";

	auto gen = pipe.GenerateUi(req);
	Check(gen.HasValue(), "pipeline produced a UI");
	if (!gen) return;

	// Feed the generated AEUIS into the Designer.
	designer::DesignerController c;
	c.NewProject("WarmEQ");
	c.SetAeu(gen.Value().tree);

	gui::Widget* root = c.BuildWidgetTree();
	Check(root != nullptr, "designer built a tree from generated AEUIS");
	Check(root->Children().size() == 6, "6 generated widgets realized");
	Check(c.NumBindings() == 6, "6 parameter bindings");

	// Every generated child is a parameter-bound knob.
	bool allKnobsBound = true;
	for (gui::Widget* w : root->Children()) {
		auto* pw = dynamic_cast<gui::ParameterWidget*>(w);
		if (dynamic_cast<gui::Knob*>(w) == nullptr || pw == nullptr || pw->Parameter() == nullptr)
			allKnobsBound = false;
	}
	Check(allKnobsBound, "all children are bound knobs");
}

void TestGeneratedProjectRoundTrips() {
	FakeProvider provider;
	ai::DefaultHeuristicDecomposer dec;
	ai::DecomposeHint hint;
	hint.maxNodes = 4;
	ai::AiPipeline pipe(provider, dec, hint);
	pipe.SetDecoder([](const std::vector<u8>&) -> Result<gfx::Image> {
		gfx::Image img;
		img.Resize(200, 200);
		return img;
	});
	ai::GenerationRequest req;
	req.prompt = "four-knob panel";
	req.model = "m";
	auto gen = pipe.GenerateUi(req);
	Check(gen.HasValue(), "generated for round-trip");
	if (!gen) return;

	designer::DesignerController c;
	c.NewProject("Gen");
	c.SetAeu(gen.Value().tree);

	Path dir = File::TempDirectory().Value().Child("ae_bridge_test");
	File::CreateDirectories(dir);
	Path file = dir.Child("gen.aeproj");
	Check(c.SaveProject(file).HasValue(), "save generated project");

	// Reload into a fresh controller and rebuild.
	designer::DesignerController c2;
	Check(c2.LoadProject(file).HasValue(), "load generated project");
	Check(c2.GetAeu().root.children.size() == 4, "4 nodes reloaded");
	gui::Widget* root = c2.BuildWidgetTree();
	Check(root != nullptr && root->Children().size() == 4, "rebuilt 4 widgets after reload");
	Check(c2.NumBindings() == 4, "4 bindings after reload");

	File::RemoveAll(dir);
}

void TestEmptyPromptProducesNoTree() {
	FakeProvider provider;
	ai::DefaultHeuristicDecomposer dec;
	ai::AiPipeline pipe(provider, dec);
	ai::GenerationRequest req; // empty
	auto gen = pipe.GenerateUi(req);
	Check(!gen.HasValue(), "empty prompt fails upstream");

	// Designer keeps its default tree (no SetAeu called).
	designer::DesignerController c;
	c.NewProject("Empty");
	Check(c.WidgetRoot() == nullptr, "no tree built without SetAeu+Build");
}

} // namespace

int main() {
	TestPromptToWidgets();
	TestGeneratedProjectRoundTrips();
	TestEmptyPromptProducesNoTree();

	if (g_failures != 0) {
		std::printf("%d test(s) failed\n", g_failures);
		return 1;
	}
	std::printf("M9.3 ai-designer bridge tests passed\n");
	return 0;
}
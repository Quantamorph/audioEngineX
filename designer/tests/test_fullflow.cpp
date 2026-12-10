// M10.3 tests - full platform flow (describe -> generate -> design -> export).
//
// One Qt-free, model-free integration test that exercises the entire product
// loop (§14.10):
//
//   prompt -> GenerationSession (AiPipeline: fake provider + fake decoder +
//            real DefaultHeuristicDecomposer) -> AEUIS
//          -> DesignerController (SetAeu + BuildWidgetTree) -> live widgets
//          -> ExportBundle.Export -> on-disk project skeleton
//          -> reload the exported .aeproj into a fresh Designer
//
// Proves the "describe it, get a buildable plugin project" promise end to end.
#include <ae/ai/AI.h>
#include <ae/designer/DesignerController.h>
#include <ae/project/ExportBundle.h>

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

class FakeProvider final : public ai::IImageProvider {
public:
	[[nodiscard]] const char* Name() const noexcept override { return "fake"; }
	Result<ai::GenerationResult> Generate(const ai::GenerationRequest& req) override {
		if (req.prompt.Empty()) return Error(String("empty prompt"));
		ai::GenerationResult r;
		r.model = req.model;
		r.pngBytes = { 0x89, 'P', 'N', 'G', static_cast<u8>(req.prompt.Size()) };
		return r;
	}
};

} // namespace

int main() {
	const Path work = File::TempDirectory().Value().Child("ae_fullflow_test");
	File::RemoveAll(work);
	File::CreateDirectories(work);

	// 1) Generate a variation from a prompt.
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
	ai::GenerationSession session(pipe);

	auto id = session.Generate("six-knob warm analog EQ", "ideogram-4-transparent");
	Check(id.HasValue(), "generated a variation");
	if (!id) { std::printf("abort: no variation\n"); File::RemoveAll(work); return 1; }

	const ai::Variation* chosen = session.Select(id.Value());
	Check(chosen != nullptr, "selected the variation");
	if (!chosen) { File::RemoveAll(work); return 1; }
	Check(chosen->tree.root.children.size() == 6, "variation has 6 widgets");

	// 2) Realize it in the Designer as a live widget tree.
	designer::DesignerController designer;
	designer.NewProject("WarmEQ");
	designer.SetAeu(chosen->tree);
	gui::Widget* root = designer.BuildWidgetTree();
	Check(root != nullptr, "designer built a tree");
	Check(root->Children().size() == 6, "6 live widgets");
	Check(designer.NumBindings() == 6, "6 parameter bindings");
	bool allBoundKnobs = true;
	for (gui::Widget* w : root->Children()) {
		auto* pw = dynamic_cast<gui::ParameterWidget*>(w);
		if (!dynamic_cast<gui::Knob*>(w) || pw == nullptr || pw->Parameter() == nullptr)
			allBoundKnobs = false;
	}
	Check(allBoundKnobs, "all widgets are bound knobs");

	// 3) Export the approved design to a build skeleton.
	ExportRequest req;
	req.project = designer.GetProject();
	req.aeu = designer.GetAeu();
	req.outputDir = work.Child("export");
	auto manifest = ExportBundle::Export(req);
	Check(manifest.HasValue(), "exported a bundle");
	if (manifest) {
		Check(File::Exists(manifest.Value().projectFile), "project file written");
		Check(File::Exists(manifest.Value().cmakeFile), "cmake written");
		Check(manifest.Value().widgetCount == 7, "manifest counts 6 knobs + root");
	}

	// 4) Reload the exported .aeproj into a fresh Designer and rebuild.
	if (manifest) {
		designer::DesignerController reloaded;
		Check(reloaded.LoadProject(manifest.Value().projectFile).HasValue(), "reloaded exported project");
		Check(reloaded.GetAeu().root.children.size() == 6, "reloaded 6 AEUIS nodes");
		gui::Widget* root2 = reloaded.BuildWidgetTree();
		Check(root2 != nullptr && root2->Children().size() == 6, "rebuilt 6 widgets after reload");
		Check(reloaded.NumBindings() == 6, "6 bindings after reload");
	}

	File::RemoveAll(work);

	if (g_failures != 0) {
		std::printf("%d test(s) failed\n", g_failures);
		return 1;
	}
	std::printf("M10.3 full platform flow tests passed\n");
	return 0;
}
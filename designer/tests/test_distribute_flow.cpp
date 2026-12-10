// M13.1 tests - end-to-end packaging flow (describe -> ... -> distribute).
//
// One Qt-free integration test that chains the ENTIRE product loop through the
// final packaging gate (§14.10, §14.32):
//
//   prompt -> GenerationSession (fake provider + fake decoder + real
//            DefaultHeuristicDecomposer) -> AEUIS
//          -> DesignerController (SetAeu + BuildWidgetTree + BuildViewModel)
//          -> ExportBundle.Export -> build skeleton + asset manifest
//          -> DistributionPackager.Pack -> top-level distribution.json
//
// Proves the full "describe it, get a shippable, packaged plugin project"
// promise end to end, including the M12 view-model and M13 distribution
// manifest, all without Qt or any real format SDK.
#include <ae/ai/AI.h>
#include <ae/designer/DesignerController.h>
#include <ae/project/DistributionManifest.h>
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
	const Path work = File::TempDirectory().Value().Child("ae_distribute_flow_test");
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

	// 2) Realize it in the Designer: live widget tree + Qt-free view-model.
	designer::DesignerController designer;
	designer.NewProject("WarmEQ");
	designer.SetAeu(chosen->tree);
	gui::Widget* root = designer.BuildWidgetTree();
	Check(root != nullptr && root->Children().size() == 6, "6 live widgets");
	Check(designer.NumBindings() == 6, "6 parameter bindings");

	const designer::DesignerViewModel& vm = designer.BuildViewModel();
	Check(vm.Count() == 7, "view-model counts 6 knobs + root");
	Check(vm.BoundCount() == 6, "view-model 6 bound");

	// 3) Export the approved design to a build skeleton + asset manifest.
	ExportRequest req;
	req.project = designer.GetProject();
	req.aeu = designer.GetAeu();
	req.outputDir = work.Child("export");
	auto manifest = ExportBundle::Export(req);
	Check(manifest.HasValue(), "exported a bundle");
	if (!manifest) { File::RemoveAll(work); return 1; }
	Check(File::Exists(manifest.Value().projectFile), "project file written");
	Check(manifest.Value().widgetCount == 7, "export counts 6 knobs + root");

	// 4) Final packaging: roll the bundle into a top-level distribution.json.
	auto dist = DistributionPackager::Pack(manifest.Value(), designer.GetProject(),
										   "win", "x86_64");
	Check(dist.HasValue(), "packaged a distribution");
	if (!dist) { File::RemoveAll(work); return 1; }
	Check(File::Exists(dist.Value().manifestFile), "distribution.json written");
	Check(dist.Value().formatCount == 2, "2 formats packaged (vst3+clap)");
	Check(dist.Value().widgetCount == 7, "distribution carries widget count");

	// The distribution manifest is valid JSON naming the plugin + formats.
	auto dtext = File::ReadAllText(dist.Value().manifestFile);
	Check(dtext.HasValue(), "distribution readable");
	auto djson = Json::Parse(dtext.Value().Std());
	Check(djson.HasValue(), "distribution is json");
	if (djson) {
		const Json* idj = djson.Value().Find("plugin");
		Check(idj != nullptr && idj->IsObject(), "distribution has identity");
		const Json* fmts = djson.Value().Find("formats");
		Check(fmts != nullptr && fmts->IsArray() && fmts->Size() == 2,
			  "distribution lists 2 formats");
	}

	File::RemoveAll(work);

	if (g_failures != 0) {
		std::printf("%d test(s) failed\n", g_failures);
		return 1;
	}
	std::printf("M13.1 end-to-end packaging flow tests passed\n");
	return 0;
}
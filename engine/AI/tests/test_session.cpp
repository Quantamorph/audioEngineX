// M10.1 tests - GenerationSession (variation library + .aigen persistence).
//
// Drives the real AiPipeline with a fake provider + fake decoder + the real
// DefaultHeuristicDecomposer; exercises generate/select/remove and a save/load
// round-trip through the .aigen manifest.
#include <ae/ai/AI.h>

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
		// Distinct bytes per prompt length so variations differ.
		r.pngBytes = { 0x89, 'P', 'N', 'G', static_cast<u8>(req.prompt.Size()) };
		return r;
	}
};

ai::AiPipeline MakePipeline(FakeProvider& p, ai::DefaultHeuristicDecomposer& d,
							i32 maxNodes, i32 w, i32 h) {
	ai::DecomposeHint hint;
	hint.maxNodes = maxNodes;
	ai::AiPipeline pipe(p, d, hint);
	pipe.SetDecoder([w, h](const std::vector<u8>&) -> Result<gfx::Image> {
		gfx::Image img;
		img.Resize(w, h);
		return img;
	});
	return pipe;
}

void TestGenerateAndSelect() {
	FakeProvider p;
	ai::DefaultHeuristicDecomposer d;
	ai::AiPipeline pipe = MakePipeline(p, d, 4, 200, 200);
	ai::GenerationSession s(pipe);

	auto id1 = s.Generate("four-knob bass", "m1");
	Check(id1.HasValue() && id1.Value() == 1, "first id is 1");
	auto id2 = s.Generate("nine-knob synth", "m2");
	Check(id2.HasValue() && id2.Value() == 2, "second id is 2");
	Check(s.NumVariations() == 2, "two variations stored");
	Check(s.NextId() == 3, "next id is 3");

	const ai::Variation* sel = s.Select(2);
	Check(sel != nullptr && sel->id == 2, "select id 2");
	Check(s.Selected() == sel, "selected accessor");
	Check(sel->prompt == "nine-knob synth", "prompt retained");
	Check(sel->tree.root.children.size() == 4, "variation AEUIS retained");

	Check(s.Select(99) == nullptr, "select missing fails");
	Check(s.Selected() == sel, "selection unchanged after miss");

	// Empty prompt rejected by pipeline (provider), nothing stored.
	auto bad = s.Generate("", "m");
	Check(!bad.HasValue(), "empty prompt generate fails");
	Check(s.NumVariations() == 2, "library unchanged after failure");
}

void TestRemove() {
	FakeProvider p;
	ai::DefaultHeuristicDecomposer d;
	ai::AiPipeline pipe = MakePipeline(p, d, 4, 100, 100);
	ai::GenerationSession s(pipe);
	s.Generate("a", "m");
	s.Generate("b", "m");
	s.Select(1);
	Check(s.Remove(1), "remove existing");
	Check(s.NumVariations() == 1, "one left");
	Check(s.Selected() == nullptr, "selection cleared when removed selected");
	Check(!s.Remove(1), "remove missing returns false");
}

void TestSaveLoadRoundTrip() {
	FakeProvider p;
	ai::DefaultHeuristicDecomposer d;
	ai::AiPipeline pipe = MakePipeline(p, d, 6, 240, 180);
	ai::GenerationSession s(pipe);
	s.Generate("warm eq", "ideogram-4-transparent", 300, 400, String(), {}, 3);
	s.Generate("glass reverb", "ideogram-4-transparent");
	s.Generate("drum comp", "ideogram-4-transparent");

	Path dir = File::TempDirectory().Value().Child("ae_session_test");
	File::CreateDirectories(dir);
	Path file = dir.Child("lib.aigen");
	Check(s.Save(file).HasValue(), "save ok");

	// Load into a fresh session (new pipeline) and verify.
	FakeProvider p2;
	ai::DefaultHeuristicDecomposer d2;
	ai::AiPipeline pipe2 = MakePipeline(p2, d2, 4, 64, 64);
	ai::GenerationSession s2(pipe2);
	Check(s2.Load(file).HasValue(), "load ok");
	Check(s2.NumVariations() == 3, "three variations loaded");
	Check(s2.NextId() == 4, "next id continues from max loaded");
	const ai::Variation* v0 = s2.VariationAt(0);
	Check(v0 != nullptr && v0->prompt == "warm eq", "first prompt restored");
	Check(v0->tree.root.children.size() == 6, "first AEUIS restored (6 knobs)");
	// PNG bytes are intentionally NOT embedded in the manifest (it would bloat
	// to hundreds of MB); the Designer reloads them from the UI Generation folder.
	Check(v0->pngBytes.empty(), "png bytes not embedded in manifest");
	Check(v0->width == 300 && v0->height == 400, "requested size restored");
	Check(v0->ratioPreset == 3, "ratio preset restored");
	Check(s2.Select(2) != nullptr && s2.Selected()->prompt == "glass reverb", "select after load");

	// Continue generating: id continues from loaded max.
	auto id = s2.Generate("new one", "m");
	Check(id.HasValue() && id.Value() == 4, "generate after load continues ids");

	// Missing file fails gracefully.
	Path missing = dir.Child("nope.aigen");
	Check(!s2.Load(missing).HasValue(), "missing manifest fails");

	File::RemoveAll(dir);
}

} // namespace

int main() {
	TestGenerateAndSelect();
	TestRemove();
	TestSaveLoadRoundTrip();

	if (g_failures != 0) {
		std::printf("%d test(s) failed\n", g_failures);
		return 1;
	}
	std::printf("M10.1 ai generation session tests passed\n");
	return 0;
}
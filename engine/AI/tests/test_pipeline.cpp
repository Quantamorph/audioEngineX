// M9.1 tests - AI pipeline seams (IImageProvider + IUiDecomposer) with fakes.
#include <ae/ai/AI.h>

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

// Fake provider: returns a fixed 1x1 PNG-ish byte payload, records the request.
class FakeProvider final : public ai::IImageProvider {
public:
	[[nodiscard]] const char* Name() const noexcept override { return "fake"; }

	Result<ai::GenerationResult> Generate(const ai::GenerationRequest& req) override {
		lastPrompt = req.prompt;
		lastTransparent = req.transparent;
		if (req.prompt.Empty()) return Error(String("empty prompt"));
		ai::GenerationResult r;
		r.model = req.model;
		r.pngBytes = { 0x89, 'P', 'N', 'G' };
		return r;
	}

	String lastPrompt;
	bool lastTransparent = false;
};

void TestProviderContract() {
	FakeProvider p;
	ai::GenerationRequest req;
	req.prompt = "a glass reverb plugin";
	req.model = "ideogram-4-transparent";
	req.transparent = true;

	auto r = p.Generate(req);
	Check(r.HasValue(), "generate ok");
	Check(p.lastPrompt == "a glass reverb plugin", "prompt passed through");
	Check(p.lastTransparent, "transparent flag passed");
	if (r) {
		Check(r.Value().pngBytes.size() == 4, "png bytes returned");
		Check(r.Value().model == "ideogram-4-transparent", "model echoed");
	}

	// Empty prompt -> error (provider validates).
	ai::GenerationRequest bad;
	auto rb = p.Generate(bad);
	Check(!rb.HasValue(), "empty prompt fails");
}

void TestDecomposeGrid() {
	ai::DefaultHeuristicDecomposer d;
	gfx::Image img;
	Check(img.Resize(400, 300), "image resized");

	ai::DecomposeHint hint;
	hint.maxNodes = 9;
	hint.preferKnobs = true;

	auto r = d.Decompose(img, hint);
	Check(r.HasValue(), "decompose ok");
	if (r) {
		Check(r.Value().root.kind == AeuNodeKind::Panel, "root panel");
		Check(r.Value().root.w == 400.0f && r.Value().root.h == 300.0f, "root sized to image");
		Check(r.Value().CountNodes() == 10, "9 knobs + root = 10 nodes");
		// 3x3 grid for maxNodes=9.
		Check(r.Value().root.children.size() == 9, "9 children");
		const AeuNode& first = r.Value().root.children[0];
		Check(first.kind == AeuNodeKind::Knob, "knob kind");
		Check(first.parameterIndex == 0, "first binds param 0");
		Check(first.minValue == 0.0f && first.maxValue == 100.0f,
			  "knob defaults to 0-100 range");
		const AeuNode& last = r.Value().root.children[8];
		Check(last.parameterIndex == 8, "last binds param 8");
		// All nodes within the image bounds.
		bool inBounds = true;
		for (const auto& n : r.Value().root.children) {
			if (n.x < 0.0f || n.y < 0.0f || n.x + n.w > 400.0f || n.y + n.h > 300.0f)
				inBounds = false;
		}
		Check(inBounds, "all nodes within bounds");
	}
}

void TestDecomposeSliderMode() {
	ai::DefaultHeuristicDecomposer d;
	gfx::Image img;
	img.Resize(200, 200);
	ai::DecomposeHint hint;
	hint.maxNodes = 4;
	hint.preferKnobs = false; // sliders
	auto r = d.Decompose(img, hint);
	Check(r.HasValue(), "slider decompose ok");
	if (r) {
		Check(r.Value().root.children.size() == 4, "4 sliders");
		Check(r.Value().root.children[0].kind == AeuNodeKind::Slider, "slider kind");
	}
}

void TestDecomposeInvalidImage() {
	ai::DefaultHeuristicDecomposer d;
	gfx::Image empty; // invalid
	ai::DecomposeHint hint;
	auto r = d.Decompose(empty, hint);
	Check(!r.HasValue(), "invalid image fails");
}

void TestFullPipeline() {
	// prompt -> provider -> (decode) -> decompose -> AEUIS, all with fakes.
	FakeProvider provider;
	ai::GenerationRequest req;
	req.prompt = "minimal 4-knob synth panel";
	req.model = "ideogram-4-transparent";

	auto gen = provider.Generate(req);
	Check(gen.HasValue(), "pipeline generate");

	// Pretend the PNG decoded to an image (no Skia needed for the seam test).
	gfx::Image img;
	img.Resize(320, 240);

	ai::DefaultHeuristicDecomposer dec;
	ai::DecomposeHint hint;
	hint.maxNodes = 4;
	auto tree = dec.Decompose(img, hint);
	Check(tree.HasValue(), "pipeline decompose");
	if (tree) Check(tree.Value().root.children.size() == 4, "pipeline 4 widgets");
}

} // namespace

int main() {
	TestProviderContract();
	TestDecomposeGrid();
	TestDecomposeSliderMode();
	TestDecomposeInvalidImage();
	TestFullPipeline();

	if (g_failures != 0) {
		std::printf("%d test(s) failed\n", g_failures);
		return 1;
	}
	std::printf("M9.1 ai pipeline tests passed\n");
	return 0;
}
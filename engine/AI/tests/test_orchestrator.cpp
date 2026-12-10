// M9.2 tests - AiPipeline orchestration (prompt -> PNG -> AEUIS) with fakes.
//
// The whole pipeline runs without any network, model, or Skia: a fake provider
// returns PNG bytes, a fake decoder turns them into an image, and the real
// DefaultHeuristicDecomposer produces the AEUIS. Error paths are covered too.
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

// Fake provider: echoes the model, returns fixed PNG bytes; errors on empty.
class FakeProvider final : public ai::IImageProvider {
public:
	[[nodiscard]] const char* Name() const noexcept override { return "fake"; }

	Result<ai::GenerationResult> Generate(const ai::GenerationRequest& req) override {
		calls = req.prompt;
		if (req.prompt.Empty()) return Error(String("empty prompt"));
		ai::GenerationResult r;
		r.model = req.model;
		r.pngBytes = { 0x89, 'P', 'N', 'G', 0x0D, 0x0A };
		return r;
	}

	String calls;
};

// Fake provider that returns an empty payload (exercises the "no image" guard).
class EmptyProvider final : public ai::IImageProvider {
public:
	[[nodiscard]] const char* Name() const noexcept override { return "empty"; }
	Result<ai::GenerationResult> Generate(const ai::GenerationRequest&) override {
		ai::GenerationResult r;
		r.model = "empty";
		return r; // pngBytes stays empty
	}
};

void TestHappyPath() {
	FakeProvider provider;
	ai::DefaultHeuristicDecomposer dec;

	ai::DecomposeHint hint;
	hint.maxNodes = 4;
	ai::AiPipeline pipe(provider, dec, hint);
	pipe.SetDecoder([](const std::vector<u8>&) -> Result<gfx::Image> {
		gfx::Image img;
		img.Resize(300, 200);
		return img;
	});

	ai::GenerationRequest req;
	req.prompt = "four-knob analog synth";
	req.model = "ideogram-4-transparent";

	auto r = pipe.GenerateUi(req);
	Check(r.HasValue(), "happy path ok");
	if (r) {
		Check(r.Value().tree.root.children.size() == 4, "4 widgets produced");
		Check(r.Value().model == "ideogram-4-transparent", "model propagated");
		Check(r.Value().pngBytes.size() == 6, "png bytes carried through");
		Check(provider.calls == "four-knob analog synth", "prompt reached provider");
	}
}

void TestEmptyPrompt() {
	FakeProvider provider;
	ai::DefaultHeuristicDecomposer dec;
	ai::AiPipeline pipe(provider, dec);
	ai::GenerationRequest req; // empty prompt
	auto r = pipe.GenerateUi(req);
	Check(!r.HasValue(), "empty prompt rejected before provider");
}

void TestProviderErrorPropagates() {
	FakeProvider provider;
	ai::DefaultHeuristicDecomposer dec;
	ai::AiPipeline pipe(provider, dec);
	pipe.SetDecoder([](const std::vector<u8>&) -> Result<gfx::Image> {
		gfx::Image img; img.Resize(10, 10); return img;
	});
	ai::GenerationRequest req; // empty -> provider errors
	auto r = pipe.GenerateUi(req);
	Check(!r.HasValue(), "provider error propagates");
}

void TestEmptyImagePayload() {
	EmptyProvider provider;
	ai::DefaultHeuristicDecomposer dec;
	ai::AiPipeline pipe(provider, dec);
	ai::GenerationRequest req;
	req.prompt = "something";
	req.model = "empty";
	auto r = pipe.GenerateUi(req);
	Check(!r.HasValue(), "empty png payload rejected");
}

void TestDecodeFailure() {
	FakeProvider provider;
	ai::DefaultHeuristicDecomposer dec;
	ai::AiPipeline pipe(provider, dec);
	pipe.SetDecoder([](const std::vector<u8>&) -> Result<gfx::Image> {
		return Error(String("bad png"));
	});
	ai::GenerationRequest req;
	req.prompt = "x";
	req.model = "m";
	auto r = pipe.GenerateUi(req);
	Check(!r.HasValue(), "decode failure propagates");
}

} // namespace

int main() {
	TestHappyPath();
	TestEmptyPrompt();
	TestProviderErrorPropagates();
	TestEmptyImagePayload();
	TestDecodeFailure();

	if (g_failures != 0) {
		std::printf("%d test(s) failed\n", g_failures);
		return 1;
	}
	std::printf("M9.2 ai orchestrator tests passed\n");
	return 0;
}
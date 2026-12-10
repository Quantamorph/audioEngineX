#pragma once

// audioEngine AI - end-to-end AI orchestration (M9.2).
//
// AiPipeline ties the M9.1 seams together into the single call the product is
// built around (§14.10):
//
//     prompt (+ optional reference image) -> IImageProvider -> PNG
//                                            -> decode -> IUiDecomposer -> AEUIS
//
// It is the Qt-free, SDK-independent heart of the "describe it and get a working
// plugin UI" flow. Real network providers / vision decomposers plug in via the
// M9.1 interfaces; the PNG->Image decode step is itself a seam (Decoder) so the
// pipeline is fully unit-testable here without Skia or any model.
//
// UI / setup-thread only; NOT real-time safe (may allocate, "decode", call a
// provider). The produced AeuTree is plain data; feeding it to the Designer
// (DesignerController::BuildWidgetTree) yields the live, editable widget tree.

#include <ae/ai/ImageProvider.h>
#include <ae/ai/UiDecomposer.h>
#include <ae/core/Result.h>
#include <ae/core/String.h>
#include <ae/core/Types.h>
#include <ae/gfx/Image.h>
#include <ae/project/AeuIS.h>

#include <functional>
#include <vector>

namespace ae::ai {

// Output of a successful run: the decomposed UI plus provenance (which model,
// and the generated PNG so the Designer can cache / show a preview).
struct PipelineResult {
	AeuTree tree;
	String model;
	std::vector<u8> pngBytes;
};

// Orchestrates provider + decomposer into one prompt -> AEUIS call.
class AE_AI_API AiPipeline {
public:
	// Turns encoded PNG bytes into a decoded image. Default wraps
	// gfx::Image::DecodePng (a stub without Skia); tests inject a fake so the
	// pipeline runs green regardless of codec availability.
	using Decoder = std::function<Result<gfx::Image>(const std::vector<u8>&)>;

	AiPipeline(IImageProvider& provider, IUiDecomposer& decomposer,
			   DecomposeHint hint = {});

	// Override the PNG->Image decode step (e.g. a real codec, or a fake in tests).
	void SetDecoder(Decoder decoder) { decoder_ = std::move(decoder); }

	// Run the full pipeline. Validates the prompt, generates the PNG, decodes it,
	// decomposes to an AEUIS, and sanity-checks the tree (non-empty, unique
	// parameter bindings). Returns a PipelineResult or the first Error.
	[[nodiscard]] Result<PipelineResult> GenerateUi(const GenerationRequest& req);

private:
	IImageProvider& provider_;
	IUiDecomposer& decomposer_;
	DecomposeHint hint_;
	Decoder decoder_;
};

} // namespace ae::ai
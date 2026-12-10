// audioEngine AI - AiPipeline orchestration implementation (M9.2).
//
// Full prompt -> PNG -> AEUIS flow, wiring the M9.1 seams together and sanity-
// checking the result. No network, no model, no Skia: the decode step is a
// pluggable seam so the whole pipeline is unit-tested with fakes.

#include <ae/ai/AiPipeline.h>

namespace ae::ai {

AiPipeline::AiPipeline(IImageProvider& provider, IUiDecomposer& decomposer,
					   DecomposeHint hint)
	: provider_(provider), decomposer_(decomposer), hint_(hint) {
	// Default decoder: the engine's PNG codec (stub without Skia).
	decoder_ = [](const std::vector<u8>& bytes) -> Result<gfx::Image> {
		gfx::Image img;
		if (!gfx::Image::DecodePng(bytes.data(), bytes.size(), img))
			return Error(String("failed to decode PNG"));
		return img;
	};
}

Result<PipelineResult> AiPipeline::GenerateUi(const GenerationRequest& req) {
	if (req.prompt.Empty())
		return Error(String("cannot generate UI from an empty prompt"));

	// 1) prompt -> PNG (provider; may be a real network model).
	auto gen = provider_.Generate(req);
	if (!gen.HasValue())
		return Error(gen.Error());
	if (gen.Value().pngBytes.empty())
		return Error(String("provider returned no image data"));

	// 2) PNG -> decoded image (pluggable decode seam).
	auto decoded = decoder_(gen.Value().pngBytes);
	if (!decoded.HasValue())
		return Error(decoded.Error());
	if (!decoded.Value().IsValid())
		return Error(String("decoded image is invalid"));

	// 3) image -> AEUIS (decomposer; real impls use CV / a vision model).
	auto tree = decomposer_.Decompose(decoded.Value(), hint_);
	if (!tree.HasValue())
		return Error(tree.Error());

	// 4) sanity-check the produced tree: non-empty, unique parameter bindings.
	const AeuTree& t = tree.Value();
	if (t.CountNodes() <= 1)
		return Error(String("decomposer produced an empty UI"));

	std::vector<bool> seen;
	for (const AeuNode& child : t.root.children) {
		if (child.parameterIndex < 0) continue; // unbound node (e.g. a label)
		const u32 idx = static_cast<u32>(child.parameterIndex);
		if (idx >= seen.size()) seen.resize(static_cast<std::size_t>(idx) + 1, false);
		if (seen[idx]) return Error(String("duplicate parameter binding in AEUIS"));
		seen[idx] = true;
	}

	PipelineResult out;
	out.tree = std::move(tree.Value());
	out.model = gen.Value().model;
	out.pngBytes = std::move(gen.Value().pngBytes);
	return out;
}

} // namespace ae::ai
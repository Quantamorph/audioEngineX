// audioEngine AI - DefaultHeuristicDecomposer implementation (M9.1).
//
// Deterministic, model-free fallback: lays out a grid of parameter-bound knobs
// sized to the (decoded) image dimensions. This keeps the PNG -> AEUIS pipeline
// fully testable without any network or vision model, and serves as the reference
// the real decomposers are validated against.

#include <ae/ai/UiDecomposer.h>

#include <cmath>

namespace ae::ai {

Result<AeuTree> DefaultHeuristicDecomposer::Decompose(const gfx::Image& image,
													  const DecomposeHint& hint) {
	if (!image.IsValid())
		return Error(String("cannot decompose an invalid image"));

	AeuTree tree;
	tree.root.kind = AeuNodeKind::Panel;
	tree.root.w = static_cast<f32>(image.Width());
	tree.root.h = static_cast<f32>(image.Height());

	const i32 maxNodes = hint.maxNodes > 0 ? hint.maxNodes : 1;

	// Choose a grid that fits within maxNodes: cols x rows <= maxNodes.
	i32 cols = static_cast<i32>(std::ceil(std::sqrt(static_cast<f64>(maxNodes))));
	if (cols < 1) cols = 1;
	i32 rows = (maxNodes + cols - 1) / cols;
	if (rows < 1) rows = 1;

	const f32 cellW = tree.root.w / static_cast<f32>(cols);
	const f32 cellH = tree.root.h / static_cast<f32>(rows);
	const f32 pad = (cellW < cellH ? cellW : cellH) * 0.15f;

	i32 produced = 0;
	for (i32 r = 0; r < rows && produced < maxNodes; ++r) {
		for (i32 c = 0; c < cols && produced < maxNodes; ++c) {
			AeuNode node;
			node.kind = hint.preferKnobs ? AeuNodeKind::Knob : AeuNodeKind::Slider;
			node.x = static_cast<f32>(c) * cellW + pad;
			node.y = static_cast<f32>(r) * cellH + pad;
			node.w = cellW - pad * 2.0f;
			node.h = cellH - pad * 2.0f;
			node.parameterIndex = produced; // each node binds its own param slot
			node.minValue = 0.0f;
			node.maxValue = 100.0f; // default 0-100 range (percent-style)
			tree.root.children.push_back(std::move(node));
			++produced;
		}
	}

	return tree;
}

} // namespace ae::ai
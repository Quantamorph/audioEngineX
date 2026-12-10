#pragma once

// audioEngine AI - PNG -> AEUIS decomposition seam (M9.1).
//
// After a provider returns a transparent PNG, the decomposition stage turns it
// into an AEUIS (structured widgets + parameter bindings, §14.10) - NEVER a flat
// image. This header defines the SDK-independent seam:
//
//   * IUiDecomposer  - analyze a decoded gfx::Image (+ optional hint) and emit an
//                      AeuTree. Real impls use CV / an AI vision model and are
//                      isolated in src; the engine sees only this interface.
//   * DecomposeHint  - optional caller guidance (target widget kinds, param count).
//
// A DefaultHeuristicDecomposer is provided as a deterministic, testable fallback
// (grid of parameter-bound knobs) so the pipeline runs green without any model.

#include <ae/core/Result.h>
#include <ae/core/Types.h>
#include <ae/gfx/Image.h>
#include <ae/project/AeuIS.h>

namespace ae::ai {

struct DecomposeHint {
	i32 maxNodes = 16;        // upper bound on produced nodes
	bool preferKnobs = true;  // bias toward parameter-bound knobs
};

class AE_AI_API IUiDecomposer {
public:
	virtual ~IUiDecomposer() = default;

	// Decompose a decoded image into an AEUIS tree. Not RT-safe.
	[[nodiscard]] virtual Result<AeuTree> Decompose(const gfx::Image& image,
													const DecomposeHint& hint) = 0;
};

// Deterministic fallback: lays out a grid of parameter-bound knobs sized to the
// image. No model, no network - fully unit-testable. Used when no real decomposer
// is configured and as the reference implementation.
class AE_AI_API DefaultHeuristicDecomposer final : public IUiDecomposer {
public:
	[[nodiscard]] Result<AeuTree> Decompose(const gfx::Image& image,
											const DecomposeHint& hint) override;
};

} // namespace ae::ai
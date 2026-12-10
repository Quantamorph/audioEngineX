#pragma once

// audioEngine AI - generation session / variation library (M10.1).
//
// The user-facing flow of the platform (§14.10): the user describes a plugin,
// the AI generates interface variations, and the user picks one to keep. This is
// the Qt-free, SDK-independent session that drives AiPipeline, retains every
// produced variation (prompt + AEUIS + generated PNG), and persists the library
// to a .aigen JSON manifest so a session survives across runs.
//
// A Variation is plain data (UI/setup-thread only, not RT): an id, the prompt
// and model that produced it, the decomposed AeuTree, and the generated PNG
// bytes (for preview / caching). Selecting a variation hands its AeuTree to the
// Designer (DesignerController::SetAeu). Real providers / decomposers plug in
// via the M9.1 seams; the session itself is fully unit-tested with fakes.

#include <ae/ai/AiPipeline.h>
#include <ae/core/Path.h>
#include <ae/core/Result.h>
#include <ae/core/String.h>
#include <ae/core/Types.h>
#include <ae/project/AeuIS.h>

#include <vector>

namespace ae::ai {

// One generated interface variation.
struct Variation {
	u32 id = 0;
	String prompt;
	String model;
	AeuTree tree;
	std::vector<u8> pngBytes;
	// The output size the user requested for this generation (the preset/custom
	// dimensions), not the decomposer's internal panel size. 0 means "unknown"
	// (e.g. a legacy manifest); the UI then falls back to the tree size.
	int width = 0;
	int height = 0;
	// Index of the size preset (or the custom index) that was active when this
	// variation was generated. -1 means "unknown". Selecting the variation
	// restores this preset so the next generation defaults to the same size.
	int ratioPreset = -1;
};

// Drives AiPipeline and owns the library of generated variations.
class AE_AI_API GenerationSession {
public:
	// The session uses the caller-owned pipeline (which holds the provider +
	// decomposer + decode seam). The session does not own the pipeline.
	explicit GenerationSession(AiPipeline& pipeline);

	// Generate a new variation from the prompt and append it to the library.
	// width/height request an exact output size from the model (<=0 falls back to
	// the model default). quality is an optional model tier ("low"/"medium"/"high").
	// Returns the id of the stored variation, or first Error.
	[[nodiscard]] Result<u32> Generate(const String& prompt, const String& model,
									int width = 1024, int height = 1024,
									const String& quality = String(),
									const std::vector<u8>& referencePng = {},
									int ratioPreset = -1);

	// Library access.
	[[nodiscard]] usize NumVariations() const noexcept { return variations_.size(); }
	[[nodiscard]] const Variation* VariationAt(usize i) const noexcept {
		return i < variations_.size() ? &variations_[i] : nullptr;
	}
	[[nodiscard]] const Variation* Find(u32 id) const noexcept;

	// The currently selected variation (nullptr until Select succeeds).
	[[nodiscard]] const Variation* Selected() const noexcept { return selected_; }

	// Mark a variation as the chosen one. Returns it, or nullptr if not found.
	[[nodiscard]] const Variation* Select(u32 id) noexcept;

	// Remove a variation from the library (clears selection if it was selected).
	// Returns false if the id was not found.
	bool Remove(u32 id);

	// Persist the library to a .aigen JSON manifest (not RT-safe).
	[[nodiscard]] Result<void> Save(const Path& path) const;

	// Replace the library from a .aigen manifest. Clears selection. The session
	// remains usable for further Generate calls; ids continue from the max seen.
	[[nodiscard]] Result<void> Load(const Path& path);

	// Next id to assign (max existing + 1, or 1 when empty).
	[[nodiscard]] u32 NextId() const noexcept;

private:
	AiPipeline& pipeline_;
	std::vector<Variation> variations_;
	const Variation* selected_ = nullptr;
	u32 nextId_ = 1;
};

} // namespace ae::ai
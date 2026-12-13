#pragma once

// audioEngine Designer - Qt-free designer core (M8.1).
//
// The Designer is the central hub (§14.10): create/load/save projects, edit the
// AEUIS, and turn it into a live widget tree. This is the platform- and
// Qt-independent core that the Qt desktop UI (designer/, optional) wraps. It
// depends on the engine layers only (Core + Project + GUI + Graphics), so it is
// fully unit-testable without Qt installed.
//
// Responsibility split:
//   * Project model / .aeproj I/O      -> ae::Project (M7)
//   * AEUIS (structured UI IR)         -> ae::AeuTree (M7.3)
//   * Live gui::Widget tree + binding  -> DesignerController (this file)
//   * Qt widgets / windows / dialogs   -> designer/ app (optional, not here)
//
// UI-thread only; NOT real-time safe. The controller owns the widget tree it
// builds (parent owns children); callers keep the controller alive while using
// the tree.

#include <ae/core/Path.h>
#include <ae/core/Result.h>
#include <ae/core/String.h>
#include <ae/designer/DesignerViewModel.h>
#include <ae/gui/Controls.h>
#include <ae/gui/Widgets.h>
#include <ae/gui/Widget.h>
#include <ae/project/AeuIS.h>
#include <ae/project/Project.h>

#include <memory>
#include <vector>

namespace ae::designer {

// Binds a GUI control to a plugin parameter by index. The concrete binding
// lives in the engine layer; the designer core only needs the seam (IParameter).
// For now the core uses gui::ValueParameter placeholders keyed by index so the
// tree is interactive in tests/preview; the host swaps in real processor params.

class AE_DESIGNER_API DesignerController {
public:
	DesignerController();

	// Start a fresh project with the given plugin name.
	void NewProject(const String& name);

	// Load a project + its AEUIS from a .aeproj file.
	[[nodiscard]] Result<void> LoadProject(const Path& path);

	// Save the current project (and its AEUIS) to a .aeproj file.
	[[nodiscard]] Result<void> SaveProject(const Path& path) const;

	// Accessors.
	[[nodiscard]] Project& GetProject() noexcept { return project_; }
	[[nodiscard]] const Project& GetProject() const noexcept { return project_; }
	[[nodiscard]] AeuTree& GetAeu() noexcept { return aeu_; }
	[[nodiscard]] const AeuTree& GetAeu() const noexcept { return aeu_; }

	// Replace the current AEUIS with a generated one (e.g. AiPipeline output).
	// Discards any built widget tree; call BuildWidgetTree to realize it.
	void SetAeu(const AeuTree& aeu);

	// Ensure the AEUIS contains at least one parameter widget (knob/slider)
	// so a fresh or still-empty design can be exported: seeds a starter
	// "Gain" knob under the root when none exists. Returns true if seeded.
	bool EnsureStarterParameter();

	// Import an ae_ui_slice manifest + slice-report into the AEUIS: each
	// sliced control becomes a node (knob/slider/button/image) at its
	// sliced box with imagePath + pivot; parameter-bound kinds receive
	// sequential parameter indices (ranges from optional manifest
	// min/max/default/unit/step fields). imageRelDir prefixes the report
	// file names (e.g. "UI Generation/Custom Ui Elements"). Replaces the
	// root's children. Returns the number of nodes imported.
	[[nodiscard]] Result<u32> ImportSliceManifest(const Path& manifestPath,
												  const Path& reportPath,
												  const String& imageRelDir);

	// Build (or rebuild) the live widget tree from the current AEUIS. The
	// controller owns the returned tree's root; previous tree is destroyed.
	// Returns the root widget (owned by the controller).
	[[nodiscard]] gui::Widget* BuildWidgetTree();

	// The current built tree root (nullptr until BuildWidgetTree is called).
	[[nodiscard]] gui::Widget* WidgetRoot() const noexcept { return root_.get(); }

	// Number of parameter bindings created in the last BuildWidgetTree.
	[[nodiscard]] u32 NumBindings() const noexcept { return numBindings_; }

	// Build (and cache) the Qt-free view-model: a flat, pre-order snapshot of
	// the current AEUIS with ABSOLUTE item rects. This is the renderer-agnostic
	// contract the optional Qt app binds to. Cached until the AEUIS changes
	// (NewProject/SetAeu/LoadProject invalidate it). UI-thread only; NOT RT.
	[[nodiscard]] const DesignerViewModel& BuildViewModel();

private:
	// Parameter store owned by the controller; controls bind to these by index.
	std::vector<std::unique_ptr<gui::ValueParameter>> params_;

	Project project_;
	AeuTree aeu_;
	std::unique_ptr<gui::Widget> root_;
	u32 numBindings_ = 0;

	// Cached view-model, rebuilt lazily by BuildViewModel; invalidated whenever
	// the AEUIS changes.
	DesignerViewModel viewModel_;
	bool viewModelDirty_ = true;

	gui::Widget* BuildNode(const AeuNode& node, gui::Widget* parent);
};

} // namespace ae::designer
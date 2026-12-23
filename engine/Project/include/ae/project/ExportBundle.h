#pragma once

// audioEngine Project - export bundle generation (M10.2).
//
// Turns an approved design (a Project + its generated AEUIS) into an on-disk
// export bundle: the project file, a generated CMake build skeleton, the
// ae_add_plugin CMake helper, plugin source templates (CLAP + VST3 + AAX), an asset
// manifest, CMake presets, VS Code workspace recommendations
// (.vscode/extensions.json + settings.json), and AI-assistant instructions
// (AGENTS.md + .github/copilot-instructions.md) describing the UI asset
// library so Copilot/agents in VS Code, VS 2026 or Xcode can find and inspect
// the generated backgrounds, plugin UIs and custom elements. This is the bridge from the AI/Designer
// flow (§14.10) to the build/export stage: the user keeps a variation, and the
// platform emits a ready-to-build project skeleton for the target formats.
//
// Export is the gate before packaging: it runs plugin::ValidateExport (M6.3) on
// the description and sanity-checks the AEUIS, failing with a readable reason
// instead of emitting a broken bundle. Pure data in, files out; UI/setup-thread
// only, NOT real-time safe (uses ae::File). No SDK dependency - the real
// format wrappers (VST3/AU/AAX/CLAP) are added by the generated build, not here.

#include <ae/core/Path.h>
#include <ae/core/Result.h>
#include <ae/core/String.h>
#include <ae/core/Types.h>
#include <ae/project/AeuIS.h>
#include <ae/project/Project.h>
#include <vector>

namespace ae {

// Input to an export: the project identity/config plus the generated UI.
struct ExportRequest {
	Project project;
	AeuTree aeu;
	Path outputDir; // directory to write the bundle into (created if missing)
	// Optional: directory containing the vendored CLAP headers (clap/clap.h)
	// and the SDK layout (../../cmake/AEPlugin.cmake relative to it). When
	// set, the headers are copied into the bundle (third_party/clap/include)
	// and the real AEPlugin.cmake is copied to cmake/AEPlugin.cmake so the
	// bundle builds standalone. Empty = skip both (placeholder written).
	Path clapIncludeDir;
	// Optional: the Designer's "UI Generation" root (generated plugin UIs,
	// extracted backgrounds/elements, uploaded custom elements incl. SVG).
	// When set and present, it is copied into the bundle as "UI Generation/"
	// so the asset library sits inside the IDE workspace and AI assistants
	// opened on this folder can see it. Empty = skip the copy (the generated
	// AGENTS.md still documents where the library lives).
	Path uiGenerationDir;
	// Optional: path to the ae_ui_slice tool binary. When set and present,
	// it is copied into the bundle as tools/ae_ui_slice.exe so AI
	// assistants opened on this folder can slice UI elements without
	// hunting for the tool next to the Designer app. Empty = skip.
	Path sliceToolPath;
	// Optional: the IDE this bundle is exported for ("vscode", "vs2026",
	// "xcode"). When set, only that IDE's workspace files are written
	// (.code-workspace + .vscode/ for VS Code; VS/Xcode open the
	// CMake-generated .sln/.xcodeproj instead, so they get nothing
	// extra). Empty = write everything (legacy behavior).
	String ideId;
};

// Summary of what was written (paths relative to outputDir are FileName-only).
struct ExportManifest {
	Path outputDir;
	Path projectFile;   // <name>.aeproj
	Path cmakeFile;     // CMakeLists.txt
	Path ideShimFile;   // cmake/AEPlugin.cmake (real ae_add_plugin, copied from SDK)
	Path assetManifest; // assets/manifest.json
	Path metadataFile;  // plugin-metadata.json (extended developer metadata)
	Path vscodeExtensionsFile; // .vscode/extensions.json (recommended extensions)
	Path vscodeSettingsFile;   // .vscode/settings.json (CMake/C++ workspace settings)
	Path pluginSourceFile;     // source/PluginEntry.cpp (scaffold: DSP + editor)
	Path pluginClapFile;       // source/PluginEntry_CLAP.cpp (CLAP wrapper)
	Path pluginVst3File;       // source/PluginEntry_VST3.cpp (VST3 wrapper)
	Path pluginAaxFile;        // source/PluginEntry_AAX.cpp (AAX wrapper)
	Path pluginAuFile;         // source/PluginEntry_AU.cpp (AU wrapper)
	Path pluginStandaloneFile; // source/PluginEntry_Standalone.cpp (standalone wrapper)
	Path aaxPagesFile;         // source/<name>Pages.xml (AAX page table)
	Path presetsFile;          // CMakePresets.json (VS 2026 / VS Code presets)
	Path readmeFile;           // README-BUILD.md (how to build the bundle)
	Path workspaceFile;        // <name>.code-workspace (VS Code workspace)
	Path clapIncludeDir;       // third_party/clap/include (empty if not copied)
	Path miniaudioIncludeDir;  // third_party/miniaudio (empty if not copied)
	Path aiInstructionsFile;   // AGENTS.md (AI assistants: VS Code/VS2026/Xcode)
	Path copilotInstructionsFile; // .github/copilot-instructions.md (Copilot)
	Path uiAssetsDir;          // UI Generation/ in the bundle (empty if none)
	Path sliceToolFile;        // tools/ae_ui_slice.exe (empty if not copied)
	// Files that existed with different content and were backed up to
	// <file>.pre-export.bak before being overwritten (re-export safety).
	// Empty on first export or when nothing changed.
	std::vector<Path> backedUpFiles;
	u32 widgetCount = 0;
};

// Generate an export bundle. Validates first; on success writes the files and
// returns their paths. On failure writes nothing and returns the first Error.
class AE_PROJECT_API ExportBundle {
public:
	[[nodiscard]] static Result<ExportManifest> Export(const ExportRequest& req);
};

} // namespace ae
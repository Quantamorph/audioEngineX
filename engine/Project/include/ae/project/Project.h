#pragma once

// audioEngine Project - .aeproj project model (M7.2).
//
// Project is the single source of truth for a plugin/host: identity, format
// targets, build/export config, and (later) the AEUIS. It serializes to/from
// the versioned, diff-friendly .aeproj JSON (M7.1 Json). Load/Save go through
// ae::File; ToJson/FromJson are pure and fully unit-testable.
//
// The on-disk schema is versioned (kCurrentVersion). FromJson accepts older
// versions and runs migration hooks forward to current. Unknown fields are
// ignored (forward-compatible); missing fields take defaults.

#include <ae/core/Json.h>
#include <ae/core/Path.h>
#include <ae/core/Result.h>
#include <ae/core/String.h>
#include <ae/core/Types.h>
#include <ae/plugin/PluginDescription.h>
#include <ae/project/AeuIS.h>

namespace ae {

struct ProjectBuildConfig {
	String format;        // "CMake" (IDE shims generated on export)
	String ideTarget;     // "vs2026" | "xcode" | "none"
	bool headlessBuild = true;
	// Absolute path of this plugin's development folder on the machine: the
	// export bundle root (sources, CMakePresets.json, .code-workspace, builds).
	// Empty = not chosen yet (the Designer asks on first IDE launch).
	String projectFolder;
	// IDE id the project folder is set up for: "vscode" | "vs2026" | "xcode".
	// Empty = no IDE attached yet. Launching a different IDE warns first.
	String activeIde;
	// Default build configuration for IDE builds: "Release" | "Debug".
	// Exported into CMakePresets.json (Ninja CMAKE_BUILD_TYPE, VS build
	// preset "configuration"); the VS multi-config presets also offer both.
	String buildType = "Release";
	// Optional local VST3 SDK root on this machine. When set, exported
	// CMake presets pass it as AE_VST3_SDK_DIR so .vst3 targets build.
	// Empty = no VST3 SDK configured (CLAP-only builds).
	String vst3SdkDir;
	// Optional local AAX SDK root on this machine. When set, exported
	// CMake presets pass it as AE_AAX_SDK_DIR so .aaxplugin targets build.
	// Empty = no AAX SDK configured (AAX skeleton only).
	String aaxSdkDir;
	// Optional local CLAP headers dir on this machine (the directory
	// containing clap/clap.h). When set, exported CMake presets pass it
	// as AE_CLAP_INCLUDE_DIR. Empty = use the vendored CLAP headers
	// copied into the export bundle.
	String clapSdkDir;
	// Optional local AudioUnitSDK root on this machine (macOS builds).
	// When set, exported CMake presets pass it as AE_AU_SDK_DIR so
	// .component targets build on macOS. Empty = AU skeleton only.
	String auSdkDir;
	// Optional local Skia root on this machine (editor rendering).
	// When set, exported CMake presets pass it as AE_SKIA_DIR so the
	// editor uses Skia. Empty = auto-fetch on macOS/Linux, native
	// canvas on Windows (unless AE_SKIA_DIR env var is set).
	String skiaDir;
};

class AE_PROJECT_API Project {
public:
	// Bump when the on-disk schema changes incompatibly; add a migration step.
	static constexpr u32 kCurrentVersion = 1;

	// Identity + formats (reuses the plugin description).
	plugin::PluginDescription description;

	// Build/export configuration.
	ProjectBuildConfig build;

	// Schema version this project was loaded from / will be saved as.
	u32 version = kCurrentVersion;

	// --- serialization (pure) ---
	[[nodiscard]] Json ToJson() const;
	static Result<Project> FromJson(const Json& json);

	// --- file I/O (uses ae::File; not RT-safe) ---
	[[nodiscard]] static Result<Project> Load(const Path& path);
	[[nodiscard]] Result<void> Save(const Path& path) const;

private:
	static Result<void> Migrate(Project& p, u32 fromVersion);
};

} // namespace ae
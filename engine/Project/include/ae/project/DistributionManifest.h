#pragma once

// audioEngine Project - distribution manifest / final packaging (M13).
//
// The packaging gate that ties the whole product loop (§14.10) into one
// shippable unit. It consumes an already-written ExportBundle (M10.2, via
// ExportManifest) plus the plugin's per-format module entry descriptors (M11.4)
// and emits a single top-level `distribution.json` describing:
//   * the plugin identity (name / vendor / bundle id / unique id),
//   * every buildable target format with its bundle name, entry path, entry
//     symbol, and whether a real binary can be produced in this SDK build,
//   * the on-disk bundle artifacts (project file, CMake, IDE shim, asset
//     manifest) and the widget count,
//   * a schema version for forward compatibility.
//
// This is the "ready to ship" summary a build server / CI / the Qt desktop app
// reads to know exactly what was produced and how each format is loaded by a
// host. Pure data in, one JSON file out; UI/setup-thread only, NOT real-time
// safe (uses ae::File). No SDK dependency: format/entry metadata comes from the
// SDK-independent ModuleEntryRegistry, not from real format wrappers.

#include <ae/core/Path.h>
#include <ae/core/Result.h>
#include <ae/core/String.h>
#include <ae/core/Types.h>
#include <ae/project/ExportBundle.h>
#include <ae/project/Project.h>

namespace ae {

// Summary of a written distribution manifest.
struct DistributionManifest {
	Path manifestFile;        // <outputDir>/distribution.json
	Path outputDir;
	u32 formatCount = 0;      // number of packaged formats
	u32 buildableCount = 0;   // formats with a real binary buildable here
	u32 widgetCount = 0;      // from the export bundle
};

// Final packaging: roll an export bundle + module entry metadata into one
// top-level distribution manifest. Writes <outputDir>/distribution.json.
class AE_PROJECT_API DistributionPackager {
public:
	// Pack an already-exported bundle. `export` is the manifest returned by
	// ExportBundle::Export; `project` supplies the plugin identity/formats.
	// `osName`/`arch` select the target platform for entry descriptors
	// (e.g. "win"/"x86_64"). On success writes distribution.json and returns
	// its summary; on failure writes nothing and returns the first Error.
	[[nodiscard]] static Result<DistributionManifest> Pack(
		const ExportManifest& exported,
		const Project& project,
		const char* osName,
		const char* arch);

	// Build the distribution JSON document (without writing it). Exposed so
	// tests and the Designer can inspect the manifest in-memory.
	[[nodiscard]] static Result<Json> BuildManifest(
		const ExportManifest& exported,
		const Project& project,
		const char* osName,
		const char* arch);

	// The distribution manifest schema version.
	static constexpr u32 kVersion = 1;
};

} // namespace ae
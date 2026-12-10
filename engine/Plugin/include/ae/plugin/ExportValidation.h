#pragma once

// audioEngine Plugin - export-readiness validation.
//
// ValidateExport walks a PluginDescription + its processors' parameters and
// reports whether the plugin is ready to be packaged/exported as a bundle. This
// is the gate the build pipeline (M6.2 ae_add_plugin) and the Designer call
// before emitting a .vst3/.clap/.component: it catches missing identity,
// unprintable ids, zero outputs, and malformed parameters early, with a
// human-readable reason instead of a broken bundle at load time.
//
// Pure, allocation-light, UI/setup-thread only. No SDK dependency.

#include <ae/core/Export.h>
#include <ae/core/String.h>
#include <ae/core/Types.h>
#include <ae/plugin/PluginDescription.h>
#include <ae/plugin/PluginParameter.h>

#include <vector>

namespace ae::plugin {

enum class ExportIssue : u32 {
	None = 0,
	MissingName,        // empty plugin name
	MissingVendor,      // empty vendor
	MissingBundleId,    // empty bundle id
	BadUniqueId,        // uniqueId not exactly 4 chars
	NoFormats,          // formats == None
	NoOutputs,          // numOutputs == 0
	NoParameters,       // a processor was given but exposes zero parameters
	EmptyParameterName, // a parameter has an empty name
	BadParameterRange,  // parameter min >= max
	BadParameterDefault,// default outside [0,1]
	BadManufacturerCode,// manufacturerCode set but not exactly 4 chars
	BadPluginCode,      // uniqueId (plugin code) not exactly 4 chars when AU/AAX
	BadBundleId,        // bundleId not reverse-DNS shaped (needs a dot, clean segments)
	BadVersion,         // version not X.Y.Z semver
	MissingAuSubtype,   // AU targeted but auSubtype empty
	BadAuSubtype,       // auSubtype not exactly 4 printable chars
	MissingAaxId,       // AAX targeted but numeric manufacturer/product ids unset
	MixedVst3Primary,   // both Fx and Instrument VST3 categories selected
	LayoutMismatch,     // channelLayout channel count != numOutputs
	BadEmail,           // email set but contains no '@'
	BadWebsite,         // website set but contains no '.'
	BadLv2Uri,          // lv2Uri set but not http(s):// or urn:
	MissingTeamId,      // AU targeted but Apple Team ID empty
	SynthAuTypeMismatch,// synth plugin with kAudioUnitType_Effect
};

struct AE_PLUGIN_API ExportReport {
	bool ok = true;             // true when no issues were found
	std::vector<ExportIssue> issues;

	[[nodiscard]] bool IsOk() const noexcept { return ok && issues.empty(); }
};

// Validate a description alone (identity + format + io). Does not require a
// processor; use the overload below to also validate parameters.
[[nodiscard]] AE_PLUGIN_API ExportReport ValidateExport(const PluginDescription& desc) noexcept;

// Validate a description plus a parameter list (e.g. from a processor). An
// empty `params` with `expectParameters == true` yields NoParameters.
[[nodiscard]] AE_PLUGIN_API ExportReport ValidateExport(const PluginDescription& desc,
												  const std::vector<PluginParameter>& params,
												  bool expectParameters = true) noexcept;

// Human-readable name for an issue (for logging / Designer UI).
[[nodiscard]] AE_PLUGIN_API const char* ToString(ExportIssue issue) noexcept;

} // namespace ae::plugin
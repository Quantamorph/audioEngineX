#pragma once

// audioEngine Plugin - structured plugin metadata export.
//
// PluginMetadataJson turns a PluginDescription's extended developer metadata
// (version, description, company/copyright/website/email, manufacturer code,
// AU export prefix + main type, VST3/AAX categories, LV2 URI, synth/MIDI flags,
// channel counts) into a stable, pretty-printed JSON object.
//
// This is the "real" consumer of the Designer's Plugin Setup fields: the export
// bundle writes it to plugin-metadata.json and the generated CMake forwards it
// to the packaging step, so the values a developer enters actually reach the
// build instead of being inert form state.
//
// Pure, allocation-light, UI/setup-thread only. No SDK dependency.

#include <ae/core/Export.h>
#include <ae/core/String.h>
#include <ae/plugin/PluginDescription.h>

namespace ae::plugin {

// Serialize the extended metadata to a pretty JSON object string. Category
// lists (comma-separated in the description) are normalized to a clean
// ", "-joined form. Returns a stable, diff-friendly string.
[[nodiscard]] AE_PLUGIN_API String PluginMetadataJson(
	const PluginDescription& d) noexcept;

// Convert the flat comma-separated VST3 category selection into hierarchical
// VST3 category paths (e.g. "Fx|EQ", "Instrument|Synth"), joined by separator.
// The primary category is Instrument if selected, else Fx, else Analyzer,
// else Fx; every other selected category becomes a sub-path under it.
[[nodiscard]] AE_PLUGIN_API String Vst3CategoryPaths(
	const PluginDescription& d, const char* separator) noexcept;

} // namespace ae::plugin
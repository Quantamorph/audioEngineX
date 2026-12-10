#pragma once

// audioEngine Plugin - format adapter registry (M11.1).
//
// Maps a PluginFormat (VST3/AU/AAX/CLAP/Standalone) to its on-disk BundleKind
// and whether the SDK needed to build a real binary for it is available in this
// build. This is the SDK-independent core of the build/export tooling: the
// generated project skeleton and the Designer query it to decide what can be
// packaged for real vs. emitted as a skeleton.
//
// Availability is driven by the optional-SDK seam: only VST3 has a wired SDK
// (AE_PLUGIN_HAS_VST3); the rest report not-yet-available but still describe
// their bundle layout, so the pipeline stays green and testable without any SDK.
// Pure, allocation-light, UI/setup-thread only.

#include <ae/core/Export.h>
#include <ae/core/String.h>
#include <ae/core/Types.h>
#include <ae/plugin/Bundle.h>
#include <ae/plugin/PluginDescription.h>

#include <vector>

namespace ae::plugin {

// One format adapter: how a PluginFormat is packaged and whether it can be
// built for real in this SDK build.
struct AE_PLUGIN_API FormatAdapter {
	PluginFormat format = PluginFormat::None;
	BundleKind bundle = BundleKind::Vst3;
	const char* name = "";      // short display name, e.g. "VST3"
	bool sdkAvailable = false;  // true when a real binary can be produced
};

class AE_PLUGIN_API FormatAdapterRegistry {
public:
	// All known adapters, in a stable order (VST3, AU, AAX, CLAP, Standalone).
	[[nodiscard]] static const std::vector<FormatAdapter>& All() noexcept;

	// Look up the adapter for a single format (nullptr if None/unknown).
	[[nodiscard]] static const FormatAdapter* Find(PluginFormat f) noexcept;

	// True when a real binary can be built for this format in this SDK build.
	[[nodiscard]] static bool IsBuildable(PluginFormat f) noexcept;

	// Compute the bundle file name for a plugin + format, e.g. "Gain.vst3"
	// or "Gain.component". Returns empty for PluginFormat::None.
	[[nodiscard]] static String BundleName(const String& pluginName,
										   PluginFormat f) noexcept;

	// The BundleKind for a format (Vst3 for None, as a harmless default).
	[[nodiscard]] static BundleKind BundleKindFor(PluginFormat f) noexcept;
};

} // namespace ae::plugin
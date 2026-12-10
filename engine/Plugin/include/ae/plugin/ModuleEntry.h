#pragma once

// audioEngine Plugin - uniform module entry descriptor (all formats).
//
// Every packaged plugin binary, regardless of format, exposes a well-known entry
// symbol a host resolves after loading the bundle. The conventions differ per
// format:
//   VST3:  GetPluginFactory        (returns IPluginFactory*)
//   CLAP:  clap_entry              (returns const clap_plugin_entry*)
//   AU:    (no exported symbol; host instantiates via the Component Manager /
//          bundle's type+subtype in Info.plist)
//   AAX:   Get wax / CreateEffect  (host uses the AAX SDK entry)
//   Standalone: the executable itself (no symbol; launched as a process)
//
// ModuleEntry is the SDK-INDEPENDENT description of that surface: bundle name,
// entry path, entry symbol (empty when the format has none), and whether a real
// binary can be built in this SDK build (mirrors FormatAdapterRegistry). The
// build pipeline (AEPlugin.cmake) and the Designer read this to know what symbol
// to expect - or that the format is launched/referenced rather than symbol-
// resolved - in a packaged binary. No SDK headers appear here; the formats with
// a wired SDK keep their real entry isolated in src behind AE_*_HAS_* seams.
//
// Pure value type; no allocation beyond the strings it holds. UI/setup-thread.

#include <ae/core/Export.h>
#include <ae/core/String.h>
#include <ae/core/Types.h>
#include <ae/plugin/Bundle.h>
#include <ae/plugin/PluginDescription.h>
#include <ae/plugin/Vst3Module.h>

#include <vector>

namespace ae::plugin {

// Uniform entry descriptor for any plugin format.
struct AE_PLUGIN_API ModuleEntry {
	PluginFormat format = PluginFormat::None;
	String bundleName;   // e.g. "Gain.vst3", "Gain.component"
	String entryPath;    // loadable binary path inside the bundle (may be empty)
	String entrySymbol;  // exported symbol, or empty when the format has none
	bool buildable = false; // true when a real binary can be produced here

	// True when a host resolves this format by a named exported symbol (as
	// opposed to launching a process or using the Component Manager).
	[[nodiscard]] bool HasEntrySymbol() const noexcept {
		return !entrySymbol.Empty();
	}
};

class AE_PLUGIN_API ModuleEntryRegistry {
public:
	// The canonical exported entry symbol for a format, or "" when the format
	// has none (AudioUnit, Standalone).
	[[nodiscard]] static const char* EntrySymbolFor(PluginFormat f) noexcept;

	// Build the uniform entry descriptor for a plugin + format on a given OS/arch.
	// Returns a descriptor with format==None for an unknown/None format.
	[[nodiscard]] static ModuleEntry For(const PluginDescription& d,
										 PluginFormat f,
										 const char* osName,
										 const char* arch) noexcept;

	// Convenience: entry descriptors for every format the plugin declares,
	// in the stable FormatAdapterRegistry order. UI/setup-thread; allocates.
	[[nodiscard]] static std::vector<ModuleEntry> ForAllFormats(
		const PluginDescription& d,
		const char* osName,
		const char* arch) noexcept;
};

} // namespace ae::plugin
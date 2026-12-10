#pragma once

// audioEngine Plugin - bundle layout description.
//
// A "bundle" is the on-disk container a host loads a plugin from. Layouts
// differ per OS/format:
//   VST3 (Win):   <name>.vst3/  (dir with Contents/x86_64-win/<name>.vst3)
//   VST3 (mac):   <name>.vst3/Contents/MacOS/<name>
//   CLAP (Win):   <name>.clap  (single dll)
//   AU (mac):     <name>.component/Contents/MacOS/<name>
//
// BundleLayout is the SDK-independent description the build pipeline fills in
// and the Designer shows. Pure value type; no allocation beyond strings.

#include <ae/core/String.h>
#include <ae/core/Types.h>
#include <ae/plugin/PluginDescription.h>

namespace ae::plugin {

enum class BundleKind : u8 { Vst3, Clap, AudioUnit, Aax, Standalone };

struct AE_PLUGIN_API BundleLayout {
	BundleKind kind = BundleKind::Vst3;
	String bundleName;     // e.g. "Gain.vst3"
	String entryPath;      // relative path to the loadable binary inside bundle
	String outputDir;      // where the bundle is written

	// Build the layout for a plugin + format on a given OS.
	// osName: "win" | "mac" | "linux". arch: "x86_64" | "arm64".
	[[nodiscard]] static BundleLayout For(const PluginDescription& d,
										  BundleKind kind,
										  const char* osName,
										  const char* arch) noexcept;
};

} // namespace ae::plugin
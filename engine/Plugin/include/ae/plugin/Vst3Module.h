#pragma once

// audioEngine Plugin - VST3 module entry descriptor.
//
// A loadable VST3 binary exposes exactly one C entry point, GetPluginFactory,
// which a host resolves via the bundle's entry path (see BundleLayout). The
// descriptor below is the SDK-INDEPENDENT description of that module: the
// exported symbol name, the C-ABI return type tag, and the bundle entry path a
// host dlopen/LoadLibrary's. The build pipeline (AEPlugin.cmake) and the
// Designer read this to know what symbol to expect in a packaged binary.
//
// The real SDK-backed factory (aevst3_get_plugin_factory) is compiled only when
// AE_PLUGIN_HAS_VST3 is defined; without the SDK this stays a pure descriptor
// so the whole plugin model is testable with no VST3 headers present. The SDK
// types (IPluginFactory) never appear in public headers - the getter returns an
// opaque void* the host casts back, exactly as the VST3 ABI requires.

#include <ae/core/Export.h>
#include <ae/core/String.h>
#include <ae/core/Types.h>
#include <ae/plugin/Bundle.h>
#include <ae/plugin/PluginDescription.h>

namespace ae::plugin {

// The canonical VST3 entry-point symbol every VST3 binary exports.
inline constexpr const char* kVst3EntrySymbol = "GetPluginFactory";

// SDK-independent description of a packaged VST3 module.
struct AE_PLUGIN_API Vst3Module {
	String bundleName;   // e.g. "Gain.vst3"
	String entryPath;    // e.g. "Contents/x86_64-win/Gain.vst3"
	String entrySymbol;  // always "GetPluginFactory"

	// Build the module descriptor for a plugin on a given OS/arch. Mirrors
	// BundleLayout::For(BundleKind::Vst3) so the two never disagree.
	[[nodiscard]] static Vst3Module For(const PluginDescription& d,
										const char* osName,
										const char* arch) noexcept;
};

// True when the VST3 SDK is available at build time (see Vst3Wrapper.h).
[[nodiscard]] AE_PLUGIN_API bool CanBuildVst3() noexcept;

// The exported C entry point a VST3 host resolves. Returns an opaque
// IPluginFactory* (cast to void* to keep SDK headers out of this signature), or
// nullptr when the module is built without the SDK. The host casts it back and
// follows the VST3 factory ABI. Compiled to the real factory only under
// AE_PLUGIN_HAS_VST3; otherwise a stub returning nullptr.
#if defined(_WIN32)
#	define AE_VST3_EXPORT __declspec(dllexport)
#else
#	define AE_VST3_EXPORT __attribute__((visibility("default")))
#endif
extern "C" AE_VST3_EXPORT void* aevst3_get_plugin_factory() noexcept;

} // namespace ae::plugin
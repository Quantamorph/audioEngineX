#pragma once

// audioEngine Plugin - plugin identity & format description.
//
// PluginDescription is the SDK-independent metadata that identifies a plugin
// and the formats it should be exported as. It is the bridge between a
// .aeproj and the format wrappers (VST3/AU/AAX/CLAP). Plain value type; no
// allocation beyond the strings it holds. UI/setup-thread only.

#include <ae/core/String.h>
#include <ae/core/Types.h>

#include <string>

namespace ae::plugin {

enum class PluginFormat : u32 {
	None = 0,
	Vst3 = 1u << 0,
	AudioUnit = 1u << 1,
	Aax = 1u << 2,
	Clap = 1u << 3,
	Standalone = 1u << 4,
};

constexpr PluginFormat operator|(PluginFormat a, PluginFormat b) noexcept {
	return static_cast<PluginFormat>(static_cast<u32>(a) | static_cast<u32>(b));
}
constexpr PluginFormat operator&(PluginFormat a, PluginFormat b) noexcept {
	return static_cast<PluginFormat>(static_cast<u32>(a) & static_cast<u32>(b));
}

struct PluginDescription {
	String name;
	String vendor;
	String version = "1.0.0";
	String bundleId;        // e.g. com.vendor.plugin
	String uniqueId;        // 4-char plugin id (legacy formats)

	PluginFormat formats = PluginFormat::Vst3 | PluginFormat::Clap;

	u32 numInputs = 2;
	u32 numOutputs = 2;

	// --- extended plugin-developer metadata (Projucer-style) ---
	String copyright;           // e.g. "atixUniverse All Rights Reserved"
	String website;             // e.g. "atixUniverse.com"
	String email;               // e.g. "atix@atixUniverse.com"
	String pluginDescription;   // human-readable summary shown in DAWs
	String manufacturerCode;    // 4-char manufacturer id (legacy formats)
	String auExportPrefix;      // e.g. "_432HzMASTER" (AU/Safari export prefix)
	String auMainType = "kAudioUnitType_Effect";
	String auSubtype;           // 4-char AU subtype code (AU type/manuf/subtype triple)
	u32 aaxManufacturerId = 0;  // numeric AAX manufacturer id (0 = unset)
	u32 aaxProductId = 0;       // numeric AAX product id (0 = unset)
	String vst3Category = "Fx"; // comma-separated, e.g. "Fx, EQ, Mastering"
	String aaxCategory = "Effect"; // comma-separated, e.g. "Effect, EQ"
	String lv2Uri;              // e.g. "https://vendor.com/plugins/myplugin"

	bool isSynth = false;       // plugin generates sound (no audio input)
	bool midiInput = false;
	bool midiOutput = false;
	u32 midiInputs = 0;         // MIDI input port count (0 = none)
	u32 midiOutputs = 0;        // MIDI output port count (0 = none)

	String channelLayout = "Stereo"; // Mono/Stereo/2.1/5.0/5.1/7.1/7.1.4 (vs numOutputs)
	u32 latencySamples = 0;     // reported processing latency (0 = none)
	u32 tailSamples = 0;        // reverb/delay tail length (0 = none)
	String clapFeatures;        // comma-separated CLAP features, e.g. "audio-effect, synth"
	String teamId;              // Apple Developer Team ID (required for signed AU)
	String minMacOs;            // minimum macOS version, e.g. "10.15"
	String minWindows;          // minimum Windows version, e.g. "10"
	bool supportsPresets = false;

	[[nodiscard]] bool HasFormat(PluginFormat f) const noexcept {
		return (formats & f) == f && f != PluginFormat::None;
	}
};

// Deterministic AAX id derivation (FNV-1a over the seed, masked to a
// positive 31-bit value, never zero). Used to auto-fill unset AAX
// manufacturer/product ids from the vendor and product names so projects
// created before AAX support (ids saved as 0) still export. For commercial
// release, replace the derived values with the registered Avid IDs.
u32 DeriveAaxId(const std::string& seed);

// 4-char AU subtype derived from the product name: the first 4 alphanumeric
// characters, right-padded with '0' when the name is shorter.
String DeriveAuSubtype(const String& name);

// Fills unset identity codes in place: zero AAX manufacturer/product ids get
// derived values and an empty AU subtype gets the name-derived code.
// Explicitly set values are kept unchanged.
void EnsureDerivedIds(PluginDescription& desc);

} // namespace ae::plugin
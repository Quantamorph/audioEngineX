// audioEngine Plugin - compiled source anchor.
//
// Header-only plugin model; a real library target keeps the static/shared
// export machinery uniform. The VST3 wrapper entry point is compiled here and
// flips to the real SDK when AE_PLUGIN_HAS_VST3 is defined.

#include <ae/plugin/Plugin.h>
#include <ae/plugin/ExportValidation.h>
#include <ae/plugin/PluginRegistry.h>
#include <ae/plugin/FormatAdapterRegistry.h>
#include <ae/plugin/Vst3Module.h>
#include <ae/plugin/ModuleEntry.h>

#include <cctype>
#include <sstream>
#include <string>

namespace ae::plugin {

bool CanBuildVst3() noexcept {
#if defined(AE_PLUGIN_HAS_VST3)
	// Real VST3 factory/controller/processor compiled when AE_VST3_SDK_DIR set.
	return true;
#else
	return false;
#endif
}

BundleLayout BundleLayout::For(const PluginDescription& d,
							   BundleKind kind,
							   const char* osName,
							   const char* arch) noexcept {
	BundleLayout b;
	b.kind = kind;
	const bool isMac = osName && (osName[0] == 'm' || osName[0] == 'M');

	switch (kind) {
		case BundleKind::Vst3:
			b.bundleName = String(d.name.Std() + ".vst3");
			if (isMac)
				b.entryPath = String("Contents/MacOS/" + d.name.Std());
			else
				b.entryPath = String("Contents/" + std::string(arch ? arch : "x86_64") +
									 "-win/" + d.name.Std() + ".vst3");
			break;
		case BundleKind::Clap:
			b.bundleName = String(d.name.Std() + ".clap");
			b.entryPath = b.bundleName;
			break;
		case BundleKind::AudioUnit:
			b.bundleName = String(d.name.Std() + ".component");
			b.entryPath = String("Contents/MacOS/" + d.name.Std());
			break;
		case BundleKind::Aax:
			b.bundleName = String(d.name.Std() + ".aaxplugin");
			b.entryPath = String("Contents/MacOS/" + d.name.Std());
			break;
		case BundleKind::Standalone:
			b.bundleName = isMac ? String(d.name.Std() + ".app")
								 : String(d.name.Std());
			b.entryPath = b.bundleName;
			break;
	}
	return b;
}

// --- Vst3Module ---

Vst3Module Vst3Module::For(const PluginDescription& d,
						   const char* osName,
						   const char* arch) noexcept {
	BundleLayout b = BundleLayout::For(d, BundleKind::Vst3, osName, arch);
	Vst3Module m;
	m.bundleName = b.bundleName;
	m.entryPath = b.entryPath;
	m.entrySymbol = String(kVst3EntrySymbol);
	return m;
}

// The exported VST3 entry point. With the SDK configured this would resolve and
// return the real IPluginFactory*; without it the module is skeleton-only and
// returns nullptr. The SDK call is isolated here (never in a public header).
extern "C" AE_VST3_EXPORT void* aevst3_get_plugin_factory() noexcept {
#if defined(AE_PLUGIN_HAS_VST3)
	// Real VST3 factory construction lives here when AE_VST3_SDK_DIR is set.
	// Returning nullptr until the SDK factory is wired keeps the ABI stable.
	return nullptr;
#else
	return nullptr;
#endif
}

// --- ModuleEntryRegistry ---

const char* ModuleEntryRegistry::EntrySymbolFor(PluginFormat f) noexcept {
	switch (f) {
		case PluginFormat::Vst3: return kVst3EntrySymbol;   // "GetPluginFactory"
		case PluginFormat::Clap: return "clap_entry";
		case PluginFormat::Aax:  return "CreateEffect";
		case PluginFormat::AudioUnit: return "";
		case PluginFormat::Standalone: return "";
		case PluginFormat::None: return "";
	}
	return "";
}

ModuleEntry ModuleEntryRegistry::For(const PluginDescription& d,
									 PluginFormat f,
									 const char* osName,
									 const char* arch) noexcept {
	ModuleEntry e;
	e.format = f;
	if (f == PluginFormat::None) return e;

	const FormatAdapter* a = FormatAdapterRegistry::Find(f);
	const BundleKind kind = a ? a->bundle : BundleKind::Vst3;
	const BundleLayout b = BundleLayout::For(d, kind, osName, arch);

	e.bundleName = b.bundleName;
	e.entryPath = b.entryPath;
	e.entrySymbol = String(EntrySymbolFor(f));
	e.buildable = a ? a->sdkAvailable : false;
	return e;
}

std::vector<ModuleEntry> ModuleEntryRegistry::ForAllFormats(
	const PluginDescription& d,
	const char* osName,
	const char* arch) noexcept {
	std::vector<ModuleEntry> out;
	for (const FormatAdapter& a : FormatAdapterRegistry::All()) {
		if (d.HasFormat(a.format))
			out.push_back(For(d, a.format, osName, arch));
	}
	return out;
}

// --- PluginRegistry ---

bool PluginRegistry::Register(PluginDescription desc, PluginFactory factory) noexcept {
	if (factory == nullptr) return false;
	for (const auto& e : plugins_) {
		if (e.desc.uniqueId == desc.uniqueId) return false;
	}
	Entry entry;
	entry.desc = static_cast<PluginDescription&&>(desc);
	entry.factory = static_cast<PluginFactory&&>(factory);
	plugins_.push_back(static_cast<Entry&&>(entry));
	return true;
}

const PluginDescription* PluginRegistry::DescriptionAt(i32 index) const noexcept {
	if (index < 0 || index >= NumPlugins()) return nullptr;
	return &plugins_[static_cast<usize>(index)].desc;
}

const PluginDescription* PluginRegistry::FindById(const String& uniqueId) const noexcept {
	for (const auto& e : plugins_) {
		if (e.desc.uniqueId == uniqueId) return &e.desc;
	}
	return nullptr;
}

std::unique_ptr<IPluginProcessor> PluginRegistry::CreateAt(i32 index) noexcept {
	if (index < 0 || index >= NumPlugins()) return nullptr;
	const auto& f = plugins_[static_cast<usize>(index)].factory;
	return f ? f() : nullptr;
}

std::unique_ptr<IPluginProcessor> PluginRegistry::CreateById(const String& uniqueId) noexcept {
	for (const auto& e : plugins_) {
		if (e.desc.uniqueId == uniqueId)
			return e.factory ? e.factory() : nullptr;
	}
	return nullptr;
}

// --- ExportValidation ---

static void AddIssue(ExportReport& r, ExportIssue issue) noexcept {
	r.issues.push_back(issue);
}

// Exactly 4 printable ASCII chars (OSType-style codes: uniqueId, manufacturer
// code, AU subtype).
static bool IsOsType(const String& s) noexcept {
	if (s.Size() != 4) return false;
	for (char c : s.Std())
		if (c < 0x20 || c > 0x7E) return false;
	return true;
}

// Strict X.Y.Z numeric semver.
static bool IsSemver(const String& s) noexcept {
	const std::string v = s.Std();
	int parts = 0;
	size_t start = 0;
	while (start <= v.size()) {
		const size_t dot = v.find('.', start);
		const std::string part =
			v.substr(start, dot == std::string::npos ? std::string::npos : dot - start);
		if (part.empty()) return false;
		for (char c : part)
			if (c < '0' || c > '9') return false;
		++parts;
		if (dot == std::string::npos) break;
		start = dot + 1;
	}
	return parts == 3;
}

// Reverse-DNS bundle id: at least one dot, clean [A-Za-z0-9-] segments.
static bool IsBundleId(const String& s) noexcept {
	const std::string v = s.Std();
	if (v.find('.') == std::string::npos) return false;
	if (v.front() == '.' || v.back() == '.') return false;
	if (v.find("..") != std::string::npos) return false;
	for (char c : v) {
		const bool ok = (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
						(c >= '0' && c <= '9') || c == '-' || c == '.';
		if (!ok) return false;
	}
	return true;
}

static bool CategoryHas(const String& csv, const char* name) noexcept {
	std::string v = csv.Std();
	std::string want = name;
	for (char& c : v) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
	for (char& c : want) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
	std::stringstream ss(v);
	std::string tok;
	while (std::getline(ss, tok, ',')) {
		const size_t b = tok.find_first_not_of(" \t");
		if (b == std::string::npos) continue;
		const size_t e = tok.find_last_not_of(" \t");
		if (tok.substr(b, e - b + 1) == want) return true;
	}
	return false;
}

// Channel count for a named layout (0 = unknown layout, not checked).
static int LayoutChannels(const String& layout) noexcept {
	const std::string v = layout.Std();
	if (v == "Mono") return 1;
	if (v == "Stereo") return 2;
	if (v == "2.1") return 3;
	if (v == "5.0") return 5;
	if (v == "5.1") return 6;
	if (v == "7.1") return 8;
	if (v == "7.1.4") return 12;
	return 0;
}

u32 DeriveAaxId(const std::string& seed) {
	u32 h = 2166136261u; // FNV-1a offset basis
	for (unsigned char c : seed) {
		h ^= c;
		h *= 16777619u; // FNV prime
	}
	h &= 0x7fffffffu; // stay positive so the id fits a signed int
	return h == 0 ? 1u : h;
}

String DeriveAuSubtype(const String& name) {
	std::string s;
	for (char c : name.Std()) {
		if (std::isalnum(static_cast<unsigned char>(c))) s += c;
		if (s.size() == 4) break;
	}
	while (s.size() < 4) s += '0';
	return String(s);
}

void EnsureDerivedIds(PluginDescription& desc) {
	if (desc.aaxManufacturerId == 0)
		desc.aaxManufacturerId = DeriveAaxId(desc.vendor.Std());
	if (desc.aaxProductId == 0)
		desc.aaxProductId =
			DeriveAaxId(desc.vendor.Std() + "/" + desc.name.Std());
	if (desc.auSubtype.Empty())
		desc.auSubtype = DeriveAuSubtype(desc.name);
}

ExportReport ValidateExport(const PluginDescription& desc) noexcept {
	ExportReport r;
	if (desc.name.Empty()) AddIssue(r, ExportIssue::MissingName);
	if (desc.vendor.Empty()) AddIssue(r, ExportIssue::MissingVendor);
	if (desc.bundleId.Empty()) AddIssue(r, ExportIssue::MissingBundleId);
	else if (!IsBundleId(desc.bundleId)) AddIssue(r, ExportIssue::BadBundleId);
	if (!desc.version.Empty() && !IsSemver(desc.version))
		AddIssue(r, ExportIssue::BadVersion);
	if (!IsOsType(desc.uniqueId)) AddIssue(r, ExportIssue::BadUniqueId);
	if (desc.formats == PluginFormat::None) AddIssue(r, ExportIssue::NoFormats);
	if (desc.numOutputs == 0) AddIssue(r, ExportIssue::NoOutputs);
	if (!desc.manufacturerCode.Empty() && !IsOsType(desc.manufacturerCode))
		AddIssue(r, ExportIssue::BadManufacturerCode);
	// AU/AAX identify the plugin by a 4-char plugin code (uniqueId); flag a
	// malformed one only when those formats are actually targeted.
	const bool needsPluginCode =
		desc.HasFormat(PluginFormat::AudioUnit) || desc.HasFormat(PluginFormat::Aax);
	if (needsPluginCode && !IsOsType(desc.uniqueId))
		AddIssue(r, ExportIssue::BadPluginCode);
	if (desc.HasFormat(PluginFormat::AudioUnit)) {
		if (desc.auSubtype.Empty()) AddIssue(r, ExportIssue::MissingAuSubtype);
		else if (!IsOsType(desc.auSubtype)) AddIssue(r, ExportIssue::BadAuSubtype);
		if (desc.teamId.Empty()) AddIssue(r, ExportIssue::MissingTeamId);
		if (desc.isSynth && desc.auMainType.Std() == "kAudioUnitType_Effect")
			AddIssue(r, ExportIssue::SynthAuTypeMismatch);
	}
	if (desc.HasFormat(PluginFormat::Aax) &&
		(desc.aaxManufacturerId == 0 || desc.aaxProductId == 0))
		AddIssue(r, ExportIssue::MissingAaxId);
	if (CategoryHas(desc.vst3Category, "Fx") &&
		CategoryHas(desc.vst3Category, "Instrument"))
		AddIssue(r, ExportIssue::MixedVst3Primary);
	const int layoutCh = LayoutChannels(desc.channelLayout);
	if (layoutCh > 0 && static_cast<u32>(layoutCh) != desc.numOutputs)
		AddIssue(r, ExportIssue::LayoutMismatch);
	if (!desc.email.Empty() && desc.email.Std().find('@') == std::string::npos)
		AddIssue(r, ExportIssue::BadEmail);
	if (!desc.website.Empty() && desc.website.Std().find('.') == std::string::npos)
		AddIssue(r, ExportIssue::BadWebsite);
	if (!desc.lv2Uri.Empty()) {
		const std::string u = desc.lv2Uri.Std();
		if (u.rfind("http://", 0) != 0 && u.rfind("https://", 0) != 0 &&
			u.rfind("urn:", 0) != 0)
			AddIssue(r, ExportIssue::BadLv2Uri);
	}
	r.ok = r.issues.empty();
	return r;
}

ExportReport ValidateExport(const PluginDescription& desc,
							const std::vector<PluginParameter>& params,
							bool expectParameters) noexcept {
	ExportReport r = ValidateExport(desc);
	if (expectParameters && params.empty()) {
		AddIssue(r, ExportIssue::NoParameters);
	}
	for (const auto& p : params) {
		if (p.name.Empty()) AddIssue(r, ExportIssue::EmptyParameterName);
		if (p.minValue >= p.maxValue) AddIssue(r, ExportIssue::BadParameterRange);
		if (p.defaultValue < 0.0f || p.defaultValue > 1.0f)
			AddIssue(r, ExportIssue::BadParameterDefault);
	}
	r.ok = r.issues.empty();
	return r;
}

const char* ToString(ExportIssue issue) noexcept {
	switch (issue) {
		case ExportIssue::None: return "None";
		case ExportIssue::MissingName: return "MissingName";
		case ExportIssue::MissingVendor: return "MissingVendor";
		case ExportIssue::MissingBundleId: return "MissingBundleId";
		case ExportIssue::BadUniqueId: return "BadUniqueId";
		case ExportIssue::NoFormats: return "NoFormats";
		case ExportIssue::NoOutputs: return "NoOutputs";
		case ExportIssue::NoParameters: return "NoParameters";
		case ExportIssue::EmptyParameterName: return "EmptyParameterName";
		case ExportIssue::BadParameterRange: return "BadParameterRange";
		case ExportIssue::BadParameterDefault: return "BadParameterDefault";
		case ExportIssue::BadManufacturerCode: return "BadManufacturerCode";
		case ExportIssue::BadPluginCode: return "BadPluginCode";
		case ExportIssue::BadBundleId: return "BadBundleId (use reverse-DNS like com.vendor.plugin)";
		case ExportIssue::BadVersion: return "BadVersion (use X.Y.Z, e.g. 1.0.0)";
		case ExportIssue::MissingAuSubtype: return "MissingAuSubtype (AU needs a 4-char subtype)";
		case ExportIssue::BadAuSubtype: return "BadAuSubtype (exactly 4 printable chars)";
		case ExportIssue::MissingAaxId: return "MissingAaxId (AAX needs numeric manufacturer/product ids)";
		case ExportIssue::MixedVst3Primary: return "MixedVst3Primary (pick Fx or Instrument, not both)";
		case ExportIssue::LayoutMismatch: return "LayoutMismatch (layout channels != audio outputs)";
		case ExportIssue::BadEmail: return "BadEmail (missing '@')";
		case ExportIssue::BadWebsite: return "BadWebsite (missing '.')";
		case ExportIssue::BadLv2Uri: return "BadLv2Uri (must start http://, https:// or urn:)";
		case ExportIssue::MissingTeamId: return "MissingTeamId (AU needs an Apple Team ID)";
		case ExportIssue::SynthAuTypeMismatch: return "SynthAuTypeMismatch (synth AU type should be Generator)";
	}
	return "Unknown";
}

// --- FormatAdapterRegistry ---

const std::vector<FormatAdapter>& FormatAdapterRegistry::All() noexcept {
	static const std::vector<FormatAdapter> kAll = {
		{ PluginFormat::Vst3,       BundleKind::Vst3,       "VST3",       CanBuildVst3() },
		{ PluginFormat::AudioUnit,  BundleKind::AudioUnit,  "AudioUnit",  false },
		{ PluginFormat::Aax,        BundleKind::Aax,        "AAX",        false },
		{ PluginFormat::Clap,       BundleKind::Clap,       "CLAP",       false },
		{ PluginFormat::Standalone, BundleKind::Standalone, "Standalone", false },
	};
	return kAll;
}

const FormatAdapter* FormatAdapterRegistry::Find(PluginFormat f) noexcept {
	if (f == PluginFormat::None) return nullptr;
	for (const FormatAdapter& a : All())
		if (a.format == f) return &a;
	return nullptr;
}

bool FormatAdapterRegistry::IsBuildable(PluginFormat f) noexcept {
	const FormatAdapter* a = Find(f);
	return a && a->sdkAvailable;
}

BundleKind FormatAdapterRegistry::BundleKindFor(PluginFormat f) noexcept {
	const FormatAdapter* a = Find(f);
	return a ? a->bundle : BundleKind::Vst3;
}

String FormatAdapterRegistry::BundleName(const String& pluginName,
										 PluginFormat f) noexcept {
	const FormatAdapter* a = Find(f);
	if (!a) return String();
	PluginDescription d;
	d.name = pluginName;
	return BundleLayout::For(d, a->bundle, "win", "x86_64").bundleName;
}

} // namespace ae::plugin
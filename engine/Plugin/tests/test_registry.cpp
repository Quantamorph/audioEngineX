// M6.3 tests - plugin registry (factory/enumeration) + export validation.
#include <ae/plugin/Plugin.h>

#include <cstdio>
#include <string>

using namespace ae;

namespace {

int g_failures = 0;

void Check(bool cond, const char* what) {
	if (!cond) {
		std::printf("FAIL: %s\n", what);
		++g_failures;
	}
}

std::unique_ptr<plugin::IPluginProcessor> MakeGain() {
	return std::make_unique<plugin::GainPlugin>();
}

void TestRegistry() {
	plugin::PluginRegistry reg;
	Check(reg.NumPlugins() == 0, "empty registry");

	plugin::PluginDescription d;
	d.name = "Gain";
	d.vendor = "audioEngine";
	d.bundleId = "com.audioengine.gain";
	d.uniqueId = "AeGn";

	Check(reg.Register(d, MakeGain), "register gain");
	Check(reg.NumPlugins() == 1, "one plugin");

	// Duplicate uniqueId rejected.
	Check(!reg.Register(d, MakeGain), "duplicate id rejected");
	Check(reg.NumPlugins() == 1, "still one plugin");

	// Enumeration.
	const plugin::PluginDescription* found = reg.DescriptionAt(0);
	Check(found != nullptr && found->name == "Gain", "desc at 0");
	Check(reg.DescriptionAt(1) == nullptr, "desc out of range");
	Check(reg.DescriptionAt(-1) == nullptr, "desc negative");

	// Find by id.
	Check(reg.FindById("AeGn") != nullptr, "find by id");
	Check(reg.FindById("ZZZZ") == nullptr, "find missing id");

	// Create by index / id.
	auto p0 = reg.CreateAt(0);
	Check(p0 != nullptr && p0->NumParameters() == 1, "create at 0");
	Check(reg.CreateAt(5) == nullptr, "create out of range");
	auto p1 = reg.CreateById("AeGn");
	Check(p1 != nullptr, "create by id");
	Check(reg.CreateById("ZZZZ") == nullptr, "create missing id");

	// Empty factory rejected at registration.
	plugin::PluginDescription d2;
	d2.uniqueId = "AeG2";
	Check(!reg.Register(d2, plugin::PluginFactory{}), "empty factory rejected");

	// Clear.
	reg.Clear();
	Check(reg.NumPlugins() == 0, "cleared");
}

void TestExportValidation() {
	plugin::PluginDescription good;
	good.name = "Gain";
	good.vendor = "audioEngine";
	good.bundleId = "com.audioengine.gain";
	good.uniqueId = "AeGn";

	auto ok = plugin::ValidateExport(good);
	Check(ok.IsOk(), "valid description passes");

	// Missing name.
	auto bad = good;
	bad.name = "";
	auto r1 = plugin::ValidateExport(bad);
	Check(!r1.IsOk(), "missing name fails");
	Check(plugin::ToString(r1.issues[0]) != nullptr, "issue has name");

	// Bad uniqueId length.
	auto bad2 = good;
	bad2.uniqueId = "TOOLONG";
	Check(!plugin::ValidateExport(bad2).IsOk(), "bad uniqueId fails");

	// No formats.
	auto bad3 = good;
	bad3.formats = plugin::PluginFormat::None;
	Check(!plugin::ValidateExport(bad3).IsOk(), "no formats fails");

	// No outputs.
	auto bad4 = good;
	bad4.numOutputs = 0;
	Check(!plugin::ValidateExport(bad4).IsOk(), "no outputs fails");

	// Parameter validation: good param set.
	std::vector<plugin::PluginParameter> params(1);
	params[0].name = "Gain";
	params[0].minValue = -60.0f;
	params[0].maxValue = 0.0f;
	params[0].defaultValue = 0.5f;
	Check(plugin::ValidateExport(good, params).IsOk(), "good params pass");

	// Empty params when expecting -> NoParameters.
	Check(!plugin::ValidateExport(good, {}).IsOk(), "no params fails");

	// Bad range.
	auto badp = params;
	badp[0].minValue = 0.0f;
	badp[0].maxValue = 0.0f;
	Check(!plugin::ValidateExport(good, badp).IsOk(), "bad range fails");

	// Default out of [0,1].
	auto badp2 = params;
	badp2[0].defaultValue = 2.0f;
	Check(!plugin::ValidateExport(good, badp2).IsOk(), "bad default fails");

	// Empty param name.
	auto badp3 = params;
	badp3[0].name = "";
	Check(!plugin::ValidateExport(good, badp3).IsOk(), "empty param name fails");
}

void TestFormatAdapterRegistry() {
	// All adapters present, stable order, well-formed.
	const auto& all = plugin::FormatAdapterRegistry::All();
	Check(all.size() == 5, "five adapters");
	Check(all[0].format == plugin::PluginFormat::Vst3, "first is VST3");
	Check(all[4].format == plugin::PluginFormat::Standalone, "last is Standalone");

	// Find + bundle kind mapping.
	const plugin::FormatAdapter* clap = plugin::FormatAdapterRegistry::Find(plugin::PluginFormat::Clap);
	Check(clap != nullptr && clap->bundle == plugin::BundleKind::Clap, "clap adapter");
	Check(plugin::FormatAdapterRegistry::Find(plugin::PluginFormat::None) == nullptr, "none has no adapter");
	Check(plugin::FormatAdapterRegistry::BundleKindFor(plugin::PluginFormat::AudioUnit) ==
		  plugin::BundleKind::AudioUnit, "au bundle kind");

	// Bundle names per format.
	Check(plugin::FormatAdapterRegistry::BundleName("Gain", plugin::PluginFormat::Vst3) == "Gain.vst3",
		  "vst3 bundle name");
	Check(plugin::FormatAdapterRegistry::BundleName("Gain", plugin::PluginFormat::AudioUnit) == "Gain.component",
		  "au bundle name");
	Check(plugin::FormatAdapterRegistry::BundleName("Gain", plugin::PluginFormat::Clap) == "Gain.clap",
		  "clap bundle name");
	Check(plugin::FormatAdapterRegistry::BundleName("Gain", plugin::PluginFormat::None).Empty(),
		  "none -> empty name");

	// Buildability is driven by the SDK seam (only VST3 possibly true).
	// Without the SDK configured, nothing is buildable; with it, VST3 is.
	const bool vst3Buildable = plugin::FormatAdapterRegistry::IsBuildable(plugin::PluginFormat::Vst3);
	Check(vst3Buildable == plugin::CanBuildVst3(), "vst3 buildable tracks SDK seam");
	Check(!plugin::FormatAdapterRegistry::IsBuildable(plugin::PluginFormat::Aax),
		  "aax never buildable (no seam)");
}

void TestVst3Module() {
	plugin::PluginDescription d;
	d.name = "Gain";
	d.vendor = "audioEngine";
	d.bundleId = "com.audioengine.gain";
	d.uniqueId = "AeGn";

	// Windows module descriptor.
	plugin::Vst3Module m = plugin::Vst3Module::For(d, "win", "x86_64");
	Check(m.bundleName == "Gain.vst3", "vst3 module bundle name");
	Check(m.entrySymbol == plugin::kVst3EntrySymbol, "vst3 entry symbol");
	Check(m.entrySymbol == "GetPluginFactory", "entry symbol literal");
	Check(m.entryPath == "Contents/x86_64-win/Gain.vst3", "vst3 win entry path");

	// Mac module descriptor differs in entry path.
	plugin::Vst3Module mm = plugin::Vst3Module::For(d, "mac", "arm64");
	Check(mm.bundleName == "Gain.vst3", "vst3 mac bundle name");
	Check(mm.entryPath == "Contents/MacOS/Gain", "vst3 mac entry path");

	// Descriptor agrees with BundleLayout for the VST3 kind.
	plugin::BundleLayout bl =
		plugin::BundleLayout::For(d, plugin::BundleKind::Vst3, "win", "x86_64");
	Check(m.bundleName == bl.bundleName, "module/bundle name agree");
	Check(m.entryPath == bl.entryPath, "module/bundle entry agree");

	// The exported entry point is always callable; without the SDK it is null.
	void* factory = plugin::aevst3_get_plugin_factory();
#if defined(AE_PLUGIN_HAS_VST3)
	(void)factory; // real factory may be non-null when SDK wired
#else
	Check(factory == nullptr, "no sdk -> null factory");
#endif
}

void TestModuleEntry() {
	// Entry symbols per format.
	Check(std::string(plugin::ModuleEntryRegistry::EntrySymbolFor(plugin::PluginFormat::Vst3)) ==
		  "GetPluginFactory", "vst3 entry symbol");
	Check(std::string(plugin::ModuleEntryRegistry::EntrySymbolFor(plugin::PluginFormat::Clap)) ==
		  "clap_entry", "clap entry symbol");
	Check(std::string(plugin::ModuleEntryRegistry::EntrySymbolFor(plugin::PluginFormat::Aax)) ==
		  "CreateEffect", "aax entry symbol");
	Check(plugin::ModuleEntryRegistry::EntrySymbolFor(plugin::PluginFormat::AudioUnit)[0] == '\0',
		  "au has no entry symbol");
	Check(plugin::ModuleEntryRegistry::EntrySymbolFor(plugin::PluginFormat::Standalone)[0] == '\0',
		  "standalone has no entry symbol");

	plugin::PluginDescription d;
	d.name = "Gain";
	d.vendor = "audioEngine";
	d.bundleId = "com.audioengine.gain";
	d.uniqueId = "AeGn";

	// VST3 entry (win).
	plugin::ModuleEntry v = plugin::ModuleEntryRegistry::For(d, plugin::PluginFormat::Vst3, "win", "x86_64");
	Check(v.format == plugin::PluginFormat::Vst3, "vst3 entry format");
	Check(v.bundleName == "Gain.vst3", "vst3 entry bundle");
	Check(v.HasEntrySymbol(), "vst3 has entry symbol");
	Check(v.buildable == plugin::CanBuildVst3(), "vst3 entry buildable tracks seam");

	// CLAP entry.
	plugin::ModuleEntry c = plugin::ModuleEntryRegistry::For(d, plugin::PluginFormat::Clap, "win", "x86_64");
	Check(c.bundleName == "Gain.clap", "clap entry bundle");
	Check(c.HasEntrySymbol(), "clap has entry symbol");
	Check(!c.buildable, "clap not buildable (no seam)");

	// AudioUnit: bundle but no symbol.
	plugin::ModuleEntry au = plugin::ModuleEntryRegistry::For(d, plugin::PluginFormat::AudioUnit, "mac", "arm64");
	Check(au.bundleName == "Gain.component", "au entry bundle");
	Check(!au.HasEntrySymbol(), "au has no entry symbol");

	// None -> empty descriptor.
	plugin::ModuleEntry none = plugin::ModuleEntryRegistry::For(d, plugin::PluginFormat::None, "win", "x86_64");
	Check(none.format == plugin::PluginFormat::None && none.bundleName.Empty(), "none entry empty");

	// ForAllFormats honours the declared formats in stable order.
	d.formats = plugin::PluginFormat::Vst3 | plugin::PluginFormat::Clap;
	auto all = plugin::ModuleEntryRegistry::ForAllFormats(d, "win", "x86_64");
	Check(all.size() == 2, "two declared formats");
	Check(all[0].format == plugin::PluginFormat::Vst3, "forall first vst3");
	Check(all[1].format == plugin::PluginFormat::Clap, "forall second clap");
}

} // namespace

int main() {
	TestRegistry();
	TestExportValidation();
	TestFormatAdapterRegistry();
	TestVst3Module();
	TestModuleEntry();

	if (g_failures != 0) {
		std::printf("%d test(s) failed\n", g_failures);
		return 1;
	}
	std::printf("M6.3 registry tests passed\n");
	return 0;
}
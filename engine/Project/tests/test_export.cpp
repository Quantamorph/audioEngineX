// M10.2 tests - ExportBundle (design -> on-disk export bundle).
//
// Builds a Project + AEUIS, exports it, and verifies the emitted files and their
// contents. Also covers the validation gate (bad identity / empty UI).
#include <ae/project/ExportBundle.h>

#include <ae/core/File.h>

#include <cstdio>
#include <cstdlib>

using namespace ae;

namespace {

int g_failures = 0;

void Check(bool cond, const char* what) {
	if (!cond) {
		std::printf("FAIL: %s\n", what);
		++g_failures;
	}
}

AeuTree MakeAeu(i32 knobs) {
	AeuTree t;
	t.root.kind = AeuNodeKind::Panel;
	t.root.w = 320.0f;
	t.root.h = 240.0f;
	for (i32 i = 0; i < knobs; ++i) {
		AeuNode k;
		k.kind = AeuNodeKind::Knob;
		k.x = 10.0f * i;
		k.y = 10.0f;
		k.w = 40.0f;
		k.h = 40.0f;
		k.parameterIndex = i;
		t.root.children.push_back(k);
	}
	return t;
}

ExportRequest MakeRequest(const Path& out) {
	ExportRequest req;
	req.project.description.name = "WarmEQ";
	req.project.description.vendor = "Acme";
	req.project.description.bundleId = "com.acme.warmeq";
	req.project.description.uniqueId = "WmEq";
	req.project.description.formats =
		plugin::PluginFormat::Vst3 | plugin::PluginFormat::Clap |
		plugin::PluginFormat::Aax | plugin::PluginFormat::AudioUnit |
		plugin::PluginFormat::Standalone;
	req.project.description.version = "1.2.3";
	req.project.description.manufacturerCode = "Acme";
	req.project.description.auExportPrefix = "_WarmEQ";
	req.project.description.auSubtype = "Warm";
	req.project.description.teamId = "AE00000000";
	req.project.description.vst3Category = "Fx, EQ";
	req.project.description.aaxCategory = "Effect,EQ";
	req.project.description.lv2Uri = "https://acme.dev/plugins/warmeq";
	req.project.description.isSynth = false;
	req.project.description.midiInput = true;
	req.project.build.vst3SdkDir = "E:/sdk/vst3sdk";
	req.project.build.aaxSdkDir = "E:/sdk/aaxsdk";
	req.project.build.clapSdkDir = "E:/sdk/clap/include";
	req.project.build.auSdkDir = "/opt/AudioUnitSDK";
	req.aeu = MakeAeu(4);
	req.outputDir = out;
#ifdef AE_CLAP_INCLUDE_DIR
	req.clapIncludeDir = Path(AE_CLAP_INCLUDE_DIR);
#endif
	return req;
}

void TestExportWritesBundle() {
	Path dir = File::TempDirectory().Value().Child("ae_export_test");
	File::RemoveAll(dir); // clean slate
	ExportRequest req = MakeRequest(dir);

	auto r = ExportBundle::Export(req);
	Check(r.HasValue(), "export ok");
	if (!r) return;

	Check(File::Exists(r.Value().projectFile), "project file exists");
	Check(File::Exists(r.Value().cmakeFile), "cmake file exists");
	Check(File::Exists(r.Value().ideShimFile), "ide shim exists");
	Check(File::Exists(r.Value().assetManifest), "asset manifest exists");
	Check(File::Exists(r.Value().pluginSourceFile), "plugin source exists");
	Check(File::Exists(r.Value().aaxPagesFile), "aax pages exists");
	Check(File::Exists(r.Value().presetsFile), "cmake presets exists");
	Check(File::Exists(r.Value().readmeFile), "readme exists");
	Check(File::Exists(r.Value().aiInstructionsFile), "AGENTS.md exists");
	Check(File::Exists(r.Value().copilotInstructionsFile),
		  "copilot instructions exists");
	Check(r.Value().widgetCount == 5, "widget count = 4 knobs + root");

	// Plugin source template carries the CLAP + VST3 entry points.
	// Scaffold (PluginEntry.cpp) has parameter tables, DSP, editor.
	auto src = File::ReadAllText(r.Value().pluginSourceFile);
	Check(src.HasValue(), "plugin source readable");
	if (src) {
		const std::string& s = src.Value().Std();
		Check(s.find("com.acme.warmeq") != std::string::npos, "source has bundle id");
		Check(s.find("kParamMins[] = { 0, 0, 0, 0 }") != std::string::npos,
			  "source has param mins");
		Check(s.find("kParamMaxs[] = { 1, 1, 1, 1 }") != std::string::npos,
			  "source has param maxs");
		Check(s.find("TemplateSynth") != std::string::npos,
			  "source has synth voice");
	}
	// Format wrappers have the format-specific entry points.
	auto clapSrc = File::ReadAllText(r.Value().pluginClapFile);
	Check(clapSrc.HasValue(), "CLAP wrapper readable");
	if (clapSrc) {
		const std::string& s = clapSrc.Value().Std();
		Check(s.find("clap_entry") != std::string::npos, "source has CLAP entry");
		Check(s.find("AE_FORMAT_CLAP") != std::string::npos, "source guards CLAP");
		Check(s.find("CLAP_EXT_STATE") != std::string::npos,
			  "source has clap.state");
		Check(s.find("CLAP_EXT_NOTE_PORTS") != std::string::npos,
			  "source has clap.note-ports");
	}
	auto vst3Src = File::ReadAllText(r.Value().pluginVst3File);
	Check(vst3Src.HasValue(), "VST3 wrapper readable");
	if (vst3Src) {
		const std::string& s = vst3Src.Value().Std();
		Check(s.find("BEGIN_FACTORY_DEF") != std::string::npos, "source has VST3 factory");
		Check(s.find("AE_FORMAT_VST3") != std::string::npos, "source guards VST3");
		Check(s.find("RangeParameter") != std::string::npos,
			  "source uses VST3 RangeParameter");
		Check(s.find("kNoteOnEvent") != std::string::npos,
			  "source handles VST3 notes");
		Check(s.find("p->toPlain(p->getNormalized())") != std::string::npos,
			  "VST3 gain uses real value");
	}
	auto aaxSrc = File::ReadAllText(r.Value().pluginAaxFile);
	Check(aaxSrc.HasValue(), "AAX wrapper readable");
	if (aaxSrc) {
		const std::string& s = aaxSrc.Value().Std();
		Check(s.find("AE_FORMAT_AAX") != std::string::npos, "source guards AAX");
		Check(s.find("GetEffectDescriptions") != std::string::npos, "source has AAX describe");
		Check(s.find("AeAaxGUI") != std::string::npos, "source has AAX GUI");
		Check(s.find("kAAX_ProcPtrID_Create_EffectGUI") != std::string::npos,
			  "source registers AAX GUI proc");
		Check(s.find("AddMIDINode") != std::string::npos,
			  "source registers AAX MIDI node");
	}
	auto auSrc = File::ReadAllText(r.Value().pluginAuFile);
	Check(auSrc.HasValue(), "AU wrapper readable");
	if (auSrc) {
		const std::string& s = auSrc.Value().Std();
		Check(s.find("AE_FORMAT_AU") != std::string::npos, "source guards AU");
		Check(s.find("AeAUFactory") != std::string::npos, "source has AU factory");
		Check(s.find("AeAUView") != std::string::npos, "source has AU Cocoa view");
		Check(s.find("initWithAudioUnit") != std::string::npos,
			  "source has AU view init");
	}
	auto standaloneSrc = File::ReadAllText(r.Value().pluginStandaloneFile);
	Check(standaloneSrc.HasValue(), "Standalone wrapper readable");
	if (standaloneSrc) {
		const std::string& s = standaloneSrc.Value().Std();
		Check(s.find("AE_FORMAT_STANDALONE") != std::string::npos,
			  "source guards Standalone");
		Check(s.find("int main(") != std::string::npos, "source has standalone main");
		Check(s.find("AeReadWav") != std::string::npos,
			  "source has standalone WAV reader");
	}

	// CMake presets carry the VS 2026 + Ninja presets.
	auto presets = File::ReadAllText(r.Value().presetsFile);
	Check(presets.HasValue(), "presets readable");
	if (presets) {
		const std::string& s = presets.Value().Std();
		Check(s.find("Visual Studio 18 2026") != std::string::npos, "presets has VS2026");
		Check(s.find("vscode-ninja") != std::string::npos, "presets has ninja");
		Check(s.find("\"name\": \"xcode\"") != std::string::npos, "presets has xcode");
		Check(s.find("\"generator\": \"Xcode\"") != std::string::npos,
			  "presets has Xcode generator");
		// Default buildType is Release: Ninja CMAKE_BUILD_TYPE + VS build
		// preset configuration, with both explicit VS variants offered.
		Check(s.find("\"CMAKE_BUILD_TYPE\": \"Release\"") != std::string::npos,
			  "presets ninja defaults Release");
		Check(s.find("\"configuration\": \"Release\"") != std::string::npos,
			  "presets has VS Release build preset");
		Check(s.find("\"configuration\": \"Debug\"") != std::string::npos,
			  "presets has VS Debug build preset");
		Check(s.find("\"AE_VST3_SDK_DIR\": \"E:/sdk/vst3sdk\"") != std::string::npos,
			  "presets passes AE_VST3_SDK_DIR");
		Check(s.find("\"AE_AAX_SDK_DIR\": \"E:/sdk/aaxsdk\"") != std::string::npos,
			  "presets passes AE_AAX_SDK_DIR");
		Check(s.find("\"AE_CLAP_INCLUDE_DIR\": \"E:/sdk/clap/include\"") != std::string::npos,
			  "presets passes AE_CLAP_INCLUDE_DIR");
		Check(s.find("\"AE_AU_SDK_DIR\": \"/opt/AudioUnitSDK\"") != std::string::npos,
			  "presets passes AE_AU_SDK_DIR");
	}

	// AAX page table maps the generated parameters onto host pages.
	auto pages = File::ReadAllText(r.Value().aaxPagesFile);
	Check(pages.HasValue(), "aax pages readable");
	if (pages) {
		Check(pages.Value().Std().find("PageTables") != std::string::npos,
			  "pages has PageTables");
		Check(pages.Value().Std().find("knobID=\"Parameter 1\"") != std::string::npos,
			  "pages maps first parameter");
	}

	// Real AEPlugin.cmake + CLAP headers copied when the SDK dir was given.
	auto shim = File::ReadAllText(r.Value().ideShimFile);
	Check(shim.HasValue(), "AEPlugin.cmake readable");
	if (shim) {
		Check(shim.Value().Std().find("ae_plugin_add_format_targets") != std::string::npos,
			"AEPlugin.cmake is the real helper");
		Check(shim.Value().Std().find("AudioUnitViewClass") != std::string::npos,
			"AEPlugin plist has AU view class");
	}
#ifdef AE_CLAP_INCLUDE_DIR
	Check(!r.Value().clapIncludeDir.Empty(), "clap headers copied");
	Check(File::Exists(r.Value().clapIncludeDir.Child("clap").Child("clap.h")),
		"clap.h in bundle");
#endif

	// Project file round-trips the AEUIS.
	auto text = File::ReadAllText(r.Value().projectFile);
	Check(text.HasValue(), "project readable");
	auto json = Json::Parse(text.Value().Std());
	Check(json.HasValue() && json.Value().Find("aeu") != nullptr, "project has AEUIS");

	// CMake skeleton mentions the plugin + formats.
	auto cm = File::ReadAllText(r.Value().cmakeFile);
	Check(cm.HasValue(), "cmake readable");
	Check(cm.Value().Std().find("ae_add_plugin") != std::string::npos, "cmake has ae_add_plugin");
	Check(cm.Value().Std().find("WarmEQ") != std::string::npos, "cmake names plugin");
	Check(cm.Value().Std().find("clap") != std::string::npos, "cmake lists clap format");
	Check(cm.Value().Std().find("PLUGIN_NAME") != std::string::npos, "cmake uses PLUGIN_NAME");
	Check(cm.Value().Std().find("AU_EXPORT_PREFIX _WarmEQ") != std::string::npos,
		"cmake carries AU export prefix");
	Check(cm.Value().Std().find("VST3_CATEGORY Fx;Fx|EQ") != std::string::npos,
		"cmake carries VST3 category");

	// plugin-metadata.json carries the extended developer metadata.
	Check(File::Exists(r.Value().metadataFile), "metadata file exists");
	auto md = File::ReadAllText(r.Value().metadataFile);
	Check(md.HasValue(), "metadata readable");
	auto mdj = Json::Parse(md.Value().Std());
	Check(mdj.HasValue(), "metadata is json");
	if (mdj) {
		const Json* ver = mdj.Value().Find("version");
		Check(ver != nullptr && ver->IsString() &&
				ver->AsString().Std() == "1.2.3",
				"metadata version");
		const Json* au = mdj.Value().Find("auExportPrefix");
		Check(au != nullptr && au->IsString() &&
				au->AsString().Std() == "_WarmEQ",
				"metadata au export prefix");
		const Json* vst3 = mdj.Value().Find("vst3Category");
		Check(vst3 != nullptr && vst3->IsString() &&
				vst3->AsString().Std() == "Fx, Fx|EQ",
				"metadata vst3 category normalized");
		const Json* aax = mdj.Value().Find("aaxCategory");
		Check(aax != nullptr && aax->IsString() &&
				aax->AsString().Std() == "Effect, EQ",
				"metadata aax category normalized");
		const Json* mi = mdj.Value().Find("midiInput");
		Check(mi != nullptr && mi->IsBool() && mi->AsBool(),
				"metadata midi input");
	}

	// VS Code workspace recommendations + settings are written.
	Check(File::Exists(r.Value().vscodeExtensionsFile), "vscode extensions file exists");
	auto ext = File::ReadAllText(r.Value().vscodeExtensionsFile);
	Check(ext.HasValue() &&
			ext.Value().Std().find("ms-vscode.cmake-tools") != std::string::npos &&
			ext.Value().Std().find("ms-vscode.cpptools") != std::string::npos,
		"vscode extensions recommend cmake tools + cpptools");
	Check(File::Exists(r.Value().vscodeSettingsFile), "vscode settings file exists");
	auto vs = File::ReadAllText(r.Value().vscodeSettingsFile);
	Check(vs.HasValue() &&
			vs.Value().Std().find("C_Cpp.default.configurationProvider") != std::string::npos &&
			vs.Value().Std().find("ms-vscode.cmake-tools") != std::string::npos,
		"vscode settings configure cpptools via cmake tools");

	// VS Code workspace file: opens exactly this folder with settings baked in.
	Check(File::Exists(r.Value().workspaceFile), "vscode workspace file exists");
	auto ws = File::ReadAllText(r.Value().workspaceFile);
	Check(ws.HasValue(), "workspace readable");
	if (ws) {
		auto wsj = Json::Parse(ws.Value().Std());
		Check(wsj.HasValue(), "workspace is json");
		if (wsj) {
			const Json* folders = wsj.Value().Find("folders");
			Check(folders != nullptr && folders->IsArray() && folders->Size() == 1,
				  "workspace has one folder");
			if (folders && folders->IsArray() && folders->Size() == 1) {
				const Json* p = folders->At(0).Find("path");
				Check(p != nullptr && p->IsString() && p->AsString().Std() == ".",
					  "workspace folder is bundle root");
			}
			const Json* exts = wsj.Value().Find("extensions");
			const Json* recs = exts ? exts->Find("recommendations") : nullptr;
			Check(recs != nullptr && recs->IsArray() && recs->Size() == 3,
				  "workspace recommends extensions");
		}
	}

	// AI instructions describe the UI asset library for IDE assistants.
	auto ai = File::ReadAllText(r.Value().aiInstructionsFile);
	Check(ai.HasValue(), "AGENTS.md readable");
	if (ai) {
		const std::string& s = ai.Value().Std();
		Check(s.find("UI Generation/") != std::string::npos,
			  "AGENTS.md maps UI Generation");
		Check(s.find("Custom Ui Elements") != std::string::npos,
			  "AGENTS.md maps custom elements");
		Check(s.find("assets-index.json") != std::string::npos,
			  "AGENTS.md points at assets index");
		Check(s.find("Ui Backgrounds") != std::string::npos,
			  "AGENTS.md maps backgrounds");
		Check(s.find("Project folder rule") != std::string::npos,
			  "AGENTS.md has project folder rule");
		Check(s.find("NEVER create them on the Desktop") != std::string::npos,
			  "AGENTS.md forbids Desktop output");
		Check(s.find("You define the real") != std::string::npos,
			  "AGENTS.md tells Copilot to define parameter ranges");
		Check(s.find("Generated files rule") != std::string::npos,
			  "AGENTS.md has generated files rule");
		Check(s.find("NEVER edit it by hand") != std::string::npos,
			  "AGENTS.md forbids editing CMakeLists.txt");
	}
	auto copilot = File::ReadAllText(r.Value().copilotInstructionsFile);
	Check(copilot.HasValue() &&
			  copilot.Value().Std().find("UI Generation/") != std::string::npos,
		  "copilot instructions map UI Generation");
	auto readmeAi = File::ReadAllText(r.Value().readmeFile);
	Check(readmeAi.HasValue() &&
			  readmeAi.Value().Std().find("## AI assistants") != std::string::npos,
		  "readme documents AI assistants");

	// Asset manifest is valid JSON with the widget count + formats.
	auto am = File::ReadAllText(r.Value().assetManifest);
	Check(am.HasValue(), "manifest readable");
	auto amj = Json::Parse(am.Value().Std());
	Check(amj.HasValue(), "manifest is json");
	if (amj) {
		const Json* wc = amj.Value().Find("widgetCount");
		Check(wc != nullptr && wc->IsNumber() && wc->AsNumber() == 5.0, "manifest widgetCount");
		const Json* fmts = amj.Value().Find("formats");
		Check(fmts != nullptr && fmts->IsArray() && fmts->Size() == 5, "manifest has 5 formats");
		if (fmts && fmts->IsArray() && fmts->Size() == 5) {
			// Each format entry carries the host-loadable module entry metadata.
			const Json& v = fmts->At(0);
			const Json* es = v.Find("entrySymbol");
			Check(es != nullptr && es->IsString() &&
					  es->AsString().Std() == "GetPluginFactory",
				  "vst3 entry symbol in manifest");
			const Json* ep = v.Find("entryPath");
			Check(ep != nullptr && ep->IsString() &&
					  ep->AsString().Std().find("WarmEQ.vst3") != std::string::npos,
				  "vst3 entry path in manifest");
			const Json* he = v.Find("hasEntrySymbol");
			Check(he != nullptr && he->IsBool() && he->AsBool(), "vst3 hasEntrySymbol true");
		}
	}

	// AE_KEEP_EXPORT=1 keeps the exported bundle for manual inspection
	// (e.g. building it standalone against a local AAX/AU SDK).
	if (!std::getenv("AE_KEEP_EXPORT")) File::RemoveAll(dir);
}

void TestExportParamRanges() {
	Path dir = File::TempDirectory().Value().Child("ae_export_ranges_test");
	File::RemoveAll(dir);
	ExportRequest req = MakeRequest(dir);

	AeuTree t;
	t.root.kind = AeuNodeKind::Panel;
	t.root.w = 320.0f;
	t.root.h = 240.0f;
	AeuNode knob;
	knob.kind = AeuNodeKind::Knob;
	knob.text = "Frequency";
	knob.parameterIndex = 0;
	knob.minValue = 20.0f;
	knob.maxValue = 20000.0f;
	knob.defaultValue = 0.25f;
	knob.stepValue = 10.0f;
	knob.unit = "Hz";
	t.root.children.push_back(knob);
	req.aeu = t;

	auto r = ExportBundle::Export(req);
	Check(r.HasValue(), "ranges export ok");
	if (!r) return;
	auto src = File::ReadAllText(r.Value().pluginSourceFile);
	Check(src.HasValue(), "ranges source readable");
	if (!src) return;
	const std::string& s = src.Value().Std();
	Check(s.find("kParamMins[] = { 20 }") != std::string::npos, "ranges mins emitted");
	Check(s.find("kParamMaxs[] = { 20000 }") != std::string::npos, "ranges maxs emitted");
	Check(s.find("kParamDefaults[] = { 5015 }") != std::string::npos,
		  "ranges real default emitted");
	Check(s.find("kParamSteps[] = { 10 }") != std::string::npos, "ranges steps emitted");
	Check(s.find("kParamUnits[] = { \"Hz\" }") != std::string::npos,
		  "ranges units emitted");

	// Untouched 0-100 knob (decomposer default): first parameter keeps the
	// template unity-gain default as a REAL value of 1.0.
	Path dir2 = File::TempDirectory().Value().Child("ae_export_default100_test");
	File::RemoveAll(dir2);
	ExportRequest req2 = MakeRequest(dir2);
	AeuTree t2;
	t2.root.kind = AeuNodeKind::Panel;
	t2.root.w = 320.0f;
	t2.root.h = 240.0f;
	AeuNode knob2;
	knob2.kind = AeuNodeKind::Knob;
	knob2.text = "Gain";
	knob2.parameterIndex = 0;
	knob2.minValue = 0.0f;
	knob2.maxValue = 100.0f;
	t2.root.children.push_back(knob2);
	req2.aeu = t2;
	auto r2 = ExportBundle::Export(req2);
	Check(r2.HasValue(), "default100 export ok");
	if (r2) {
		auto src2 = File::ReadAllText(r2.Value().pluginSourceFile);
		Check(src2.HasValue(), "default100 source readable");
		if (src2) {
			const std::string& s2 = src2.Value().Std();
			Check(s2.find("kParamMaxs[] = { 100 }") != std::string::npos,
				  "default100 max emitted");
			Check(s2.find("kParamDefaults[] = { 1 }") != std::string::npos,
				  "default100 unity-gain real default");
		}
	}

	// Synth + MIDI flags flow into the template constants.
	Path dir3 = File::TempDirectory().Value().Child("ae_export_synth_test");
	File::RemoveAll(dir3);
	ExportRequest req3 = MakeRequest(dir3);
	req3.project.description.isSynth = true;
	req3.project.description.auMainType = "kAudioUnitType_MusicDevice";
	auto r3 = ExportBundle::Export(req3);
	Check(r3.HasValue(), "synth export ok");
	if (r3) {
		auto src3 = File::ReadAllText(r3.Value().pluginSourceFile);
		Check(src3.HasValue(), "synth source readable");
		if (src3) {
			const std::string& s3 = src3.Value().Std();
			Check(s3.find("kIsSynth = true") != std::string::npos,
				  "synth constant emitted");
			Check(s3.find("kMidiInput = true") != std::string::npos,
				  "midi input constant emitted");
		}
	}
}

void TestDerivedIds() {
	// Derivation is deterministic, non-zero, and distinct per seed.
	Check(plugin::DeriveAaxId("Acme") == plugin::DeriveAaxId("Acme"),
		  "aax id derivation deterministic");
	Check(plugin::DeriveAaxId("Acme") != 0, "aax id non-zero");
	Check(plugin::DeriveAaxId("Acme") != plugin::DeriveAaxId("Acme/WarmEQ"),
		  "manufacturer/product ids differ");
	Check(plugin::DeriveAuSubtype(String("WarmEQ")).Std() == "Warm",
		  "au subtype from name");
	Check(plugin::DeriveAuSubtype(String("EQ")).Std() == "EQ00",
		  "au subtype padded");

	plugin::PluginDescription d;
	d.vendor = "Acme";
	d.name = "WarmEQ";
	plugin::EnsureDerivedIds(d);
	Check(d.aaxManufacturerId != 0 && d.aaxProductId != 0,
		  "ensure fills aax ids");
	Check(d.auSubtype.Std() == "Warm", "ensure fills au subtype");
	d.aaxManufacturerId = 4242;
	plugin::EnsureDerivedIds(d);
	Check(d.aaxManufacturerId == 4242, "ensure keeps explicit aax id");

	// Export-level: AAX+AU project with zero ids / empty subtype (like a
	// project created before AAX/AU support) must export successfully and
	// carry the derived values in the metadata.
	Path dir = File::TempDirectory().Value().Child("ae_export_aaxids_test");
	File::RemoveAll(dir);
	ExportRequest req = MakeRequest(dir);
	req.project.description.formats =
		plugin::PluginFormat::Aax | plugin::PluginFormat::AudioUnit;
	req.project.description.teamId = "AE00000000"; // AU still needs a team id
	// aax ids + au subtype intentionally left 0/empty
	auto r = ExportBundle::Export(req);
	Check(r.HasValue(), "aax/au export with unset ids ok");
	if (r) {
		auto md = File::ReadAllText(r.Value().metadataFile);
		Check(md.HasValue(), "derived-ids metadata readable");
		if (md) {
			auto mdj = Json::Parse(md.Value().Std());
			Check(mdj.HasValue(), "derived-ids metadata is json");
			if (mdj) {
				const Json* man = mdj.Value().Find("aaxManufacturerId");
				Check(man != nullptr && man->IsNumber() &&
						  man->AsNumber() != 0,
					  "metadata aax manufacturer id derived");
				const Json* prod = mdj.Value().Find("aaxProductId");
				Check(prod != nullptr && prod->IsNumber() &&
						  prod->AsNumber() != 0,
					  "metadata aax product id derived");
				const Json* sub = mdj.Value().Find("auSubtype");
				Check(sub != nullptr && sub->IsString() &&
						  sub->AsString().Std() == "Warm",
					  "metadata au subtype derived");
			}
		}
	}
	File::RemoveAll(dir);
}

void TestValidationGate() {
	Path dir = File::TempDirectory().Value().Child("ae_export_bad");
	File::RemoveAll(dir);

	// Bad identity: empty name + bad uniqueId.
	ExportRequest req = MakeRequest(dir);
	req.project.description.name = "";
	req.project.description.uniqueId = "toolong";
	auto r = ExportBundle::Export(req);
	Check(!r.HasValue(), "invalid identity rejected");
	Check(!File::Exists(dir), "nothing written on validation failure");

	// Empty UI rejected.
	ExportRequest req2 = MakeRequest(dir);
	req2.aeu = MakeAeu(0); // root only
	auto r2 = ExportBundle::Export(req2);
	Check(!r2.HasValue(), "empty UI rejected");

	File::RemoveAll(dir);
}

void TestExportStandaloneFormat() {
	Path dir = File::TempDirectory().Value().Child("ae_export_standalone_test");
	File::RemoveAll(dir);
	ExportRequest req = MakeRequest(dir);
	req.project.description.formats =
		req.project.description.formats | plugin::PluginFormat::Standalone;

	auto r = ExportBundle::Export(req);
	Check(r.HasValue(), "standalone export ok");
	if (!r) return;

	auto cmake = File::ReadAllText(r.Value().cmakeFile);
	Check(cmake.HasValue(), "standalone cmake readable");
	if (cmake) {
		Check(cmake.Value().Std().find("standalone") != std::string::npos,
			  "cmake skeleton lists standalone format");
		Check(cmake.Value().Std().find("AE_SIGN_WINDOWS_CERT") != std::string::npos,
			  "cmake skeleton mentions signing");
	}
	auto readme = File::ReadAllText(r.Value().readmeFile);
	Check(readme.HasValue(), "standalone readme readable");
	if (readme) {
		const std::string& s = readme.Value().Std();
		Check(s.find("Standalone") != std::string::npos,
			  "readme documents standalone");
		Check(s.find("skeleton-only") == std::string::npos,
			  "readme no longer calls standalone skeleton-only");
		Check(s.find("## Code signing") != std::string::npos,
			  "readme documents code signing");
		Check(s.find("PACE Eden") != std::string::npos,
			  "readme warns about PACE Eden for AAX");
		Check(s.find("AE_SIGN_NOTARIZE") != std::string::npos,
			  "readme documents notarization");
	}
	File::RemoveAll(dir);
}

void TestExportCopiesUiAssets() {
	// Source UI Generation library (as the Designer would leave it).
	Path srcRoot = File::TempDirectory().Value().Child("ae_export_ui_src");
	File::RemoveAll(srcRoot);
	const Path customDir =
		srcRoot.Child("Custom Ui Elements");
	const Path bgDir = srcRoot.Child("Ui Backgrounds");
	File::CreateDirectories(customDir);
	File::CreateDirectories(bgDir);
	File::WriteAllText(customDir.Child("knob.svg"),
					   "<svg xmlns=\"http://www.w3.org/2000/svg\" "
					   "viewBox=\"0 0 10 10\"></svg>");
	File::WriteAllText(bgDir.Child("WarmEQ-bg-1.png"), "not-a-real-png");

	Path dir = File::TempDirectory().Value().Child("ae_export_ui_test");
	File::RemoveAll(dir);
	ExportRequest req = MakeRequest(dir);
	req.uiGenerationDir = srcRoot;

	auto r = ExportBundle::Export(req);
	Check(r.HasValue(), "ui-assets export ok");
	if (!r) return;
	Check(!r.Value().uiAssetsDir.Empty(), "ui assets dir recorded");
	Check(File::Exists(r.Value().uiAssetsDir.Child("Custom Ui Elements")
						   .Child("knob.svg")),
		  "custom SVG copied into bundle");
	Check(File::Exists(r.Value().uiAssetsDir.Child("Ui Backgrounds")
						   .Child("WarmEQ-bg-1.png")),
		  "background copied into bundle");
	auto ai = File::ReadAllText(r.Value().aiInstructionsFile);
	Check(ai.HasValue(), "AGENTS.md readable (ui assets)");
	if (ai) {
		const std::string& s = ai.Value().Std();
		Check(s.find("Custom Ui Elements/knob.svg") != std::string::npos,
			  "AGENTS.md inventory lists custom SVG");
			Check(s.find("Ui Backgrounds/WarmEQ-bg-1.png") != std::string::npos,
				  "AGENTS.md inventory lists background");
			}
			File::RemoveAll(dir);
			File::RemoveAll(srcRoot);
		}

		void TestExportInstalledSdkLayout() {
			// Fake installed SDK prefix: include/clap/clap.h +
			// lib/cmake/ae/AEPlugin.cmake (the layout the shipped Designer uses).
			Path prefix = File::TempDirectory().Value().Child("ae_export_installed_sdk");
			File::RemoveAll(prefix);
			const Path includeDir = prefix.Child("include");
			const Path clapDir = includeDir.Child("clap");
			const Path cmakeDir = prefix.Child("lib").Child("cmake").Child("ae");
			File::CreateDirectories(clapDir);
			File::CreateDirectories(cmakeDir);
			File::WriteAllText(clapDir.Child("clap.h"), "// fake clap.h");
			File::WriteAllText(cmakeDir.Child("AEPlugin.cmake"),
							   "# ae_plugin_add_format_targets installed-layout-marker\n");

			Path dir = File::TempDirectory().Value().Child("ae_export_installed_test");
			File::RemoveAll(dir);
			ExportRequest req = MakeRequest(dir);
			req.clapIncludeDir = includeDir;

			auto r = ExportBundle::Export(req);
			Check(r.HasValue(), "installed-layout export ok");
			if (!r) return;
			auto shim = File::ReadAllText(r.Value().ideShimFile);
			Check(shim.HasValue(), "installed AEPlugin.cmake readable");
			if (shim) {
				Check(shim.Value().Std().find("installed-layout-marker") != std::string::npos,
					  "installed-layout AEPlugin.cmake copied");
			}
			Check(File::Exists(r.Value().clapIncludeDir.Child("clap").Child("clap.h")),
				  "installed-layout clap.h copied");
			File::RemoveAll(dir);
			File::RemoveAll(prefix);
		}

		} // namespace

void TestIdeSpecificFiles() {
	// VS Code export: workspace + .vscode files written.
	{
		Path dir = File::TempDirectory().Value().Child("ae_export_vscode");
		File::RemoveAll(dir);
		ExportRequest req = MakeRequest(dir);
		req.ideId = "vscode";
		auto r = ExportBundle::Export(req);
		Check(r.HasValue(), "vscode export ok");
		if (r) {
			Check(File::Exists(r.Value().workspaceFile), "vscode workspace exists");
			Check(File::Exists(r.Value().vscodeExtensionsFile),
				  "vscode extensions exists");
			Check(File::Exists(r.Value().vscodeSettingsFile),
				  "vscode settings exists");
		}
		File::RemoveAll(dir);
	}
	// VS export: no VS Code files (VS opens the generated .sln instead).
	{
		Path dir = File::TempDirectory().Value().Child("ae_export_vs");
		File::RemoveAll(dir);
		ExportRequest req = MakeRequest(dir);
		req.ideId = "vs2026";
		auto r = ExportBundle::Export(req);
		Check(r.HasValue(), "vs export ok");
		if (r) {
			Check(!File::Exists(r.Value().workspaceFile),
				  "vs has no workspace file");
			Check(!File::Exists(r.Value().vscodeExtensionsFile),
				  "vs has no vscode extensions");
			Check(!File::Exists(r.Value().vscodeSettingsFile),
				  "vs has no vscode settings");
			Check(!File::IsDirectory(dir.Child(".vscode")),
				  "vs has no .vscode dir");
		}
		File::RemoveAll(dir);
	}
	// Xcode export: no VS Code files either (Xcode opens the .xcodeproj).
	{
		Path dir = File::TempDirectory().Value().Child("ae_export_xcode");
		File::RemoveAll(dir);
		ExportRequest req = MakeRequest(dir);
		req.ideId = "xcode";
		auto r = ExportBundle::Export(req);
		Check(r.HasValue(), "xcode export ok");
		if (r) {
			Check(!File::Exists(r.Value().workspaceFile),
				  "xcode has no workspace file");
			Check(!File::IsDirectory(dir.Child(".vscode")),
				  "xcode has no .vscode dir");
		}
		File::RemoveAll(dir);
	}
}

void TestSkiaTemplate() {
	// The generated PluginEntry.cpp must contain the Skia replay path
	// (guarded by AE_GFX_HAS_SKIA) so Copilot can use Skia features.
	Path dir = File::TempDirectory().Value().Child("ae_export_skia");
	File::RemoveAll(dir);
	ExportRequest req = MakeRequest(dir);
	auto r = ExportBundle::Export(req);
	Check(r.HasValue(), "skia export ok");
	if (r) {
		const Path entry = dir.Child("source").Child("PluginEntry.cpp");
		Check(File::Exists(entry), "PluginEntry.cpp exists");
		if (File::Exists(entry)) {
			auto text = File::ReadAllText(entry);
			Check(text.HasValue(), "PluginEntry.cpp readable");
			if (text) {
				const std::string& s = text.Value().Std();
				Check(s.find("AE_GFX_HAS_SKIA") != std::string::npos,
					  "template has AE_GFX_HAS_SKIA guard");
				Check(s.find("AeEditorReplaySkia") != std::string::npos,
					  "template has Skia replay function");
				Check(s.find("SkCanvas") != std::string::npos,
					  "template includes SkCanvas");
				Check(s.find("SkBitmap") != std::string::npos,
					  "template includes SkBitmap");
			}
		}
		// AGENTS.md must document the Skia path.
		const Path agents = dir.Child("AGENTS.md");
		Check(File::Exists(agents), "AGENTS.md exists");
		if (File::Exists(agents)) {
			auto text = File::ReadAllText(agents);
			Check(text.HasValue(), "AGENTS.md readable");
			if (text) {
				const std::string& s = text.Value().Std();
				Check(s.find("AE_GFX_HAS_SKIA") != std::string::npos,
					  "AGENTS.md documents Skia");
				Check(s.find("AE_SKIA_DIR") != std::string::npos,
					  "AGENTS.md documents AE_SKIA_DIR");
			}
		}
	}
	File::RemoveAll(dir);
}

void TestSplitPluginEntry() {
	// Verify that PluginEntry.cpp is split into scaffold + format wrappers,
	// and that PluginEntry.cpp is not overwritten on re-export (preserves
	// Copilot's customizations).
	Path dir = File::TempDirectory().Value().Child("ae_export_split");
	File::RemoveAll(dir);
	ExportRequest req = MakeRequest(dir);
	// MakeRequest uses VST3 + CLAP by default.
	auto r = ExportBundle::Export(req);
	Check(r.HasValue(), "split export ok");
	if (r) {
		// Check scaffold exists.
		const Path scaffold = dir.Child("source").Child("PluginEntry.cpp");
		Check(File::Exists(scaffold), "PluginEntry.cpp (scaffold) exists");
		// Check format wrappers exist.
		const Path clap = dir.Child("source").Child("PluginEntry_CLAP.cpp");
		const Path vst3 = dir.Child("source").Child("PluginEntry_VST3.cpp");
		Check(File::Exists(clap), "PluginEntry_CLAP.cpp exists");
		Check(File::Exists(vst3), "PluginEntry_VST3.cpp exists");
		// Check that format wrappers include the scaffold.
		if (File::Exists(clap)) {
			auto text = File::ReadAllText(clap);
			Check(text.HasValue(), "PluginEntry_CLAP.cpp readable");
			if (text) {
				const std::string& s = text.Value().Std();
				Check(s.find("#include \"PluginEntry.cpp\"") != std::string::npos,
					  "CLAP wrapper includes scaffold");
				Check(s.find("AE_FORMAT_CLAP") != std::string::npos,
					  "CLAP wrapper has CLAP section");
			}
		}
		// Modify the scaffold to simulate Copilot's customization.
		if (File::Exists(scaffold)) {
			auto text = File::ReadAllText(scaffold);
			Check(text.HasValue(), "scaffold readable");
			if (text) {
				std::string modified = text.Value().Std();
				modified += "\n// Copilot customization marker\n";
				auto wr = File::WriteAllText(scaffold, modified);
				Check(wr.HasValue(), "scaffold modified");
			}
		}
		// Re-export - scaffold should NOT be overwritten.
		auto r2 = ExportBundle::Export(req);
		Check(r2.HasValue(), "re-export ok");
		if (File::Exists(scaffold)) {
			auto text = File::ReadAllText(scaffold);
			Check(text.HasValue(), "scaffold readable after re-export");
			if (text) {
				const std::string& s = text.Value().Std();
				Check(s.find("Copilot customization marker") != std::string::npos,
					  "scaffold preserved on re-export (Copilot work safe)");
			}
		}
		// Migration test: simulate old single-file layout by appending a
		// format section to the scaffold, then re-export. The migration
		// should extract the scaffold (preserving the marker) and discard
		// the old format section.
		if (File::Exists(scaffold)) {
			auto text = File::ReadAllText(scaffold);
			Check(text.HasValue(), "scaffold readable for migration test");
			if (text) {
				std::string oldLayout = text.Value().Std();
				oldLayout +=
					"\n#if defined(AE_FORMAT_CLAP)\n// ---------------------------------------------------------------------------\n// CLAP entry point\n// old format section\n#endif // AE_FORMAT_CLAP\n";
				auto wr = File::WriteAllText(scaffold, oldLayout);
				Check(wr.HasValue(), "scaffold converted to old layout");
			}
		}
		auto r3 = ExportBundle::Export(req);
		Check(r3.HasValue(), "migration re-export ok");
		if (File::Exists(scaffold)) {
			auto text = File::ReadAllText(scaffold);
			Check(text.HasValue(), "scaffold readable after migration");
			if (text) {
				const std::string& s = text.Value().Std();
				Check(s.find("Copilot customization marker") != std::string::npos,
					  "migration preserves Copilot work");
				Check(s.find("old format section") == std::string::npos,
					  "migration discards old format section");
				Check(s.find("// CLAP entry point") == std::string::npos,
					  "migration removes CLAP entry point marker");
			}
		}
		// CRLF migration test: same as above but with CRLF line endings
		// (Copilot/VS Code on Windows may save with CRLF). The migration
		// must still detect the old layout and extract the scaffold.
		if (File::Exists(scaffold)) {
			auto text = File::ReadAllText(scaffold);
			Check(text.HasValue(), "scaffold readable for CRLF migration test");
			if (text) {
				std::string crlfLayout;
				const std::string& src = text.Value().Std();
				for (char c : src) {
					if (c == '\n') crlfLayout += "\r\n";
					else crlfLayout += c;
				}
				crlfLayout +=
					"#if defined(AE_FORMAT_CLAP)\r\n// ---------------------------------------------------------------------------\r\n// CLAP entry point\r\n// old CRLF format section\r\n#endif // AE_FORMAT_CLAP\r\n";
				auto wr = File::WriteAllText(scaffold, crlfLayout);
				Check(wr.HasValue(), "scaffold converted to CRLF old layout");
			}
		}
		auto r4 = ExportBundle::Export(req);
		Check(r4.HasValue(), "CRLF migration re-export ok");
		if (File::Exists(scaffold)) {
			auto text = File::ReadAllText(scaffold);
			Check(text.HasValue(), "scaffold readable after CRLF migration");
			if (text) {
				const std::string& s = text.Value().Std();
				Check(s.find("Copilot customization marker") != std::string::npos,
					  "CRLF migration preserves Copilot work");
				Check(s.find("old CRLF format section") == std::string::npos,
					  "CRLF migration discards old format section");
				Check(s.find("// CLAP entry point") == std::string::npos,
					  "CRLF migration removes CLAP entry point marker");
			}
		}
	}
	File::RemoveAll(dir);
}

void TestScaffoldIdentityPatch() {
	// Verify that Plugin Setup identity changes patch the scaffold's 10
	// constants on re-export without touching Copilot's DSP/editor work.
	Path dir = File::TempDirectory().Value().Child("ae_export_patch");
	File::RemoveAll(dir);
	ExportRequest req = MakeRequest(dir);
	// MakeRequest: name=WarmEQ, vendor=Acme, bundleId=com.acme.warmeq,
	// version=1.2.3, numInputs/Outputs default 2, isSynth=false,
	// midiInput=true, website/pluginDescription empty.
	auto r = ExportBundle::Export(req);
	Check(r.HasValue(), "patch test initial export ok");
	if (!r) {
		File::RemoveAll(dir);
		return;
	}
	const Path scaffold = dir.Child("source").Child("PluginEntry.cpp");
	Check(File::Exists(scaffold), "patch test scaffold exists");
	if (!File::Exists(scaffold)) {
		File::RemoveAll(dir);
		return;
	}
	// Simulate Copilot customization: append marker + custom DSP function.
	{
		auto text = File::ReadAllText(scaffold);
		Check(text.HasValue(), "patch test scaffold readable");
		if (!text) {
			File::RemoveAll(dir);
			return;
		}
		std::string modified = text.Value().Std();
		modified += "\n// Copilot DSP customization - must survive patch\n";
		modified += "float CopilotCustomDsp(float x) { return x * 2.0f; }\n";
		// Also corrupt the identity constants to simulate stale values
		// (as if user changed Plugin Setup but scaffold wasn't updated).
		// Replace kNumInputs = 2u with kNumInputs = 99u to prove patching.
		size_t pos = modified.find("kNumInputs = ");
		if (pos != std::string::npos) {
			size_t numStart = modified.find_first_of("0123456789", pos);
			size_t numEnd = modified.find_first_not_of("0123456789", numStart);
			modified.replace(numStart, numEnd - numStart, "99");
		}
		auto wr = File::WriteAllText(scaffold, modified);
		Check(wr.HasValue(), "patch test scaffold modified");
	}
	// Change Plugin Setup: new identity + channels + synth flags.
	ExportRequest req2 = req;
	req2.project.description.name = "WarmEQ2";
	req2.project.description.vendor = "Acme2";
	req2.project.description.bundleId = "com.acme.warmeq2";
	req2.project.description.version = "2.0.0";
	req2.project.description.website = "acme2.dev";
	req2.project.description.pluginDescription = "New desc";
	req2.project.description.numInputs = 4;
	req2.project.description.numOutputs = 6;
	req2.project.description.channelLayout = "5.1"; // must match numOutputs
	req2.project.description.isSynth = true;
	req2.project.description.auMainType = "kAudioUnitType_MusicDevice";
	req2.project.description.midiInput = false;
	// Note: name change means new .aeproj filename, but scaffold path is
	// fixed (source/PluginEntry.cpp), so patching still applies.
	auto r2 = ExportBundle::Export(req2);
	Check(r2.HasValue(), "patch test re-export ok");
	if (File::Exists(scaffold)) {
		auto text = File::ReadAllText(scaffold);
		Check(text.HasValue(), "patch test scaffold readable after re-export");
		if (text) {
			const std::string& s = text.Value().Std();
			// Copilot work preserved.
			Check(s.find("Copilot DSP customization") != std::string::npos,
				  "patch preserves Copilot DSP marker");
			Check(s.find("CopilotCustomDsp") != std::string::npos,
				  "patch preserves Copilot DSP function");
			// Identity patched to new Plugin Setup values.
			Check(s.find("kPluginId = \"com.acme.warmeq2\"") != std::string::npos,
				  "patch updates kPluginId (Bundle Id)");
			Check(s.find("kPluginName = \"WarmEQ2\"") != std::string::npos,
				  "patch updates kPluginName");
			Check(s.find("kPluginVendor = \"Acme2\"") != std::string::npos,
				  "patch updates kPluginVendor");
			Check(s.find("kPluginVersion = \"2.0.0\"") != std::string::npos,
				  "patch updates kPluginVersion");
			Check(s.find("kPluginUrl = \"acme2.dev\"") != std::string::npos,
				  "patch updates kPluginUrl (Website)");
			Check(s.find("kPluginDescription = \"New desc\"") != std::string::npos,
				  "patch updates kPluginDescription");
			Check(s.find("kNumInputs = 4u") != std::string::npos,
				  "patch updates kNumInputs (Channels)");
			Check(s.find("kNumOutputs = 6u") != std::string::npos,
				  "patch updates kNumOutputs (Channels)");
			Check(s.find("kIsSynth = true") != std::string::npos,
				  "patch updates kIsSynth");
			Check(s.find("kMidiInput = false") != std::string::npos,
				  "patch updates kMidiInput");
			// Stale value gone.
			Check(s.find("kNumInputs = 99u") == std::string::npos,
				  "patch removes stale kNumInputs");
			// Param tables untouched (still 4 params from MakeAeu(4)).
			Check(s.find("kNumParams = 4u") != std::string::npos,
				  "patch preserves kNumParams (design, not Plugin Setup)");
		}
	}
	File::RemoveAll(dir);
}

void TestScaffoldFeaturePatch() {
	// Verify that missing scaffold feature symbols (liveDsp, hostTempoBpm,
	// AeEditorValueOverride, peak-hold) are added to old scaffolds on re-export.
	Path dir = File::TempDirectory().Value().Child("ae_export_feature_patch");
	File::RemoveAll(dir);
	ExportRequest req = MakeRequest(dir);
	auto r = ExportBundle::Export(req);
	Check(r.HasValue(), "feature patch test initial export ok");
	if (!r) {
		File::RemoveAll(dir);
		return;
	}
	const Path scaffold = dir.Child("source").Child("PluginEntry.cpp");
	Check(File::Exists(scaffold), "feature patch test scaffold exists");
	if (!File::Exists(scaffold)) {
		File::RemoveAll(dir);
		return;
	}
	// Simulate old scaffold: remove the new feature symbols.
	{
		auto text = File::ReadAllText(scaffold);
		Check(text.HasValue(), "feature patch test scaffold readable");
		if (!text) {
			File::RemoveAll(dir);
			return;
		}
		std::string modified = text.Value().Std();
		// Remove liveDsp callback.
		size_t pos = modified.find("\tconst AeDspState* (*liveDsp)(void* ctx) = nullptr;");
		if (pos != std::string::npos) {
			size_t end = modified.find('\n', pos);
			modified.erase(pos, end - pos + 1);
		}
		// Remove live[4] and hostTempoBpm from AeDspState.
		pos = modified.find("\tstd::atomic<float> live[4]{};");
		if (pos != std::string::npos) {
			size_t end = modified.find('\n', pos);
			modified.erase(pos, end - pos + 1);
		}
		pos = modified.find("\tstd::atomic<double> hostTempoBpm{0.0};");
		if (pos != std::string::npos) {
			size_t end = modified.find('\n', pos);
			modified.erase(pos, end - pos + 1);
		}
		// Remove AeEditorValueOverride function.
		pos = modified.find("inline bool AeEditorValueOverride");
		if (pos != std::string::npos) {
			size_t end = modified.find("\n}\n", pos);
			if (end != std::string::npos) {
				modified.erase(pos, end - pos + 3);
			}
		}
		// Remove peak-hold structs/functions.
		pos = modified.find("struct AePeakHoldState {");
		if (pos != std::string::npos) {
			size_t end = modified.find("\n}\n", pos);
			if (end != std::string::npos) {
				modified.erase(pos, end - pos + 3);
			}
		}
		pos = modified.find("inline int64_t AeEditorNowMs()");
		if (pos != std::string::npos) {
			size_t end = modified.find("\n}\n", pos);
			if (end != std::string::npos) {
				modified.erase(pos, end - pos + 3);
			}
		}
		pos = modified.find("inline void AeEditorUpdatePeakHold");
		if (pos != std::string::npos) {
			size_t end = modified.find("\n}\n", pos);
			if (end != std::string::npos) {
				modified.erase(pos, end - pos + 3);
			}
		}
		// Remove peakHold member from AeEditorState.
		pos = modified.find("\tAePeakHoldState peakHold;");
		if (pos != std::string::npos) {
			size_t end = modified.find('\n', pos);
			modified.erase(pos, end - pos + 1);
		}
		auto wr = File::WriteAllText(scaffold, modified);
		Check(wr.HasValue(), "feature patch test scaffold modified (old version)");
	}
	// Re-export: feature patch should add missing symbols back.
	auto r2 = ExportBundle::Export(req);
	Check(r2.HasValue(), "feature patch test re-export ok");
	if (File::Exists(scaffold)) {
		auto text = File::ReadAllText(scaffold);
		Check(text.HasValue(), "feature patch test scaffold readable after re-export");
		if (text) {
			const std::string& s = text.Value().Std();
			// Feature symbols should be present again.
			Check(s.find("(*liveDsp)") != std::string::npos,
				  "feature patch adds liveDsp callback");
			Check(s.find("std::atomic<float> live[4]") != std::string::npos,
				  "feature patch adds live[4] to AeDspState");
			Check(s.find("std::atomic<double> hostTempoBpm") != std::string::npos,
				  "feature patch adds hostTempoBpm to AeDspState");
			Check(s.find("AeEditorValueOverride") != std::string::npos,
				  "feature patch adds AeEditorValueOverride function");
			Check(s.find("struct AePeakHoldState") != std::string::npos,
				  "feature patch adds AePeakHoldState struct");
			Check(s.find("AeEditorUpdatePeakHold") != std::string::npos,
				  "feature patch adds AeEditorUpdatePeakHold function");
			Check(s.find("AePeakHoldState peakHold;") != std::string::npos,
				  "feature patch adds peakHold member to AeEditorState");
		}
	}
	File::RemoveAll(dir);
}

void TestEditorScaffoldFixes() {
	// Regression checks for the editor scaffold fixes (DPI scaling,
	// text rendering, hit-testing): the generated PluginEntry.cpp must
	// contain the corrected code paths.
	Path dir = File::TempDirectory().Value().Child("ae_export_scaffold_fix");
	File::RemoveAll(dir);
	ExportRequest req = MakeRequest(dir);
	auto r = ExportBundle::Export(req);
	Check(r.HasValue(), "scaffold-fix export ok");
	if (r) {
		const Path entry = dir.Child("source").Child("PluginEntry.cpp");
		Check(File::Exists(entry), "PluginEntry.cpp exists (scaffold fix)");
		if (File::Exists(entry)) {
			auto text = File::ReadAllText(entry);
			Check(text.HasValue(), "PluginEntry.cpp readable (scaffold fix)");
			if (text) {
				const std::string& s = text.Value().Std();
				// Wheel coordinates are screen-space: must convert.
				Check(s.find("ScreenToClient") != std::string::npos,
					  "wheel handler converts screen to client coords");
				// GDI text: wide-char API + baseline offset.
				Check(s.find("TextOutW") != std::string::npos,
					  "GDI replay uses TextOutW (UTF-8 safe)");
				Check(s.find("TextOutA") == std::string::npos,
					  "GDI replay no longer uses TextOutA");
				Check(s.find("tmAscent") != std::string::npos,
					  "GDI replay offsets text by font ascent (baseline)");
				// Measured centered text, no char-count estimates.
				Check(s.find("DrawTextCentered") != std::string::npos,
					  "template has DrawTextCentered command");
				Check(s.find("7.2f") == std::string::npos &&
						  s.find("6.6f") == std::string::npos,
					  "no char-count width estimates remain");
				// Skia: premultiplied, linear sampling, no static cache.
				Check(s.find("kPremul_SkAlphaType") != std::string::npos,
					  "Skia cache is premultiplied");
				Check(s.find("kUnpremul_SkAlphaType") == std::string::npos,
					  "no unpremultiplied Skia cache");
				Check(s.find("SkFilterMode::kLinear") != std::string::npos,
					  "Skia image sampling is linear");
				Check(s.find("static SkBitmap cache") == std::string::npos,
					  "no static shared Skia cache");
				// Letterbox scaling for sliced-image UIs.
				Check(s.find("letterbox") != std::string::npos,
					  "image path letterbox-scales to client rect");
				// AeAssetPathImpl must be static: every wrapper TU
				// includes the scaffold, so external linkage collides
				// at link time (LNK2005).
				Check(s.find("static const char* AeAssetPathImpl") !=
						  std::string::npos,
					  "AeAssetPathImpl has internal linkage");
				// AGENTS.md documents the text contract.
				const Path agents = dir.Child("AGENTS.md");
				if (File::Exists(agents)) {
					auto at = File::ReadAllText(agents);
					if (at) {
						Check(at.Value().Std().find("BASELINE") !=
								  std::string::npos,
							  "AGENTS.md documents baseline text contract");
					}
				}
			}
		}
		// CLAP set_scale must resize the editor.
		const Path clap = dir.Child("source").Child("PluginEntry_CLAP.cpp");
		if (File::Exists(clap)) {
			auto text = File::ReadAllText(clap);
			if (text) {
				Check(text.Value().Std().find("AeEditorResize") !=
						  std::string::npos,
					  "CLAP set_scale resizes editor");
			}
		}
	}
	File::RemoveAll(dir);
}

void TestDspInScaffold() {
	// Regression checks for DSP-in-scaffold: the scaffold must define
	// AeDspState + AeProcessAudio, and every wrapper must delegate to
	// AeProcessAudio instead of containing inline DSP.
	Path dir = File::TempDirectory().Value().Child("ae_export_dsp_scaffold");
	File::RemoveAll(dir);
	ExportRequest req = MakeRequest(dir);
	auto r = ExportBundle::Export(req);
	Check(r.HasValue(), "dsp-scaffold export ok");
	if (r) {
		const Path entry = dir.Child("source").Child("PluginEntry.cpp");
		Check(File::Exists(entry), "PluginEntry.cpp exists (dsp scaffold)");
		if (File::Exists(entry)) {
			auto text = File::ReadAllText(entry);
			Check(text.HasValue(), "PluginEntry.cpp readable (dsp scaffold)");
			if (text) {
				const std::string& s = text.Value().Std();
				Check(s.find("struct AeDspState") != std::string::npos,
					  "scaffold defines AeDspState");
				Check(s.find("AeProcessAudio") != std::string::npos,
					  "scaffold defines AeProcessAudio");
				Check(s.find("inline void AeProcessAudio") != std::string::npos,
					  "AeProcessAudio is inline (avoids LNK2005)");
			}
		}
		// Every wrapper must call AeProcessAudio.
		const char* wrappers[] = {
			"PluginEntry_CLAP.cpp",
			"PluginEntry_VST3.cpp",
			"PluginEntry_AAX.cpp",
			"PluginEntry_AU.cpp",
			"PluginEntry_Standalone.cpp",
		};
		for (const char* w : wrappers) {
			const Path wp = dir.Child("source").Child(w);
			if (File::Exists(wp)) {
				auto text = File::ReadAllText(wp);
				if (text) {
					Check(text.Value().Std().find("AeProcessAudio") !=
							  std::string::npos,
						  "wrapper delegates to AeProcessAudio");
				}
			}
		}
	}
	File::RemoveAll(dir);
}

void TestAaxTemplateFixes() {
	// Regression checks for AAX wrapper fixes: no UsesClientGUI (host GUI),
	// MIDI gated by if constexpr, wrapper-owned DSP state (no data-in port),
	// levels/spectrum wired in GUI.
	Path dir = File::TempDirectory().Value().Child("ae_export_aax_fixes");
	File::RemoveAll(dir);
	ExportRequest req = MakeRequest(dir);
	req.project.description.formats =
		plugin::PluginFormat::Aax | plugin::PluginFormat::Clap;
	auto r = ExportBundle::Export(req);
	Check(r.HasValue(), "aax-fixes export ok");
	if (r) {
		const Path aax = dir.Child("source").Child("PluginEntry_AAX.cpp");
		Check(File::Exists(aax), "PluginEntry_AAX.cpp exists (aax fixes)");
		if (File::Exists(aax)) {
			auto text = File::ReadAllText(aax);
			Check(text.HasValue(), "PluginEntry_AAX.cpp readable (aax fixes)");
			if (text) {
				const std::string& s = text.Value().Std();
				Check(s.find("AAX_eProperty_UsesClientGUI") == std::string::npos,
					  "AAX: no UsesClientGUI (custom editor)");
				Check(s.find("if constexpr (kIsSynth || kMidiInput)") !=
						  std::string::npos,
					  "AAX: MIDI gated by if constexpr");
				Check(s.find("ePortDsp") == std::string::npos,
					  "AAX: no ePortDsp (wrapper-owned state)");
				Check(s.find("mDspP") == std::string::npos,
					  "AAX: no mDspP field");
				Check(s.find("AeAaxGetDspState") != std::string::npos,
					  "AAX: wrapper-owned DSP state getter");
				Check(s.find("sAeAaxDspStates") != std::string::npos,
					  "AAX: per-instance DSP state map");
				Check(s.find("params.levels") != std::string::npos,
					  "AAX: levels wired in GUI");
				Check(s.find("params.spectrumBands") != std::string::npos,
					  "AAX: spectrum wired in GUI");
				Check(s.find("analyzer.Init(2048, 44100.0)") !=
						  std::string::npos,
					  "AAX: analyzer.Init (not init)");
				Check(s.find("meter.Reset()") != std::string::npos,
					  "AAX: meter.Reset (not init)");
				Check(s.find("analyzer.init(") == std::string::npos,
					  "AAX: no analyzer.init (lowercase)");
				Check(s.find("meter.init(") == std::string::npos,
					  "AAX: no meter.init (lowercase)");
				Check(s.find("AAX_IViewContainer.h") != std::string::npos,
					  "AAX: IViewContainer include for mouse forwarding");
				Check(s.find("HandleParameterMouseDown") !=
						  std::string::npos,
					  "AAX: mouse down forwarded to host");
				Check(s.find("HandleParameterMouseUp") !=
						  std::string::npos,
					  "AAX: mouse up forwarded to host");
				Check(s.find("AeAaxInstanceInit") != std::string::npos,
					  "AAX: instance init callback for DSP state");
				Check(s.find("AeAaxReleaseDspState") != std::string::npos,
					  "AAX: DSP state release helper");
				Check(s.find("AAX_eComponentInstanceInitAction_AddingNewInstance") !=
						  std::string::npos,
					  "AAX: AddingNewInstance action handled");
				Check(s.find("AAX_eComponentInstanceInitAction_RemovingInstance") !=
						  std::string::npos,
					  "AAX: RemovingInstance action handled");
				Check(s.find("AddProcessProc_Native(AeAaxProcess, properties, AeAaxInstanceInit)") !=
						  std::string::npos,
					  "AAX: instance init passed to AddProcessProc_Native");
				Check(s.find("AddInitProc") == std::string::npos,
					  "AAX: no AddInitProc (does not exist in SDK)");
				Check(s.find("AddTerminateProc") == std::string::npos,
					  "AAX: no AddTerminateProc (does not exist in SDK)");
			}
		}
		// Scaffold inputs-null guard.
		const Path entry = dir.Child("source").Child("PluginEntry.cpp");
		if (File::Exists(entry)) {
			auto text = File::ReadAllText(entry);
			if (text) {
				Check(text.Value().Std().find("(inputs && ch < numInCh)") !=
						  std::string::npos,
					  "scaffold: inputs null guard in AeProcessAudio");
			}
		}
	}
	File::RemoveAll(dir);
}

void TestAaxBindMechanism() {
	// Regression checks for AAX multi-instance bind mechanism: GUI posts
	// its pointer to its algorithm instance via PostPacket, process proc
	// registers GUI→DSP mapping, editor callbacks resolve own state.
	Path dir = File::TempDirectory().Value().Child("ae_export_aax_bind");
	File::RemoveAll(dir);
	ExportRequest req = MakeRequest(dir);
	req.project.description.formats =
		plugin::PluginFormat::Aax | plugin::PluginFormat::Clap;
	auto r = ExportBundle::Export(req);
	Check(r.HasValue(), "aax-bind export ok");
	if (r) {
		const Path aax = dir.Child("source").Child("PluginEntry_AAX.cpp");
		Check(File::Exists(aax), "PluginEntry_AAX.cpp exists (aax bind)");
		if (File::Exists(aax)) {
			auto text = File::ReadAllText(aax);
			Check(text.HasValue(), "PluginEntry_AAX.cpp readable (aax bind)");
			if (text) {
				const std::string& s = text.Value().Std();
				Check(s.find("struct AeAaxBind") != std::string::npos,
					  "AAX bind: AeAaxBind struct defined");
				Check(s.find("void* mGui") != std::string::npos,
					  "AAX bind: AeAaxBind has mGui field");
				Check(s.find("ePortBind") != std::string::npos,
					  "AAX bind: ePortBind port defined");
				Check(s.find("mBindP") != std::string::npos,
					  "AAX bind: mBindP field in AeAaxContext");
				Check(s.find("sAeAaxGuiDsp") != std::string::npos,
					  "AAX bind: GUI→DSP map defined");
				Check(s.find("AeAaxDspForGui") != std::string::npos,
					  "AAX bind: AeAaxDspForGui helper defined");
				Check(s.find("AeBindToInstance") != std::string::npos,
					  "AAX bind: AeBindToInstance method defined");
				Check(s.find("PostPacket(ePortBind") != std::string::npos,
					  "AAX bind: GUI posts bind packet");
				Check(s.find("sAeAaxGuiDsp[inst->mBindP->mGui]") !=
						  std::string::npos,
					  "AAX bind: process proc registers binding");
				Check(s.find("AeAaxDspForGui(ctx)") != std::string::npos,
					  "AAX bind: editor callbacks use AeAaxDspForGui");
				Check(s.find("sAeAaxGuiDsp.erase(this)") !=
						  std::string::npos,
					  "AAX bind: GUI destructor erases binding");
				Check(s.find("AddDataInPort(ePortBind") !=
						  std::string::npos,
					  "AAX bind: bind port registered in Describe");
			}
		}
	}
	File::RemoveAll(dir);
}

void TestAaxMultiDescriptor() {
	// Regression checks for AAX multi-descriptor registration: effects
	// with stereo output register Mono, Stereo, and Mono-to-Stereo
	// descriptors so Pro Tools shows the right option per track type.
	Path dir = File::TempDirectory().Value().Child("ae_export_aax_multi");
	File::RemoveAll(dir);
	ExportRequest req = MakeRequest(dir);
	req.project.description.formats =
		plugin::PluginFormat::Aax | plugin::PluginFormat::Clap;
	req.project.description.numInputs = 2;
	req.project.description.numOutputs = 2;
	req.project.description.isSynth = false;
	req.project.description.midiInput = false;
	auto r = ExportBundle::Export(req);
	Check(r.HasValue(), "aax-multi export ok");
	if (r) {
		const Path aax = dir.Child("source").Child("PluginEntry_AAX.cpp");
		Check(File::Exists(aax), "PluginEntry_AAX.cpp exists (aax multi)");
		if (File::Exists(aax)) {
			auto text = File::ReadAllText(aax);
			Check(text.HasValue(), "PluginEntry_AAX.cpp readable (aax multi)");
			if (text) {
				const std::string& s = text.Value().Std();
				Check(s.find("AeAaxAddDescriptor") != std::string::npos,
					  "AAX multi: AeAaxAddDescriptor helper defined");
				Check(s.find("AAX_eStemFormat_Mono") != std::string::npos,
					  "AAX multi: Mono stem format used");
				Check(s.find("AAX_eStemFormat_Stereo") != std::string::npos,
					  "AAX multi: Stereo stem format used");
				Check(s.find(".mono\"") != std::string::npos,
					  "AAX multi: Mono descriptor effect ID");
				Check(s.find(".mono2stereo\"") != std::string::npos,
					  "AAX multi: Mono-to-Stereo descriptor effect ID");
				Check(s.find("DescribeAeAaxAlgorithm(compDesc, inStem, outStem, plugInIdNative, plugInIdAudioSuite)") !=
						  std::string::npos,
					  "AAX multi: Describe takes stem format and PlugInID params");
				Check(s.find("AeAaxAddDescriptor(outCollection,") != std::string::npos &&
					  s.find("plugInIdNative") != std::string::npos,
					  "AAX multi: AddDescriptor takes PlugInID params");
			}
		}
	}
	File::RemoveAll(dir);
}

void TestWrapperBackup() {
	// Re-export with a hand-modified wrapper must back it up to
	// .pre-export.bak and record it in the manifest.
	Path dir = File::TempDirectory().Value().Child("ae_export_wrapper_backup");
	File::RemoveAll(dir);
	ExportRequest req = MakeRequest(dir);
	auto r1 = ExportBundle::Export(req);
	Check(r1.HasValue(), "wrapper-backup first export ok");
	if (r1) {
		Check(r1.Value().backedUpFiles.empty(),
			  "wrapper-backup: first export has no backups");
		// Hand-modify the CLAP wrapper.
		const Path clap = dir.Child("source").Child("PluginEntry_CLAP.cpp");
		if (File::Exists(clap)) {
			auto text = File::ReadAllText(clap);
			if (text) {
				const std::string modified =
					text.Value().Std() + "\n// HAND-FIX-MARKER\n";
				File::WriteAllText(clap, modified);
			}
		}
		// Re-export: wrapper differs, must be backed up.
		auto r2 = ExportBundle::Export(req);
		Check(r2.HasValue(), "wrapper-backup re-export ok");
		if (r2) {
			Check(!r2.Value().backedUpFiles.empty(),
				  "wrapper-backup: re-export records backup");
			const Path bak = Path(clap.ToString().Std() + ".pre-export.bak");
			Check(File::Exists(bak),
				  "wrapper-backup: .pre-export.bak file exists");
			if (File::Exists(bak)) {
				auto bakText = File::ReadAllText(bak);
				if (bakText) {
					Check(bakText.Value().Std().find("HAND-FIX-MARKER") !=
							  std::string::npos,
						  "wrapper-backup: backup contains hand-fix");
				}
			}
		}
	}
	File::RemoveAll(dir);
}

void TestStandaloneInteractive() {
	// Standalone wrapper must include miniaudio, CLI flags, and the
	// interactive app structure.
	Path dir = File::TempDirectory().Value().Child("ae_export_standalone_interactive");
	File::RemoveAll(dir);
	ExportRequest req = MakeRequest(dir);
	auto r = ExportBundle::Export(req);
	Check(r.HasValue(), "standalone-interactive export ok");
	if (r) {
		const Path standalone =
			dir.Child("source").Child("PluginEntry_Standalone.cpp");
		Check(File::Exists(standalone), "standalone wrapper exists");
		if (File::Exists(standalone)) {
			auto text = File::ReadAllText(standalone);
			if (text) {
				const std::string s = text.Value().Std();
				Check(s.find("miniaudio.h") != std::string::npos,
					  "standalone includes miniaudio.h");
				Check(s.find("MINIAUDIO_IMPLEMENTATION") != std::string::npos,
					  "standalone defines MINIAUDIO_IMPLEMENTATION");
				Check(s.find("--offline") != std::string::npos,
					  "standalone has --offline flag");
				Check(s.find("--screenshot") != std::string::npos,
					  "standalone has --screenshot flag");
				Check(s.find("AE_EDITOR_SCREENSHOT") != std::string::npos,
					  "standalone has AE_EDITOR_SCREENSHOT env");
				Check(s.find("AeRunInteractive") != std::string::npos,
					  "standalone has interactive runner");
				Check(s.find("AeAudioEngine") != std::string::npos,
					  "standalone has audio engine");
				Check(s.find("AeStandaloneConfig") != std::string::npos,
					  "standalone has config struct");
				Check(s.find("AeSettingsBar") != std::string::npos,
					  "standalone has settings bar");
				Check(s.find("AeMidiStub") != std::string::npos,
					  "standalone has MIDI stub");
				Check(s.find("AeProcessAudio") != std::string::npos,
					  "standalone calls AeProcessAudio");
				Check(s.find("AeRunOffline") != std::string::npos,
					  "standalone has offline runner");
				Check(s.find("AeRunScreenshot") != std::string::npos,
					  "standalone has screenshot runner");
				Check(s.find("std::make_unique<AeAudioEngine>") !=
						  std::string::npos,
					  "standalone heap-allocates AeAudioEngine (no stack overflow)");
				Check(s.find("std::make_unique<AeEditorState>") !=
						  std::string::npos,
					  "standalone heap-allocates AeEditorState");
				Check(s.find("WinMain") != std::string::npos,
					  "standalone has WinMain for WIN32_EXECUTABLE (no console window)");
			}
		}
		// AGENTS.md must document the interactive app.
		const Path agents = dir.Child("AGENTS.md");
		if (File::Exists(agents)) {
			auto text = File::ReadAllText(agents);
			if (text) {
				const std::string s = text.Value().Std();
				Check(s.find("Standalone app") != std::string::npos,
					  "AGENTS.md documents Standalone app");
				Check(s.find("miniaudio") != std::string::npos,
					  "AGENTS.md mentions miniaudio");
				Check(s.find("--offline") != std::string::npos,
					  "AGENTS.md documents --offline");
				Check(s.find("--screenshot") != std::string::npos,
					  "AGENTS.md documents --screenshot");
			}
		}
		// AEPlugin.cmake must build Standalone as GUI-subsystem (no console window).
		const Path aeplugin = dir.Child("cmake").Child("AEPlugin.cmake");
		if (File::Exists(aeplugin)) {
			auto text = File::ReadAllText(aeplugin);
			if (text) {
				const std::string s = text.Value().Std();
				Check(s.find("WIN32_EXECUTABLE") != std::string::npos,
					  "AEPlugin.cmake sets WIN32_EXECUTABLE for standalone (no console window)");
			}
		}
	}
	File::RemoveAll(dir);
}

void TestHostTempoWiring() {
	// Host tempo must be read in every wrapper into
	// AeDspState::hostTempoBpm, and the editor value override hook
	// must be called in every wrapper's value callback.
	Path dir = File::TempDirectory().Value().Child("ae_export_host_tempo");
	File::RemoveAll(dir);
	ExportRequest req = MakeRequest(dir);
	auto r = ExportBundle::Export(req);
	Check(r.HasValue(), "host-tempo export ok");
	if (r) {
		// Scaffold: hostTempoBpm field + override hook.
		const Path scaffold = dir.Child("source").Child("PluginEntry.cpp");
		Check(File::Exists(scaffold), "scaffold exists");
		if (File::Exists(scaffold)) {
			auto text = File::ReadAllText(scaffold);
			if (text) {
				const std::string s = text.Value().Std();
				Check(s.find("hostTempoBpm") != std::string::npos,
					  "scaffold has hostTempoBpm");
				Check(s.find("AeEditorValueOverride") != std::string::npos,
					  "scaffold has AeEditorValueOverride hook");
			}
		}
		// VST3: processContext tempo + override in EditorParamValue.
		const Path vst3 = dir.Child("source").Child("PluginEntry_VST3.cpp");
		if (File::Exists(vst3)) {
			auto text = File::ReadAllText(vst3);
			if (text) {
				const std::string s = text.Value().Std();
				Check(s.find("processContext->tempo") != std::string::npos,
					  "VST3 reads processContext tempo");
				Check(s.find("kTempoValid") != std::string::npos,
					  "VST3 checks kTempoValid");
				Check(s.find("AeEditorValueOverride") != std::string::npos,
					  "VST3 calls AeEditorValueOverride");
			}
		}
		// CLAP: transport tempo + override in EdValue.
		const Path clap = dir.Child("source").Child("PluginEntry_CLAP.cpp");
		if (File::Exists(clap)) {
			auto text = File::ReadAllText(clap);
			if (text) {
				const std::string s = text.Value().Std();
				Check(s.find("transport->tempo") != std::string::npos,
					  "CLAP reads transport tempo");
				Check(s.find("CLAP_TRANSPORT_HAS_TEMPO") != std::string::npos,
					  "CLAP checks CLAP_TRANSPORT_HAS_TEMPO");
				Check(s.find("AeEditorValueOverride") != std::string::npos,
					  "CLAP calls AeEditorValueOverride");
			}
		}
		// AAX: Transport node + UsesTransport + GetCurrentTempo + override.
		const Path aax = dir.Child("source").Child("PluginEntry_AAX.cpp");
		if (File::Exists(aax)) {
			auto text = File::ReadAllText(aax);
			if (text) {
				const std::string s = text.Value().Std();
				Check(s.find("AAX_eMIDINodeType_Transport") != std::string::npos,
					  "AAX registers Transport node");
				Check(s.find("AAX_eProperty_UsesTransport") != std::string::npos,
					  "AAX sets UsesTransport property");
				Check(s.find("GetCurrentTempo") != std::string::npos,
					  "AAX reads GetCurrentTempo");
				Check(s.find("AeEditorValueOverride") != std::string::npos,
					  "AAX calls AeEditorValueOverride");
			}
		}
		// AU: transport state + override in AeAuEdValue.
		const Path au = dir.Child("source").Child("PluginEntry_AU.cpp");
		if (File::Exists(au)) {
			auto text = File::ReadAllText(au);
			if (text) {
				const std::string s = text.Value().Std();
				Check(s.find("CallHostBeatAndTempo") != std::string::npos,
					  "AU reads CallHostBeatAndTempo");
				Check(s.find("AeEditorValueOverride") != std::string::npos,
					  "AU calls AeEditorValueOverride");
			}
		}
		// Standalone: override in AeLiveValue.
		const Path standalone =
			dir.Child("source").Child("PluginEntry_Standalone.cpp");
		if (File::Exists(standalone)) {
			auto text = File::ReadAllText(standalone);
			if (text) {
				const std::string s = text.Value().Std();
				Check(s.find("AeEditorValueOverride") != std::string::npos,
					  "Standalone calls AeEditorValueOverride");
			}
		}
		// AGENTS.md must document host tempo.
		const Path agents = dir.Child("AGENTS.md");
		if (File::Exists(agents)) {
			auto text = File::ReadAllText(agents);
			if (text) {
				const std::string s = text.Value().Std();
				Check(s.find("hostTempoBpm") != std::string::npos,
					  "AGENTS.md documents hostTempoBpm");
				Check(s.find("AeEditorValueOverride") != std::string::npos,
					  "AGENTS.md documents AeEditorValueOverride");
			}
		}
	}
	File::RemoveAll(dir);
}

void TestLiveDspWiring() {
	// liveDsp must be wired in every wrapper, and the scaffold must
	// provide per-instance live storage + peak-hold state.
	Path dir = File::TempDirectory().Value().Child("ae_export_live_dsp");
	File::RemoveAll(dir);
	ExportRequest req = MakeRequest(dir);
	auto r = ExportBundle::Export(req);
	Check(r.HasValue(), "live-dsp export ok");
	if (r) {
		// Scaffold: liveDsp callback, live storage, peak-hold.
		const Path scaffold = dir.Child("source").Child("PluginEntry.cpp");
		Check(File::Exists(scaffold), "scaffold exists");
		if (File::Exists(scaffold)) {
			auto text = File::ReadAllText(scaffold);
			if (text) {
				const std::string s = text.Value().Std();
				Check(s.find("liveDsp") != std::string::npos,
					  "scaffold declares liveDsp callback");
				Check(s.find("std::atomic<float> live[4]") != std::string::npos,
					  "scaffold has per-instance live storage");
				Check(s.find("AePeakHoldState") != std::string::npos,
					  "scaffold has AePeakHoldState");
				Check(s.find("AeEditorUpdatePeakHold") != std::string::npos,
					  "scaffold has peak-hold update");
				Check(s.find("AePeakHoldState peakHold") != std::string::npos,
					  "scaffold editor state holds peak-hold");
			}
		}
		// Every wrapper must wire params.liveDsp.
		const char* wrappers[] = {"PluginEntry_CLAP.cpp", "PluginEntry_VST3.cpp",
								  "PluginEntry_AAX.cpp", "PluginEntry_AU.cpp",
								  "PluginEntry_Standalone.cpp"};
		for (const char* w : wrappers) {
			const Path p = dir.Child("source").Child(w);
			Check(File::Exists(p), "wrapper exists");
			if (File::Exists(p)) {
				auto text = File::ReadAllText(p);
				if (text) {
					const std::string s = text.Value().Std();
					Check(s.find("params.liveDsp") != std::string::npos,
						  "wrapper wires liveDsp");
				}
			}
		}
		// VST3 needs the LiveDsp accessor on AePlugin.
		const Path vst3 = dir.Child("source").Child("PluginEntry_VST3.cpp");
		if (File::Exists(vst3)) {
			auto text = File::ReadAllText(vst3);
			if (text) {
				const std::string s = text.Value().Std();
				Check(s.find("LiveDsp()") != std::string::npos,
					  "VST3 has LiveDsp accessor");
			}
		}
		// AGENTS.md must document the multi-instance contract.
		const Path agents = dir.Child("AGENTS.md");
		if (File::Exists(agents)) {
			auto text = File::ReadAllText(agents);
			if (text) {
				const std::string s = text.Value().Std();
				Check(s.find("liveDsp") != std::string::npos,
					  "AGENTS.md documents liveDsp");
				Check(s.find("peakHold") != std::string::npos,
					  "AGENTS.md documents peak-hold");
			}
		}
	}
	File::RemoveAll(dir);
}

int main() {
	TestExportWritesBundle();
	TestExportParamRanges();
	TestExportStandaloneFormat();
	TestExportCopiesUiAssets();
	TestExportInstalledSdkLayout();
	TestValidationGate();
	TestDerivedIds();
	TestIdeSpecificFiles();
	TestSkiaTemplate();
	TestSplitPluginEntry();
	TestScaffoldIdentityPatch();
	TestScaffoldFeaturePatch();
	TestEditorScaffoldFixes();
	TestDspInScaffold();
	TestAaxTemplateFixes();
	TestAaxBindMechanism();
	TestAaxMultiDescriptor();
	TestWrapperBackup();
	TestStandaloneInteractive();
	TestLiveDspWiring();
	TestHostTempoWiring();

	if (g_failures != 0) {
		std::printf("%d test(s) failed\n", g_failures);
		return 1;
	}
	std::printf("M10.2 project export tests passed\n");
	return 0;
}
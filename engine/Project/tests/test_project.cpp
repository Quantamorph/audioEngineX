// M7.2 tests - .aeproj project model JSON round-trip + file load/save.
#include <ae/project/Project.h>

#include <ae/core/File.h>
#include <ae/core/Path.h>

#include <cstdio>

using namespace ae;

namespace {

int g_failures = 0;

void Check(bool cond, const char* what) {
	if (!cond) {
		std::printf("FAIL: %s\n", what);
		++g_failures;
	}
}

Project MakeProject() {
	Project p;
	p.description.name = "Gain";
	p.description.vendor = "audioEngine";
	p.description.version = "1.2.3";
	p.description.bundleId = "com.audioengine.gain";
	p.description.uniqueId = "AeGn";
	p.description.formats = plugin::PluginFormat::Vst3 | plugin::PluginFormat::Clap;
	p.description.numInputs = 2;
	p.description.numOutputs = 2;
	p.description.copyright = "audioEngine All Rights Reserved";
	p.description.website = "audioengine.dev";
	p.description.email = "dev@audioengine.dev";
	p.description.pluginDescription = "A simple gain plugin";
	p.description.manufacturerCode = "AeGn";
	p.description.auExportPrefix = "_Gain";
	p.description.auMainType = "kAudioUnitType_Effect";
	p.description.vst3Category = "Fx";
	p.description.aaxCategory = "Effect";
	p.description.lv2Uri = "https://audioengine.dev/plugins/gain";
	p.description.isSynth = false;
	p.description.midiInput = true;
	p.description.midiOutput = false;
	p.build.format = "CMake";
	p.build.ideTarget = "vs2026";
	p.build.headlessBuild = true;
	p.build.projectFolder = "E:/dev/plugins/Gain";
	p.build.activeIde = "vscode";
	p.build.buildType = "Debug";
	p.build.vst3SdkDir = "E:/sdk/vst3sdk";
	p.build.aaxSdkDir = "E:/sdk/aaxsdk";
	p.build.clapSdkDir = "E:/sdk/clap/include";
	p.build.auSdkDir = "/opt/AudioUnitSDK";
	return p;
}

void TestRoundTrip() {
	Project p = MakeProject();
	Json j = p.ToJson();
	auto r = Project::FromJson(j);
	Check(r.HasValue(), "fromjson ok");
	if (r) {
		const Project& q = r.Value();
		Check(q.description.name == p.description.name, "name round-trip");
		Check(q.description.vendor == p.description.vendor, "vendor round-trip");
		Check(q.description.version == "1.2.3", "version string round-trip");
		Check(q.description.bundleId == p.description.bundleId, "bundleId round-trip");
		Check(q.description.uniqueId == "AeGn", "uniqueId round-trip");
		Check(q.description.HasFormat(plugin::PluginFormat::Vst3), "vst3 format");
		Check(q.description.HasFormat(plugin::PluginFormat::Clap), "clap format");
		Check(!q.description.HasFormat(plugin::PluginFormat::Aax), "no aax");
		Check(q.description.numInputs == 2 && q.description.numOutputs == 2, "io round-trip");
		Check(q.description.copyright == p.description.copyright, "copyright round-trip");
		Check(q.description.website == p.description.website, "website round-trip");
		Check(q.description.email == p.description.email, "email round-trip");
		Check(q.description.pluginDescription == p.description.pluginDescription, "desc round-trip");
		Check(q.description.manufacturerCode == "AeGn", "manufacturer code round-trip");
		Check(q.description.auExportPrefix == "_Gain", "au prefix round-trip");
		Check(q.description.auMainType == "kAudioUnitType_Effect", "au main type round-trip");
		Check(q.description.vst3Category == "Fx", "vst3 category round-trip");
		Check(q.description.aaxCategory == "Effect", "aax category round-trip");
		Check(q.description.lv2Uri == p.description.lv2Uri, "lv2 uri round-trip");
		Check(!q.description.isSynth, "isSynth round-trip");
		Check(q.description.midiInput && !q.description.midiOutput, "midi flags round-trip");
		Check(q.build.format == "CMake", "build format");
		Check(q.build.ideTarget == "vs2026", "ide target");
		Check(q.build.headlessBuild, "headless");
		Check(q.build.projectFolder == p.build.projectFolder, "project folder round-trip");
		Check(q.build.activeIde == p.build.activeIde, "active ide round-trip");
		Check(q.build.buildType == p.build.buildType, "build type round-trip");
		Check(q.build.vst3SdkDir == p.build.vst3SdkDir, "vst3 sdk dir round-trip");
		Check(q.build.aaxSdkDir == p.build.aaxSdkDir, "aax sdk dir round-trip");
		Check(q.build.clapSdkDir == p.build.clapSdkDir, "clap sdk dir round-trip");
		Check(q.build.auSdkDir == p.build.auSdkDir, "au sdk dir round-trip");
		Check(q.version == Project::kCurrentVersion, "version current");
	}
}

void TestJsonShape() {
	Project p = MakeProject();
	Json j = p.ToJson();
	Check(j.IsObject(), "root object");
	Check(j.Find("version") != nullptr, "has version");
	Check(j.Find("description") != nullptr, "has description");
	Check(j.Find("build") != nullptr, "has build");
	// Formats serialized as array of strings.
	const Json* formats = j.Find("description")->Find("formats");
	Check(formats && formats->IsArray() && formats->Size() == 2, "formats array");
}

void TestDefaults() {
	// Missing fields take defaults; unknown fields ignored (forward-compat).
	Json j = Json::Object();
	j.Set("version", Json(1));
	Json desc = Json::Object();
	desc.Set("name", Json("X"));
	desc.Set("unknownField", Json(123)); // ignored
	j.Set("description", desc);
	auto r = Project::FromJson(j);
	Check(r.HasValue(), "defaults parse");
	if (r) {
		Check(r.Value().description.name == "X", "name set");
		Check(r.Value().description.vendor.Empty(), "vendor default empty");
		Check(r.Value().build.ideTarget.Empty(), "ideTarget default empty");
		Check(r.Value().build.projectFolder.Empty(), "projectFolder default empty");
		Check(r.Value().build.activeIde.Empty(), "activeIde default empty");
		Check(r.Value().build.buildType.Std() == "Release", "buildType default Release");
		Check(r.Value().build.vst3SdkDir.Empty(), "vst3SdkDir default empty");
		Check(r.Value().build.aaxSdkDir.Empty(), "aaxSdkDir default empty");
		Check(r.Value().build.clapSdkDir.Empty(), "clapSdkDir default empty");
		Check(r.Value().build.auSdkDir.Empty(), "auSdkDir default empty");
	}
}

void TestErrors() {
	Json notObj = Json::Array();
	Check(!Project::FromJson(notObj).HasValue(), "non-object root fails");
}

void TestAeuRoundTrip() {
	AeuTree t;
	t.root.kind = AeuNodeKind::Panel;
	t.root.w = 400.0f;
	t.root.h = 300.0f;

	AeuNode knob;
	knob.kind = AeuNodeKind::Knob;
	knob.x = 20.0f;
	knob.y = 20.0f;
	knob.w = 64.0f;
	knob.h = 64.0f;
	knob.parameterIndex = 0;
	knob.minValue = 20.0f;
	knob.maxValue = 20000.0f;
	knob.defaultValue = 0.25f;
	knob.stepValue = 10.0f;
	knob.unit = "Hz";
	t.root.children.push_back(knob);

	AeuNode label;
	label.kind = AeuNodeKind::Label;
	label.text = "Gain";
	label.parameterIndex = -1;
	t.root.children.push_back(label);

	Json j = t.ToJson();
	auto r = AeuTree::FromJson(j);
	Check(r.HasValue(), "aeu parse");
	if (r) {
		Check(r.Value().root.kind == AeuNodeKind::Panel, "root kind");
		Check(r.Value().CountNodes() == 3, "count nodes");
		const AeuNode& k = r.Value().root.children[0];
		Check(k.kind == AeuNodeKind::Knob && k.parameterIndex == 0, "knob binding");
		Check(k.minValue == 20.0f && k.maxValue == 20000.0f, "knob range roundtrip");
		Check(k.defaultValue == 0.25f && k.stepValue == 10.0f, "knob default/step roundtrip");
		Check(k.unit == "Hz", "knob unit roundtrip");
		Check(k.ToReal(0.25f) == 5015.0f, "knob ToReal");
		Check(k.ToNormalized(5015.0f) == 0.25f, "knob ToNormalized");
		Check(r.Value().root.children[1].text == "Gain", "label text");
	}
}

void TestAeuErrors() {
	Json notObj = Json::Array();
	Check(!AeuTree::FromJson(notObj).HasValue(), "aeu non-object fails");
	Json badChildren = Json::Object();
	badChildren.Set("children", Json(5)); // not an array
	Check(!AeuTree::FromJson(badChildren).HasValue(), "aeu bad children fails");
}

void TestFileIO() {
	Project p = MakeProject();
	Path dir = File::TempDirectory().Value().Child("ae_proj_test");
	File::CreateDirectories(dir);
	Path file = dir.Child("test.aeproj");

	auto saved = p.Save(file);
	Check(saved.HasValue(), "save ok");
	Check(File::Exists(file), "file exists");

	auto loaded = Project::Load(file);
	Check(loaded.HasValue(), "load ok");
	if (loaded) {
		Check(loaded.Value().description.name == "Gain", "loaded name");
		Check(loaded.Value().description.uniqueId == "AeGn", "loaded id");
		Check(loaded.Value().build.ideTarget == "vs2026", "loaded ide");
	}

	// Missing file fails gracefully.
	Path missing = dir.Child("nope.aeproj");
	Check(!Project::Load(missing).HasValue(), "missing file fails");

	File::RemoveAll(dir);
}

} // namespace

int main() {
	TestRoundTrip();
	TestJsonShape();
	TestDefaults();
	TestErrors();
	TestAeuRoundTrip();
	TestAeuErrors();
	TestFileIO();

	if (g_failures != 0) {
		std::printf("%d test(s) failed\n", g_failures);
		return 1;
	}
	std::printf("M7.3 project tests passed\n");
	return 0;
}
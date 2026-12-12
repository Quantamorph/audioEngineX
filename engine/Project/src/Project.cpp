// audioEngine Project - .aeproj project model implementation.

#include <ae/project/Project.h>
#include <ae/project/AeuIS.h>

#include <ae/core/File.h>

namespace ae {

namespace {

Json FormatToJson(plugin::PluginFormat f) {
	u32 bits = static_cast<u32>(f);
	Json a = Json::Array();
	const struct { plugin::PluginFormat fmt; const char* name; } kMap[] = {
		{ plugin::PluginFormat::Vst3, "vst3" },
		{ plugin::PluginFormat::AudioUnit, "audiounit" },
		{ plugin::PluginFormat::Aax, "aax" },
		{ plugin::PluginFormat::Clap, "clap" },
		{ plugin::PluginFormat::Standalone, "standalone" },
	};
	for (const auto& m : kMap) {
		if ((bits & static_cast<u32>(m.fmt)) != 0) a.PushBack(Json(m.name));
	}
	return a;
}

plugin::PluginFormat FormatFromJson(const Json& a) {
	u32 bits = 0;
	if (!a.IsArray()) return plugin::PluginFormat::None;
	for (usize i = 0; i < a.Size(); ++i) {
		if (!a.At(i).IsString()) continue;
		const String& s = a.At(i).AsString();
		if (s == "vst3") bits |= static_cast<u32>(plugin::PluginFormat::Vst3);
		else if (s == "audiounit") bits |= static_cast<u32>(plugin::PluginFormat::AudioUnit);
		else if (s == "aax") bits |= static_cast<u32>(plugin::PluginFormat::Aax);
		else if (s == "clap") bits |= static_cast<u32>(plugin::PluginFormat::Clap);
		else if (s == "standalone") bits |= static_cast<u32>(plugin::PluginFormat::Standalone);
	}
	return static_cast<plugin::PluginFormat>(bits);
}

} // namespace

Json Project::ToJson() const {
	Json root = Json::Object();
	root.Set("version", Json(static_cast<int>(version)));

	Json desc = Json::Object();
	desc.Set("name", Json(description.name));
	desc.Set("vendor", Json(description.vendor));
	desc.Set("version", Json(description.version));
	desc.Set("bundleId", Json(description.bundleId));
	desc.Set("uniqueId", Json(description.uniqueId));
	desc.Set("formats", FormatToJson(description.formats));
	desc.Set("numInputs", Json(static_cast<int>(description.numInputs)));
	desc.Set("numOutputs", Json(static_cast<int>(description.numOutputs)));
	desc.Set("copyright", Json(description.copyright));
	desc.Set("website", Json(description.website));
	desc.Set("email", Json(description.email));
	desc.Set("pluginDescription", Json(description.pluginDescription));
	desc.Set("manufacturerCode", Json(description.manufacturerCode));
	desc.Set("auExportPrefix", Json(description.auExportPrefix));
	desc.Set("auMainType", Json(description.auMainType));
	desc.Set("vst3Category", Json(description.vst3Category));
	desc.Set("aaxCategory", Json(description.aaxCategory));
	desc.Set("lv2Uri", Json(description.lv2Uri));
	desc.Set("isSynth", Json(description.isSynth));
	desc.Set("midiInput", Json(description.midiInput));
	desc.Set("midiOutput", Json(description.midiOutput));
	desc.Set("midiInputs", Json(static_cast<int>(description.midiInputs)));
	desc.Set("midiOutputs", Json(static_cast<int>(description.midiOutputs)));
	desc.Set("auSubtype", Json(description.auSubtype));
	desc.Set("aaxManufacturerId", Json(static_cast<int>(description.aaxManufacturerId)));
	desc.Set("aaxProductId", Json(static_cast<int>(description.aaxProductId)));
	desc.Set("channelLayout", Json(description.channelLayout));
	desc.Set("latencySamples", Json(static_cast<int>(description.latencySamples)));
	desc.Set("tailSamples", Json(static_cast<int>(description.tailSamples)));
	desc.Set("clapFeatures", Json(description.clapFeatures));
	desc.Set("teamId", Json(description.teamId));
	desc.Set("minMacOs", Json(description.minMacOs));
	desc.Set("minWindows", Json(description.minWindows));
	desc.Set("supportsPresets", Json(description.supportsPresets));
	root.Set("description", desc);

	Json b = Json::Object();
	b.Set("format", Json(build.format));
	b.Set("ideTarget", Json(build.ideTarget));
	b.Set("headlessBuild", Json(build.headlessBuild));
	b.Set("projectFolder", Json(build.projectFolder));
	b.Set("activeIde", Json(build.activeIde));
	b.Set("buildType", Json(build.buildType));
	b.Set("vst3SdkDir", Json(build.vst3SdkDir));
	b.Set("aaxSdkDir", Json(build.aaxSdkDir));
	b.Set("clapSdkDir", Json(build.clapSdkDir));
	b.Set("auSdkDir", Json(build.auSdkDir));
	root.Set("build", b);

	return root;
}

Result<Project> Project::FromJson(const Json& json) {
	if (!json.IsObject())
		return Error(String("project root must be a JSON object"));

	Project p;
	const Json* ver = json.Find("version");
	if (ver && ver->IsNumber()) {
		const double v = ver->AsNumber();
		if (v < 0) return Error(String("negative project version"));
		p.version = static_cast<u32>(v);
	}

	const Json* desc = json.Find("description");
	if (desc && desc->IsObject()) {
		if (const Json* n = desc->Find("name")) if (n->IsString()) p.description.name = n->AsString();
		if (const Json* n = desc->Find("vendor")) if (n->IsString()) p.description.vendor = n->AsString();
		if (const Json* n = desc->Find("version")) if (n->IsString()) p.description.version = n->AsString();
		if (const Json* n = desc->Find("bundleId")) if (n->IsString()) p.description.bundleId = n->AsString();
		if (const Json* n = desc->Find("uniqueId")) if (n->IsString()) p.description.uniqueId = n->AsString();
		if (const Json* n = desc->Find("formats")) p.description.formats = FormatFromJson(*n);
		if (const Json* n = desc->Find("numInputs")) if (n->IsNumber()) p.description.numInputs = static_cast<u32>(n->AsNumber());
		if (const Json* n = desc->Find("numOutputs")) if (n->IsNumber()) p.description.numOutputs = static_cast<u32>(n->AsNumber());
		if (const Json* n = desc->Find("copyright")) if (n->IsString()) p.description.copyright = n->AsString();
		if (const Json* n = desc->Find("website")) if (n->IsString()) p.description.website = n->AsString();
		if (const Json* n = desc->Find("email")) if (n->IsString()) p.description.email = n->AsString();
		if (const Json* n = desc->Find("pluginDescription")) if (n->IsString()) p.description.pluginDescription = n->AsString();
		if (const Json* n = desc->Find("manufacturerCode")) if (n->IsString()) p.description.manufacturerCode = n->AsString();
		if (const Json* n = desc->Find("auExportPrefix")) if (n->IsString()) p.description.auExportPrefix = n->AsString();
		if (const Json* n = desc->Find("auMainType")) if (n->IsString()) p.description.auMainType = n->AsString();
		if (const Json* n = desc->Find("vst3Category")) if (n->IsString()) p.description.vst3Category = n->AsString();
		if (const Json* n = desc->Find("aaxCategory")) if (n->IsString()) p.description.aaxCategory = n->AsString();
		if (const Json* n = desc->Find("lv2Uri")) if (n->IsString()) p.description.lv2Uri = n->AsString();
		if (const Json* n = desc->Find("isSynth")) if (n->IsBool()) p.description.isSynth = n->AsBool();
		if (const Json* n = desc->Find("midiInput")) if (n->IsBool()) p.description.midiInput = n->AsBool();
		if (const Json* n = desc->Find("midiOutput")) if (n->IsBool()) p.description.midiOutput = n->AsBool();
		if (const Json* n = desc->Find("midiInputs")) if (n->IsNumber()) p.description.midiInputs = static_cast<u32>(n->AsNumber());
		if (const Json* n = desc->Find("midiOutputs")) if (n->IsNumber()) p.description.midiOutputs = static_cast<u32>(n->AsNumber());
		if (const Json* n = desc->Find("auSubtype")) if (n->IsString()) p.description.auSubtype = n->AsString();
		if (const Json* n = desc->Find("aaxManufacturerId")) if (n->IsNumber()) p.description.aaxManufacturerId = static_cast<u32>(n->AsNumber());
		if (const Json* n = desc->Find("aaxProductId")) if (n->IsNumber()) p.description.aaxProductId = static_cast<u32>(n->AsNumber());
		if (const Json* n = desc->Find("channelLayout")) if (n->IsString()) p.description.channelLayout = n->AsString();
		if (const Json* n = desc->Find("latencySamples")) if (n->IsNumber()) p.description.latencySamples = static_cast<u32>(n->AsNumber());
		if (const Json* n = desc->Find("tailSamples")) if (n->IsNumber()) p.description.tailSamples = static_cast<u32>(n->AsNumber());
		if (const Json* n = desc->Find("clapFeatures")) if (n->IsString()) p.description.clapFeatures = n->AsString();
		if (const Json* n = desc->Find("teamId")) if (n->IsString()) p.description.teamId = n->AsString();
		if (const Json* n = desc->Find("minMacOs")) if (n->IsString()) p.description.minMacOs = n->AsString();
		if (const Json* n = desc->Find("minWindows")) if (n->IsString()) p.description.minWindows = n->AsString();
		if (const Json* n = desc->Find("supportsPresets")) if (n->IsBool()) p.description.supportsPresets = n->AsBool();
	}

	const Json* b = json.Find("build");
	if (b && b->IsObject()) {
		if (const Json* n = b->Find("format")) if (n->IsString()) p.build.format = n->AsString();
		if (const Json* n = b->Find("ideTarget")) if (n->IsString()) p.build.ideTarget = n->AsString();
		if (const Json* n = b->Find("headlessBuild")) if (n->IsBool()) p.build.headlessBuild = n->AsBool();
		if (const Json* n = b->Find("projectFolder")) if (n->IsString()) p.build.projectFolder = n->AsString();
		if (const Json* n = b->Find("activeIde")) if (n->IsString()) p.build.activeIde = n->AsString();
		if (const Json* n = b->Find("buildType")) if (n->IsString()) p.build.buildType = n->AsString();
		if (const Json* n = b->Find("vst3SdkDir")) if (n->IsString()) p.build.vst3SdkDir = n->AsString();
		if (const Json* n = b->Find("aaxSdkDir")) if (n->IsString()) p.build.aaxSdkDir = n->AsString();
		if (const Json* n = b->Find("clapSdkDir")) if (n->IsString()) p.build.clapSdkDir = n->AsString();
		if (const Json* n = b->Find("auSdkDir")) if (n->IsString()) p.build.auSdkDir = n->AsString();
	}

	// Run migrations forward to current if an older schema was loaded.
	if (p.version < kCurrentVersion) {
		auto mig = Migrate(p, p.version);
		if (!mig) return Error(mig.Error());
	}
	return p;
}

Result<void> Project::Migrate(Project& p, u32 fromVersion) {
	(void)fromVersion;
	// v1 is the first schema; no migrations yet. Future: step version by version.
	p.version = kCurrentVersion;
	return Ok();
}

Result<Project> Project::Load(const Path& path) {
	auto text = File::ReadAllText(path);
	if (!text) return Error(text.Error());
	auto json = Json::Parse(text.Value().Std());
	if (!json) return Error(json.Error());
	return FromJson(json.Value());
}

Result<void> Project::Save(const Path& path) const {
	const String dumped = ToJson().Dump(true); // pretty for diff-friendliness
	return File::WriteAllText(path, dumped.Std());
}

// --- AEUIS ---

namespace {

const char* KindName(AeuNodeKind k) {
	switch (k) {
		case AeuNodeKind::Panel: return "panel";
		case AeuNodeKind::Label: return "label";
		case AeuNodeKind::Slider: return "slider";
		case AeuNodeKind::Button: return "button";
		case AeuNodeKind::Knob: return "knob";
		case AeuNodeKind::Image: return "image";
	}
	return "panel";
}

AeuNodeKind KindFromName(const String& s) {
	if (s == "label") return AeuNodeKind::Label;
	if (s == "slider") return AeuNodeKind::Slider;
	if (s == "button") return AeuNodeKind::Button;
	if (s == "knob") return AeuNodeKind::Knob;
	if (s == "image") return AeuNodeKind::Image;
	return AeuNodeKind::Panel;
}

} // namespace

Json AeuNode::ToJson() const {
	Json n = Json::Object();
	n.Set("kind", Json(KindName(kind)));
	n.Set("x", Json(static_cast<int>(x)));
	n.Set("y", Json(static_cast<int>(y)));
	n.Set("w", Json(static_cast<int>(w)));
	n.Set("h", Json(static_cast<int>(h)));
	n.Set("background", Json(static_cast<int>(background)));
	n.Set("foreground", Json(static_cast<int>(foreground)));
	n.Set("fontSize", Json(static_cast<int>(fontSize)));
	n.Set("text", Json(text));
	n.Set("parameterIndex", Json(parameterIndex));
	if (minValue != 0.0f)
		n.Set("minValue", Json(static_cast<double>(minValue)));
	if (maxValue != 1.0f)
		n.Set("maxValue", Json(static_cast<double>(maxValue)));
	if (defaultValue != 0.5f)
		n.Set("defaultValue", Json(static_cast<double>(defaultValue)));
	if (stepValue != 0.0f)
		n.Set("stepValue", Json(static_cast<double>(stepValue)));
	if (!unit.Empty()) n.Set("unit", Json(unit));
	if (!imagePath.Empty()) n.Set("image", Json(imagePath));
	if (pivotX >= 0.0f) n.Set("pivotX", Json(static_cast<double>(pivotX)));
	if (pivotY >= 0.0f) n.Set("pivotY", Json(static_cast<double>(pivotY)));
	if (!children.empty()) {
		Json a = Json::Array();
		for (const auto& c : children) a.PushBack(c.ToJson());
		n.Set("children", a);
	}
	return n;
}

Result<AeuNode> AeuNode::FromJson(const Json& json) {
	if (!json.IsObject())
		return Error(String("AEU node must be a JSON object"));

	AeuNode n;
	if (const Json* k = json.Find("kind")) if (k->IsString()) n.kind = KindFromName(k->AsString());
	if (const Json* v = json.Find("x")) if (v->IsNumber()) n.x = static_cast<f32>(v->AsNumber());
	if (const Json* v = json.Find("y")) if (v->IsNumber()) n.y = static_cast<f32>(v->AsNumber());
	if (const Json* v = json.Find("w")) if (v->IsNumber()) n.w = static_cast<f32>(v->AsNumber());
	if (const Json* v = json.Find("h")) if (v->IsNumber()) n.h = static_cast<f32>(v->AsNumber());
	if (const Json* v = json.Find("background")) if (v->IsNumber()) n.background = static_cast<u32>(v->AsNumber());
	if (const Json* v = json.Find("foreground")) if (v->IsNumber()) n.foreground = static_cast<u32>(v->AsNumber());
	if (const Json* v = json.Find("fontSize")) if (v->IsNumber()) n.fontSize = static_cast<f32>(v->AsNumber());
	if (const Json* v = json.Find("text")) if (v->IsString()) n.text = v->AsString();
	if (const Json* v = json.Find("parameterIndex")) if (v->IsNumber()) n.parameterIndex = static_cast<i32>(v->AsNumber());
	if (const Json* v = json.Find("minValue")) if (v->IsNumber()) n.minValue = static_cast<f32>(v->AsNumber());
	if (const Json* v = json.Find("maxValue")) if (v->IsNumber()) n.maxValue = static_cast<f32>(v->AsNumber());
	if (const Json* v = json.Find("defaultValue")) if (v->IsNumber()) n.defaultValue = static_cast<f32>(v->AsNumber());
	if (const Json* v = json.Find("stepValue")) if (v->IsNumber()) n.stepValue = static_cast<f32>(v->AsNumber());
	if (const Json* v = json.Find("unit")) if (v->IsString()) n.unit = v->AsString();
	if (const Json* v = json.Find("image")) if (v->IsString()) n.imagePath = v->AsString();
	if (const Json* v = json.Find("pivotX")) if (v->IsNumber()) n.pivotX = static_cast<f32>(v->AsNumber());
	if (const Json* v = json.Find("pivotY")) if (v->IsNumber()) n.pivotY = static_cast<f32>(v->AsNumber());

	if (const Json* c = json.Find("children")) {
		if (!c->IsArray()) return Error(String("AEU children must be an array"));
		n.children.reserve(c->Size());
		for (usize i = 0; i < c->Size(); ++i) {
			auto child = AeuNode::FromJson(c->At(i));
			if (!child) return Error(child.Error());
			n.children.push_back(std::move(child.Value()));
		}
	}
	return n;
}

Result<AeuTree> AeuTree::FromJson(const Json& json) {
	auto root = AeuNode::FromJson(json);
	if (!root) return Error(root.Error());
	AeuTree t;
	t.root = std::move(root.Value());
	return t;
}

void AeuTree::CountNodesImpl(const AeuNode& n, u32& out) noexcept {
	++out;
	for (const auto& c : n.children) CountNodesImpl(c, out);
}

u32 AeuTree::CountNodes() const noexcept {
	u32 n = 0;
	CountNodesImpl(root, n);
	return n;
}

} // namespace ae
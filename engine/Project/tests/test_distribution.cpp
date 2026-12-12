// M13 tests - DistributionPackager (final packaging manifest).
//
// Exports a bundle, then packs it into a top-level distribution.json and
// verifies the manifest contents: identity, per-format entry metadata, artifact
// list, target, and counts. Also checks the in-memory BuildManifest path and the
// buildable-count summary (tracks the VST3 SDK seam: 1 with SDK, else 0).
#include <ae/project/DistributionManifest.h>
#include <ae/project/ExportBundle.h>
#include <ae/plugin/Vst3Wrapper.h>

#include <ae/core/File.h>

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
		plugin::PluginFormat::Vst3 | plugin::PluginFormat::Clap;
	req.aeu = MakeAeu(4);
	req.outputDir = out;
	return req;
}

void TestPackWritesManifest() {
	Path dir = File::TempDirectory().Value().Child("ae_distribution_test");
	File::RemoveAll(dir);
	ExportRequest req = MakeRequest(dir);

	auto exp = ExportBundle::Export(req);
	Check(exp.HasValue(), "export ok");
	if (!exp) { File::RemoveAll(dir); return; }

	auto r = DistributionPackager::Pack(exp.Value(), req.project, "win", "x86_64");
	Check(r.HasValue(), "pack ok");
	if (!r) { File::RemoveAll(dir); return; }

	Check(File::Exists(r.Value().manifestFile), "distribution.json written");
	Check(r.Value().formatCount == 2, "2 formats packaged");
	Check(r.Value().widgetCount == 5, "widget count carried over");
	// Buildable count tracks the SDK seam: VST3 buildable only when the
	// SDK is configured (CI provides one); CLAP entry is not buildable
	// in this registry context.
	Check(r.Value().buildableCount == (plugin::CanBuildVst3() ? 1u : 0u),
		  "buildable count tracks vst3 sdk seam");

	// Manifest is valid JSON with identity + per-format entry metadata.
	auto text = File::ReadAllText(r.Value().manifestFile);
	Check(text.HasValue(), "manifest readable");
	auto json = Json::Parse(text.Value().Std());
	Check(json.HasValue(), "manifest is json");
	if (json) {
		const Json& j = json.Value();
		const Json* ver = j.Find("version");
		Check(ver != nullptr && ver->IsNumber() &&
				  ver->AsNumber() == static_cast<double>(DistributionPackager::kVersion),
			  "manifest version");

		const Json* id = j.Find("plugin");
		Check(id != nullptr && id->IsObject(), "plugin identity object");
		if (id) {
			const Json* nm = id->Find("name");
			Check(nm != nullptr && nm->IsString() && nm->AsString().Std() == "WarmEQ",
				  "identity name");
		}

		const Json* target = j.Find("target");
		Check(target != nullptr && target->IsString() &&
				  target->AsString().Std() == "win/x86_64", "target os/arch");

		const Json* wc = j.Find("widgetCount");
		Check(wc != nullptr && wc->IsNumber() && wc->AsNumber() == 5.0,
			  "manifest widgetCount");

		const Json* arts = j.Find("artifacts");
		Check(arts != nullptr && arts->IsArray() && arts->Size() == 4,
			  "4 artifacts listed");

		const Json* fmts = j.Find("formats");
		Check(fmts != nullptr && fmts->IsArray() && fmts->Size() == 2,
			  "2 formats in manifest");
		if (fmts && fmts->IsArray() && fmts->Size() == 2) {
			const Json& v = fmts->At(0);
			const Json* es = v.Find("entrySymbol");
			Check(es != nullptr && es->IsString() &&
					  es->AsString().Std() == "GetPluginFactory",
				  "vst3 entry symbol");
			const Json* he = v.Find("hasEntrySymbol");
			Check(he != nullptr && he->IsBool() && he->AsBool(),
				  "vst3 hasEntrySymbol true");
			const Json* bd = v.Find("buildable");
			Check(bd != nullptr && bd->IsBool(), "buildable flag present");
		}
	}

	File::RemoveAll(dir);
}

void TestBuildManifestInMemory() {
	Path dir = File::TempDirectory().Value().Child("ae_distribution_mem");
	File::RemoveAll(dir);
	ExportRequest req = MakeRequest(dir);
	auto exp = ExportBundle::Export(req);
	Check(exp.HasValue(), "export ok");
	if (!exp) { File::RemoveAll(dir); return; }

	// BuildManifest must not require Pack and must yield the same shape.
	auto built = DistributionPackager::BuildManifest(exp.Value(), req.project,
													 "mac", "arm64");
	Check(built.HasValue(), "build manifest ok");
	if (built) {
		const Json* target = built.Value().Find("target");
		Check(target != nullptr && target->IsString() &&
				  target->AsString().Std() == "mac/arm64", "in-memory target");
	}

	File::RemoveAll(dir);
}

} // namespace

int main() {
	TestPackWritesManifest();
	TestBuildManifestInMemory();

	if (g_failures != 0) {
		std::printf("%d test(s) failed\n", g_failures);
		return 1;
	}
	std::printf("M13 distribution packaging tests passed\n");
	return 0;
}
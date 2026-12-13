// ae_project_export_cli - writes a minimal CiShot export bundle to disk.
//
// Used by CI (.github/workflows/ci.yml, plugin-template job) to prove the
// generated PluginEntry.cpp template compiles and its editor renders on
// Windows/macOS/Linux: export -> configure bundle -> build -> run the
// standalone with AE_EDITOR_SCREENSHOT=<png>.
//
// Usage: ae_project_export_cli <outputDir> [clapIncludeDir]
#include <ae/project/ExportBundle.h>

#include <cstdio>

using namespace ae;

int main(int argc, char** argv) {
	if (argc < 2) {
		std::fprintf(stderr,
					 "usage: ae_project_export_cli <outputDir> "
					 "[clapIncludeDir]\n");
		return 2;
	}

	ExportRequest req;
	req.project.description.name = "CiShot";
	req.project.description.vendor = "audioEngine";
	req.project.description.bundleId = "com.audioengine.cishot";
	req.project.description.uniqueId = "CiSh";
	req.project.description.manufacturerCode = "AeSh";
	req.project.description.version = "1.0.0";
	req.project.description.formats = plugin::PluginFormat::Vst3 |
									  plugin::PluginFormat::Clap | plugin::PluginFormat::AudioUnit |
									  plugin::PluginFormat::Standalone;
	req.project.description.vst3Category = "Fx";
	req.project.description.aaxCategory = "Effect";
	req.project.description.auExportPrefix = "_CiShot";
	req.project.description.auSubtype = "CiSh";
	req.project.description.teamId = "AE00000000";
	req.project.description.numInputs = 2;
	req.project.description.numOutputs = 2;
	req.project.description.isSynth = false;

	AeuTree t;
	t.root.kind = AeuNodeKind::Panel;
	t.root.w = 640.0f;
	t.root.h = 360.0f;
	t.root.background = 0xFF20242Au;
	{
		AeuNode k;
		k.kind = AeuNodeKind::Knob;
		k.x = 80.0f;
		k.y = 120.0f;
		k.w = 90.0f;
		k.h = 90.0f;
		k.text = "Gain";
		k.parameterIndex = 0;
		k.minValue = 0.0f;
		k.maxValue = 1.0f;
		k.defaultValue = 0.75f;
		t.root.children.push_back(k);
	}
	{
		AeuNode k;
		k.kind = AeuNodeKind::Knob;
		k.x = 280.0f;
		k.y = 120.0f;
		k.w = 90.0f;
		k.h = 90.0f;
		k.text = "Tone";
		k.parameterIndex = 1;
		k.minValue = 20.0f;
		k.maxValue = 20000.0f;
		k.defaultValue = 0.5f;
		k.unit = "Hz";
		t.root.children.push_back(k);
	}
	req.aeu = t;
	req.outputDir = Path(argv[1]);
	if (argc > 2) req.clapIncludeDir = Path(argv[2]);

	auto r = ExportBundle::Export(req);
	if (!r) {
		std::fprintf(stderr, "export failed: %s\n",
					 r.Error().Message().CStr());
		return 1;
	}
	std::printf("exported CiShot bundle to %s\n", argv[1]);
	return 0;
}

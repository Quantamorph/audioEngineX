// audioEngine Project - DistributionPackager implementation (M13).
//
// Final packaging gate: composes the ExportBundle output (M10.2) with the
// SDK-independent per-format module entry descriptors (M11.4) into a single
// top-level distribution.json that a build server / CI / the Qt app reads to
// know what was produced and how a host loads each packaged format.

#include <ae/project/DistributionManifest.h>

#include <ae/core/File.h>
#include <ae/plugin/ModuleEntry.h>

namespace ae {

namespace {

// Short display name for a format (matches FormatAdapterRegistry order/names).
const char* FormatName(plugin::PluginFormat f) noexcept {
	switch (f) {
		case plugin::PluginFormat::Vst3: return "VST3";
		case plugin::PluginFormat::AudioUnit: return "AU";
		case plugin::PluginFormat::Aax: return "AAX";
		case plugin::PluginFormat::Clap: return "CLAP";
		case plugin::PluginFormat::Standalone: return "Standalone";
		default: return "None";
	}
}

// The bundle artifact paths, relative to the output dir, as a JSON array.
Json ArtifactsJson(const ExportManifest& m) {
	Json a = Json::Array();
	a.PushBack(Json(m.projectFile.Filename().Std()));
	a.PushBack(Json(m.cmakeFile.Filename().Std()));
	a.PushBack(Json(m.ideShimFile.Filename().Std()));
	a.PushBack(Json(m.assetManifest.Filename().Std()));
	return a;
}

} // namespace

Result<Json> DistributionPackager::BuildManifest(
	const ExportManifest& exported,
	const Project& project,
	const char* osName,
	const char* arch) {

	const plugin::PluginDescription& d = project.description;

	Json doc = Json::Object();
	doc.Set("generator", Json("audioEngine M13"));
	doc.Set("version", Json(static_cast<int>(kVersion)));

	// Identity.
	Json id = Json::Object();
	id.Set("name", Json(d.name));
	id.Set("vendor", Json(d.vendor));
	id.Set("bundleId", Json(d.bundleId));
	id.Set("uniqueId", Json(d.uniqueId));
	doc.Set("plugin", std::move(id));

	// Per-format packaging + entry metadata, in the stable registry order.
	const std::vector<plugin::ModuleEntry> entries =
		plugin::ModuleEntryRegistry::ForAllFormats(d, osName, arch);

	Json formats = Json::Array();
	u32 buildable = 0;
	for (const plugin::ModuleEntry& e : entries) {
		if (e.buildable) ++buildable;

		Json fo = Json::Object();
		fo.Set("format", Json(FormatName(e.format)));
		fo.Set("bundle", Json(e.bundleName));
		fo.Set("entryPath", Json(e.entryPath));
		fo.Set("entrySymbol", Json(e.entrySymbol));
		fo.Set("hasEntrySymbol", Json(e.HasEntrySymbol()));
		fo.Set("buildable", Json(e.buildable));
		formats.PushBack(std::move(fo));
	}
	doc.Set("formats", std::move(formats));

	// Bundle artifacts + counts.
	doc.Set("widgetCount", Json(static_cast<int>(exported.widgetCount)));
	doc.Set("target", Json(std::string(osName) + "/" + arch));
	doc.Set("artifacts", ArtifactsJson(exported));

	return doc;
}

Result<DistributionManifest> DistributionPackager::Pack(
	const ExportManifest& exported,
	const Project& project,
	const char* osName,
	const char* arch) {

	auto built = BuildManifest(exported, project, osName, arch);
	if (!built) return Error(built.Error());

	const Path dir = exported.outputDir;
	if (auto r = File::CreateDirectories(dir); !r) return Error(r.Error());

	DistributionManifest m;
	m.outputDir = dir;
	m.manifestFile = dir.Child("distribution.json");
	m.widgetCount = exported.widgetCount;

	const std::vector<plugin::ModuleEntry> entries =
		plugin::ModuleEntryRegistry::ForAllFormats(project.description, osName, arch);
	m.formatCount = static_cast<u32>(entries.size());
	for (const plugin::ModuleEntry& e : entries)
		if (e.buildable) ++m.buildableCount;

	if (auto r = File::WriteAllText(m.manifestFile, built.Value().Dump(true).Std()); !r)
		return Error(r.Error());

	return m;
}

} // namespace ae
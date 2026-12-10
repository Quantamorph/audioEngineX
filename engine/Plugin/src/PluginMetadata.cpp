// audioEngine Plugin - structured plugin metadata export implementation.

#include <ae/plugin/PluginMetadata.h>

#include <ae/core/Json.h>

#include <cctype>
#include <sstream>
#include <string>
#include <vector>

namespace ae::plugin {

namespace {

// Normalize a comma-separated category list to a clean ", "-joined string,
// dropping empty segments and surrounding whitespace.
String JoinCategories(const String& csv) noexcept {
	std::string out;
	std::stringstream ss(csv.Std());
	std::string tok;
	bool first = true;
	while (std::getline(ss, tok, ',')) {
		const size_t b = tok.find_first_not_of(" \t");
		if (b == std::string::npos) continue;
		const size_t e = tok.find_last_not_of(" \t");
		tok = tok.substr(b, e - b + 1);
		if (!first) out += ", ";
		out += tok;
		first = false;
	}
	return String(out);
}

} // namespace

String Vst3CategoryPaths(const PluginDescription& d, const char* separator) noexcept {
	// Parse the flat comma-separated selection, preserving token case.
	std::vector<std::string> toks;
	{
		std::stringstream ss(d.vst3Category.Std());
		std::string tok;
		while (std::getline(ss, tok, ',')) {
			const size_t b = tok.find_first_not_of(" \t");
			if (b == std::string::npos) continue;
			const size_t e = tok.find_last_not_of(" \t");
			toks.push_back(tok.substr(b, e - b + 1));
		}
	}
	auto lower = [](std::string s) {
		for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
		return s;
	};
	auto has = [&](const char* name) {
		const std::string want = lower(name);
		for (const std::string& t : toks)
			if (lower(t) == want) return true;
		return false;
	};
	const std::string primary = has("Instrument") ? "Instrument"
								: has("Fx")		? "Fx"
								: has("Analyzer") ? "Analyzer"
												: "Fx";
	std::string out = primary;
	for (const std::string& t : toks) {
		const std::string lt = lower(t);
		if (lt == lower(primary) || lt == "fx" || lt == "instrument" ||
			lt == "analyzer")
			continue; // primaries are represented by the path root only
		out += separator;
		out += primary + "|" + t;
	}
	return String(out);
}

String PluginMetadataJson(const PluginDescription& d) noexcept {
	Json o = Json::Object();
	o.Set("version", Json(d.version));
	o.Set("description", Json(d.pluginDescription));
	o.Set("copyright", Json(d.copyright));
	o.Set("website", Json(d.website));
	o.Set("email", Json(d.email));
	o.Set("manufacturerCode", Json(d.manufacturerCode));
	o.Set("auExportPrefix", Json(d.auExportPrefix));
	o.Set("auMainType", Json(d.auMainType));
	o.Set("auSubtype", Json(d.auSubtype));
	o.Set("aaxManufacturerId", Json(static_cast<int>(d.aaxManufacturerId)));
	o.Set("aaxProductId", Json(static_cast<int>(d.aaxProductId)));
	o.Set("vst3Category", Json(Vst3CategoryPaths(d, ", ")));
	o.Set("aaxCategory", Json(JoinCategories(d.aaxCategory)));
	o.Set("lv2Uri", Json(d.lv2Uri));
	o.Set("isSynth", Json(d.isSynth));
	o.Set("midiInput", Json(d.midiInput));
	o.Set("midiOutput", Json(d.midiOutput));
	o.Set("numInputs", Json(static_cast<int>(d.numInputs)));
	o.Set("numOutputs", Json(static_cast<int>(d.numOutputs)));
	o.Set("midiInputs", Json(static_cast<int>(d.midiInputs)));
	o.Set("midiOutputs", Json(static_cast<int>(d.midiOutputs)));
	o.Set("channelLayout", Json(d.channelLayout));
	o.Set("latencySamples", Json(static_cast<int>(d.latencySamples)));
	o.Set("tailSamples", Json(static_cast<int>(d.tailSamples)));
	o.Set("clapFeatures", Json(d.clapFeatures));
	o.Set("teamId", Json(d.teamId));
	o.Set("minMacOs", Json(d.minMacOs));
	o.Set("minWindows", Json(d.minWindows));
	o.Set("supportsPresets", Json(d.supportsPresets));
	return o.Dump(true);
}

} // namespace ae::plugin
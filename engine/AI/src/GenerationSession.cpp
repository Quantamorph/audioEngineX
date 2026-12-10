// audioEngine AI - GenerationSession implementation (M10.1).
//
// Drives AiPipeline, retains each generated variation, and persists the library
// to a .aigen JSON manifest. No network, model, or codec: the pipeline's seams
// make the whole session unit-testable with fakes.

#include <ae/ai/GenerationSession.h>

#include <ae/core/File.h>

namespace ae::ai {

namespace {

constexpr u32 kSchemaVersion = 1;

Json VariationToJson(const Variation& v) {
	Json o = Json::Object();
	o.Set("id", Json(static_cast<int>(v.id)));
	o.Set("prompt", Json(v.prompt));
	o.Set("model", Json(v.model));
	o.Set("aeu", v.tree.ToJson());
	o.Set("width", Json(static_cast<int>(v.width)));
	o.Set("height", Json(static_cast<int>(v.height)));
	o.Set("ratioPreset", Json(static_cast<int>(v.ratioPreset)));

	// Do NOT embed the full PNG in the manifest. The image lives as a file in
	// the project's "UI Generation" folder; embedding megabytes of PNG as JSON
	// number arrays made the manifest huge (100+ MB) and slow/unreliable to
	// load. The Designer reloads the full image (and builds the strip thumbnail)
	// from that file when present.
	o.Set("png", Json::Array());
	return o;
}

Result<Variation> VariationFromJson(const Json& o) {
	if (!o.IsObject()) return Error(String("variation is not an object"));

	Variation v;
	if (const Json* id = o.Find("id")) {
		if (!id->IsNumber()) return Error(String("variation id is not a number"));
		v.id = static_cast<u32>(id->AsNumber());
	}
	if (const Json* p = o.Find("prompt")) {
		if (!p->IsString()) return Error(String("variation prompt is not a string"));
		v.prompt = p->AsString();
	}
	if (const Json* m = o.Find("model")) {
		if (!m->IsString()) return Error(String("variation model is not a string"));
		v.model = m->AsString();
	}
	if (const Json* a = o.Find("aeu")) {
		auto t = AeuTree::FromJson(*a);
		if (!t) return Error(t.Error());
		v.tree = std::move(t.Value());
	} else {
		return Error(String("variation has no AEUIS"));
	}
	if (const Json* png = o.Find("png")) {
		if (!png->IsArray()) return Error(String("variation png is not an array"));
		v.pngBytes.reserve(png->Size());
		for (usize i = 0; i < png->Size(); ++i) {
			const Json& e = png->At(i);
			if (!e.IsNumber()) return Error(String("variation png entry is not a number"));
			v.pngBytes.push_back(static_cast<u8>(static_cast<int>(e.AsNumber())));
		}
	}
	if (const Json* w = o.Find("width")) {
		if (!w->IsNumber()) return Error(String("variation width is not a number"));
		v.width = static_cast<int>(w->AsNumber());
	}
	if (const Json* h = o.Find("height")) {
		if (!h->IsNumber()) return Error(String("variation height is not a number"));
		v.height = static_cast<int>(h->AsNumber());
	}
	if (const Json* rp = o.Find("ratioPreset")) {
		if (!rp->IsNumber()) return Error(String("variation ratioPreset is not a number"));
		v.ratioPreset = static_cast<int>(rp->AsNumber());
	}
	return v;
}

} // namespace

GenerationSession::GenerationSession(AiPipeline& pipeline) : pipeline_(pipeline) {}

Result<u32> GenerationSession::Generate(const String& prompt, const String& model,
						int width, int height, const String& quality,
						const std::vector<u8>& referencePng, int ratioPreset) {
	GenerationRequest req;
	req.prompt = prompt;
	req.model = model;
	req.transparent = true;
	if (width > 0) req.width = width;
	if (height > 0) req.height = height;
	if (!quality.Empty()) req.quality = quality;
	if (!referencePng.empty()) req.referencePng = referencePng;

	auto r = pipeline_.GenerateUi(req);
	if (!r.HasValue()) return Error(r.Error());

	Variation v;
	v.id = nextId_++;
	v.prompt = prompt;
	v.model = r.Value().model.Empty() ? model : r.Value().model;
	v.tree = std::move(r.Value().tree);
	v.pngBytes = std::move(r.Value().pngBytes);
	if (width > 0) v.width = width;
	if (height > 0) v.height = height;
	v.ratioPreset = ratioPreset;

	variations_.push_back(std::move(v));
	return variations_.back().id;
}

const Variation* GenerationSession::Find(u32 id) const noexcept {
	for (const Variation& v : variations_)
		if (v.id == id) return &v;
	return nullptr;
}

const Variation* GenerationSession::Select(u32 id) noexcept {
	const Variation* v = Find(id);
	if (v) selected_ = v;
	return v;
}

bool GenerationSession::Remove(u32 id) {
	for (auto it = variations_.begin(); it != variations_.end(); ++it) {
		if (it->id == id) {
			if (selected_ == &(*it)) selected_ = nullptr;
			variations_.erase(it);
			return true;
		}
	}
	return false;
}

u32 GenerationSession::NextId() const noexcept { return nextId_; }

Result<void> GenerationSession::Save(const Path& path) const {
	Json doc = Json::Object();
	doc.Set("schema", Json(static_cast<int>(kSchemaVersion)));
	Json arr = Json::Array();
	for (const Variation& v : variations_) arr.PushBack(VariationToJson(v));
	doc.Set("variations", std::move(arr));
	return File::WriteAllText(path, doc.Dump(true).Std());
}

Result<void> GenerationSession::Load(const Path& path) {
	auto text = File::ReadAllText(path);
	if (!text) return Error(text.Error());
	auto json = Json::Parse(text.Value().Std());
	if (!json) return Error(json.Error());
	if (!json.Value().IsObject()) return Error(String("manifest is not an object"));

	std::vector<Variation> loaded;
	if (const Json* arr = json.Value().Find("variations")) {
		if (!arr->IsArray()) return Error(String("variations is not an array"));
		loaded.reserve(arr->Size());
		u32 maxId = 0;
		for (usize i = 0; i < arr->Size(); ++i) {
			auto v = VariationFromJson(arr->At(i));
			if (!v) return Error(v.Error());
			if (v.Value().id > maxId) maxId = v.Value().id;
			loaded.push_back(std::move(v.Value()));
		}
		nextId_ = maxId + 1;
	} else {
		nextId_ = 1;
	}

	variations_ = std::move(loaded);
	selected_ = nullptr;
	return Ok();
}

} // namespace ae::ai
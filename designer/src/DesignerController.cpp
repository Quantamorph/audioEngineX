// audioEngine Designer - Qt-free designer core implementation.

#include <ae/designer/DesignerController.h>

#include <ae/core/File.h>

namespace ae::designer {

namespace {

// Unpack a 0xAARRGGBB value into a gfx::Color.
gfx::Color UnpackColor(u32 v) noexcept {
	return gfx::Color(static_cast<u8>((v >> 16) & 0xFF),
					  static_cast<u8>((v >> 8) & 0xFF),
					  static_cast<u8>(v & 0xFF),
					  static_cast<u8>((v >> 24) & 0xFF));
}

} // namespace

DesignerController::DesignerController() {
	// One placeholder parameter slot; grown on demand in BuildNode.
	params_.push_back(std::make_unique<gui::ValueParameter>(0.5f));
}

void DesignerController::NewProject(const String& name) {
	project_ = Project();
	project_.description.name = name;
	if (project_.description.vendor.Empty()) project_.description.vendor = "audioEngine";
	if (project_.description.bundleId.Empty())
		project_.description.bundleId = String("com.audioengine." + name.ToLower().Std());
	if (project_.description.uniqueId.Size() != 4) project_.description.uniqueId = "AePl";

	// Default AEUIS: a single panel spanning a 400x300 viewport.
	aeu_ = AeuTree();
	aeu_.root.kind = AeuNodeKind::Panel;
	aeu_.root.w = 400.0f;
	aeu_.root.h = 300.0f;

	root_.reset();
	numBindings_ = 0;
	viewModelDirty_ = true;
}

Result<void> DesignerController::LoadProject(const Path& path) {
	auto p = Project::Load(path);
	if (!p) return Error(p.Error());
	project_ = std::move(p.Value());

	// AEUIS is stored under the "aeu" key of the same .aeproj JSON.
	auto text = File::ReadAllText(path);
	if (!text) return Error(text.Error());
	auto json = Json::Parse(text.Value().Std());
	if (!json) return Error(json.Error());
	if (const Json* aeu = json.Value().Find("aeu")) {
		auto t = AeuTree::FromJson(*aeu);
		if (!t) return Error(t.Error());
		aeu_ = std::move(t.Value());
	} else {
		// No AEUIS yet: create a default panel.
		aeu_ = AeuTree();
		aeu_.root.kind = AeuNodeKind::Panel;
		aeu_.root.w = 400.0f;
		aeu_.root.h = 300.0f;
	}

	root_.reset();
	numBindings_ = 0;
	viewModelDirty_ = true;
	return Ok();
}

Result<void> DesignerController::SaveProject(const Path& path) const {
	// Serialize project + AEUIS into one .aeproj JSON document.
	Json doc = project_.ToJson();
	doc.Set("aeu", aeu_.ToJson());
	const String dumped = doc.Dump(true);
	return File::WriteAllText(path, dumped.Std());
}

namespace {

const Json* FindControl(const Json& manifest, const String& name) {
	const Json* controls = manifest.Find("controls");
	if (!controls || !controls->IsArray()) return nullptr;
	for (usize i = 0; i < controls->Size(); ++i) {
		const Json& c = controls->At(i);
		const Json* n = c.Find("name");
		if (n && n->IsString() && n->AsString() == name) return &c;
	}
	return nullptr;
}

double JsonNum(const Json* obj, const char* key, double fallback) {
	if (!obj) return fallback;
	const Json* v = obj->Find(key);
	return v && v->IsNumber() ? v->AsNumber() : fallback;
}

String JsonStr(const Json* obj, const char* key) {
	if (!obj) return String();
	const Json* v = obj->Find(key);
	return v && v->IsString() ? v->AsString() : String();
}

AeuNodeKind SliceKindForType(const String& type) {
	if (type == "knob") return AeuNodeKind::Knob;
	if (type == "fader" || type == "slider") return AeuNodeKind::Slider;
	if (type == "button" || type == "toggle" || type == "radio")
		return AeuNodeKind::Button;
	return AeuNodeKind::Image; // meter/led/decoration/preset_bar/...
}

} // namespace

namespace {

void CountParametersImpl(const AeuNode& n, u32& out) noexcept {
	if (n.kind == AeuNodeKind::Knob || n.kind == AeuNodeKind::Slider) ++out;
	for (const AeuNode& ch : n.children) CountParametersImpl(ch, out);
}

} // namespace

bool DesignerController::EnsureStarterParameter() {
	u32 params = 0;
	CountParametersImpl(aeu_.root, params);
	if (params > 0) return false;
	AeuNode knob;
	knob.kind = AeuNodeKind::Knob;
	knob.text = String("Gain");
	knob.x = 24.0f;
	knob.y = 24.0f;
	knob.w = 64.0f;
	knob.h = 64.0f;
	knob.parameterIndex = 0;
	knob.minValue = 0.0f;
	knob.maxValue = 1.0f;
	knob.defaultValue = 0.5f; // template maps first-param 0.5 -> unity gain
	aeu_.root.children.push_back(std::move(knob));
	viewModelDirty_ = true;
	return true;
}

Result<u32> DesignerController::ImportSliceManifest(const Path& manifestPath,
													const Path& reportPath,
													const String& imageRelDir) {
	auto manifestText = File::ReadAllText(manifestPath);
	if (!manifestText) return Error(manifestText.Error());
	auto reportText = File::ReadAllText(reportPath);
	if (!reportText) return Error(reportText.Error());
	auto manifest = Json::Parse(manifestText.Value().Std());
	if (!manifest) return Error(manifest.Error());
	auto report = Json::Parse(reportText.Value().Std());
	if (!report) return Error(report.Error());
	if (!report.Value().IsArray())
		return Error(String("slice-report must be a JSON array"));

	// Root panel spans the sliced image when the manifest declares its size.
	aeu_.root.kind = AeuNodeKind::Panel;
	aeu_.root.children.clear();
	if (const Json* size = manifest.Value().Find("imageSize");
		size && size->IsArray() && size->Size() == 2) {
		aeu_.root.w = static_cast<f32>(size->At(0).AsNumber());
		aeu_.root.h = static_cast<f32>(size->At(1).AsNumber());
	}

	String relDir = imageRelDir;
	while (!relDir.Empty() &&
		   (relDir.Std().back() == '/' || relDir.Std().back() == '\\'))
		relDir = String(relDir.Std().substr(0, relDir.Std().size() - 1));

	u32 imported = 0;

	// Background image node (drawn first by the exporter): the extracted
	// background in the sibling "Ui Backgrounds" folder, when present.
	// Its project-relative path derives from imageRelDir's parent
	// ("UI Generation/Custom Ui Elements" -> "UI Generation").
	{
		const Path manifestDir = Path(manifestPath.Parent().Std());
		const Path bgDir =
			Path(manifestDir.Parent().Std()).Child(String("Ui Backgrounds"));
		if (auto listing = File::ListDirectory(bgDir); listing) {
			std::vector<Path> candidates;
			for (const Path& p : listing.Value()) {
				const String fn = p.Filename();
				const String ext = p.Extension();
				const bool isImage = ext == ".png" || ext == ".jpg" ||
									 ext == ".jpeg";
				if (isImage && fn.Std().find("-bg-") != std::string::npos)
					candidates.push_back(p);
			}
			std::sort(candidates.begin(), candidates.end(),
					  [](const Path& a, const Path& b) {
						  return a.Filename().Std() < b.Filename().Std();
					  });
			if (!candidates.empty()) {
				const String parentRel =
					Path(relDir).Parent();
				AeuNode bg;
				bg.kind = AeuNodeKind::Image;
				bg.x = 0.0f;
				bg.y = 0.0f;
				bg.w = aeu_.root.w;
				bg.h = aeu_.root.h;
				bg.text = String("background");
				bg.imagePath =
					String(parentRel.Std() + "/Ui Backgrounds/" +
						   candidates.front().Filename().Std());
				aeu_.root.children.push_back(std::move(bg));
				++imported;
			}
		}
	}

	i32 nextParam = 0;
	const Json& entries = report.Value();
	for (usize i = 0; i < entries.Size(); ++i) {
		const Json& e = entries.At(i);
		const String name = JsonStr(&e, "name");
		const String file = JsonStr(&e, "file");
		const Json* box = e.Find("box");
		if (name.Empty() || file.Empty() || !box || !box->IsArray() ||
			box->Size() != 4)
			continue;
		const Json* mc = FindControl(manifest.Value(), name);
		String type = JsonStr(&e, "type");
		if (type.Empty()) type = JsonStr(mc, "type");

		AeuNode node;
		node.kind = SliceKindForType(type);
		node.x = static_cast<f32>(box->At(0).AsNumber());
		node.y = static_cast<f32>(box->At(1).AsNumber());
		node.w = static_cast<f32>(box->At(2).AsNumber());
		node.h = static_cast<f32>(box->At(3).AsNumber());
		node.text = name;
		node.imagePath = relDir.Empty() ? file : String(relDir.Std() + "/" + file.Std());
		if (const Json* piv = e.Find("pivotRel");
			piv && piv->IsArray() && piv->Size() == 2) {
			node.pivotX = static_cast<f32>(piv->At(0).AsNumber());
			node.pivotY = static_cast<f32>(piv->At(1).AsNumber());
		}
		// Only Knob/Slider become plugin parameters (mirrors the export
		// param collection); Buttons keep their baked generation state.
		if (node.kind == AeuNodeKind::Knob || node.kind == AeuNodeKind::Slider) {
			node.parameterIndex = nextParam++;
			node.minValue = static_cast<f32>(JsonNum(mc, "min", 0.0));
			node.maxValue = static_cast<f32>(JsonNum(mc, "max", 1.0));
			// Manifest "default" is a REAL-WORLD value in [min, max];
			// AeuNode.defaultValue is normalized 0..1 (export convention).
			const double dMin = node.minValue, dMax = node.maxValue;
			const double dDef = JsonNum(mc, "default", dMin + 0.5 * (dMax - dMin));
			const double dClamped = dDef < dMin ? dMin : (dDef > dMax ? dMax : dDef);
			node.defaultValue = static_cast<f32>(
				dMax > dMin ? (dClamped - dMin) / (dMax - dMin) : 0.5);
			node.stepValue = static_cast<f32>(JsonNum(mc, "step", 0.0));
			node.unit = JsonStr(mc, "unit");
		}
		aeu_.root.children.push_back(std::move(node));
		++imported;
	}

	root_.reset();
	numBindings_ = 0;
	viewModelDirty_ = true;
	return imported;
}

gui::Widget* DesignerController::BuildNode(const AeuNode& node, gui::Widget* parent) {
	gui::Widget* w = nullptr;

	switch (node.kind) {
		case AeuNodeKind::Panel: {
			auto* panel = new gui::Panel(UnpackColor(node.background));
			w = panel;
			break;
		}
		case AeuNodeKind::Label: {
			auto* label = new gui::Label(node.text.CStr(), node.fontSize,
										 UnpackColor(node.foreground));
			w = label;
			break;
		}
		case AeuNodeKind::Slider: {
			auto* s = new gui::Slider(node.y, node.y + node.h,
									  UnpackColor(node.background),
									  UnpackColor(node.foreground));
			w = s;
			break;
		}
		case AeuNodeKind::Button: {
			auto* b = new gui::Button(UnpackColor(node.background));
			w = b;
			break;
		}
		case AeuNodeKind::Knob: {
			auto* k = new gui::Knob(UnpackColor(node.background),
									UnpackColor(node.foreground));
			w = k;
			break;
		}
		case AeuNodeKind::Image: {
			// Sliced-image nodes render as images in exported plugins; the
			// Qt-free widget tree uses a plain panel placeholder.
			auto* panel = new gui::Panel(UnpackColor(node.background));
			w = panel;
			break;
		}
	}

	if (!w) return nullptr;

	// Bind parameter for parameter-bound control kinds.
	if (node.kind == AeuNodeKind::Slider || node.kind == AeuNodeKind::Knob ||
		node.kind == AeuNodeKind::Button) {
		const i32 idx = node.parameterIndex;
		if (idx >= 0) {
			// Grow the parameter store to cover the index.
			while (static_cast<i32>(params_.size()) <= idx)
				params_.push_back(std::make_unique<gui::ValueParameter>(0.5f));
			if (auto* pw = dynamic_cast<gui::ParameterWidget*>(w))
				pw->SetParameter(params_[static_cast<usize>(idx)].get());
			++numBindings_;
		}
	}

	// Recurse into children first (so they exist before layout), then attach.
	for (const auto& child : node.children) BuildNode(child, w);

	if (parent) parent->AddChild(w);
	return w;
}

void DesignerController::SetAeu(const AeuTree& aeu) {
	aeu_ = aeu;
	root_.reset();
	numBindings_ = 0;
	viewModelDirty_ = true;
}

gui::Widget* DesignerController::BuildWidgetTree() {
	root_.reset();
	numBindings_ = 0;

	// The AEUIS root becomes a host panel; we wrap it so the controller owns a
	// single root widget. BuildNode attaches children to parents.
	auto* host = new gui::Panel(UnpackColor(aeu_.root.background));
	root_.reset(host);

	for (const auto& child : aeu_.root.children) BuildNode(child, host);

	// Layout the whole tree into the root rect.
	host->Layout(gfx::Rect(0.0f, 0.0f, aeu_.root.w, aeu_.root.h));
	return host;
}

const DesignerViewModel& DesignerController::BuildViewModel() {
	if (viewModelDirty_) {
		viewModel_ = DesignerViewModel::BuildFromAeu(aeu_);
		viewModelDirty_ = false;
	}
	return viewModel_;
}

} // namespace ae::designer
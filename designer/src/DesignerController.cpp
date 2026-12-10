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
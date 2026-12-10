// audioEngine Designer - Qt-free view-model export implementation (M12).

#include <ae/designer/DesignerViewModel.h>

namespace ae::designer {

namespace {

ViewItemKind ToViewKind(AeuNodeKind k) noexcept {
	switch (k) {
		case AeuNodeKind::Panel:  return ViewItemKind::Panel;
		case AeuNodeKind::Label:  return ViewItemKind::Label;
		case AeuNodeKind::Slider: return ViewItemKind::Slider;
		case AeuNodeKind::Button: return ViewItemKind::Button;
		case AeuNodeKind::Knob:   return ViewItemKind::Knob;
	}
	return ViewItemKind::Panel;
}

const char* KindName(ViewItemKind k) noexcept {
	switch (k) {
		case ViewItemKind::Panel:  return "Panel";
		case ViewItemKind::Label:  return "Label";
		case ViewItemKind::Slider: return "Slider";
		case ViewItemKind::Button: return "Button";
		case ViewItemKind::Knob:   return "Knob";
	}
	return "Panel";
}

} // namespace

Json ViewItem::ToJson() const {
	Json o = Json::Object();
	o.Set("id", Json(static_cast<int>(id)));
	o.Set("parentId", Json(static_cast<int>(parentId)));
	o.Set("kind", Json(KindName(kind)));
	o.Set("x", Json(static_cast<double>(x)));
	o.Set("y", Json(static_cast<double>(y)));
	o.Set("w", Json(static_cast<double>(w)));
	o.Set("h", Json(static_cast<double>(h)));
	o.Set("background", Json(static_cast<int>(background)));
	o.Set("foreground", Json(static_cast<int>(foreground)));
	o.Set("fontSize", Json(static_cast<double>(fontSize)));
	o.Set("text", Json(text));
	o.Set("parameterIndex", Json(static_cast<int>(parameterIndex)));
	o.Set("depth", Json(static_cast<int>(depth)));
	return o;
}

void DesignerViewModel::AddNode(const AeuNode& n, i32 parentId, u32 depth,
								f32 offsetX, f32 offsetY, u32& nextId) {
	ViewItem item;
	item.id = nextId++;
	item.parentId = parentId;
	item.kind = ToViewKind(n.kind);
	item.x = offsetX + n.x;
	item.y = offsetY + n.y;
	item.w = n.w;
	item.h = n.h;
	item.background = n.background;
	item.foreground = n.foreground;
	item.fontSize = n.fontSize;
	item.text = n.text;
	item.parameterIndex = n.parameterIndex;
	item.depth = depth;

	if (n.parameterIndex >= 0 &&
		(n.kind == AeuNodeKind::Slider || n.kind == AeuNodeKind::Knob ||
		 n.kind == AeuNodeKind::Button)) {
		++boundCount_;
	}

	const u32 myId = item.id;
	items_.push_back(std::move(item));

	// Children accumulate this node's absolute offset.
	const f32 childOffX = offsetX + n.x;
	const f32 childOffY = offsetY + n.y;
	for (const auto& child : n.children)
		AddNode(child, static_cast<i32>(myId), depth + 1, childOffX, childOffY, nextId);
}

DesignerViewModel DesignerViewModel::BuildFromAeu(const AeuTree& aeu) {
	DesignerViewModel vm;
	vm.width_ = aeu.root.w;
	vm.height_ = aeu.root.h;
	u32 nextId = 0;
	// Root at absolute (0,0); its own x/y are typically 0 but honour them.
	vm.AddNode(aeu.root, -1, 0, 0.0f, 0.0f, nextId);
	return vm;
}

Json DesignerViewModel::ToJson() const {
	Json o = Json::Object();
	o.Set("version", Json(static_cast<int>(kVersion)));
	o.Set("width", Json(static_cast<double>(width_)));
	o.Set("height", Json(static_cast<double>(height_)));
	o.Set("boundCount", Json(static_cast<int>(boundCount_)));
	Json items = Json::Array();
	for (const ViewItem& it : items_) items.PushBack(it.ToJson());
	o.Set("items", std::move(items));
	return o;
}

} // namespace ae::designer
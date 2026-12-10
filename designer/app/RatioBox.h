// audioEngine Designer - visual size preset box (M14).
//
// One checkable tile of the Plugin UI Dimension card. The tile is a small rounded
// rectangle drawn as a single 1px outline (no filled shape) with the preset name
// in bold light-gray text inside it. Tiles are laid out compactly by FlowLayout.

#pragma once

#include <QPushButton>

namespace ae::designer {

class RatioBox final : public QPushButton {
	Q_OBJECT

public:
	RatioBox(const QString& label, float w, float h, QWidget* parent = nullptr);

	[[nodiscard]] float AspectW() const { return w_; }
	[[nodiscard]] float AspectH() const { return h_; }

	[[nodiscard]] QSize sizeHint() const override;

protected:
	void paintEvent(QPaintEvent* ev) override;

private:
	QString label_;
	float w_ = 0.0f;
	float h_ = 0.0f;
};

} // namespace ae::designer

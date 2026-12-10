// audioEngine Designer - flow layout (M14).
//
// Left-to-right, top-to-bottom layout that reflows its children when the
// available width changes. Used by the Size Presets card so the preset boxes
// adapt to the width the window gives them.

#pragma once

#include <QLayout>
#include <QRect>
#include <QSize>
#include <QStyle>
#include <QVector>

namespace ae::designer {

class FlowLayout final : public QLayout {
public:
	explicit FlowLayout(QWidget* parent, int margin = 0, int hSpacing = -1,
						int vSpacing = -1);
	~FlowLayout() override;

	void addItem(QLayoutItem* item) override;
	[[nodiscard]] Qt::Orientations expandingDirections() const override;
	[[nodiscard]] bool hasHeightForWidth() const override;
	[[nodiscard]] int heightForWidth(int width) const override;
	[[nodiscard]] int count() const override;
	[[nodiscard]] QLayoutItem* itemAt(int index) const override;
	QLayoutItem* takeAt(int index) override;
	[[nodiscard]] QSize minimumSize() const override;
	void setGeometry(const QRect& rect) override;
	[[nodiscard]] QSize sizeHint() const override;

	// Make the vertical spacing track the horizontal spacing when unset.
	void setSpacing(int spacing);

	// Lay children out in a vertical column (top-to-bottom, then wrap to a new
	// column) instead of the default left-to-right rows.
	void setVertical(bool vertical) { vertical_ = vertical; }

	// Center each row of children horizontally within the available width.
	void setRowAlignment(Qt::AlignmentFlag flag) { rowAlign_ = flag; }

	// Masonry packing: place each child in the currently-shortest of N columns
	// (left-to-right, top-to-bottom within a column). Minimizes total height by
	// letting short tiles fill the gaps beside taller ones. 0 disables it.
	void setMasonry(int columns) { masonryCols_ = columns; }

private:
	int DoLayout(const QRect& rect, bool testOnly) const;
	[[nodiscard]] int SmartSpacing(QStyle::PixelMetric pm) const;

	QVector<QLayoutItem*> items_;
	int hSpace_ = -1;
	int vSpace_ = -1;
	bool vertical_ = false;
	Qt::AlignmentFlag rowAlign_ = Qt::AlignmentFlag::AlignLeft;
	int masonryCols_ = 0;
};

} // namespace ae::designer
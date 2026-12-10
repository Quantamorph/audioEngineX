// audioEngine Designer - flow layout implementation (M14).

#include "FlowLayout.h"

#include <QApplication>
#include <QStyle>
#include <QWidget>

namespace ae::designer {

FlowLayout::FlowLayout(QWidget* parent, int margin, int hSpacing, int vSpacing)
	: QLayout(parent), hSpace_(hSpacing), vSpace_(vSpacing) {
	setContentsMargins(margin, margin, margin, margin);
}

FlowLayout::~FlowLayout() {
	// QLayout's destructor deletes the items it owns.
	while (auto* item = takeAt(0)) delete item;
}

void FlowLayout::addItem(QLayoutItem* item) { items_.append(item); }

Qt::Orientations FlowLayout::expandingDirections() const { return Qt::Orientations{}; }

bool FlowLayout::hasHeightForWidth() const { return true; }

int FlowLayout::SmartSpacing(QStyle::PixelMetric pm) const {
	const QLayout* parent = parentWidget() ? parentWidget()->layout() : nullptr;
	if (!parent || parent->spacing() < 0)
		return QApplication::style()->pixelMetric(pm, nullptr, parentWidget());
	return parent->spacing();
}

int FlowLayout::DoLayout(const QRect& rect, bool testOnly) const {
	const QMargins m = contentsMargins();
	const int x = rect.x() + m.left();
	const int y = rect.y() + m.top();
	const int right = rect.right() - m.right();
	const int bottom = rect.bottom() - m.bottom();
	const int hSpace = hSpace_ >= 0 ? hSpace_ : SmartSpacing(QStyle::PM_LayoutHorizontalSpacing);
	const int vSpace = vSpace_ >= 0 ? vSpace_ : SmartSpacing(QStyle::PM_LayoutVerticalSpacing);

	if (masonryCols_ > 0) {
		// Masonry packing: distribute children across a fixed number of columns,
		// each child going into the currently-shortest column. Column width is the
		// widest child so the grid stays aligned; shorter tiles leave gaps that the
		// next tile in that column fills, minimizing overall height.
		QVector<int> colX(masonryCols_);
		QVector<int> colY(masonryCols_, y);
		int colW = 0;
		for (QLayoutItem* item : items_) colW = qMax(colW, item->sizeHint().width());
		const int blockW = masonryCols_ * colW + (masonryCols_ - 1) * hSpace;
		const int startX = (rowAlign_ == Qt::AlignHCenter)
							   ? x + qMax(0, ((right - x + 1) - blockW) / 2)
							   : x;
		for (int c = 0; c < masonryCols_; ++c)
			colX[c] = startX + c * (colW + hSpace);
		for (QLayoutItem* item : items_) {
			int shortest = 0;
			for (int c = 1; c < masonryCols_; ++c)
				if (colY[c] < colY[shortest]) shortest = c;
			const QSize hint = item->sizeHint();
			if (!testOnly)
				item->setGeometry(QRect(colX[shortest], colY[shortest], colW, hint.height()));
			colY[shortest] += hint.height() + vSpace;
		}
		int maxY = y;
		for (int c = 0; c < masonryCols_; ++c) maxY = qMax(maxY, colY[c]);
		(void)right;
		(void)bottom;
		return (maxY - vSpace) - y + m.top() + m.bottom();
	}

	if (vertical_) {
		// Column-major flow: stack top-to-bottom, wrap to a new column at the
		// bottom edge.
		int effX = x;
		int effY = y;
		int colWidth = 0;
		int maxWidth = 0;
		for (QLayoutItem* item : items_) {
			const QSize hint = item->sizeHint();
			const int h = qMin(hint.height(), bottom - y);
			if (effY > y && effY + h - 1 > bottom) {
				maxWidth = qMax(maxWidth, effX - x + colWidth);
				effX = effX + colWidth + hSpace;
				effY = y;
				colWidth = 0;
			}
			if (!testOnly) item->setGeometry(QRect(effX, effY, hint.width(), h));
			effY = effY + h + vSpace;
			colWidth = qMax(colWidth, hint.width());
		}
		maxWidth = qMax(maxWidth, effX - x + colWidth);
		(void)right;
		return maxWidth + m.left() + m.right();
	}

	int effX = x;
	int effY = y;
	int rowHeight = 0;
	int maxWidth = 0;
	// Items placed in the current row, so the row can be shifted as a group when
	// centering is requested.
	QVector<QLayoutItem*> rowItems;

	for (QLayoutItem* item : items_) {
		const QSize hint = item->sizeHint();
		const int w = qMin(hint.width(), right - x);
		if (effX > x && effX + w - 1 > right) {
			maxWidth = qMax(maxWidth, effX - x - hSpace);
			if (rowAlign_ == Qt::AlignHCenter && !testOnly && !rowItems.isEmpty()) {
				const int rowWidth = effX - hSpace - x;
				const int shift = qMax(0, (right - x + 1 - rowWidth) / 2);
				for (QLayoutItem* ri : rowItems) {
					QRect g = ri->geometry();
					g.moveLeft(g.x() + shift);
					ri->setGeometry(g);
				}
			}
			rowItems.clear();
			effX = x;
			effY = effY + rowHeight + vSpace;
			rowHeight = 0;
		}
		if (!testOnly) item->setGeometry(QRect(effX, effY, w, hint.height()));
		rowItems.append(item);
		effX = effX + w + hSpace;
		rowHeight = qMax(rowHeight, hint.height());
	}
	// Center the final row.
	if (rowAlign_ == Qt::AlignHCenter && !testOnly && !rowItems.isEmpty()) {
		const int rowWidth = effX - hSpace - x;
		const int shift = qMax(0, (right - x + 1 - rowWidth) / 2);
		for (QLayoutItem* ri : rowItems) {
			QRect g = ri->geometry();
			g.moveLeft(g.x() + shift);
			ri->setGeometry(g);
		}
	}
	maxWidth = qMax(maxWidth, effX - x - hSpace);
	const int totalHeight = effY + rowHeight - y + m.bottom();
	(void)bottom;
	return totalHeight;
}

void FlowLayout::setGeometry(const QRect& rect) {
	QLayout::setGeometry(rect);
	DoLayout(rect, false);
}

QSize FlowLayout::sizeHint() const { return minimumSize(); }

QSize FlowLayout::minimumSize() const {
	QSize s;
	for (QLayoutItem* item : items_) s = s.expandedTo(item->minimumSize());
	const QMargins m = contentsMargins();
	return s + QSize(m.left() + m.right(), m.top() + m.bottom());
}

int FlowLayout::heightForWidth(int width) const { return DoLayout(QRect(0, 0, width, 0), true); }

int FlowLayout::count() const { return items_.size(); }

QLayoutItem* FlowLayout::itemAt(int index) const {
	if (index < 0 || index >= items_.size()) return nullptr;
	return items_[index];
}

QLayoutItem* FlowLayout::takeAt(int index) {
	if (index < 0 || index >= items_.size()) return nullptr;
	return items_.takeAt(index);
}

void FlowLayout::setSpacing(int spacing) {
	hSpace_ = spacing;
	vSpace_ = spacing;
}

} // namespace ae::designer
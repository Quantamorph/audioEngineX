// audioEngine Designer - visual size preset box implementation (M14).

#include "RatioBox.h"

#include <QFontMetrics>
#include <QPainter>
#include <QPaintEvent>
#include <QPair>

namespace ae::designer {

// Flip to false to restore the original fixed-square-footprint tiles.
// When true, each tile is sized to a fixed column width and drawn at its true
// aspect ratio (Option B: ragged, tightly packed rows).
static constexpr bool kPackedRatios = true;
// Column width each packed tile is scaled to; row height follows the ratio.
static constexpr int kPackedColumnW = 86;
// Cap on the drawn shape height so extreme ratios (e.g. nano-banana 1:4) do
// not produce towering tiles; the shape shrinks to fit while keeping its ratio.
static constexpr int kPackedMaxH = 160;

RatioBox::RatioBox(const QString& label, float w, float h, QWidget* parent)
	: QPushButton(parent), label_(label), w_(w), h_(h) {
	setCursor(Qt::PointingHandCursor);
	setCheckable(true);
	// QPushButton::text() is empty unless setText() is called; the custom
	// paintEvent draws label_ but tests (and a11y) read text().
	setText(label);
}

namespace {
// "300 × 400 (3:4)" -> { "300 × 400", "(3:4)" }. If there is no trailing
// parenthesized ratio, the whole label is the first line.
QPair<QString, QString> SplitLabel(const QString& label) {
	const int open = label.lastIndexOf(QStringLiteral(" ("));
	if (open > 0 && label.endsWith(QStringLiteral(")")))
		return { label.left(open), label.mid(open + 1) };
	return { label, QString() };
}
} // namespace

QSize RatioBox::sizeHint() const {
	// Each tile shows a white rectangle at the preset's TRUE aspect ratio (so a
	// 1:1 preset is a square, a 21:9 preset a wide box, a ~5:9 preset a tall
	// box) with the name centered inside. Tiles share a fixed square footprint so
	// they line up in a grid.
	const int pad = 6;
	QFont f = font();
	f.setPixelSize(10);
	f.setWeight(QFont::DemiBold);
	const QFontMetrics fm(f);

	if (kPackedRatios) {
		// Option B: scale the shape to a fixed column width; height follows the
		// true ratio. The tile hugs the shape plus a minimum for the two label lines.
		const float ar = (w_ > 0.0f && h_ > 0.0f) ? (w_ / h_) : 1.0f;
		int sh = qMax(1, static_cast<int>(kPackedColumnW / ar));
		if (sh > kPackedMaxH) sh = kPackedMaxH;
		const int tileW = kPackedColumnW + pad * 2;
		const int tileH = qMax(sh, fm.height() * 2) + pad * 2;
		return QSize(tileW, tileH);
	}

	const int shapeMax = 80; // longest side of the drawn shape, in px
	const float ar = (w_ > 0.0f && h_ > 0.0f) ? (w_ / h_) : 1.0f;
	int sw = shapeMax;
	int sh = shapeMax;
	if (ar >= 1.0f) {
		sh = qMax(1, static_cast<int>(shapeMax / ar));
	} else {
		sw = qMax(1, static_cast<int>(shapeMax * ar));
	}
	const int tileW = qMax(sw, fm.horizontalAdvance(label_)) + pad * 2;
	const int tileH = qMax(sh, fm.height()) + pad * 2;
	return QSize(tileW, tileH);
}

void RatioBox::paintEvent(QPaintEvent*) {
	QPainter p(this);
	p.setRenderHint(QPainter::Antialiasing, true);

	const bool sel = isChecked();

	int sw = 0;
	int sh = 0;
	if (kPackedRatios) {
		// Option B: shape fills the column width, height from the true ratio.
		// Extreme portrait ratios are capped in height (width shrinks to fit).
		const float ar = (w_ > 0.0f && h_ > 0.0f) ? (w_ / h_) : 1.0f;
		sw = kPackedColumnW;
		sh = qMax(1, static_cast<int>(kPackedColumnW / ar));
		if (sh > kPackedMaxH) {
			sh = kPackedMaxH;
			sw = qMax(1, static_cast<int>(sh * ar));
		}
	} else {
		// White shape at the preset's true aspect ratio, centered in the tile, with
		// no gray outline. The name is centered inside the shape.
		const float ar = (w_ > 0.0f && h_ > 0.0f) ? (w_ / h_) : 1.0f;
		const int shapeMax = 80;
		sw = shapeMax;
		sh = shapeMax;
		if (ar >= 1.0f) {
			sh = qMax(1, static_cast<int>(shapeMax / ar));
		} else {
			sw = qMax(1, static_cast<int>(shapeMax * ar));
		}
	}
	const QRectF shape((width() - sw) / 2.0, (height() - sh) / 2.0, sw, sh);

	p.setPen(QPen(QColor(0xc8, 0xc8, 0xce), 1));
	p.setBrush(QColor(0xff, 0xff, 0xff));
	p.drawRoundedRect(shape, 4.0, 4.0);

	const auto lines = SplitLabel(label_);
	QFont f = p.font();
	f.setPixelSize(10);
	f.setWeight(QFont::DemiBold);
	// Shrink the label when it is wider than the shape (extreme portrait
	// ratios draw narrow shapes) so the text stays inside the white box.
	{
		const QFontMetrics fm(f);
		const int textW = qMax(fm.horizontalAdvance(lines.first),
							   fm.horizontalAdvance(lines.second));
		const int avail = qMax(1, static_cast<int>(shape.width()) - 4);
		if (textW > avail)
			f.setPixelSize(qMax(6, 10 * avail / textW));
	}
	p.setFont(f);

	p.setPen(sel ? QColor(0x0e, 0x8e, 0x6d) : QColor(0x50, 0x50, 0x56));
	if (lines.second.isEmpty()) {
		p.drawText(shape, Qt::AlignCenter, label_);
	} else {
		const QFontMetrics fm(p.font());
		const int lh = fm.height();
		const int top = static_cast<int>(shape.center().y()) - lh;
		const QRectF sizeRect(shape.left(), top, shape.width(), lh);
		const QRectF ratioRect(shape.left(), top + lh, shape.width(), lh);
		p.drawText(sizeRect, Qt::AlignCenter, lines.first);
		p.drawText(ratioRect, Qt::AlignCenter, lines.second);
	}
}

} // namespace ae::designer

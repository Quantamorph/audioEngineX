// audioEngine Designer - Qt asset thumbnail implementation (M14).

#include "AssetThumbnail.h"

#include <QPainter>
#include <QPaintEvent>

namespace ae::designer {

static QColor Argb(u32 v) {
	return QColor((v >> 16) & 0xFF, (v >> 8) & 0xFF, v & 0xFF, (v >> 24) & 0xFF);
}

AssetThumbnail::AssetThumbnail(const ViewItem& item, QWidget* parent)
	: QWidget(parent), item_(item) {
	setFixedSize(72, 72);
	setToolTip(QString::fromStdString(item_.text.Std()));
}

void AssetThumbnail::paintEvent(QPaintEvent*) {
	QPainter p(this);
	p.fillRect(rect(), QColor(0x20, 0x20, 0x20));

	const QRectF r = QRectF(8, 8, width() - 16, height() - 16);
	switch (item_.kind) {
		case ViewItemKind::Panel:
			p.fillRect(r, Argb(item_.background));
			break;
		case ViewItemKind::Label:
			p.fillRect(r, Argb(item_.background));
			p.setPen(Argb(item_.foreground));
			p.drawText(r, Qt::AlignCenter, QString::fromStdString(item_.text.Std()));
			break;
		case ViewItemKind::Button:
			p.fillRect(r, Argb(item_.background));
			p.setPen(Argb(item_.foreground));
			p.drawText(r, Qt::AlignCenter, QString::fromStdString(item_.text.Std()));
			break;
		case ViewItemKind::Slider: {
			p.fillRect(r, Argb(item_.background));
			const QRectF fill(r.x(), r.y(), r.width() * 0.5, r.height());
			p.fillRect(fill, Argb(item_.foreground));
			break;
		}
		case ViewItemKind::Knob:
			p.setBrush(Argb(item_.background));
			p.setPen(Argb(item_.foreground));
			p.drawEllipse(r);
			break;
	}

	p.setPen(QColor(0x50, 0x50, 0x50));
	p.drawRect(rect().adjusted(0, 0, -1, -1));
}

} // namespace ae::designer
// audioEngine Designer - slice review dialog implementation.

#include "SliceReviewDialog.h"

#include <ae/core/File.h>
#include <ae/core/Json.h>

#include <QApplication>
#include <QCoreApplication>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QListWidget>
#include <QMouseEvent>
#include <QPainter>
#include <QProcess>
#include <QPushButton>
#include <QVBoxLayout>

using namespace ae;

namespace {

QString Qs(const ae::String& s) { return QString::fromStdString(s.Std()); }
QString Qs(const ae::Path& p) { return Qs(p.ToString()); }

} // namespace

namespace ae::designer {

// Canvas showing the elements image with draggable boxes/pivots.
class SliceCanvas final : public QWidget {
	Q_OBJECT

public:
	explicit SliceCanvas(QWidget* parent = nullptr) : QWidget(parent) {
		setMinimumSize(480, 320);
		setMouseTracking(true);
	}

	void SetData(const QPixmap& image, std::vector<SliceControl>* controls,
				 int* selected) {
		image_ = image;
		controls_ = controls;
		selected_ = selected;
		update();
	}

signals:
	void changed(int index);

protected:
	void paintEvent(QPaintEvent*) override {
		QPainter p(this);
		p.fillRect(rect(), QColor(24, 24, 28));
		if (image_.isNull() || !controls_) return;
		const QRectF dst = ImageRect();
		p.drawPixmap(dst, image_, QRectF(image_.rect()));
		const double s = Scale();
		for (size_t i = 0; i < controls_->size(); ++i) {
			const SliceControl& c = (*controls_)[i];
			const bool sel = selected_ && static_cast<int>(i) == *selected_;
			const QRectF r = ToWidget(c.box);
			p.setPen(sel ? QPen(QColor(255, 176, 66), 2.0)
						 : QPen(QColor(64, 200, 255), 1.0));
			p.setBrush(Qt::NoBrush);
			p.drawRect(r);
			p.setPen(sel ? QColor(255, 176, 66) : QColor(180, 230, 255));
			p.drawText(r.topLeft() + QPointF(2, 12), c.name);
			if (c.hasPivot) {
				const QPointF piv = ToWidget(c.pivot);
				const double rad = 6.0;
				p.setPen(QPen(QColor(255, 80, 80), 1.5));
				p.drawLine(QPointF(piv.x() - rad, piv.y()),
						   QPointF(piv.x() + rad, piv.y()));
				p.drawLine(QPointF(piv.x(), piv.y() - rad),
						   QPointF(piv.x(), piv.y() + rad));
				p.drawEllipse(piv, rad, rad);
			}
			(void)s;
		}
	}

	void mousePressEvent(QMouseEvent* e) override {
		if (!controls_ || image_.isNull()) return;
		const QPoint img = ToImage(e->pos());
		const double tol = 10.0 / Scale();
		// Pivot hit first (topmost selected control wins ties).
		for (size_t i = 0; i < controls_->size(); ++i) {
			SliceControl& c = (*controls_)[i];
			if (c.hasPivot &&
				QPoint(img - c.pivot).manhattanLength() <= tol) {
				Select(static_cast<int>(i));
				dragMode_ = DragPivot;
				return;
			}
		}
		for (size_t k = controls_->size(); k-- > 0;) {
			SliceControl& c = (*controls_)[k];
			if (c.box.contains(img)) {
				Select(static_cast<int>(k));
				dragMode_ = DragBox;
				grabOffset_ = img - c.box.topLeft();
				return;
			}
		}
		Select(-1);
	}

	void mouseMoveEvent(QMouseEvent* e) override {
		if (!controls_ || dragMode_ == None || !selected_ ||
			*selected_ < 0 ||
			*selected_ >= static_cast<int>(controls_->size()))
			return;
		SliceControl& c = (*controls_)[*selected_];
		const QPoint img = ToImage(e->pos());
		if (dragMode_ == DragPivot) {
			c.pivot = ClampToImage(img);
			c.hasPivot = true;
		} else {
			QPoint tl = ClampToImage(img - grabOffset_);
			// Keep the whole box inside the image when possible.
			tl.setX(qMin(tl.x(), qMax(0, image_.width() - c.box.width())));
			tl.setY(qMin(tl.y(), qMax(0, image_.height() - c.box.height())));
			const QPoint delta = tl - c.box.topLeft();
			c.box.moveTo(tl);
			if (c.hasPivot) c.pivot += delta;
		}
		update();
		emit changed(*selected_);
	}

	void mouseReleaseEvent(QMouseEvent*) override { dragMode_ = None; }

private:
	enum DragMode { None, DragBox, DragPivot };

	double Scale() const {
		if (image_.isNull()) return 1.0;
		return qMin(static_cast<double>(width()) / image_.width(),
					static_cast<double>(height()) / image_.height());
	}

	QRectF ImageRect() const {
		const double s = Scale();
		const double w = image_.width() * s;
		const double h = image_.height() * s;
		return QRectF((width() - w) * 0.5, (height() - h) * 0.5, w, h);
	}

	QRectF ToWidget(const QRect& r) const {
		const QRectF ir = ImageRect();
		const double s = Scale();
		return QRectF(ir.x() + r.x() * s, ir.y() + r.y() * s, r.width() * s,
					  r.height() * s);
	}

	QPointF ToWidget(const QPoint& pt) const {
		const QRectF ir = ImageRect();
		const double s = Scale();
		return QPointF(ir.x() + pt.x() * s, ir.y() + pt.y() * s);
	}

	QPoint ToImage(const QPoint& widgetPos) const {
		const QRectF ir = ImageRect();
		const double s = Scale();
		return QPoint(static_cast<int>((widgetPos.x() - ir.x()) / s),
					  static_cast<int>((widgetPos.y() - ir.y()) / s));
	}

	QPoint ClampToImage(const QPoint& pt) const {
		return QPoint(qBound(0, pt.x(), qMax(0, image_.width() - 1)),
					  qBound(0, pt.y(), qMax(0, image_.height() - 1)));
	}

	void Select(int index) {
		if (selected_) *selected_ = index;
		update();
		emit changed(index);
	}

	QPixmap image_;
	std::vector<SliceControl>* controls_ = nullptr;
	int* selected_ = nullptr;
	DragMode dragMode_ = None;
	QPoint grabOffset_;
};

SliceReviewDialog::SliceReviewDialog(const Path& manifestPath,
									 const Path& elementsPath,
									 const Path& customDir, QWidget* parent)
	: QDialog(parent),
	  manifestPath_(manifestPath),
	  elementsPath_(elementsPath),
	  customDir_(customDir) {
	setWindowTitle(QStringLiteral("Slice Review - ") +
				   QFileInfo(Qs(manifestPath_)).fileName());
	resize(1100, 700);

	auto* layout = new QHBoxLayout(this);
	canvas_ = new SliceCanvas(this);
	layout->addWidget(canvas_, 3);

	auto* side = new QVBoxLayout();
	list_ = new QListWidget(this);
	side->addWidget(list_, 1);

	auto* resliceBtn = new QPushButton(QStringLiteral("Re-slice"), this);
	connect(resliceBtn, &QPushButton::clicked, this,
			[this]() { Reslice(); });
	side->addWidget(resliceBtn);

	auto* importBtn =
		new QPushButton(QStringLiteral("Import to Design"), this);
	connect(importBtn, &QPushButton::clicked, this, [this]() {
		const QString report =
			Qs(customDir_.Child(String("slice-report.json")));
		emit importRequested(Qs(manifestPath_), report);
	});
	side->addWidget(importBtn);

	auto* closeBtn = new QPushButton(QStringLiteral("Close"), this);
	connect(closeBtn, &QPushButton::clicked, this,
			[this]() { accept(); });
	side->addWidget(closeBtn);
	layout->addLayout(side, 1);

	connect(list_, &QListWidget::currentRowChanged, this,
			[this](int row) {
				selected_ = row;
				canvas_->update();
			});
	connect(canvas_, &SliceCanvas::changed, this,
			[this](int index) { SyncListSelection(); (void)index; });

	LoadManifest();
	const QPixmap image(Qs(elementsPath_));
	canvas_->SetData(image, &controls_, &selected_);
	for (const SliceControl& c : controls_)
		list_->addItem(c.name + QStringLiteral("  (") + c.type +
					   QStringLiteral(")"));
	if (!controls_.empty()) {
		selected_ = 0;
		list_->setCurrentRow(0);
		canvas_->update();
	}
}

void SliceReviewDialog::LoadManifest() {
	controls_.clear();
	auto text = File::ReadAllText(manifestPath_);
	if (!text) return;
	auto json = Json::Parse(text.Value().Std());
	if (!json || !json.Value().IsObject()) return;
	const Json* controls = json.Value().Find("controls");
	if (!controls || !controls->IsArray()) return;
	for (usize i = 0; i < controls->Size(); ++i) {
		const Json& c = controls->At(i);
		SliceControl sc;
		const Json* n = c.Find("name");
		if (n && n->IsString()) sc.name = Qs(n->AsString());
		const Json* t = c.Find("type");
		if (t && t->IsString()) sc.type = Qs(t->AsString());
		const Json* box = c.Find("box");
		if (box && box->IsArray() && box->Size() == 4) {
			sc.box = QRect(static_cast<int>(box->At(0).AsNumber()),
						   static_cast<int>(box->At(1).AsNumber()),
						   static_cast<int>(box->At(2).AsNumber()),
						   static_cast<int>(box->At(3).AsNumber()));
		}
		const Json* piv = c.Find("pivot");
		if (piv && piv->IsArray() && piv->Size() == 2) {
			sc.pivot = QPoint(static_cast<int>(piv->At(0).AsNumber()),
							  static_cast<int>(piv->At(1).AsNumber()));
			sc.hasPivot = true;
		}
		if (!sc.name.isEmpty()) controls_.push_back(sc);
	}
}

void SliceReviewDialog::SaveManifest() {
	auto text = File::ReadAllText(manifestPath_);
	if (!text) return;
	auto json = Json::Parse(text.Value().Std());
	if (!json || !json.Value().IsObject()) return;
	const Json* controls = json.Value().Find("controls");
	if (!controls || !controls->IsArray()) return;
	// Json accessors are const-only: rebuild the controls array from
	// copies with updated box/pivot, then swap it into a root copy.
	Json updated = Json::Array();
	for (usize i = 0; i < controls->Size(); ++i) {
		Json c = controls->At(i);
		const Json* n = c.Find("name");
		if (n && n->IsString()) {
			const QString name = Qs(n->AsString());
			for (const SliceControl& sc : controls_) {
				if (sc.name != name) continue;
				Json box = Json::Array();
				box.PushBack(Json(sc.box.x()));
				box.PushBack(Json(sc.box.y()));
				box.PushBack(Json(sc.box.width()));
				box.PushBack(Json(sc.box.height()));
				c.Set("box", box);
				if (sc.hasPivot) {
					Json piv = Json::Array();
					piv.PushBack(Json(sc.pivot.x()));
					piv.PushBack(Json(sc.pivot.y()));
					c.Set("pivot", piv);
				}
				break;
			}
		}
		updated.PushBack(c);
	}
	Json doc = json.Value();
	doc.Set("controls", updated);
	File::WriteAllText(manifestPath_, doc.Dump(true).Std());
}

void SliceReviewDialog::Reslice() {
	SaveManifest();
	const QString exe =
		QCoreApplication::applicationDirPath() +
		QStringLiteral("/ae_ui_slice.exe");
	if (!QFileInfo::exists(exe)) {
		emit statusMessage(QStringLiteral(
			"Manifest saved. ae_ui_slice.exe not found next to Designer - "
			"run it manually to refresh the slices."));
		return;
	}
	auto* proc = new QProcess(this);
	connect(proc,
			QOverload<int, QProcess::ExitStatus>::of(
				&QProcess::finished),
			this, [this, proc](int code, QProcess::ExitStatus) {
				emit statusMessage(code == 0
									   ? QStringLiteral("Slices updated")
									   : QStringLiteral("ae_ui_slice failed (exit %1)").arg(code));
				proc->deleteLater();
			});
	proc->start(exe,
				{QStringLiteral("slice"), Qs(elementsPath_),
				 Qs(manifestPath_), Qs(customDir_)});
}

void SliceReviewDialog::SyncListSelection() {
	if (selected_ >= 0 && selected_ < list_->count() &&
		list_->currentRow() != selected_)
		list_->setCurrentRow(selected_);
}

} // namespace ae::designer

#include "SliceReviewDialog.moc"

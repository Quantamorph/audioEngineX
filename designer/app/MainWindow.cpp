// audioEngine Designer - Qt main window implementation (M14, ChatGPT-style).

#include "MainWindow.h"
#include "AssetThumbnail.h"
#include "FlowLayout.h"
#include "PreviewCanvas.h"
#include "RatioBox.h"

#include <ae/ai/AiPipeline.h>
#include <ae/ai/FalImageProvider.h>
#include <ae/core/File.h>
#include <ae/plugin/ExportValidation.h>
#include <ae/project/ExportBundle.h>

#include <QApplication>
#include <QButtonGroup>
#include <QCheckBox>
#include <QDialog>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QDebug>
#include <QDir>
#include <QEventLoop>
#include <QFile>
#include <QCoreApplication>
#include <QFileDialog>
#include <QFileInfo>
#include <QFrame>
#include <QFormLayout>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QBuffer>
#include <QIcon>
#include <QImage>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QComboBox>
#include <QListWidget>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QPainter>
#include <QPainterPath>
#include <QFileIconProvider>
#include <QPixmap>
#include <QSvgRenderer>
#include <QProcess>
#include <QProcessEnvironment>
#include <QProgressDialog>
#include <QPushButton>
#include <QSet>
#include <QCursor>
#include <QThread>
#include <QRegularExpression>
#include <QScrollBar>
#include <QScrollArea>
#include <QSignalBlocker>
#include <QWheelEvent>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <future>
#include <memory>
#include <utility>
#include <QSettings>
#include <QSpinBox>
#include <QStandardPaths>
#include <QStatusBar>
#include <QStackedWidget>
#include <QTextEdit>
#include <QTimer>
#include <QUrl>
#include <QVBoxLayout>
#include <QWidget>

#include <algorithm>

namespace ae::designer {

namespace {

// Network-free provider so the Designer chat produces real variations offline.
// Real providers (Ideogram 4 Transparent, etc.) swap in behind IImageProvider.
class LocalStubProvider final : public ai::IImageProvider {
public:
	[[nodiscard]] const char* Name() const noexcept override { return "local-stub"; }
	Result<ai::GenerationResult> Generate(const ai::GenerationRequest& req) override {
		if (req.prompt.Empty()) return Error(String("empty prompt"));
		ai::GenerationResult r;
		r.model = req.model;
		// A real (decodable) PNG at the requested size: the variation strip
		// skips undecodable images, and the decomposer analyzes real pixels.
		const int w = req.width > 0 ? std::min(req.width, 2048) : 64;
		const int h = req.height > 0 ? std::min(req.height, 2048) : 64;
		QImage img(w, h, QImage::Format_RGB32);
		img.fill(QColor(0x2b, 0x2b, 0x30));
		{
			// Panel + a few elements so the decomposer segments real children.
			QPainter p(&img);
			p.fillRect(QRectF(w * 0.08, h * 0.08, w * 0.84, h * 0.84),
					   QColor(0x8a, 0x7f, 0xd6));
			p.setBrush(QColor(0xff, 0xd1, 0x66));
			p.setPen(Qt::NoPen);
			for (int i = 0; i < 3; ++i) {
				const qreal cx = w * (0.25 + 0.25 * i);
				const qreal cy = h * 0.5;
				const qreal r = std::min(w, h) * 0.07;
				p.drawEllipse(QPointF(cx, cy), r, r);
			}
		}
		QByteArray bytes;
		QBuffer buffer(&bytes);
		buffer.open(QIODevice::WriteOnly);
		img.save(&buffer, "PNG");
		r.pngBytes.assign(bytes.begin(), bytes.end());
		return r;
	}
};

QString Qs(const ae::String& s) { return QString::fromStdString(s.Std()); }

// Remove every item from a layout, recursively deleting widgets held by
// nested row layouts too (deleting a layout alone orphans its widgets,
// leaving stale cards visible behind freshly built ones).
void ClearLayoutItems(QLayout* lay) {
	QLayoutItem* item = nullptr;
	while ((item = lay->takeAt(0)) != nullptr) {
		if (QWidget* w = item->widget())
			w->deleteLater();
		else if (QLayout* sub = item->layout())
			ClearLayoutItems(sub);
		delete item;
	}
}

// Painter-drawn "+" icon, geometrically centered in its pixmap (font glyph
// centering in QPushButton text drifts off-center, so draw the plus instead).
QIcon MakePlusIcon(int buttonSize, const QColor& normalColor,
				   const QColor& activeColor) {
	auto makePixmap = [&](const QColor& c) {
		const int px = buttonSize * 2; // 2x for crispness
		QPixmap pm(px, px);
		pm.fill(Qt::transparent);
		QPainter p(&pm);
		p.setRenderHint(QPainter::Antialiasing);
		p.setPen(Qt::NoPen);
		p.setBrush(c);
		const double len = px * 0.44;
		const double thick = px * 0.08;
		const double x = (px - len) / 2.0;
		const double y = (px - thick) / 2.0;
		const double r = thick / 2.0;
		p.drawRoundedRect(QRectF(x, y, len, thick), r, r);
		p.drawRoundedRect(QRectF(y, x, thick, len), r, r);
		return pm;
	};
	QIcon icon;
	icon.addPixmap(makePixmap(normalColor), QIcon::Normal);
	icon.addPixmap(makePixmap(activeColor), QIcon::Active);
	return icon;
}

// Painter-drawn triangle (up or down) with rounded corners, for spinbox
// up/down arrows and combobox dropdown arrows. Drawn at 2x for crispness.
QPixmap MakeTrianglePixmap(bool up, const QColor& color) {
	const int w = 24, h = 16;
	QPixmap pm(w, h);
	pm.fill(Qt::transparent);
	QPainter p(&pm);
	p.setRenderHint(QPainter::Antialiasing);
	QPolygonF poly;
	if (up)
		poly << QPointF(4, 11) << QPointF(20, 11) << QPointF(12, 5);
	else
		poly << QPointF(4, 5) << QPointF(20, 5) << QPointF(12, 11);
	QPainterPath path;
	path.addPolygon(poly);
	path.closeSubpath();
	p.setPen(QPen(color, 2.5, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
	p.setBrush(color);
	p.drawPath(path);
	return pm;
}

// IDE logo for the sidebar launcher button and the Exporter rows: the real
// application icon extracted from the installed executable when available,
// otherwise a simple brand-colored tile with the IDE's short mark.
QIcon MakeIdeIcon(const QString& id, const QString& exePath,
				  const QString& logoText) {
	if (!exePath.isEmpty() && QFileInfo::exists(exePath)) {
		QFileIconProvider provider;
		QIcon icon = provider.icon(QFileInfo(exePath));
		if (!icon.isNull()) return icon;
		QIcon direct(exePath);
		if (!direct.isNull()) return direct;
	}
	QColor brand = QColor("#5a5a5f");
	if (id == QStringLiteral("vs2026")) brand = QColor("#5c2d91");
	else if (id == QStringLiteral("vscode")) brand = QColor("#007acc");
	else if (id == QStringLiteral("xcode")) brand = QColor("#147ce5");
	QPixmap pm(64, 64);
	pm.fill(Qt::transparent);
	QPainter p(&pm);
	p.setRenderHint(QPainter::Antialiasing);
	p.setPen(Qt::NoPen);
	p.setBrush(brand);
	p.drawRoundedRect(QRectF(2, 2, 60, 60), 14, 14);
	p.setPen(Qt::white);
	QFont font(QStringLiteral("Segoe UI"));
	font.setPixelSize(26);
	font.setBold(true);
	p.setFont(font);
	p.drawText(pm.rect(), Qt::AlignCenter, logoText);
	QIcon icon;
	icon.addPixmap(pm);
	return icon;
}

// A single-row strip of variation thumbnails with horizontal scrolling.
// Tiles are laid out in a QHBoxLayout inside a QScrollArea so the strip never
// grows wider than its max width — instead a horizontal scrollbar appears.
// Vertical mouse wheel is translated to horizontal scroll for a ChatGPT-like feel.
// Edge fade gradients hint that more tiles exist off-screen.
class VariationStrip final : public QWidget {
public:
	explicit VariationStrip(QWidget* parent)
		: QWidget(parent) {
		// Hard cap: ~6 tiles visible (6 * 120 + 5 * 10 = 770). Beyond that the
		// strip scrolls horizontally instead of pushing the dimension card.
		kMaxWidth_ = 770;

		auto* outer = new QVBoxLayout(this);
		outer->setContentsMargins(0, 0, 0, 0);
		outer->setSpacing(0);

		scroll_ = new QScrollArea(this);
		scroll_->setFrameShape(QFrame::NoFrame);
		scroll_->setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
		scroll_->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
		// false: the content widget keeps its own explicit size (set in
		// RebuildVariationList) so tall tiles are never cropped to the viewport.
		scroll_->setWidgetResizable(false);
		scroll_->setStyleSheet(
			"QScrollArea { background:transparent; border:none; }"
			"QScrollBar:horizontal { height:6px; background:transparent; }"
			"QScrollBar::handle:horizontal { background:#c8c8ce; border-radius:3px;"
			" min-width:30px; }"
			"QScrollBar::add-line:horizontal, QScrollBar::sub-line:horizontal"
			" { width:0; }"
			"QScrollBar::add-page:horizontal, QScrollBar::sub-page:horizontal"
			" { background:transparent; }");

		content_ = new QWidget();
		content_->setStyleSheet("QWidget { background:transparent; }");
		layout_ = new QHBoxLayout(content_);
		layout_->setContentsMargins(0, 0, 0, 0);
		layout_->setSpacing(10);
		layout_->setAlignment(Qt::AlignLeft);

		scroll_->setWidget(content_);
		outer->addWidget(scroll_);

		setStyleSheet("QWidget { background:transparent; }");

		// Install event filter for wheel-to-horizontal translation.
		scroll_->viewport()->installEventFilter(this);
	}

	QLayout* rowLayout() const { return layout_; }
	QWidget* content() const { return content_; }
	QScrollArea* scrollArea() const { return scroll_; }

	QSize sizeHint() const override {
		int maxH = 0, totalW = 0;
		for (int i = 0; i < layout_->count(); ++i) {
			QWidget* w = layout_->itemAt(i)->widget();
			if (!w) continue;
			const QSize s = w->sizeHint();
			maxH = qMax(maxH, s.height());
			totalW += s.width() + layout_->spacing();
		}
		if (layout_->count() > 0) totalW -= layout_->spacing();
		const QMargins m = contentsMargins();
		// Clamp width to the max so the strip never pushes sibling widgets.
		const int clampedW = qMin(totalW + m.left() + m.right(), kMaxWidth_);
		return QSize(clampedW, qMax(maxH, 68) + m.top() + m.bottom());
	}
	QSize minimumSizeHint() const override {
		// Never demand more than kMaxWidth_ — this is the key fix that prevents
		// the strip from shifting the Plugin UI Dimension card.
		QSize s = sizeHint();
		s.setWidth(qMin(s.width(), kMaxWidth_));
		return s;
	}

	bool eventFilter(QObject* obj, QEvent* ev) override {
		// Translate vertical wheel into horizontal scroll on the viewport.
		if (obj == scroll_->viewport() && ev->type() == QEvent::Wheel) {
			auto* we = static_cast<QWheelEvent*>(ev);
			if (we->angleDelta().y() != 0) {
				// Scroll the horizontal scrollbar directly by the wheel delta.
				const int delta = -we->angleDelta().y();
				scroll_->horizontalScrollBar()->setValue(
					scroll_->horizontalScrollBar()->value() + delta / 2);
				// Tiles moved under a stationary cursor: hide all hover
				// buttons until the next mouse move re-evaluates hover.
				for (QPushButton* b : findChildren<QPushButton*>(
						 QStringLiteral("extractBtn")))
					b->hide();
				for (QPushButton* b : findChildren<QPushButton*>(
						 QStringLiteral("elementsBtn")))
					b->hide();
				update(); // repaint edge fades
				return true;
			}
		}
		return QWidget::eventFilter(obj, ev);
	}

protected:
	void paintEvent(QPaintEvent*) override {
		// Draw edge-fade gradients when content overflows horizontally,
		// hinting to the user that more tiles exist off-screen.
		const int scrollVal = scroll_->horizontalScrollBar()->value();
		const int maxScroll = scroll_->horizontalScrollBar()->maximum();
		const int viewW = scroll_->viewport()->width();
		const int fadeW = 30; // width of the fade gradient

		QPainter p(this);
		p.setRenderHint(QPainter::Antialiasing, false);

		// Left fade: visible when scrolled right of position 0.
		if (scrollVal > 0) {
			QLinearGradient lg(0, 0, fadeW, 0);
			lg.setColorAt(0.0, QColor(255, 255, 255, 200));
			lg.setColorAt(1.0, QColor(255, 255, 255, 0));
			p.fillRect(0, 0, fadeW, height(), lg);
		}
		// Right fade: visible when not scrolled to the end.
		if (scrollVal < maxScroll) {
			const int rightEdge = viewW;
			QLinearGradient rg(rightEdge - fadeW, 0, rightEdge, 0);
			rg.setColorAt(0.0, QColor(255, 255, 255, 0));
			rg.setColorAt(1.0, QColor(255, 255, 255, 200));
			p.fillRect(rightEdge - fadeW, 0, fadeW, height(), rg);
		}
	}

private:
	QWidget* content_ = nullptr;
	QHBoxLayout* layout_ = nullptr;
	QScrollArea* scroll_ = nullptr;
	int kMaxWidth_ = 770;
};

// Format a preset dimension for the W/H fields: integral values stay integral.
QString RatioDimText(f32 v) { return QString::number(v, 'g', 6); }

// The 9 Plugin Ratio presets shown in the Designer's right-side module:
// exact label + exact pixel width/height. The last entry is the editable Custom
// ratio, which keeps manual W x H entry available.
struct RatioPreset {
	QString label;
	f32 w;
	f32 h;
};
// Preset dimensions are the TRUE output sizes: they are already multiples of 16
// and inside the [655360, 8294400] px budget, so FalImageProvider::BuildRequest
// passes them through unchanged and the generated image matches the label.
static const RatioPreset kRatios[] = {
	{ QStringLiteral("816 \u00D7 816 (1:1)"), 816.0f, 816.0f },
	{ QStringLiteral("1072 \u00D7 624 (1.72:1)"), 1072.0f, 624.0f },
	{ QStringLiteral("608 \u00D7 1088 (0.56:1)"), 608.0f, 1088.0f },
	{ QStringLiteral("720 \u00D7 928 (0.78:1)"), 720.0f, 928.0f },
	{ QStringLiteral("928 \u00D7 720 (1.29:1)"), 928.0f, 720.0f },
	{ QStringLiteral("1024 \u00D7 640 (1.60:1)"), 1024.0f, 640.0f },
	{ QStringLiteral("1104 \u00D7 608 (1.82:1)"), 1104.0f, 608.0f },
	{ QStringLiteral("1232 \u00D7 544 (2.26:1)"), 1232.0f, 544.0f },
	{ QStringLiteral("1376 \u00D7 480 (2.87:1)"), 1376.0f, 480.0f },
	{ QStringLiteral("1296 \u00D7 800 (1.62:1)"), 1296.0f, 800.0f },
	{ QStringLiteral("928 \u00D7 720 (1.29:1)"), 928.0f, 720.0f },
	{ QStringLiteral("1344 \u00D7 496 (2.71:1)"), 1344.0f, 496.0f },
	{ QStringLiteral("1168 \u00D7 608 (1.92:1)"), 1168.0f, 608.0f },
	{ QStringLiteral("1168 \u00D7 656 (1.78:1)"), 1168.0f, 656.0f },
	{ QStringLiteral("1344 \u00D7 496 (2.71:1)"), 1344.0f, 496.0f },
	{ QStringLiteral("1088 \u00D7 608 (1.79:1)"), 1088.0f, 608.0f },
	{ QStringLiteral("992 \u00D7 720 (1.38:1)"), 992.0f, 720.0f },
	{ QStringLiteral("992 \u00D7 1120 (0.89:1)"), 992.0f, 1120.0f },
	{ QStringLiteral("1040 \u00D7 720 (1.44:1)"), 1040.0f, 720.0f },
	{ QStringLiteral("1200 \u00D7 576 (2.08:1)"), 1200.0f, 576.0f },
	{ QStringLiteral("Custom"), 0.0f, 0.0f }, // index 20: user-entered W x H
};
static constexpr int kCustomRatioIndex = 20;

// nano-banana-3 accepts only fixed aspect ratios at a resolution tier (no exact
// pixel sizes), so in nano mode the grid shows its allowed ratios at the locked
// 1K tier: label + true 1K output dimensions per Google's table. The extreme
// 4:1, 8:1 and 1:8 ratios are omitted (not useful for plugin UIs).
static const RatioPreset kNanoRatios[] = {
	{ QStringLiteral("1493 \u00D7 640 (21:9)"), 1493.0f, 640.0f },
	{ QStringLiteral("1344 \u00D7 756 (16:9)"), 1344.0f, 756.0f },
	{ QStringLiteral("1248 \u00D7 832 (3:2)"), 1248.0f, 832.0f },
	{ QStringLiteral("1152 \u00D7 864 (4:3)"), 1152.0f, 864.0f },
	{ QStringLiteral("1120 \u00D7 895 (5:4)"), 1120.0f, 895.0f },
	{ QStringLiteral("1024 \u00D7 1024 (1:1)"), 1024.0f, 1024.0f },
	{ QStringLiteral("895 \u00D7 1120 (4:5)"), 895.0f, 1120.0f },
	{ QStringLiteral("864 \u00D7 1152 (3:4)"), 864.0f, 1152.0f },
	{ QStringLiteral("832 \u00D7 1248 (2:3)"), 832.0f, 1248.0f },
	{ QStringLiteral("756 \u00D7 1344 (9:16)"), 756.0f, 1344.0f },
	{ QStringLiteral("512 \u00D7 2048 (1:4)"), 512.0f, 2048.0f },
};
static constexpr int kNanoRatioCount =
	static_cast<int>(std::size(kNanoRatios));
// Nano preset button ids are offset so a stored variation preset stays
// unambiguous about which table it came from.
static constexpr int kNanoIdOffset = 100;

// Index of the preset whose aspect ratio is nearest (log scale) to w:h.
int NearestPresetIndex(const RatioPreset* table, int count, float w, float h) {
	if (count <= 0) return 0;
	const double r = (w > 0.0f && h > 0.0f) ? static_cast<double>(w) / h : 1.0;
	int best = 0;
	double bestDiff = 1e100;
	for (int i = 0; i < count; ++i) {
		if (table[i].w <= 0.0f || table[i].h <= 0.0f) continue;
		const double d = std::abs(
			std::log(r) - std::log(static_cast<double>(table[i].w) / table[i].h));
		if (d < bestDiff) {
			bestDiff = d;
			best = i;
		}
	}
	return best;
}

// Build a decoder that produces a decoded image at the given aspect ratio, so the
// decomposer's root panel (and the preview) take that shape. gpt-image-2 custom
// sizes flow through the same path: the provider returns a PNG at the requested
// ratio and this keeps the offline stub consistent with it.
ai::AiPipeline::Decoder RatioDecoder(f32 aspectW, f32 aspectH) {
	return [aspectW, aspectH](const std::vector<u8>&) -> Result<gfx::Image> {
		gfx::Image img;
		const f32 aw = aspectW > 0.0f ? aspectW : 3.0f;
		const f32 ah = aspectH > 0.0f ? aspectH : 2.0f;
		i32 w = 360;
		i32 h = static_cast<i32>(360.0f * (ah / aw));
		if (h < 1) h = 1;
		img.Resize(w, h);
		return img;
	};
}

// Minimal synchronous QNetworkAccessManager-backed IHttpClient for the Fal.ai
// adapter. The engine stays Qt-free; this adapter lives only in the Qt app and is
// never called from the RT thread. UI/setup-thread only.
class QtHttpClient final : public ai::IHttpClient {
public:
	Result<ai::HttpResponse> Execute(const ai::HttpRequest& req) override {
		// Follow redirects (Fal's queue/status endpoints commonly 307/303 to a
		// CDN) and retry a few times on transient transport errors so a single
		// blip during status polling does not abort the whole job.
		const int attempts = 6;
		QString lastErr;
		for (int attempt = 0; attempt < attempts; ++attempt) {
			QNetworkRequest qreq(QUrl(QString::fromStdString(req.url.Std())));
			qreq.setTransferTimeout(config_timeoutMs);
			qreq.setAttribute(QNetworkRequest::RedirectPolicyAttribute,
							  QNetworkRequest::NoLessSafeRedirectPolicy);
			qreq.setAttribute(QNetworkRequest::Http2AllowedAttribute, false);

			// Apply the caller's headers (Authorization, Content-Type, etc.).
			// Without this the request goes out unauthenticated and Fal returns
			// 401 "Authentication is required" even with a valid key.
			for (const auto& h : req.headers) {
				qreq.setRawHeader(
					QByteArray::fromStdString(h.first.Std()),
					QByteArray::fromStdString(h.second.Std()));
			}

			// A fresh manager per attempt (Execute may run on a worker thread, so
			// parenting to a main-thread QObject would warn about cross-thread
			// parenting). Keep it alive until the reply is fully read below.
			auto mgr = std::make_unique<QNetworkAccessManager>();
			QNetworkReply* reply = mgr->sendCustomRequest(
				qreq, QByteArray::fromStdString(req.method.Std()),
				QByteArray::fromStdString(req.body.Std()));

			QEventLoop loop;
			QObject::connect(reply, &QNetworkReply::finished, &loop,
							 &QEventLoop::quit);
			QTimer timer;
			timer.setSingleShot(true);
			QObject::connect(&timer, &QTimer::timeout, reply, &QNetworkReply::abort);
			QObject::connect(&timer, &QTimer::timeout, &loop, &QEventLoop::quit);
			timer.start(240000);
			loop.exec();

			const int err = reply->error();
			const QString errStr = reply->errorString();
			const int sc =
				reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();

			ai::HttpResponse resp;
			resp.statusCode = sc;
			// Only read the body when the transport succeeded. Reading a reply
			// whose device never opened (connection reset / canceled) is what
			// produces the misleading "QIODevice::read ... device not open"
			// warning and hides the real transport error.
			if (err == QNetworkReply::NoError || (sc >= 100 && sc < 600))
				resp.body = String(std::string(reply->readAll().toStdString()));
			reply->deleteLater();

			// Wire logging to stderr (visible in the console window) so the exact
			// Fal submit/status exchange can be diagnosed. Body is truncated.
			{
				const std::string b = resp.body.Std();
				const std::string head =
					b.size() > 600 ? b.substr(0, 600) + "..." : b;
				std::fprintf(stderr, "[fal] %s %s -> %d : %s\n",
							 req.method.Std().c_str(), req.url.Std().c_str(),
							 resp.statusCode, head.c_str());
			}

			if (err == QNetworkReply::NoError) return resp;

			// A server-side answer (any HTTP status) is still a real response;
			// hand it back so the adapter can report the status/body precisely.
			if (resp.statusCode >= 100 && resp.statusCode < 600) return resp;

			lastErr = errStr.isEmpty()
						  ? QStringLiteral("HTTP %1").arg(resp.statusCode)
						  : errStr;
			// Exponential backoff before retrying transient transport errors
			// (connection reset / "device not open" / "operation canceled"):
			// 500ms, 1s, 2s, 4s, 8s...
			if (attempt + 1 < attempts) {
				QThread::msleep(static_cast<unsigned long>(
					500 * (1 << attempt)));
			}
		}
		return Error(String("Fal.ai network error: " + lastErr.toStdString()));
	}

	int config_timeoutMs = 30000;
};

// A ChatGPT-style left-sidebar nav button.
QPushButton* NavButton(const QString& text, QWidget* parent) {
	auto* b = new QPushButton(text, parent);
	b->setCursor(Qt::PointingHandCursor);
	b->setStyleSheet(
		"QPushButton { text-align:left; border:none; padding:10px 12px;"
		" border-radius:8px; font-size:14px; color:#202123; background:transparent; }"
		"QPushButton:hover { background:#ececf1; }"
		"QPushButton:checked { background:#e8e8ed; }");
	b->setCheckable(true);
	b->setFocusPolicy(Qt::NoFocus); // no focus rectangle around the label
	return b;
}

} // namespace

MainWindow::MainWindow(QWidget* parent) : QMainWindow(parent) {

	// Open maximized: the Designer fills the whole screen on launch. The show() in
	// main.cpp is what makes the window visible, so the maximized state is applied
	// there through setWindowState() rather than by showing it from the ctor.
	controller_.NewProject("Untitled");

	decomposer_ = std::make_unique<ai::DefaultHeuristicDecomposer>();
	pipeline_ = std::make_unique<ai::AiPipeline>(
		[]() -> ai::IImageProvider& { static LocalStubProvider p; return p; }(),
		*decomposer_, ai::DecomposeHint{});
	pipeline_->SetDecoder(RatioDecoder(3.0f, 2.0f));
	session_ = std::make_unique<ai::GenerationSession>(*pipeline_);

	// Restore the variation history that belongs to this project (if any).
	UpdateSessionPath();
	LoadSession();

	// Top menu bar (File / View / Project / Help). Built early so the window
	// title reflects the freshly-created Untitled project from the start.
	BuildMenuBar();
	UpdateWindowTitle();

	BuildSidebar();

	// Main: a centered stacked panel to the right of the sidebar.
	stack_ = new QStackedWidget(this);
	BuildDesignerPage();
	BuildSetupPage();
	BuildAssetsPage();
	BuildProviderPage();
	BuildExporterPage();

	// Now that the carousel widget exists, populate it (empty-state slots or
	// restored history).
	RebuildVariationList(false);

	auto* central = new QWidget(this);
	auto* h = new QHBoxLayout(central);
	h->setContentsMargins(0, 0, 0, 0);
	h->setSpacing(0);
	h->addWidget(sidebar_);
	h->addWidget(stack_, 1);
	setCentralWidget(central);

	ShowPage(0);
	RefreshDesigner();
	RefreshSetup();
	RefreshAssets();
	RefreshProvider();
	SetStatus(projectDirty_ ? "Ready (unsaved changes)" : "Ready");
}

void MainWindow::BuildMenuBar() {
	// A slim, audioEngine-tailored menu bar. Height is kept compact so it blends
	// with the 48px sidebar and does not push the page into a scrollbar.
	QMenuBar* bar = menuBar();
	bar->setStyleSheet(
		"QMenuBar { background:#f7f7f8; spacing:2px; padding:2px 8px; }"
		"QMenuBar::item { background:transparent; padding:4px 12px; color:#333338;"
		" border-radius:6px; }"
		"QMenuBar::item:selected { background:#e6e6ea; }"
		"QMenu { background:#ffffff; border:1px solid #d9d9e0; padding:4px; }"
		"QMenu::item { padding:5px 24px; border-radius:4px; }"
		"QMenu::item:selected { background:#eef0fe; }");

	// ---- File ----
	QMenu* file = bar->addMenu("File");
	file->addAction("New Project", this, &MainWindow::OnNewProject);
	file->addAction("Open Project", this, &MainWindow::OnOpenProject);
	recentMenu_ = file->addMenu("Open Recent");
	file->addSeparator();
	file->addAction("Save", this, &MainWindow::OnSaveProject);
	file->addAction("Save As", this, &MainWindow::OnSaveProjectAs);
	file->addSeparator();
	file->addAction("Close Project", this, &MainWindow::OnCloseProject);
	RefreshRecentMenu();

	// ---- View (workspace navigation) ----
	QMenu* view = bar->addMenu("View");
	view->addAction("Designer", this, [this] { ShowPage(0); });
	view->addAction("Plugin Setup", this, [this] { ShowPage(1); });
	view->addAction("Assets", this, [this] { ShowPage(2); });
	view->addAction("AI Provider", this, [this] { ShowPage(3); });
	view->addAction("Exporter", this, [this] { ShowPage(4); });

	// ---- Project ----
	QMenu* project = bar->addMenu("Project");
	project->addAction("Export Build Bundle", this, &MainWindow::OnExport);

	// ---- Help ----
	QMenu* help = bar->addMenu("Help");
	help->addAction("About audioEngine Designer", this, [this] {
		QMessageBox::about(this, "About audioEngine Designer",
						   "audioEngine Designer\n\n"
						   "A reference host that drives the generation UI and "
						   "persists a plugin project (.aeproj).");
	});
}

void MainWindow::UpdateWindowTitle() {
	const String name = controller_.GetProject().description.name;
	const QString qname = QString::fromUtf8(name.CStr());
	// A leading asterisk marks unsaved changes (ASCII so it renders everywhere).
	setWindowTitle((projectDirty_ ? "* " : "") + qname + " - audioEngine");
}

void MainWindow::RefreshRecentMenu() {
	if (!recentMenu_) return;
	recentMenu_->clear();
	if (recentProjects_.isEmpty()) {
		QAction* none = recentMenu_->addAction("(no recent projects)");
		none->setEnabled(false);
		return;
	}
	for (const Path& p : recentProjects_) {
		const QString label = QString::fromUtf8(p.ToString().CStr());
		QAction* act = recentMenu_->addAction(label);
		act->setData(label);
		connect(act, &QAction::triggered, this, [this, label] {
			const std::string utf8 = label.toUtf8().toStdString();
			LoadProjectPath(Path(utf8));
		});
	}
}

void MainWindow::AddRecentProject(const Path& path) {
	if (path.Empty()) return;
	// De-dupe (most-recent-first), then cap.
	recentProjects_.erase(
		std::remove(recentProjects_.begin(), recentProjects_.end(), path),
		recentProjects_.end());
	recentProjects_.insert(recentProjects_.begin(), path);
	if (recentProjects_.size() > 8) recentProjects_.resize(8);
	RefreshRecentMenu();
}

void MainWindow::SetCurrentProject(const Path& path, const QString& name) {
	Q_UNUSED(name);
	projectPath_ = path;
	projectDirty_ = false;
	if (!projectPath_.Empty()) AddRecentProject(projectPath_);
	UpdateWindowTitle();
}

void MainWindow::OnNewProject() {
	bool ok = false;
	const QString name = QInputDialog::getText(
		this, "New Project", "Project name:", QLineEdit::Normal, "Untitled", &ok);
	if (!ok || name.trimmed().isEmpty()) return;

	controller_.NewProject(name.toUtf8().toStdString());
	projectPath_ = Path();
	projectDirty_ = false;
	session_.reset();
	UpdateSessionPath();
	session_ = std::make_unique<ai::GenerationSession>(*pipeline_);
	LoadSession();
	RebuildVariationList(false);
	hasGenerated_ = false;
	OnRatioSelected(0); // fresh project: default preset (816x816), cleared preview
	RefreshDesigner();
	RefreshSetup();
	RefreshAssets();
	RefreshProvider();
	ShowPage(0);
	UpdateWindowTitle();
	SetStatus("New project created");
}

void MainWindow::OnOpenProject() {
	const QString startDir = projectPath_.Empty()
								 ? QString()
								 : QString::fromUtf8(projectPath_.Parent().CStr());
	const QString file = QFileDialog::getOpenFileName(
		this, "Open Project", startDir, "audioEngine project (*.aeproj)");
	if (file.isEmpty()) return;
	LoadProjectPath(Path(file.toUtf8().toStdString()));
}

void MainWindow::OnOpenRecent() {
	if (recentProjects_.isEmpty()) return;
	LoadProjectPath(recentProjects_.front());
}

void MainWindow::LoadProjectPath(const Path& path) {
	if (!controller_.LoadProject(path)) {
		QMessageBox::warning(this, "Open Project",
							 "Could not open the selected project file.");
		return;
	}
	projectPath_ = path;
	projectDirty_ = false;
	AddRecentProject(path);

	// Rebuild the session bound to this project's own .aigen library.
	session_.reset();
	UpdateSessionPath();
	session_ = std::make_unique<ai::GenerationSession>(*pipeline_);
	hasGenerated_ = false; // LoadSession re-derives it from this project's variations
	LoadSession();
	RebuildVariationList(false);
	RefreshDesigner();
	RefreshSetup();
	RefreshAssets();
	RefreshProvider();
	ShowPage(0);
	UpdateWindowTitle();
	SetStatus("Opened project");
}

void MainWindow::OnSaveProject() {
	if (projectPath_.Empty()) { OnSaveProjectAs(); return; }
	SaveProjectTo(projectPath_, false);
}

void MainWindow::OnSaveProjectAs() {
	const QString startDir = projectPath_.Empty()
								 ? QString()
								 : QString::fromUtf8(projectPath_.Parent().CStr());
	QString file = QFileDialog::getSaveFileName(
		this, "Save Project As", startDir, "audioEngine project (*.aeproj)");
	if (file.isEmpty()) return;
	if (!file.endsWith(".aeproj", Qt::CaseInsensitive)) file += ".aeproj";
	SaveProjectTo(Path(file.toUtf8().toStdString()), true);
}

void MainWindow::SaveProjectTo(const Path& path, bool deriveName) {
	// On Save As, adopt the filename (without extension) as the project name so
	// the title bar reflects what the user just named the file.
	if (deriveName) {
		const QString stem =
			QString::fromUtf8(path.Stem().CStr()).trimmed();
		if (!stem.isEmpty())
			controller_.GetProject().description.name =
				String(stem.toUtf8().toStdString());
	}
	if (!controller_.SaveProject(path)) {
		QMessageBox::warning(this, "Save Project",
							 "Could not save the project file.");
		return;
	}
	projectPath_ = path;
	projectDirty_ = false;
	AddRecentProject(path);
	UpdateSessionPath(); // keep the .aigen beside the saved project
	SaveSession();
	UpdateWindowTitle();
	SetStatus("Saved " + QString::fromUtf8(path.ToString().CStr()));
}

void MainWindow::OnCloseProject() {
	controller_.NewProject("Untitled");
	projectPath_ = Path();
	projectDirty_ = false;
	session_.reset();
	UpdateSessionPath();
	session_ = std::make_unique<ai::GenerationSession>(*pipeline_);
	LoadSession();
	RebuildVariationList(false);
	hasGenerated_ = false;
	OnRatioSelected(0); // fresh project: default preset (816x816), cleared preview
	RefreshDesigner();
	RefreshSetup();
	RefreshAssets();
	RefreshProvider();
	ShowPage(0);
	UpdateWindowTitle();
	SetStatus("Project closed");
}

void MainWindow::BuildSidebar() {
	sidebar_ = new QWidget(this);
	sidebar_->setFixedWidth(248);
	sidebar_->setStyleSheet("QWidget#sidebar { background:#f7f7f8; }");
	sidebar_->setObjectName("sidebar");
	auto* v = new QVBoxLayout(sidebar_);
	v->setContentsMargins(12, 14, 12, 14);
	v->setSpacing(6);

	auto* navHeader = new QLabel(sidebar_);
	navHeader->setToolTip(QStringLiteral("audioEngine X"));
	{
		QSvgRenderer renderer(QStringLiteral(":/assets/audioEngineX.svg"));
		if (renderer.isValid()) {
			const QSizeF vb = renderer.viewBoxF().size();
			const qreal dpr = navHeader->devicePixelRatioF();
			const int logicalH = 66;
			const int logicalW =
				static_cast<int>(logicalH * vb.width() / vb.height() + 0.5);
			QPixmap pix(static_cast<int>(logicalW * dpr + 0.5),
						static_cast<int>(logicalH * dpr + 0.5));
			pix.setDevicePixelRatio(dpr);
			pix.fill(Qt::transparent);
			QPainter p(&pix);
			renderer.render(&p, QRectF(0, 0, logicalW, logicalH));
			p.end();
			navHeader->setPixmap(pix);
		} else {
			navHeader->setText(QStringLiteral("audioEngine X"));
		}
	}
	navHeader->setStyleSheet("padding:4px 0px 36px;");
	v->addWidget(navHeader);

	auto* designerBtn = NavButton("Designer", sidebar_);
	auto* setupBtn = NavButton("Plugin Setup", sidebar_);
	auto* assetsBtn = NavButton("Assets", sidebar_);
	auto* providerBtn = NavButton("AI Provider", sidebar_);
	auto* exporterBtn = NavButton("Exporter", sidebar_);
	v->addWidget(designerBtn);
	v->addWidget(setupBtn);
	v->addWidget(assetsBtn);
	v->addWidget(providerBtn);
	v->addWidget(exporterBtn);

	connect(designerBtn, &QPushButton::clicked, this, [this]() { ShowPage(0); });
	connect(setupBtn, &QPushButton::clicked, this, [this]() { ShowPage(1); });
	connect(assetsBtn, &QPushButton::clicked, this, [this]() { ShowPage(2); });
	connect(providerBtn, &QPushButton::clicked, this, [this]() { ShowPage(3); });
	connect(exporterBtn, &QPushButton::clicked, this, [this]() { ShowPage(4); });

	// ShowPage() keeps the checked (highlighted) button in sync, whether
	// the page was chosen here or from the View menu.
	navButtons_ = { designerBtn, setupBtn, assetsBtn, providerBtn, exporterBtn };
	designerBtn->setChecked(true);

	v->addStretch();

	// Bottom-of-sidebar IDE launcher: shows the chosen IDE's logo + name and
	// launches it (with a freshly exported build bundle) when clicked.
	ideLauncher_ = new QPushButton(sidebar_);
	ideLauncher_->setCursor(Qt::PointingHandCursor);
	ideLauncher_->setStyleSheet(
		"QPushButton { text-align:left; border:1px solid #d9d9e0; border-radius:10px;"
		" padding:10px 12px; font-size:13px; color:#202123; background:#ffffff; }"
		"QPushButton:hover { background:#f0f0f3; }");
	connect(ideLauncher_, &QPushButton::clicked, this, &MainWindow::OnLaunchIde);
	v->addWidget(ideLauncher_);
	RefreshIdeLauncher();

	statusBar()->setStyleSheet("QStatusBar { background:transparent; color:#8a8a8f; }");
}

void MainWindow::BuildDesignerPage() {
	auto* page = new QWidget(stack_);
	page->setStyleSheet("QWidget { background:#ffffff; }");
	auto* v = new QVBoxLayout(page);
	v->setContentsMargins(0, 0, 0, 0);
	v->setSpacing(0);

	// Scrollable conversation area (preview + chat log + variations).
	auto* scroll = new QScrollArea(page);
	scroll->setWidgetResizable(true);
	scroll->setFrameShape(QFrame::NoFrame);
	// Keep the area scrollable if the content ever overflows, but hide the
	// vertical scrollbar so the page still looks fixed and clean.
	scroll->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
	scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
	scroll->setStyleSheet("QScrollArea { background:#ffffff; }");
	auto* inner = new QWidget(scroll);
	auto* col = new QVBoxLayout(inner);
	col->setAlignment(Qt::AlignHCenter);
	col->setContentsMargins(24, 0, 24, 0);
	col->setSpacing(8);

	// Center row: the plugin preview on the left, the Plugin Ratios module on the
	// right. The preview reshapes to the chosen ratio before generation.
	auto* centerRow = new QHBoxLayout();
	centerRow->setAlignment(Qt::AlignCenter);
	centerRow->setSpacing(20);
	// Push the preview, variations strip and dimension card down as a group.
	centerRow->setContentsMargins(0, 8, 0, 0);

	preview_ = new PreviewCanvas(inner);

	// Left column: the plugin preview with the variation strip directly beneath it.
	// This sits to the LEFT of the Plugin UI Dimension module and above the chat,
	// so the strip no longer adds height below the card (which pushed the page into
	// scrolling). The variation list widget is retained only as a controller hook;
	// the visible strip is a plain row of child widgets so no viewport background
	// can appear.
	variationList_ = new QListWidget(inner);
	variationList_->setVisible(false);
	auto* leftCol = new QWidget(inner);
	auto* leftColLayout = new QVBoxLayout(leftCol);
	leftColLayout->setContentsMargins(0, 0, 0, 0);
	leftColLayout->setSpacing(8);
	leftColLayout->addWidget(preview_, 1, Qt::AlignVCenter);

	// A single-row horizontal strip of variation thumbnails with its own slim
	// rounded scrollbar; tiles scroll horizontally when they exceed the max width.
	auto* slotScroll = new VariationStrip(leftCol);
	slotStrip_ = slotScroll->content();
	slotRow_ = slotScroll->rowLayout();
	slotScroll_ = slotScroll;
	// Push the thumbnail strip down so it sits clearly below the preview.
	slotScroll->setContentsMargins(0, 60, 0, 0);
	// Cap the strip width so it never pushes the dimension card sideways.
	slotScroll->setMaximumWidth(770);
	leftColLayout->addWidget(slotScroll, 0, Qt::AlignHCenter);

	centerRow->addWidget(leftCol, 1, Qt::AlignVCenter);

	auto* ratioCard = new QFrame(inner);
	// Pin the width directly: the FlowLayout content hint is small and the row's
	// stretch goes to the preview, so size policies alone don't widen the card.
	// Narrow on purpose so the preset grid stacks into a tall, vertical column.
	ratioCard->setFixedWidth(314);
	ratioCard->setStyleSheet(
		"QFrame#ratioCard { background:#e6e2df; border:none; border-radius:14px; }");
	ratioCard->setObjectName(QStringLiteral("ratioCard"));
	auto* ratioCol = new QVBoxLayout(ratioCard);
	ratioCol->setContentsMargins(2, 8, 2, 13);
	ratioCol->setSpacing(6);
	auto* ratioTitle = new QLabel("Plugin UI Dimension", ratioCard);
	ratioTitle->setStyleSheet(
		"color:#202123; font-size:15px; font-weight:600; border:none;"
		" background:transparent; padding:0;");
	ratioCol->addWidget(ratioTitle, 0, Qt::AlignHCenter);

	// Visual preset boxes: each is a checkable button whose face is a rectangle
	// drawn at the preset's real aspect ratio, with the preset name inside it.
	// A flow widget reflows the boxes to the available width, so the card adapts
	// when the window is resized.
	ratioGroup_ = new QButtonGroup(this);
	ratioGroup_->setExclusive(true);
	// The white box the presets live in. A plain vertical box layout stacks every
	// preset top-to-bottom and reports the correct height, so all 9 tiles show.
	auto* presetHost = new QFrame(ratioCard);
	presetHost->setStyleSheet("background:transparent;");
	// Horizontal minimum only: the flow can still wrap, but its width tracks the
	// narrow card, so every preset lands on its own row and the card grows tall.
	auto* presetFlow = new FlowLayout(presetHost, 2, 6, 6);
	presetFlow->setRowAlignment(Qt::AlignHCenter);
	// Masonry (honeycomb-style) packing in 3 columns so the tall 5:9 preset
	// doesn't inflate the card height. Set to 0 to fall back to the grid.
	presetFlow->setMasonry(3);
	// The preset boxes are registered with explicit ids (creation order is
	// not a contract), and toggling a box is what selects it: setChecked() is
	// how both the mouse and the tests drive the selection. The grid is built
	// by RebuildPresetGrid() so it can swap exact <-> nano ratios on model change.
	presetHost_ = presetHost;
	presetFlow_ = presetFlow;
	RebuildPresetGrid();
	ratioCol->addWidget(presetHost);

	// Custom is a title above the W/H fields; clicking it switches the card out
	// of preset mode so the fields become editable. It is a plain checkable
	// button (not a RatioBox) so the preset group stays the 9 visual boxes.
	auto* customTitle = new QPushButton("Custom", ratioCard);
	customTitle_ = customTitle;
	customTitle->setCheckable(true);
	customTitle->setCursor(Qt::PointingHandCursor);
	customTitle->setStyleSheet(
		"QPushButton { background:transparent; border:0; color:#6b6b70;"
		" font-size:13px; font-weight:600; }");
	ratioGroup_->addButton(customTitle, kCustomRatioIndex);

	// Wrap the Custom title + W/H fields in their own container so the whole
	// group can be nudged up 12px without disturbing the preset grid above.
	auto* customBox = new QWidget(ratioCard);
	customBox->setStyleSheet("QWidget { background:transparent; }");
	auto* customCol = new QVBoxLayout(customBox);
	customCol->setContentsMargins(0, 0, 0, 0);
	customCol->setSpacing(6);
	customCol->addWidget(customTitle, 0, Qt::AlignHCenter);

	auto* customRow = new QHBoxLayout();
	customRow->setSpacing(14);
	customWEdit_ = new QLineEdit(customBox);
	customWEdit_->setPlaceholderText("W");
	customWEdit_->setFixedWidth(64);
	customHEdit_ = new QLineEdit(customBox);
	customHEdit_->setPlaceholderText("H");
	customHEdit_->setFixedWidth(64);
	for (QLineEdit* e : { customWEdit_, customHEdit_ })
		e->setStyleSheet(
			"QLineEdit { background:#ffffff; border:1px solid #d9d9e0; border-radius:8px;"
			" padding:6px 8px; color:#202123; font-size:13px; }");
	auto* xLabel = new QLabel("x", customBox);
	xLabel->setStyleSheet(
		"QLabel { background:transparent; color:#202123; font-size:13px;"
		" font-weight:700; }");
	customRow->addStretch();
	customRow->addWidget(customWEdit_);
	customRow->addWidget(xLabel);
	customRow->addWidget(customHEdit_);
	customRow->addStretch();
	customCol->addLayout(customRow);
	ratioCol->addWidget(customBox);

	centerRow->addWidget(ratioCard, 0, Qt::AlignTop);
	col->addLayout(centerRow);

	// The tall preset card already fills the vertical space, so no extra
	// stretch here: it would push the chat log and carousel below the fold.

	chatLog_ = new QTextEdit(inner);
	chatLog_->setReadOnly(true);
	chatLog_->setMaximumWidth(1040);
	// Keep the log short: an unbounded QTextEdit expands to fill the page and
	// pushes the carousel below the fold, which raises the vertical scrollbar.
	chatLog_->setMaximumHeight(40);
	chatLog_->setStyleSheet(
		"QTextEdit { background:transparent; border:none; color:#202123;"
		" font-size:15px; padding:4px; }");
	col->addWidget(chatLog_);

	col->addStretch();

	scroll->setWidget(inner);
	v->addWidget(scroll, 1);

	// Attached-image module: a fixed-height row that sits directly above the
	// chat composer (outside the scroll area, so it never scrolls away or hides
	// behind the chat). Left-aligned over the "+" button. Hidden until a
	// reference image is attached; clicking the preview clears the attachment.
	auto* attachModule = new QWidget(page);
	attachModule->setStyleSheet("QWidget { background:#ffffff; }");
	attachModule->setMaximumWidth(1160);
	attachModule_ = attachModule;
	auto* attachRow = new QHBoxLayout(attachModule);
	attachRow->setContentsMargins(18, 0, 0, 4);
	attachRow->setAlignment(Qt::AlignLeft | Qt::AlignBottom);
	attachPreview_ = new QLabel(attachModule);
	attachPreview_->setFixedSize(48, 48);
	attachPreview_->setAlignment(Qt::AlignCenter);
	attachPreview_->setCursor(Qt::PointingHandCursor);
	attachPreview_->setStyleSheet(
		"QLabel { background:#f0f0f3; border:1px solid #d9d9e0; border-radius:10px;"
		" color:#8a8a8f; font-size:11px; }");
	attachPreview_->setVisible(false);
	attachPreview_->setProperty("attachPreview", true);
	attachPreview_->installEventFilter(this);
	attachRow->addWidget(attachPreview_);
	attachHint_ = new QLabel(attachModule);
	attachHint_->setStyleSheet(
		"QLabel { color:#5a5a5f; font-size:12px; padding:2px 8px; }");
	attachHint_->setVisible(false);
	attachRow->addWidget(attachHint_);
	attachRow->addStretch();
	// The module keeps a fixed height so showing/hiding the preview never
	// resizes the page or pushes the composer around.
	attachModule->setFixedHeight(52);
	// Narrower than the composer so its right edge stops before the Plugin UI
	// Dimension card and never overlaps it.
	attachModule->setFixedWidth(360);
	// Overlay (not in any layout) so it reserves zero vertical space and can
	// never make the page scroll. Positioned above the composer in
	// PositionAttachPreview(); raised so it is never hidden behind the chat.
	attachModule->hide();

	// Docked composer (ChatGPT's bottom input pill), centered horizontally.
	auto* composer = new QWidget(page);
	composer->setStyleSheet("QWidget { background:#ffffff; }");
	composer->setMaximumWidth(1160);
	composerWidget_ = composer;
	auto* composerRow = new QHBoxLayout();
	composerRow->setAlignment(Qt::AlignCenter);
	composerRow->setContentsMargins(0, 0, 0, 0);
	composerRow->addWidget(composer);
	v->addLayout(composerRow);
	auto* ch = new QHBoxLayout(composer);
	ch->setAlignment(Qt::AlignCenter);
	ch->setContentsMargins(24, 10, 24, 18);

	// "+" reference-upload button: a dark-gray plus in a light-gray circle.
	// Lets the user attach their own Plugin UI image and send it to the edit
	// model along with a description of the changes they want.
	attachBtn_ = new QPushButton(composer);
	attachBtn_->setFixedSize(40, 40);
	attachBtn_->setIcon(MakePlusIcon(40, QColor("#5a5a5f"), QColor("#5a5a5f")));
	attachBtn_->setIconSize(QSize(40, 40));
	attachBtn_->setCursor(Qt::PointingHandCursor);
	attachBtn_->setStyleSheet(
		"QPushButton { background:#e6e6e9; border:none; padding:0px;"
		" border-radius:20px; }"
		"QPushButton:hover { background:#dcdce0; }");
	ch->addWidget(attachBtn_);
	connect(attachBtn_, &QPushButton::clicked, this,
			&MainWindow::OnAttachReference);

	promptEdit_ = new QLineEdit(composer);
	promptEdit_->setPlaceholderText("Ask anything to generate a plugin UI...");
	promptEdit_->setStyleSheet(
		"QLineEdit { background:#f7f7f8; border:1px solid #d9d9e0; border-radius:24px;"
		" padding:12px 18px; color:#202123; font-size:15px; }");
	ch->addWidget(promptEdit_, 1);

	// Model + Quality pickers: compact, arrow-less, stacked one over the other.
	// Clicking the field opens the popup; there is no drop-down indicator button.
	const QString pickerStyle =
		"QComboBox { background:#f7f7f8; border:1px solid #d9d9e0; border-radius:8px;"
		" padding:3px 8px; color:#202123; font-size:12px; }"
		"QComboBox::drop-down { border:none; width:0; }"
		"QComboBox::down-arrow { image:none; width:0; }"
		"QComboBox QAbstractItemView { selection-background-color:#eef0fe;"
		" min-width:280px; }";
	auto* pickers = new QWidget(composer);
	pickers->setStyleSheet("QWidget { background:transparent; }");
	auto* pickersCol = new QVBoxLayout(pickers);
	pickersCol->setContentsMargins(0, 0, 0, 0);
	pickersCol->setSpacing(4);

	// Model picker: text-to-image for the first generation, edit for tweaking an
	// existing Plugin UI (the edit model requires the current image as reference).
	modelCombo_ = new QComboBox(pickers);
	modelCombo_->addItem("gpt-image-2", "openai/gpt-image-2");
	modelCombo_->addItem("gpt-image-2 (edit)", "openai/gpt-image-2/edit");
	modelCombo_->addItem("flux-3.1",
						 "blackforestlabs/flux-3.1/text-to-image");
	modelCombo_->addItem("flux-3.1 (edit)",
						 "blackforestlabs/flux-3.1/edit-image");
	modelCombo_->addItem("gpt-image-2.6 flare",
						 "openai/gpt-image-2.6/flare/text-to-image");
	modelCombo_->addItem("gpt-image-2.6 flare (edit)",
						 "openai/gpt-image-2.6/flare/edit");
	modelCombo_->addItem("gpt-image-2.6 sunburst",
						 "openai/gpt-image-2.6/sunburst/text-to-image");
	modelCombo_->addItem("gpt-image-2.6 sunburst (edit)",
						 "openai/gpt-image-2.6/sunburst/edit");
	modelCombo_->addItem("gpt-image-2.5 sunburst",
						 "openai/gpt-image-2.5/sunburst/text-to-image");
	modelCombo_->addItem("gpt-image-2.5 sunburst (edit)",
						 "openai/gpt-image-2.5/sunburst/edit");
	modelCombo_->addItem("gpt-image-2.5 flare",
						 "openai/gpt-image-2.5/flare/text-to-image");
	modelCombo_->addItem("gpt-image-2.5 flare (edit)",
						 "openai/gpt-image-2.5/flare/edit");
	modelCombo_->addItem("nano-banana-3", "google/nano-banana-3");
	modelCombo_->addItem("nano-banana-3 (edit)", "google/nano-banana-3/edit");
	modelCombo_->setStyleSheet(pickerStyle);
	// Set a fixed width so the popup is wide enough to show full model names.
	modelCombo_->setMinimumWidth(140);
	modelCombo_->setMaxVisibleItems(20);
	pickersCol->addWidget(modelCombo_);
	// Quality picker for gpt-image-2 tiers.
	qualityCombo_ = new QComboBox(pickers);
	qualityCombo_->addItem("Quality: Medium", "medium");
	qualityCombo_->addItem("Quality: High", "high");
	qualityCombo_->addItem("Quality: Low", "low");
	qualityCombo_->setStyleSheet(pickerStyle);
	qualityCombo_->setMinimumWidth(140);
	pickersCol->addWidget(qualityCombo_);
	ch->addWidget(pickers);

	auto* genBtn = new QPushButton("Generate", composer);
	genBtn->setStyleSheet(
		"QPushButton { background:#10a37f; color:white; border:none; border-radius:20px;"
		" padding:12px 22px; font-size:15px; font-weight:600; }"
		"QPushButton:hover { background:#0e8e6d; }");
	ch->addWidget(genBtn);

	connect(genBtn, &QPushButton::clicked, this, &MainWindow::OnGenerate);
	connect(promptEdit_, &QLineEdit::returnPressed, this, &MainWindow::OnGenerate);
	connect(ratioGroup_, &QButtonGroup::idToggled, this, [this](int id, bool on) {
		if (on) OnRatioSelected(id);
	});
	// Switching to/from a nano-banana model swaps the preset grid between the
	// exact-size presets and nano's fixed ratios (and greys out Quality/Custom).
	connect(modelCombo_, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
			[this](int) { OnModelChanged(); });
	connect(customWEdit_, &QLineEdit::textChanged, this, &MainWindow::OnCustomRatioChanged);
	connect(customHEdit_, &QLineEdit::textChanged, this, &MainWindow::OnCustomRatioChanged);

	// Sync the initial state: the first preset box is checked but the signal is
	// attached above, so apply it explicitly (loads 400 x 400 into W/H and leaves
	// the fields read-only until Custom is chosen).
	OnRatioSelected(0);
	connect(variationList_, &QListWidget::currentRowChanged, this,
			[this](int row) { SelectVariation(row); });

	stack_->addWidget(page);
}

void MainWindow::SelectVariation(int row) {
	if (row < 0) return;
	// The slot's "row" property is the LIBRARY index (the carousel is built
	// newest-first but stores each slot's own library index), so use it directly.
	const usize index = static_cast<usize>(row);
	const ai::Variation* var = session_->VariationAt(index);
	if (!var) return;
	session_->Select(var->id);
	controller_.SetAeu(var->tree);
	// Restore the size preset this variation was created with so the next
	// generation defaults to the same preset/custom size (the user can still
	// pick a different one).
	if ((var->ratioPreset >= 0 && var->ratioPreset <= kCustomRatioIndex) ||
		(var->ratioPreset >= kNanoIdOffset &&
		 var->ratioPreset < kNanoIdOffset + kNanoRatioCount))
		OnRatioSelected(var->ratioPreset); // maps across modes if needed
	// Use this variation's image as the chat reference so the user can describe
	// changes and Generate an edit directly from the thumbnail.
	const std::vector<u8>& img = VariationImage(var->id);
	if (!img.empty())
		SetAttachment(img, QStringLiteral("Variation #%1").arg(var->id));
	RefreshDesigner();
	RefreshAssets();
}

void MainWindow::BuildSetupPage() {
	auto* page = new QWidget(stack_);
	page->setStyleSheet("QWidget { background:#ffffff; }");
	auto* v = new QVBoxLayout(page);
	v->setAlignment(Qt::AlignTop);
	v->setContentsMargins(24, 40, 24, 24);
	v->setSpacing(18);

	auto* title = new QLabel("Plugin Setup", page);
	title->setAlignment(Qt::AlignHCenter);
	title->setStyleSheet("color:#202123; font-size:22px; font-weight:600;");
	v->addWidget(title);

	// Page-filling scroll area: the sections stack vertically and the whole page
	// scrolls (like a regular software settings page), not a small inner window.
	auto* scroll = new QScrollArea(page);
	scroll->setWidgetResizable(true);
	scroll->setFrameShape(QFrame::NoFrame);
	// Full-width scroll area so the scrollbar sits at the right edge of the
	// window; the 840px settings column is centered inside the content.
	scroll->setStyleSheet(
		"QScrollArea { background:transparent; }"
		"QScrollArea > QWidget > QWidget { background:transparent; }"
		"QScrollBar:vertical { background:transparent; width:6px; }"
		"QScrollBar::handle:vertical { background:#c8c8ce; border-radius:3px;"
		" min-height:30px; }"
		"QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical { height:0; }"
		"QScrollBar::add-page:vertical, QScrollBar::sub-page:vertical { background:transparent; }");
	auto* host = new QWidget(scroll);
	auto* hostV = new QVBoxLayout(host);
	hostV->setContentsMargins(0, 0, 0, 0);
	hostV->setSpacing(16);
	hostV->setAlignment(Qt::AlignTop | Qt::AlignHCenter);
	auto* content = new QWidget(host);
	content->setMaximumWidth(840);
	auto* contentV = new QVBoxLayout(content);
	contentV->setContentsMargins(0, 0, 0, 0);
	contentV->setSpacing(16);
	contentV->setAlignment(Qt::AlignTop);
	hostV->addWidget(content);
	scroll->setWidget(host);
	v->addWidget(scroll, 1);

	// Triangle arrow icons (rounded corners) for spinbox up/down buttons and
	// combobox dropdowns, drawn once and referenced from the stylesheets.
	const QString arrowDir =
		QDir::tempPath() + QStringLiteral("/ae_designer_icons");
	QDir().mkpath(arrowDir);
	const QString upArrowFile = arrowDir + QStringLiteral("/arrow_up.png");
	const QString downArrowFile = arrowDir + QStringLiteral("/arrow_down.png");
	MakeTrianglePixmap(true, QColor("#5a5a5f")).save(upArrowFile);
	MakeTrianglePixmap(false, QColor("#5a5a5f")).save(downArrowFile);
	QString upArrowPath = upArrowFile;
	upArrowPath.replace('\\', '/');
	QString downArrowPath = downArrowFile;
	downArrowPath.replace('\\', '/');
	const QString upArrowUrl =
		QStringLiteral("url(") + upArrowPath + QStringLiteral(")");
	const QString downArrowUrl =
		QStringLiteral("url(") + downArrowPath + QStringLiteral(")");

	auto mkEdit = [host](const QString& ph) {
		auto* e = new QLineEdit(host);
		e->setPlaceholderText(ph);
		e->setStyleSheet(
			"QLineEdit { background:#ffffff; border:1px solid #c2c2c8; border-radius:8px;"
			" padding:8px 12px; color:#202123; font-size:14px; }"
			"QLineEdit:focus { border:1px solid #10a37f; }");
		return e;
	};
	auto mkCombo = [host, downArrowUrl](const QStringList& items) {
		auto* c = new QComboBox(host);
		c->addItems(items);
		c->setStyleSheet(
			QStringLiteral(
				"QComboBox { background:#ffffff; border:1px solid #c2c2c8; border-radius:8px;"
				" padding:8px 24px 8px 12px; color:#202123; font-size:14px; }"
				"QComboBox:focus { border:1px solid #10a37f; }"
				"QComboBox::drop-down { subcontrol-origin:padding;"
				" subcontrol-position:top right; width:20px; border:none;"
				" background:transparent; }"
				"QComboBox::drop-down:hover { background:#eef0f2;"
				" border-top-right-radius:7px; border-bottom-right-radius:7px; }"
				"QComboBox::down-arrow { image:%1; width:12px; height:8px; }")
				.arg(downArrowUrl));
		return c;
	};
	auto mkSpin = [host, upArrowUrl, downArrowUrl](int maxv) {
		auto* s = new QSpinBox(host);
		s->setRange(0, maxv);
		s->setStyleSheet(
			QStringLiteral(
				"QSpinBox { background:#ffffff; border:1px solid #c2c2c8; border-radius:8px;"
				" padding:6px 20px 6px 8px; color:#202123; font-size:14px; }"
				"QSpinBox:focus { border:1px solid #10a37f; }"
				"QSpinBox::up-button { subcontrol-origin:padding;"
				" subcontrol-position:top right; width:18px; border:none;"
				" background:transparent; }"
				"QSpinBox::down-button { subcontrol-origin:padding;"
				" subcontrol-position:bottom right; width:18px; border:none;"
				" background:transparent; }"
				"QSpinBox::up-button:hover { background:#eef0f2;"
				" border-top-right-radius:7px; }"
				"QSpinBox::down-button:hover { background:#eef0f2;"
				" border-bottom-right-radius:7px; }"
				"QSpinBox::up-arrow { image:%1; width:12px; height:8px; }"
				"QSpinBox::down-arrow { image:%2; width:12px; height:8px; }")
				.arg(upArrowUrl)
				.arg(downArrowUrl));
		return s;
	};
	auto mkCheck = [host](const QString& text) {
		auto* c = new QCheckBox(text, host);
		c->setStyleSheet("QCheckBox { color:#202123; font-size:14px; }");
		return c;
	};

	// Grouped card factory: a titled section with a form inside.
	auto makeSection = [host](const QString& heading,
		std::initializer_list<std::pair<QString, QWidget*>> rows) {
		auto* card = new QFrame(host);
		card->setStyleSheet(
			"QFrame { background:#f7f7f8; border:1px solid #d9d9e0; border-radius:14px; }"
			"QLabel { border:none; background:transparent; }");
		auto* cv = new QVBoxLayout(card);
		cv->setContentsMargins(24, 18, 24, 22);
		cv->setSpacing(12);
		auto* h = new QLabel(heading, card);
		h->setStyleSheet("color:#10a37f; font-size:15px; font-weight:700;");
		cv->addWidget(h);
		auto* form = new QFormLayout();
		form->setContentsMargins(0, 0, 0, 0);
		form->setSpacing(12);
		form->setLabelAlignment(Qt::AlignRight);
		for (const auto& kv : rows) form->addRow(kv.first, kv.second);
		cv->addLayout(form);
		cv->addStretch();
		return card;
	};

	// --- Identity ---
	nameEdit_ = mkEdit("Plugin name");
	vendorEdit_ = mkEdit("Vendor");
	versionEdit_ = mkEdit("1.0.0");
	bundleEdit_ = mkEdit("com.vendor.plugin");
	uniqueEdit_ = mkEdit("4-char id");
	descEdit_ = mkEdit("Short plugin description");
	copyrightEdit_ = mkEdit("Vendor All Rights Reserved");
	websiteEdit_ = mkEdit("vendor.com");
	emailEdit_ = mkEdit("dev@vendor.com");
	formatsLabel_ = new QLabel(host);
	formatsLabel_->setStyleSheet("color:#10a37f; font-size:14px; font-weight:600;");

	contentV->addWidget(makeSection("Identity", {
		{"Name", nameEdit_},
		{"Vendor", vendorEdit_},
		{"Version", versionEdit_},
		{"Bundle Id", bundleEdit_},
		{"Unique Id", uniqueEdit_},
		{"Description", descEdit_},
		{"Copyright", copyrightEdit_},
		{"Website", websiteEdit_},
		{"Email", emailEdit_},
		{"Formats", formatsLabel_},
	}));

	// --- Project Folder ---
	// The on-machine development folder: plugin sources, the .code-workspace
	// file and build outputs all live here. Empty = asked on first IDE launch.
	{
		auto* card = makeSection("Project Folder", {});
		auto* cv = qobject_cast<QVBoxLayout*>(card->layout());
		auto* rowHost = new QWidget(card);
		auto* rh = new QHBoxLayout(rowHost);
		rh->setContentsMargins(0, 0, 0, 0);
		rh->setSpacing(8);
		projectFolderEdit_ = new QLineEdit(rowHost);
		projectFolderEdit_->setPlaceholderText(
			"Not set - chosen on first IDE launch");
		auto* browseBtn = new QPushButton("Browse...", rowHost);
		browseBtn->setCursor(Qt::PointingHandCursor);
		connect(browseBtn, &QPushButton::clicked, this,
				[this]() { OnBrowseProjectFolder(); });
		rh->addWidget(projectFolderEdit_);
		rh->addWidget(browseBtn);
		cv->addWidget(rowHost);
		projectIdeLabel_ = new QLabel(card);
		projectIdeLabel_->setWordWrap(true);
		projectIdeLabel_->setStyleSheet(
			"QLabel { color:#6e6e6e; font-size:12px; border:none; background:transparent; }");
		cv->addWidget(projectIdeLabel_);
		auto* cfgHost = new QWidget(card);
		auto* cfgLayout = new QHBoxLayout(cfgHost);
		cfgLayout->setContentsMargins(0, 0, 0, 0);
		cfgLayout->setSpacing(8);
		auto* cfgLabel = new QLabel("Build configuration", cfgHost);
		buildTypeCombo_ = mkCombo({"Release", "Debug"});
		buildTypeCombo_->setToolTip(
			"Default configuration for IDE builds (CMake presets). "
			"Visual Studio multi-config builds can still switch Debug/Release in the IDE.");
		cfgLayout->addWidget(cfgLabel);
		cfgLayout->addWidget(buildTypeCombo_);
		cfgLayout->addStretch();
		cv->addWidget(cfgHost);
		auto* clapSdkHost = new QWidget(card);
		auto* clapSdkLayout = new QHBoxLayout(clapSdkHost);
		clapSdkLayout->setContentsMargins(0, 0, 0, 0);
		clapSdkLayout->setSpacing(8);
		auto* clapSdkLabel = new QLabel("CLAP SDK dir", clapSdkHost);
		clapSdkEdit_ = new QLineEdit(clapSdkHost);
		clapSdkEdit_->setPlaceholderText(
			"Optional - CLAP headers dir (e.g. E:/sdk/clap/include); empty = vendored");
		clapSdkLayout->addWidget(clapSdkLabel);
		clapSdkLayout->addWidget(clapSdkEdit_);
		cv->addWidget(clapSdkHost);
		auto* sdkHost = new QWidget(card);
		auto* sdkLayout = new QHBoxLayout(sdkHost);
		sdkLayout->setContentsMargins(0, 0, 0, 0);
		sdkLayout->setSpacing(8);
		auto* sdkLabel = new QLabel("VST3 SDK dir", sdkHost);
		vst3SdkEdit_ = new QLineEdit(sdkHost);
		vst3SdkEdit_->setPlaceholderText(
			"Optional - enables .vst3 builds (e.g. E:/sdk/vst3sdk)");
		sdkLayout->addWidget(sdkLabel);
		sdkLayout->addWidget(vst3SdkEdit_);
		cv->addWidget(sdkHost);
		auto* aaxSdkHost = new QWidget(card);
		auto* aaxSdkLayout = new QHBoxLayout(aaxSdkHost);
		aaxSdkLayout->setContentsMargins(0, 0, 0, 0);
		aaxSdkLayout->setSpacing(8);
		auto* aaxSdkLabel = new QLabel("AAX SDK dir", aaxSdkHost);
		aaxSdkEdit_ = new QLineEdit(aaxSdkHost);
		aaxSdkEdit_->setPlaceholderText(
			"Optional - enables .aaxplugin builds (e.g. E:/sdk/aaxsdk)");
		aaxSdkLayout->addWidget(aaxSdkLabel);
		aaxSdkLayout->addWidget(aaxSdkEdit_);
		cv->addWidget(aaxSdkHost);
		auto* auSdkHost = new QWidget(card);
		auto* auSdkLayout = new QHBoxLayout(auSdkHost);
		auSdkLayout->setContentsMargins(0, 0, 0, 0);
		auSdkLayout->setSpacing(8);
		auto* auSdkLabel = new QLabel("AU SDK dir", auSdkHost);
		auSdkEdit_ = new QLineEdit(auSdkHost);
		auSdkEdit_->setPlaceholderText(
			"Optional - enables .component builds on macOS (AudioUnitSDK path)");
		auSdkLayout->addWidget(auSdkLabel);
		auSdkLayout->addWidget(auSdkEdit_);
		cv->addWidget(auSdkHost);
		contentV->addWidget(card);
	}

	// --- Formats & Characteristics ---
	fmtVst3_ = mkCheck("VST3");
	fmtAu_ = mkCheck("AU");
	fmtAax_ = mkCheck("AAX");
	fmtClap_ = mkCheck("CLAP");
	fmtStandalone_ = mkCheck("Standalone");
	fmtStandalone_->setToolTip(
		"Standalone console app: renders/processes WAV files without a DAW "
		"(no audio device needed). Run it with no arguments to render a demo "
		"signal through the plugin.");
	synthCheck_ = mkCheck("Plugin is a Synth");
	midiInCheck_ = mkCheck("MIDI Input");
	midiOutCheck_ = mkCheck("MIDI Output");
	{
		auto* card = makeSection("Formats & Characteristics", {});
		auto* cv = qobject_cast<QVBoxLayout*>(card->layout());
		// Replace the empty form with checkbox rows.
		auto* gridHost = new QWidget(card);
		auto* gh = new QHBoxLayout(gridHost);
		gh->setContentsMargins(0, 0, 0, 0);
		gh->setSpacing(10);
		for (QCheckBox* c : {fmtVst3_, fmtAu_, fmtAax_, fmtClap_, fmtStandalone_})
			gh->addWidget(c);
		gh->addStretch();
		cv->addWidget(gridHost);
		auto* gh2Host = new QWidget(card);
		auto* gh2 = new QHBoxLayout(gh2Host);
		gh2->setContentsMargins(0, 0, 0, 0);
		gh2->setSpacing(10);
		for (QCheckBox* c : {synthCheck_, midiInCheck_, midiOutCheck_})
			gh2->addWidget(c);
		gh2->addStretch();
		cv->addWidget(gh2Host);
		contentV->addWidget(card);
	}

	// --- Plugin Codes & IDs ---
	manufCodeEdit_ = mkEdit("4-char manufacturer code");
	auPrefixEdit_ = mkEdit("AU export prefix");
	auSubtypeEdit_ = mkEdit("4-char AU subtype");
	aaxManufSpin_ = mkSpin(2147483647);
	aaxProdSpin_ = mkSpin(2147483647);
	lv2UriEdit_ = mkEdit("https://vendor.com/plugins/myplugin");
	lv2UriEdit_->setEnabled(false);
	lv2UriEdit_->setToolTip(
		"LV2 export is coming soon. This field is reserved for the LV2 "
		"plugin URI and is not used yet.");
	contentV->addWidget(makeSection("Codes & IDs", {
		{"Manufacturer Code", manufCodeEdit_},
		{"AU Export Prefix", auPrefixEdit_},
		{"AU Subtype", auSubtypeEdit_},
		{"AAX Manufacturer ID", aaxManufSpin_},
		{"AAX Product ID", aaxProdSpin_},
		{"LV2 URI (coming soon)", lv2UriEdit_},
	}));

	// --- Categories & AU ---
	auMainTypeCombo_ = mkCombo({
		"kAudioUnitType_Effect", "kAudioUnitType_FormatConverter",
		"kAudioUnitType_Generator", "kAudioUnitType_MIDIProcessor"});

	// VST3 / AAX categories are multi-select checkbox grids.
	auto mkCatGrid = [host, &mkCheck](const QStringList& cats) {
		auto* gridHost = new QWidget(host);
		auto* g = new QGridLayout(gridHost);
		g->setContentsMargins(0, 0, 0, 0);
		g->setSpacing(8);
		QList<QCheckBox*> checks;
		const int cols = 3;
		for (int i = 0; i < cats.size(); ++i) {
			auto* c = mkCheck(cats[i]);
			g->addWidget(c, i / cols, i % cols);
			checks.push_back(c);
		}
		return std::make_pair(gridHost, checks);
	};
	{
		auto vst3 = mkCatGrid({
			"Fx", "Instrument", "Analyzer", "Delay", "Distortion", "Drum",
			"Dynamics", "EQ", "External", "Filter", "Generator", "Mastering",
			"Modulation", "Mono", "Network", "Pitch Shift", "Reverb", "Sampler",
			"Spatial", "Stereo", "Surround", "Synth", "Tools"});
		vst3CatChecks_ = vst3.second;
		auto aax = mkCatGrid({
			"Effect", "Delay", "Dither", "Dynamics", "EQ", "HW", "Generators",
			"Harmonic", "MIDI", "Modulation", "NoiseReduction", "None",
			"PitchShift", "Reverb", "SWGenerators", "SoundField",
			"WrappedPlugin"});
		aaxCatChecks_ = aax.second;

		auto* card = makeSection("Categories & AU", {});
		auto* cv = qobject_cast<QVBoxLayout*>(card->layout());
		auto* auRowHost = new QWidget(card);
		auto* auRow = new QHBoxLayout(auRowHost);
		auRow->setContentsMargins(0, 0, 0, 0);
		auRow->addWidget(new QLabel("AU Main Type", card));
		auRow->addWidget(auMainTypeCombo_);
		auRow->addStretch();
		cv->addWidget(auRowHost);
		auto* vst3Lbl = new QLabel("VST3 Category", card);
		vst3Lbl->setStyleSheet("color:#202123; font-size:14px;");
		cv->addWidget(vst3Lbl);
		cv->addWidget(vst3.first);
		auto* aaxLbl = new QLabel("AAX Category", card);
		aaxLbl->setStyleSheet("color:#202123; font-size:14px;");
		cv->addWidget(aaxLbl);
		cv->addWidget(aax.first);
		contentV->addWidget(card);
	}

	// --- Channels & MIDI ---
	numInputsSpin_ = mkSpin(256);
	numOutputsSpin_ = mkSpin(256);
	midiInSpin_ = mkSpin(256);
	midiOutSpin_ = mkSpin(256);
	layoutCombo_ = mkCombo({"Mono", "Stereo", "2.1", "5.0", "5.1", "7.1", "7.1.4"});
	contentV->addWidget(makeSection("Channels & MIDI", {
		{"Audio Inputs", numInputsSpin_},
		{"Audio Outputs", numOutputsSpin_},
		{"MIDI Inputs", midiInSpin_},
		{"MIDI Outputs", midiOutSpin_},
		{"Layout", layoutCombo_},
	}));

	// --- Framework ---
	latencySpin_ = mkSpin(2147483647);
	tailSpin_ = mkSpin(2147483647);
	clapFeaturesEdit_ = mkEdit("e.g. audio-effect, synth");
	teamIdEdit_ = mkEdit("Apple Team ID (10 chars)");
	minMacOsEdit_ = mkEdit("10.15");
	minWindowsEdit_ = mkEdit("10");
	presetsCheck_ = mkCheck("Supports Presets");
	contentV->addWidget(makeSection("Framework", {
		{"Latency (samples)", latencySpin_},
		{"Tail (samples)", tailSpin_},
		{"CLAP Features", clapFeaturesEdit_},
		{"Team ID", teamIdEdit_},
		{"Min macOS", minMacOsEdit_},
		{"Min Windows", minWindowsEdit_},
		{"Presets", presetsCheck_},
	}));

	validationLabel_ = new QLabel(host);
	validationLabel_->setMaximumWidth(560);
	validationLabel_->setWordWrap(true);
	validationLabel_->setStyleSheet(
		"QLabel { font-size:13px; padding:8px 10px; border-radius:8px; }");
	contentV->addWidget(validationLabel_);

	// Auto-save: persist the project whenever any setup field changes.
	auto wire = [this](QWidget* w) {
		if (auto* le = qobject_cast<QLineEdit*>(w))
			connect(le, &QLineEdit::textChanged, this,
					[this] { OnSettingsChanged(); });
		else if (auto* cb = qobject_cast<QCheckBox*>(w))
			connect(cb, &QCheckBox::toggled, this,
					[this] { OnSettingsChanged(); });
		else if (auto* sp = qobject_cast<QSpinBox*>(w))
			connect(sp, QOverload<int>::of(&QSpinBox::valueChanged), this,
					[this] { OnSettingsChanged(); });
		else if (auto* cbo = qobject_cast<QComboBox*>(w))
			connect(cbo, QOverload<int>::of(&QComboBox::currentIndexChanged),
					this, [this] { OnSettingsChanged(); });
	};
	for (QLineEdit* e : {nameEdit_, vendorEdit_, versionEdit_, bundleEdit_,
						 uniqueEdit_, descEdit_, copyrightEdit_, websiteEdit_,
						 emailEdit_, manufCodeEdit_, auPrefixEdit_, lv2UriEdit_,
						 auSubtypeEdit_, clapFeaturesEdit_, teamIdEdit_,
						 minMacOsEdit_, minWindowsEdit_, projectFolderEdit_,
						 vst3SdkEdit_, aaxSdkEdit_, clapSdkEdit_, auSdkEdit_})
		wire(e);
	for (QCheckBox* c : {fmtVst3_, fmtAu_, fmtAax_, fmtClap_, fmtStandalone_,
						 synthCheck_, midiInCheck_, midiOutCheck_, presetsCheck_})
		wire(c);
	for (QCheckBox* c : vst3CatChecks_) wire(c);
	for (QCheckBox* c : aaxCatChecks_) wire(c);
	for (QSpinBox* s : {numInputsSpin_, numOutputsSpin_, midiInSpin_, midiOutSpin_,
						aaxManufSpin_, aaxProdSpin_, latencySpin_, tailSpin_})
		wire(s);
	wire(auMainTypeCombo_);
	wire(layoutCombo_);
	wire(buildTypeCombo_);

	contentV->addStretch();
	stack_->addWidget(page);
}

void MainWindow::BuildAssetsPage() {
	auto* page = new QWidget(stack_);
	page->setStyleSheet("QWidget { background:#ffffff; }");
	auto* v = new QVBoxLayout(page);
	v->setAlignment(Qt::AlignHCenter);
	v->setContentsMargins(24, 151, 24, 24);
	v->setSpacing(18);

	auto* title = new QLabel("MASTER PLUGIN UI", page);
	title->setAlignment(Qt::AlignLeft);
	title->setStyleSheet("color:#6e6e6e; font-size:11px; font-weight:700;");
	v->addWidget(title);

	// Card-style gallery (ChatGPT grid), rebuilt in RefreshAssets.
	assetGallery_ = new QWidget(page);
	assetGrid_ = new QVBoxLayout(assetGallery_);
	assetGrid_->setAlignment(Qt::AlignTop | Qt::AlignHCenter);
	assetGrid_->setSpacing(14);
	v->addWidget(assetGallery_, 1);

	auto* bgTitle = new QLabel("UI BACKGROUNDS", page);
	bgTitle->setAlignment(Qt::AlignLeft);
	bgTitle->setStyleSheet("color:#6e6e6e; font-size:11px; font-weight:700;");
	v->addWidget(bgTitle);

	auto* bgGallery = new QWidget(page);
	auto* bgGrid = new QVBoxLayout(bgGallery);
	bgGrid->setAlignment(Qt::AlignTop | Qt::AlignHCenter);
	bgGrid->setSpacing(14);
	v->addWidget(bgGallery, 1);
	bgGallery_ = bgGallery;
	bgGrid_ = bgGrid;

	auto* elTitle = new QLabel("UI ELEMENTS", page);
	elTitle->setAlignment(Qt::AlignLeft);
	elTitle->setStyleSheet("color:#6e6e6e; font-size:11px; font-weight:700;");
	v->addWidget(elTitle);

	auto* elGallery = new QWidget(page);
	auto* elGrid = new QVBoxLayout(elGallery);
	elGrid->setAlignment(Qt::AlignTop | Qt::AlignHCenter);
	elGrid->setSpacing(14);
	v->addWidget(elGallery, 1);
	elGallery_ = elGallery;
	elGrid_ = elGrid;

	auto* cuTitle = new QLabel("CUSTOM UI ELEMENTS", page);
	cuTitle->setStyleSheet("color:#6e6e6e; font-size:11px; font-weight:700;");
	v->addWidget(cuTitle);

	auto* cuGallery = new QWidget(page);
	auto* cuGrid = new QVBoxLayout(cuGallery);
	cuGrid->setAlignment(Qt::AlignTop | Qt::AlignHCenter);
	cuGrid->setSpacing(14);
	v->addWidget(cuGallery, 1);
	cuGallery_ = cuGallery;
	cuGrid_ = cuGrid;

	// Wrap the whole page in a scroll area so long galleries (many backgrounds)
	// can be scrolled instead of clipped.
	auto* scroll = new QScrollArea(stack_);
	scroll->setWidgetResizable(true);
	scroll->setFrameShape(QFrame::NoFrame);
	scroll->setWidget(page);
	stack_->addWidget(scroll);
}

void MainWindow::BuildProviderPage() {
	auto* page = new QWidget(stack_);
	page->setStyleSheet("QWidget { background:#ffffff; }");
	auto* v = new QVBoxLayout(page);
	v->setAlignment(Qt::AlignHCenter);
	v->setContentsMargins(24, 40, 24, 24);
	v->setSpacing(18);

	auto* title = new QLabel("AI Provider", page);
	title->setStyleSheet("color:#202123; font-size:22px; font-weight:600;");
	v->addWidget(title);

	auto* sub = new QLabel("Connect your own Fal.ai account (BYOK) to generate plugin UIs",
						  page);
	sub->setStyleSheet("color:#8a8a8f; font-size:14px;");
	v->addWidget(sub);

	auto* card = new QFrame(page);
	card->setMaximumWidth(560);
	card->setStyleSheet(
		"QFrame { background:transparent; border:none; }");
	auto* form = new QFormLayout(card);
	form->setContentsMargins(28, 28, 28, 28);
	form->setSpacing(14);
	form->setLabelAlignment(Qt::AlignRight);

	auto mk = [page](const QString& ph) {
		auto* e = new QLineEdit(page);
		e->setPlaceholderText(ph);
		e->setStyleSheet(
			"QLineEdit { background:#ffffff; border:1px solid #d9d9e0; border-radius:8px;"
			" padding:8px 12px; color:#202123; font-size:14px; }");
		return e;
	};
	apiKeyEdit_ = mk("Fal.ai API key (kebab-...)"); // never persisted
	apiKeyEdit_->setEchoMode(QLineEdit::Password);
	baseUrlEdit_ = mk("https://queue.fal.run");
	baseUrlEdit_->setText("https://queue.fal.run");

	providerStatus_ = new QLabel(card);
	providerStatus_->setStyleSheet("color:#8a8a8f; font-size:13px;");

	form->addRow("API Key", apiKeyEdit_);
	form->addRow("Base URL", baseUrlEdit_);
	form->addRow("Status", providerStatus_);
	v->addWidget(card);

	auto* connectBtn = new QPushButton("Connect", page);
	connectBtn->setMaximumWidth(560);
	connectBtn->setStyleSheet(
		"QPushButton { background:#10a37f; color:white; border:none; border-radius:10px;"
		" padding:11px; font-size:15px; font-weight:600; }"
		"QPushButton:hover { background:#0e8e6d; }");
	v->addWidget(connectBtn);
	connect(connectBtn, &QPushButton::clicked, this, &MainWindow::OnConnectProvider);

	auto* testBtn = new QPushButton("Test Key", page);
	testBtn->setMaximumWidth(560);
	testBtn->setStyleSheet(
		"QPushButton { background:#ffffff; color:#202123; border:1px solid #d9d9e0;"
		" border-radius:10px; padding:11px; font-size:15px; }"
		"QPushButton:hover { background:#f0f0f3; }");
	v->addWidget(testBtn);
	connect(testBtn, &QPushButton::clicked, this, &MainWindow::OnTestProvider);

	v->addStretch();
	stack_->addWidget(page);
}

void MainWindow::RefreshProvider() {
	if (!providerStatus_) return;
	if (providerConnected_)
		providerStatus_->setText("Connected - the Designer chat now uses Fal.ai");
	else
		providerStatus_->setText("Not connected - using the offline demo provider");
}

void MainWindow::OnConnectProvider() {
	const String key(apiKeyEdit_->text().toStdString());
	// The model id comes from the Designer chat picker so it stays switchable;
	// fall back to a sensible default only if nothing is selected.
	String model(modelCombo_ && !modelCombo_->currentData().isNull()
					 ? modelCombo_->currentData().toString().toStdString()
					 : String("openai/gpt-image-2"));
	String base(baseUrlEdit_->text().toStdString());
	if (base.Empty()) base = "https://queue.fal.run";

	ai::FalProviderConfig cfg;
	cfg.apiKey = key;
	cfg.modelId = model;
	cfg.baseUrl = base;
	if (auto v = cfg.Validate(); !v) {
		providerConnected_ = false;
		RefreshProvider();
		providerStatus_->setStyleSheet("color:#c0392b; font-size:13px;");
		providerStatus_->setText(QString::fromStdString(v.Error().Message().Std()));
		SetStatus("AI Provider: " + QString::fromStdString(v.Error().Message().Std()));
		return;
	}

	// Build a fresh pipeline backed by the Fal.ai provider (BYOK). Any Fal model
	// id works here (e.g. openai/gpt-image-2/edit). The key stays only in this
	// runtime config - it is never written to .aeproj/.aigen.
	http_ = std::make_unique<QtHttpClient>();
	{
		const std::string k = cfg.apiKey.Std();
		const std::string mask = k.size() > 8
									 ? k.substr(0, 4) + "..." + k.substr(k.size() - 4)
									 : std::string("(short)");
		std::fprintf(stderr, "[fal] Connect: len=%zu key=%s base=%s model=%s\n",
					 k.size(), mask.c_str(), cfg.baseUrl.Std().c_str(),
					 cfg.modelId.Std().c_str());
	}
	falProvider_ = std::make_unique<ai::FalImageProvider>(cfg, *http_);
	pipeline_ = std::make_unique<ai::AiPipeline>(*falProvider_, *decomposer_,
									 ai::DecomposeHint{});
	pipeline_->SetDecoder(RatioDecoder(selectedRatioW(), selectedRatioH()));
	session_ = std::make_unique<ai::GenerationSession>(*pipeline_);
	// Reconnecting rebuilds the session, which resets the id counter to 1 and
	// drops the in-memory variations. Reload the saved library so new
	// generations continue from the right id (no overwriting GOTOR-1.png) and
	// the existing variations reappear in the strip.
	LoadSession();
	if (variationList_) RebuildVariationList(false);
	RefreshDesigner();

	providerConnected_ = true;
	providerStatus_->setStyleSheet("color:#10a37f; font-size:13px;");
	RefreshProvider();
	SetStatus("AI Provider connected (Fal.ai)");
}

void MainWindow::OnTestProvider() {
	ai::FalProviderConfig cfg;
	cfg.apiKey = String(apiKeyEdit_->text().toStdString());
	// Validate against the currently selected chat model (switchable).
	cfg.modelId = modelCombo_ && !modelCombo_->currentData().isNull()
					  ? String(modelCombo_->currentData().toString().toStdString())
					  : String("openai/gpt-image-2");
	cfg.baseUrl = baseUrlEdit_->text().isEmpty()
					  ? String("https://queue.fal.run")
					  : String(baseUrlEdit_->text().toStdString());
	if (auto v = cfg.Validate(); !v) {
		providerStatus_->setStyleSheet("color:#c0392b; font-size:13px;");
		providerStatus_->setText(QString::fromStdString(v.Error().Message().Std()));
		return;
	}
	QtHttpClient client;
	ai::FalImageProvider prov(cfg, client);
	auto r = prov.ValidateCredentials();
	{
		const std::string k = cfg.apiKey.Std();
		const std::string mask = k.size() > 8
										 ? k.substr(0, 4) + "..." + k.substr(k.size() - 4)
										 : std::string("(short)");
		std::fprintf(stderr, "[fal] Test Key: len=%zu key=%s base=%s model=%s\n",
					 k.size(), mask.c_str(),
					 cfg.baseUrl.Std().c_str(),
					 cfg.modelId.Std().c_str());
	}
	if (r) {
		providerStatus_->setStyleSheet("color:#10a37f; font-size:13px;");
		providerStatus_->setText("Key valid - Fal.ai accepted the credentials");
	} else {
		providerStatus_->setStyleSheet("color:#c0392b; font-size:13px;");
		providerStatus_->setText(
			QString::fromStdString(r.Error().Message().Std()));
	}
}

void MainWindow::ShowPage(int index) {
	stack_->setCurrentIndex(index);
	for (int i = 0; i < static_cast<int>(navButtons_.size()); ++i)
		navButtons_[i]->setChecked(i == index);
}

void MainWindow::BuildExporterPage() {
	auto* page = new QWidget(stack_);
	page->setStyleSheet("QWidget { background:#ffffff; }");
	auto* v = new QVBoxLayout(page);
	v->setAlignment(Qt::AlignHCenter);
	v->setContentsMargins(24, 40, 24, 24);
	v->setSpacing(18);

	auto* title = new QLabel("Exporter", page);
	title->setStyleSheet("color:#202123; font-size:22px; font-weight:600;");
	v->addWidget(title);

	auto* sub = new QLabel(
		"Pick an installed IDE. Clicking its logo in the sidebar exports the "
		"plugin into its project folder (Plugin Setup) and opens the IDE on it.",
		page);
	sub->setStyleSheet("color:#8a8a8f; font-size:14px;");
	v->addWidget(sub);

	auto* card = new QFrame(page);
	card->setMaximumWidth(560);
	card->setStyleSheet(
		"QFrame { background:#f7f7f8; border:1px solid #d9d9e0; border-radius:14px; }"
		"QLabel { border:none; background:transparent; }");
	auto* cardLay = new QVBoxLayout(card);
	cardLay->setContentsMargins(20, 20, 20, 20);
	cardLay->setSpacing(10);

	auto* scanHeader = new QLabel("INSTALLED IDEs", card);
	scanHeader->setStyleSheet(
		"color:#6e6e6e; font-size:11px; font-weight:700;");
	cardLay->addWidget(scanHeader);

	ideListHost_ = new QWidget(card);
	ideListLayout_ = new QVBoxLayout(ideListHost_);
	ideListLayout_->setContentsMargins(0, 0, 0, 0);
	ideListLayout_->setSpacing(8);
	cardLay->addWidget(ideListHost_);

	auto* rescanBtn = new QPushButton("Rescan", card);
	rescanBtn->setCursor(Qt::PointingHandCursor);
	rescanBtn->setStyleSheet(
		"QPushButton { background:#ffffff; color:#202123; border:1px solid #d9d9e0;"
		" border-radius:8px; padding:8px; font-size:13px; }"
		"QPushButton:hover { background:#f0f0f3; }");
	connect(rescanBtn, &QPushButton::clicked, this, [this]() {
		ScanForIdes();
		RefreshIdeLauncher();
	});
	cardLay->addWidget(rescanBtn);

	v->addWidget(card);
	v->addStretch();
	stack_->addWidget(page);

	// Populate the IDE list for the first time.
	ScanForIdes();
}

void MainWindow::ScanForIdes() {
	ides_.clear();

	// Visual Studio: ask vswhere (the official locator) for the latest install's
	// devenv.exe. This tracks whatever version/edition is actually present (the
	// folder is the toolset version, e.g. "18", not the marketing year "2026").
	QString vsPath;
	const QString vswhere =
		QStringLiteral("C:/Program Files (x86)/Microsoft Visual Studio/Installer/vswhere.exe");
	if (QFileInfo::exists(vswhere)) {
		QProcess p;
		p.start(vswhere, QStringList() << QStringLiteral("-latest")
									   << QStringLiteral("-requires")
									   << QStringLiteral("-property")
									   << QStringLiteral("installationPath"));
		if (p.waitForFinished(5000)) {
			const QString inst = QString::fromUtf8(p.readAllStandardOutput()).trimmed();
			if (!inst.isEmpty()) {
				const QString devenv = inst + QStringLiteral("/Common7/IDE/devenv.exe");
				if (QFileInfo::exists(devenv)) vsPath = devenv;
			}
		}
	}
	// Fallback: scan the version-numbered folders under Program Files.
	if (vsPath.isEmpty()) {
		const QString base = QStringLiteral("C:/Program Files/Microsoft Visual Studio");
		const QDir root(base);
		for (const QString& ver : root.entryList(QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name)) {
			for (const QString& ed : { QStringLiteral("Community"),
									   QStringLiteral("Professional"),
									   QStringLiteral("Enterprise"),
									   QStringLiteral("BuildTools") }) {
				const QString devenv = base + "/" + ver + "/" + ed +
									   QStringLiteral("/Common7/IDE/devenv.exe");
				if (QFileInfo::exists(devenv)) { vsPath = devenv; break; }
			}
			if (!vsPath.isEmpty()) break;
		}
	}
	ides_.push_back({ QStringLiteral("Visual Studio"), QStringLiteral("vs2026"),
					  vsPath, QStringLiteral("VS"), !vsPath.isEmpty() });

	// VS Code: prefer `code` on PATH (resolves to .../Microsoft VS Code/bin/code.cmd),
	// then fall back to the standard per-user install location for Code.exe.
	QString codePath;
	const QString codeCmd = QStandardPaths::findExecutable(QStringLiteral("code"));
	if (!codeCmd.isEmpty()) {
		// bin/code.cmd -> ../Code.exe
		const QFileInfo fi(codeCmd);
		const QString sibling = fi.absolutePath() + QStringLiteral("/../Code.exe");
		if (QFileInfo::exists(sibling))
			codePath = QFileInfo(sibling).canonicalFilePath();
		else if (fi.suffix().compare("exe", Qt::CaseInsensitive) == 0)
			codePath = codeCmd;
	}
	if (codePath.isEmpty()) {
		const QString perUser =
			QStandardPaths::writableLocation(QStandardPaths::HomeLocation) +
			QStringLiteral("/AppData/Local/Programs/Microsoft VS Code/Code.exe");
		if (QFileInfo::exists(perUser)) codePath = perUser;
	}
	const QString macApp =
		QStandardPaths::writableLocation(QStandardPaths::ApplicationsLocation) +
		QStringLiteral("/Visual Studio Code.app");
	if (codePath.isEmpty() && QFileInfo::exists(macApp)) codePath = macApp;
	ides_.push_back({ QStringLiteral("Visual Studio Code"), QStringLiteral("vscode"),
					  codePath, QStringLiteral("<>"), !codePath.isEmpty() });

	// Xcode (macOS only).
	const QString xcodePath = QStringLiteral("/Applications/Xcode.app");
	const bool hasXcode = QFileInfo::exists(xcodePath);
	ides_.push_back({ QStringLiteral("Xcode"), QStringLiteral("xcode"),
					  hasXcode ? xcodePath : QString(), QStringLiteral("XC"), hasXcode });

	// If a previously-chosen IDE is still present, keep it selected.
	if (selectedIde_ >= 0 && selectedIde_ < ides_.size() &&
		ides_[selectedIde_].found)
		selectedIde_ = selectedIde_;
	else
		selectedIde_ = -1;

	RefreshIdeLauncher();
}

void MainWindow::RefreshIdeLauncher() {
	// Rebuild the Exporter page IDE rows.
	if (ideListLayout_) {
		QLayoutItem* item = nullptr;
		while ((item = ideListLayout_->takeAt(0)) != nullptr) {
			if (QWidget* w = item->widget()) w->deleteLater();
			delete item;
		}
		for (int i = 0; i < ides_.size(); ++i) {
			const IdeChoice& ide = ides_[i];
			auto* row = new QPushButton(ideListHost_);
			row->setCursor(Qt::PointingHandCursor);
			row->setCheckable(true);
			row->setChecked(i == selectedIde_);
			row->setStyleSheet(
				"QPushButton { text-align:left; border:1px solid #d9d9e0; border-radius:8px;"
				" padding:10px 12px; font-size:14px; color:#202123; background:#ffffff; }"
				"QPushButton:hover { background:#f0f0f3; }"
				"QPushButton:checked { background:#e8f7f1; border:1px solid #10a37f; }");
			row->setIcon(MakeIdeIcon(ide.id, ide.exePath, ide.logo));
			row->setIconSize(QSize(22, 22));
			const QString status = ide.found
				? QStringLiteral("  \u2713 found")
				: QStringLiteral("  (not installed)");
			row->setText(QStringLiteral("%1   %2")
							 .arg(ide.name, status));
			row->setEnabled(ide.found);
			connect(row, &QPushButton::clicked, this, [this, i]() { SelectIde(i); });
			ideListLayout_->addWidget(row);
		}
	}

	// Update the bottom-of-sidebar launcher button.
	if (ideLauncher_) {
		if (selectedIde_ >= 0 && selectedIde_ < ides_.size() &&
			ides_[selectedIde_].found) {
			const IdeChoice& ide = ides_[selectedIde_];
			ideLauncher_->setIcon(MakeIdeIcon(ide.id, ide.exePath, ide.logo));
			ideLauncher_->setIconSize(QSize(20, 20));
			ideLauncher_->setText(QStringLiteral("Launch %1")
									.arg(ide.name));
			const String pf = controller_.GetProject().build.projectFolder;
			ideLauncher_->setToolTip(
				pf.Empty()
					? QStringLiteral("Export and open %1").arg(ide.name)
					: QStringLiteral("Export to %1 and open %2")
						  .arg(Qs(pf), ide.name));
			ideLauncher_->setEnabled(true);
		} else {
			ideLauncher_->setIcon(QIcon());
			ideLauncher_->setText(QStringLiteral("No IDE selected"));
			ideLauncher_->setToolTip(QStringLiteral(
				"Open the Exporter page and pick an installed IDE"));
			ideLauncher_->setEnabled(false);
		}
	}
}

void MainWindow::SelectIde(int index) {
	if (index < 0 || index >= ides_.size() || !ides_[index].found) return;
	selectedIde_ = index;
	// Reflect the chosen IDE in the project's build config so the exported
	// bundle targets it.
	const QString id = ides_[index].id;
	String target = "none";
	if (id == QStringLiteral("vs2026")) target = "vs2026";
	else if (id == QStringLiteral("xcode")) target = "xcode";
	else if (id == QStringLiteral("vscode")) target = "CMake";
	controller_.GetProject().build.ideTarget = target;
	projectDirty_ = true;
	UpdateWindowTitle();
	RefreshIdeLauncher();
	SetStatus("Selected IDE: " + ides_[index].name);
}

// Locate the vendored CLAP headers (+ SDK layout) so exports can copy them
// into the bundle. Probes: AE_CLAP_INCLUDE_DIR env, the dev-build layout
// relative to the executable (build/<cfg>/bin -> repo root), then installed
// layouts next to the executable. Empty when not found.
static Path FindClapIncludeDir() {
	QStringList candidates;
	const QString env = qEnvironmentVariable("AE_CLAP_INCLUDE_DIR");
	if (!env.isEmpty()) candidates << env;
	const QString appDir = QCoreApplication::applicationDirPath();
	candidates << appDir + QStringLiteral("/../../../engine/Plugin/third_party/clap/include");
	candidates << appDir + QStringLiteral("/third_party/clap/include");
	candidates << appDir + QStringLiteral("/../third_party/clap/include");
	for (const QString& c : candidates) {
		if (QFileInfo::exists(c + QStringLiteral("/clap/clap.h")))
			return Path(c.toStdString());
	}
	return Path();
}

Path MainWindow::ExportForIde(const Path& folder) {
	// Export into the project folder without wiping it: generated files are
	// overwritten, but user edits, extra sources and build dirs (out/) stay.
	File::CreateDirectories(folder);

	ExportRequest req;
	req.project = controller_.GetProject();
	req.aeu = controller_.GetAeu();
	req.outputDir = folder;
	req.clapIncludeDir = FindClapIncludeDir();
	auto manifest = ExportBundle::Export(req);
	if (!manifest) return Path();
	return folder;
}

Path MainWindow::ResolveProjectFolder() {
	auto& build = controller_.GetProject().build;
	if (!build.projectFolder.Empty()) return Path(build.projectFolder);

	// First launch for this project: ask where the plugin development folder
	// lives. Everything plugin-related (sources, workspace, builds) goes there.
	const QString pluginName = Qs(controller_.GetProject().description.name);
	const QString def = !projectPath_.Empty()
							? Qs(projectPath_.Parent())
							: QStandardPaths::writableLocation(
								  QStandardPaths::DocumentsLocation);
	const QString chosen = QFileDialog::getExistingDirectory(
		this,
		QStringLiteral("Choose Project Folder for %1").arg(pluginName),
		def);
	if (chosen.isEmpty()) return Path();

	build.projectFolder = String(chosen.toStdString());
	build.activeIde = String(); // fresh folder: no IDE attached yet
	setupLoading_ = true;
	if (projectFolderEdit_) projectFolderEdit_->setText(chosen);
	setupLoading_ = false;
	RefreshProjectIdeLabel();
	PersistBuildSettings();
	SetStatus("Project folder: " + chosen);
	return Path(build.projectFolder);
}

void MainWindow::PersistBuildSettings() {
	if (!projectPath_.Empty()) {
		if (controller_.SaveProject(projectPath_)) {
			projectDirty_ = false;
			AddRecentProject(projectPath_);
		} else {
			projectDirty_ = true;
		}
	} else {
		projectDirty_ = true;
	}
	UpdateWindowTitle();
}

QString MainWindow::IdeDisplayName(const QString& id) const {
	for (const IdeChoice& c : ides_)
		if (c.id == id) return c.name;
	if (id == QStringLiteral("vscode"))
		return QStringLiteral("Visual Studio Code");
	if (id == QStringLiteral("vs2026"))
		return QStringLiteral("Visual Studio 2026");
	if (id == QStringLiteral("xcode")) return QStringLiteral("Xcode");
	return id;
}

int MainWindow::IndexOfIde(const QString& id) const {
	for (int i = 0; i < ides_.size(); ++i)
		if (ides_[i].id == id) return i;
	return -1;
}

void MainWindow::RefreshProjectIdeLabel() {
	if (!projectIdeLabel_) return;
	const auto& build = controller_.GetProject().build;
	if (build.projectFolder.Empty()) {
		projectIdeLabel_->setText(QStringLiteral(
			"No project folder yet - you'll be asked to choose one on first "
			"IDE launch. Plugin sources, workspace file and builds live there."));
	} else if (build.activeIde.Empty()) {
		projectIdeLabel_->setText(
			QStringLiteral("Folder: %1 - no IDE attached yet.")
				.arg(Qs(build.projectFolder)));
	} else {
		projectIdeLabel_->setText(
			QStringLiteral("Folder: %1 - set up for %2.")
				.arg(Qs(build.projectFolder),
					 IdeDisplayName(Qs(build.activeIde))));
	}
}

void MainWindow::OnBrowseProjectFolder() {
	const QString cur =
		projectFolderEdit_ ? projectFolderEdit_->text() : QString();
	const QString def = !cur.isEmpty()
							? cur
							: (!projectPath_.Empty()
								   ? Qs(projectPath_.Parent())
								   : QStandardPaths::writableLocation(
										 QStandardPaths::DocumentsLocation));
	const QString chosen = QFileDialog::getExistingDirectory(
		this, QStringLiteral("Choose Project Folder"), def);
	if (chosen.isEmpty()) return;
	// Fires textChanged -> OnSettingsChanged stores it (and clears the IDE lock).
	if (projectFolderEdit_) projectFolderEdit_->setText(chosen);
}

void MainWindow::EnsureVsCodeExtensions(const QString& codeExe) {
	QSettings settings(QStringLiteral("audioEngine"), QStringLiteral("Designer"));
	if (settings.value(QStringLiteral("vscode/extensionsDismissed")).toBool())
		return;

	// Resolve the CLI command prefix. On Windows `code` is bin/code.cmd, a
	// batch shim that runs Code.exe as a Node CLI; invoking Code.exe directly
	// with --list-extensions would open the editor instead, so batch shims
	// must go through cmd.exe /c.
	QString cli = QStandardPaths::findExecutable(QStringLiteral("code"));
	if (cli.isEmpty() && !codeExe.isEmpty()) {
		const QString shim = QFileInfo(codeExe).absolutePath() +
							 QStringLiteral("/bin/code.cmd");
		if (QFileInfo::exists(shim)) cli = shim;
	}
	QStringList cliPrefix;
	if (!cli.isEmpty()) {
		const QString suffix = QFileInfo(cli).suffix().toLower();
		if (suffix == QStringLiteral("cmd") || suffix == QStringLiteral("bat")) {
			const QString comSpec =
				qEnvironmentVariable("ComSpec", QStringLiteral("cmd.exe"));
			cliPrefix << comSpec << QStringLiteral("/c") << cli;
		} else {
			cliPrefix << cli;
		}
	} else if (!codeExe.isEmpty()) {
		cliPrefix << codeExe;
	}
	if (cliPrefix.isEmpty()) return;

	struct Ext { const char* id; const char* name; bool essential; };
	const Ext required[] = {
		{ "ms-vscode.cmake-tools", "CMake Tools", true },
		{ "ms-vscode.cpptools", "C/C++", true },
		{ "vadimcn.vscode-lldb", "CodeLLDB", false },
	};

	QProcess listProc;
	QStringList listArgs = cliPrefix;
	listArgs << QStringLiteral("--list-extensions");
	listProc.start(listArgs.first(), listArgs.mid(1));
	if (!listProc.waitForFinished(15000) ||
		listProc.exitStatus() != QProcess::NormalExit)
		return; // cannot check - launch anyway; workspace recommendations still apply
	QSet<QString> installed;
	const QStringList lines =
		QString::fromUtf8(listProc.readAllStandardOutput())
			.split(QRegularExpression(QStringLiteral("[\\r\\n]+")),
				   Qt::SkipEmptyParts);
	for (const QString& line : lines)
		installed.insert(line.trimmed().toLower());

	QStringList missingIds;
	QString missingText;
	for (const Ext& e : required) {
		if (!installed.contains(QString::fromLatin1(e.id))) {
			missingIds << QString::fromLatin1(e.id);
			missingText += QStringLiteral("\u2022 %1 (%2)%3\n")
							   .arg(QString::fromLatin1(e.name),
									QString::fromLatin1(e.id),
									e.essential ? QStringLiteral(" - essential")
												: QString());
		}
	}
	if (missingIds.isEmpty()) {
		settings.setValue(QStringLiteral("vscode/extensionsChecked"), true);
		return;
	}

	QMessageBox msg(this);
	msg.setIcon(QMessageBox::Question);
	msg.setWindowTitle(QStringLiteral("Visual Studio Code extensions"));
	msg.setText(QStringLiteral(
		"Visual Studio Code is missing extensions needed for audio plugin "
		"development:\n\n%1\nInstall them now?")
					.arg(missingText));
	QPushButton* installBtn =
		msg.addButton(QStringLiteral("Install All"), QMessageBox::AcceptRole);
	msg.addButton(QStringLiteral("Skip"), QMessageBox::RejectRole);
	QPushButton* dontAskBtn =
		msg.addButton(QStringLiteral("Don't ask again"), QMessageBox::ActionRole);
	msg.exec();
	if (msg.clickedButton() == dontAskBtn) {
		settings.setValue(QStringLiteral("vscode/extensionsDismissed"), true);
		return;
	}
	if (msg.clickedButton() != installBtn)
		return; // Skip (or dialog closed): ask again next launch

	QProgressDialog progress(QString(), QString(), 0, missingIds.size(), this);
	progress.setWindowTitle(QStringLiteral("Installing VS Code extensions"));
	progress.setCancelButton(nullptr);
	progress.setMinimumDuration(0);
	progress.show();

	QStringList failed;
	for (int i = 0; i < missingIds.size(); ++i) {
		const QString id = missingIds[i];
		QString display = id;
		for (const Ext& e : required)
			if (id == QString::fromLatin1(e.id)) display = QString::fromLatin1(e.name);
		progress.setLabelText(QStringLiteral("Installing %1 (%2)...")
								  .arg(display, id));
		progress.setValue(i);

		QProcess proc;
		QStringList installArgs = cliPrefix;
		installArgs << QStringLiteral("--install-extension") << id;
		proc.start(installArgs.first(), installArgs.mid(1));
		QTimer timer;
		timer.setSingleShot(true);
		QEventLoop loop;
		connect(&proc, &QProcess::finished, &loop, &QEventLoop::quit);
		connect(&proc, &QProcess::errorOccurred, &loop, &QEventLoop::quit);
		connect(&timer, &QTimer::timeout, &loop, &QEventLoop::quit);
		timer.start(180000);
		loop.exec();

		if (proc.state() == QProcess::Running) {
			proc.kill();
			proc.waitForFinished(5000);
			failed << id;
		} else if (proc.exitStatus() != QProcess::NormalExit || proc.exitCode() != 0) {
			failed << id;
		}
	}
	progress.setValue(missingIds.size());
	progress.close();

	if (failed.isEmpty()) {
		settings.setValue(QStringLiteral("vscode/extensionsChecked"), true);
		SetStatus("Installed VS Code extensions for audio plugin development");
	} else {
		QMessageBox::warning(
			this, QStringLiteral("Visual Studio Code extensions"),
			QStringLiteral("Could not install: %1\n\nVS Code will still open; "
						   "it may prompt you to install the recommended "
						   "extensions from the workspace.")
				.arg(failed.join(QStringLiteral(", "))));
	}
}

void MainWindow::OnLaunchIde() {
	if (selectedIde_ < 0 || selectedIde_ >= ides_.size() ||
		!ides_[selectedIde_].found) {
		SetStatus("Choose an installed IDE in the Exporter first");
		return;
	}
	const QString chosenId = ides_[selectedIde_].id;

	// 1) The project folder on this machine (prompted on first use).
	Path folder = ResolveProjectFolder();
	if (folder.Empty()) {
		SetStatus("No project folder chosen - IDE launch cancelled");
		return;
	}

	// 2) IDE lock: the folder may already be set up for a different IDE.
	QString launchId = chosenId;
	const String activeIde = controller_.GetProject().build.activeIde;
	if (!activeIde.Empty() && Qs(activeIde) != chosenId) {
		const QString otherName = IdeDisplayName(Qs(activeIde));
		const QString chosenName = IdeDisplayName(chosenId);
		QMessageBox msg(this);
		msg.setIcon(QMessageBox::Warning);
		msg.setWindowTitle(
			QStringLiteral("Project folder already set up for %1").arg(otherName));
		msg.setText(QStringLiteral(
						"This project folder is already being developed in %1.\n\n"
						"Switching to %2 in the same folder can leave stale build "
						"files behind (out/, .vscode/, generated solution).\n\n"
						"Continue in %1, switch this folder to %2, or pick a new "
						"project folder to start from scratch.")
						.arg(otherName, chosenName));
		auto* continueBtn = msg.addButton(
			QStringLiteral("Continue in %1").arg(otherName),
			QMessageBox::AcceptRole);
		auto* switchBtn = msg.addButton(
			QStringLiteral("Switch to %1").arg(chosenName),
			QMessageBox::ActionRole);
		auto* newFolderBtn = msg.addButton(
			QStringLiteral("New Project Folder..."), QMessageBox::ActionRole);
		msg.addButton(QMessageBox::Cancel);
		msg.exec();
		if (msg.clickedButton() == continueBtn) {
			const int otherIdx = IndexOfIde(Qs(activeIde));
			if (otherIdx < 0 || !ides_[otherIdx].found) {
				SetStatus(otherName + " is not installed - cannot continue there");
				return;
			}
			launchId = Qs(activeIde);
			SelectIde(otherIdx); // keep the launcher selection in sync
		} else if (msg.clickedButton() == switchBtn) {
			launchId = chosenId;
		} else if (msg.clickedButton() == newFolderBtn) {
			const QString chosen = QFileDialog::getExistingDirectory(
				this, QStringLiteral("Choose New Project Folder"),
				Qs(folder.ToString()));
			if (chosen.isEmpty()) {
				SetStatus("IDE launch cancelled");
				return;
			}
			auto& build = controller_.GetProject().build;
			build.projectFolder = String(chosen.toStdString());
			build.activeIde = String(); // fresh folder: no IDE lock
			folder = Path(build.projectFolder);
			setupLoading_ = true;
			if (projectFolderEdit_) projectFolderEdit_->setText(chosen);
			setupLoading_ = false;
			RefreshProjectIdeLabel();
			launchId = chosenId;
		} else {
			SetStatus("IDE launch cancelled");
			return;
		}
	}

	// 3) Export the bundle into the project folder (no wipe: IDE edits and
	// build outputs in the folder survive re-launches).
	const Path outDir = ExportForIde(folder);
	if (outDir.Empty()) {
		SetStatus("Export failed - cannot launch IDE");
		return;
	}

	// 4) Record which IDE this folder is set up for.
	{
		auto& build = controller_.GetProject().build;
		if (build.activeIde != String(launchId.toStdString())) {
			build.activeIde = String(launchId.toStdString());
			RefreshProjectIdeLabel();
			PersistBuildSettings();
		}
	}

	// 5) Launch the IDE on exactly this project.
	const int launchIdx = IndexOfIde(launchId);
	if (launchIdx < 0) {
		SetStatus("Exported to " + Qs(outDir.ToString()) + " but IDE not found");
		return;
	}
	const IdeChoice& ide = ides_[launchIdx];
	const QString dir = Qs(outDir.ToString());
	const QString exe = ide.exePath;

	bool started = false;
	if (ide.id == QStringLiteral("vs2026")) {
		// Prefer the preset-generated solution when a configure already ran;
		// otherwise open the folder (VS offers the CMake presets from there).
		const QDir buildDir(dir + QStringLiteral("/out/build/vs2026-x64"));
		const QStringList slns =
			buildDir.entryList(QStringList() << QStringLiteral("*.sln"), QDir::Files);
		const QString target =
			!slns.isEmpty() ? buildDir.filePath(slns.first()) : dir;
		started = QProcess::startDetached(exe, QStringList() << target);
	} else if (ide.id == QStringLiteral("vscode")) {
		EnsureVsCodeExtensions(exe);
		// Open the .code-workspace file so VS Code shows THIS project, not
		// whatever workspace was open last.
		const QString ws = dir + QStringLiteral("/") +
						   Qs(controller_.GetProject().description.name) +
						   QStringLiteral(".code-workspace");
		started = QProcess::startDetached(
			exe, QStringList() << (QFileInfo::exists(ws) ? ws : dir));
	} else if (ide.id == QStringLiteral("xcode")) {
		started = QProcess::startDetached(QStringLiteral("open"),
										  QStringList() << QStringLiteral("-a") << exe << dir);
	}
	if (started)
		SetStatus("Exported to " + dir + " and launched " + ide.name);
	else
		SetStatus("Exported to " + dir + " but could not launch " + ide.name);
}

void MainWindow::RefreshDesigner() {
	// Before the first generation, show a ratio-shaped concept frame instead of
	// the default placeholder items (the "black boxes").
	if (!hasGenerated_) {
		ApplyConceptPreview();
		return;
	}
	// Show the actual generated image (the real AI result) in the center, in
	// place of the ratio placeholder. Prefer the selected variation, else the
	// newest one with a decodable image. A restored session can hold variations
	// whose image files are missing or corrupt (e.g. a truncated stub write);
	// with nothing usable to show, keep the concept frame rather than falling
	// through to the placeholder view-model's black boxes.
	const ai::Variation* sel = session_->Selected();
	if (sel && preview_->SetImage(VariationImage(sel->id))) return;
	for (usize i = session_->NumVariations(); i-- > 0;) {
		const ai::Variation* var = session_->VariationAt(i);
		if (var && preview_->SetImage(VariationImage(var->id))) return;
	}
	ApplyConceptPreview();
}

f32 MainWindow::selectedRatioW() const {
	if (nanoMode_) {
		const int idx = selectedRatio_ - kNanoIdOffset;
		if (idx >= 0 && idx < kNanoRatioCount) return kNanoRatios[idx].w;
		return 1024.0f;
	}
	if (customRatio_) {
		const bool okW = customWEdit_ && !customWEdit_->text().isEmpty();
		if (okW) return customWEdit_->text().toFloat();
		return 3.0f;
	}
	if (selectedRatio_ >= 0 && selectedRatio_ <= kCustomRatioIndex)
		return kRatios[selectedRatio_].w;
	return 3.0f;
}

f32 MainWindow::selectedRatioH() const {
	if (nanoMode_) {
		const int idx = selectedRatio_ - kNanoIdOffset;
		if (idx >= 0 && idx < kNanoRatioCount) return kNanoRatios[idx].h;
		return 1024.0f;
	}
	if (customRatio_) {
		const bool okH = customHEdit_ && !customHEdit_->text().isEmpty();
		if (okH) return customHEdit_->text().toFloat();
		return 2.0f;
	}
	if (selectedRatio_ >= 0 && selectedRatio_ <= kCustomRatioIndex)
		return kRatios[selectedRatio_].h;
	return 2.0f;
}

void MainWindow::ApplyConceptPreview() {
	f32 w = selectedRatioW();
	f32 h = selectedRatioH();
	if (w <= 0.0f) w = 1.0f;
	if (h <= 0.0f) h = 1.0f;
	// The ratio frame is only the pre-generation placeholder; once a design is
	// generated the preview shows the real view-model instead.
	preview_->SetAspectConcept(w, h);
}

void MainWindow::OnRatioSelected(int index) {
	// Track the active preset so the center preview and the AI generation use
	// the dimensions the user actually clicked (previously selectedRatio_ was
	// never updated, so the center always showed preset 0).
	// Ids from the other mode's table (e.g. restoring a variation created under
	// a different model family) map to the nearest preset of the active mode.
	const bool nanoId = index >= kNanoIdOffset;
	if (nanoMode_ && !nanoId) {
		float w = 1024.0f, h = 1024.0f;
		if (index == kCustomRatioIndex) {
			if (customWEdit_ && !customWEdit_->text().isEmpty())
				w = customWEdit_->text().toFloat();
			if (customHEdit_ && !customHEdit_->text().isEmpty())
				h = customHEdit_->text().toFloat();
		} else if (index >= 0 && index < kCustomRatioIndex) {
			w = kRatios[index].w;
			h = kRatios[index].h;
		}
		index = kNanoIdOffset +
				NearestPresetIndex(kNanoRatios, kNanoRatioCount, w, h);
	} else if (!nanoMode_ && nanoId) {
		const int nidx = index - kNanoIdOffset;
		float w = 1024.0f, h = 1024.0f;
		if (nidx >= 0 && nidx < kNanoRatioCount) {
			w = kNanoRatios[nidx].w;
			h = kNanoRatios[nidx].h;
		}
		index = NearestPresetIndex(kRatios, kCustomRatioIndex, w, h);
	}
	selectedRatio_ = index;
	customRatio_ = (!nanoMode_ && index == kCustomRatioIndex);
	if (nanoMode_) {
		lastNanoRatio_ = index - kNanoIdOffset;
	} else {
		lastExactRatio_ = index;
	}
	// Selecting a preset shows its exact dimensions in the fields so they
	// mirror the active ratio. Selecting Custom keeps whatever is in the
	// fields and selects the width so the user can type their own W x H.
	// Programmatic field updates are signal-blocked so they cannot flip the
	// card into Custom mode (and are inert in nano mode, where fields are off).
	if (customRatio_) {
		if (customWEdit_) customWEdit_->selectAll();
		if (customWEdit_) customWEdit_->setFocus();
	} else {
		float w = 0.0f, h = 0.0f;
		if (nanoMode_) {
			const int nidx = index - kNanoIdOffset;
			if (nidx >= 0 && nidx < kNanoRatioCount) {
				w = kNanoRatios[nidx].w;
				h = kNanoRatios[nidx].h;
			}
		} else if (index >= 0 && index < kCustomRatioIndex) {
			w = kRatios[index].w;
			h = kRatios[index].h;
		}
		if (w > 0.0f && h > 0.0f) {
			const QSignalBlocker blockW(customWEdit_);
			const QSignalBlocker blockH(customHEdit_);
			if (customWEdit_) customWEdit_->setText(RatioDimText(w));
			if (customHEdit_) customHEdit_->setText(RatioDimText(h));
		}
	}
	// The W/H fields stay editable in exact mode: typing in them switches the
	// card into Custom mode (see OnCustomRatioChanged). In nano mode exact
	// custom sizes are impossible, so Custom and the fields are greyed out.
	if (customWEdit_) customWEdit_->setEnabled(!nanoMode_);
	if (customHEdit_) customHEdit_->setEnabled(!nanoMode_);
	if (customTitle_) customTitle_->setEnabled(!nanoMode_);
	// Keep the visual checked state in sync (programmatic selection path).
	if (ratioGroup_) {
		QAbstractButton* btn = ratioGroup_->button(index);
		if (btn && !btn->isChecked()) btn->setChecked(true);
	}
	ApplyConceptPreview();
}

void MainWindow::OnCustomRatioChanged() {
	if (nanoMode_) return; // fields are disabled; ignore programmatic updates
	// Editing either dimension field means the user wants a custom size: switch
	// the card out of preset mode so the typed W x H is what gets generated.
	// Sync the Custom toggle without recursing back through OnRatioSelected.
	if (!customRatio_) {
		customRatio_ = true;
		selectedRatio_ = kCustomRatioIndex;
		lastExactRatio_ = kCustomRatioIndex;
		if (ratioGroup_) {
			QAbstractButton* customBtn = ratioGroup_->button(kCustomRatioIndex);
			if (customBtn) customBtn->setChecked(true);
		}
	}
	ApplyConceptPreview();
}

bool MainWindow::IsNanoModel() const {
	if (!modelCombo_) return false;
	return modelCombo_->currentData().toString().startsWith(
		QStringLiteral("google/nano-banana-3"));
}

void MainWindow::RebuildPresetGrid() {
	if (!presetHost_ || !presetFlow_ || !ratioGroup_) return;
	const auto boxes = presetHost_->findChildren<RatioBox*>();
	for (RatioBox* box : boxes) {
		ratioGroup_->removeButton(box);
		delete box;
	}
	const int count = nanoMode_ ? kNanoRatioCount : kCustomRatioIndex;
	for (int i = 0; i < count; ++i) {
		const RatioPreset& p = nanoMode_ ? kNanoRatios[i] : kRatios[i];
		auto* box = new RatioBox(p.label, p.w, p.h, presetHost_);
		ratioGroup_->addButton(box, nanoMode_ ? kNanoIdOffset + i : i);
		presetFlow_->addWidget(box);
	}
	presetFlow_->invalidate();
	presetHost_->updateGeometry();
}

void MainWindow::OnModelChanged() {
	const bool nano = IsNanoModel();
	if (nano == nanoMode_) return; // e.g. nano <-> nano-edit: grid unchanged
	if (nano) {
		// Leaving exact mode: remember its selection (and custom W/H text),
		// then map the current size to the nearest nano ratio.
		const float w = selectedRatioW();
		const float h = selectedRatioH();
		lastExactRatio_ = selectedRatio_;
		if (customRatio_) {
			if (customWEdit_) savedCustomW_ = customWEdit_->text();
			if (customHEdit_) savedCustomH_ = customHEdit_->text();
		}
		nanoMode_ = true;
		RebuildPresetGrid();
		OnRatioSelected(kNanoIdOffset +
						NearestPresetIndex(kNanoRatios, kNanoRatioCount, w, h));
	} else {
		// Leaving nano mode: restore the remembered exact selection.
		nanoMode_ = false;
		RebuildPresetGrid();
		if (lastExactRatio_ == kCustomRatioIndex && !savedCustomW_.isEmpty()) {
			const QSignalBlocker blockW(customWEdit_);
			const QSignalBlocker blockH(customHEdit_);
			if (customWEdit_) customWEdit_->setText(savedCustomW_);
			if (customHEdit_) customHEdit_->setText(savedCustomH_);
		}
		OnRatioSelected(lastExactRatio_);
	}
	// Nano size is locked to the 1K tier, so the Quality picker does not apply.
	if (qualityCombo_) qualityCombo_->setEnabled(!nanoMode_);
}

void MainWindow::RefreshSetup() {
	setupLoading_ = true;
	const auto& desc = controller_.GetProject().description;
	nameEdit_->setText(Qs(desc.name));
	vendorEdit_->setText(Qs(desc.vendor));
	versionEdit_->setText(Qs(desc.version));
	bundleEdit_->setText(Qs(desc.bundleId));
	uniqueEdit_->setText(Qs(desc.uniqueId));
	descEdit_->setText(Qs(desc.pluginDescription));
	copyrightEdit_->setText(Qs(desc.copyright));
	websiteEdit_->setText(Qs(desc.website));
	emailEdit_->setText(Qs(desc.email));
	manufCodeEdit_->setText(Qs(desc.manufacturerCode));
	auPrefixEdit_->setText(Qs(desc.auExportPrefix));
	lv2UriEdit_->setText(Qs(desc.lv2Uri));
	auSubtypeEdit_->setText(Qs(desc.auSubtype));
	clapFeaturesEdit_->setText(Qs(desc.clapFeatures));
	teamIdEdit_->setText(Qs(desc.teamId));
	minMacOsEdit_->setText(Qs(desc.minMacOs));
	minWindowsEdit_->setText(Qs(desc.minWindows));
	if (aaxManufSpin_) aaxManufSpin_->setValue(static_cast<int>(desc.aaxManufacturerId));
	if (aaxProdSpin_) aaxProdSpin_->setValue(static_cast<int>(desc.aaxProductId));
	if (latencySpin_) latencySpin_->setValue(static_cast<int>(desc.latencySamples));
	if (tailSpin_) tailSpin_->setValue(static_cast<int>(desc.tailSamples));
	if (presetsCheck_) presetsCheck_->setChecked(desc.supportsPresets);
	if (layoutCombo_)
		layoutCombo_->setCurrentText(desc.channelLayout.Empty()
										? QStringLiteral("Stereo")
										: Qs(desc.channelLayout));
	if (auMainTypeCombo_) auMainTypeCombo_->setCurrentText(Qs(desc.auMainType));
	{
		const QStringList vst3Sel = Qs(desc.vst3Category).split(",",
			Qt::SkipEmptyParts);
		for (QCheckBox* c : vst3CatChecks_) {
			c->setChecked(vst3Sel.contains(c->text(), Qt::CaseInsensitive));
		}
		const QStringList aaxSel = Qs(desc.aaxCategory).split(",",
			Qt::SkipEmptyParts);
		for (QCheckBox* c : aaxCatChecks_) {
			c->setChecked(aaxSel.contains(c->text(), Qt::CaseInsensitive));
		}
	}
	if (numInputsSpin_) numInputsSpin_->setValue(static_cast<int>(desc.numInputs));
	if (numOutputsSpin_) numOutputsSpin_->setValue(static_cast<int>(desc.numOutputs));
	if (midiInSpin_) midiInSpin_->setValue(desc.midiInputs > 0 ? static_cast<int>(desc.midiInputs) : (desc.midiInput ? 16 : 0));
	if (midiOutSpin_) midiOutSpin_->setValue(desc.midiOutputs > 0 ? static_cast<int>(desc.midiOutputs) : (desc.midiOutput ? 16 : 0));
	if (synthCheck_) synthCheck_->setChecked(desc.isSynth);
	if (midiInCheck_) midiInCheck_->setChecked(desc.midiInput);
	if (midiOutCheck_) midiOutCheck_->setChecked(desc.midiOutput);
	if (fmtVst3_) fmtVst3_->setChecked(desc.HasFormat(plugin::PluginFormat::Vst3));
	if (fmtAu_) fmtAu_->setChecked(desc.HasFormat(plugin::PluginFormat::AudioUnit));
	if (fmtAax_) fmtAax_->setChecked(desc.HasFormat(plugin::PluginFormat::Aax));
	if (fmtClap_) fmtClap_->setChecked(desc.HasFormat(plugin::PluginFormat::Clap));
	if (fmtStandalone_)
		fmtStandalone_->setChecked(desc.HasFormat(plugin::PluginFormat::Standalone));
	QString fmts;
	if (desc.HasFormat(plugin::PluginFormat::Vst3)) fmts += "VST3 ";
	if (desc.HasFormat(plugin::PluginFormat::Clap)) fmts += "CLAP ";
	if (desc.HasFormat(plugin::PluginFormat::AudioUnit)) fmts += "AU ";
	if (desc.HasFormat(plugin::PluginFormat::Aax)) fmts += "AAX ";
	if (desc.HasFormat(plugin::PluginFormat::Standalone)) fmts += "Standalone ";
	formatsLabel_->setText(fmts.trimmed());
	if (projectFolderEdit_)
		projectFolderEdit_->setText(
			Qs(controller_.GetProject().build.projectFolder));
	if (buildTypeCombo_) {
		const String bt = controller_.GetProject().build.buildType;
		buildTypeCombo_->setCurrentText(
			bt.Std() == "Debug" ? QStringLiteral("Debug")
								: QStringLiteral("Release"));
	}
	if (vst3SdkEdit_)
		vst3SdkEdit_->setText(
			Qs(controller_.GetProject().build.vst3SdkDir));
	if (aaxSdkEdit_)
		aaxSdkEdit_->setText(
			Qs(controller_.GetProject().build.aaxSdkDir));
	if (clapSdkEdit_)
		clapSdkEdit_->setText(
			Qs(controller_.GetProject().build.clapSdkDir));
	if (auSdkEdit_)
		auSdkEdit_->setText(
			Qs(controller_.GetProject().build.auSdkDir));
	// Restore the launcher selection from the project's saved IDE so a
	// project set up for VS Code shows "Launch Visual Studio Code" on open
	// instead of "No IDE selected" (selection itself is session state).
	if (!controller_.GetProject().build.activeIde.Empty()) {
		const int idx = IndexOfIde(
			Qs(controller_.GetProject().build.activeIde));
		if (idx >= 0 && ides_[idx].found)
			selectedIde_ = idx;
	}
	RefreshIdeLauncher();
	RefreshProjectIdeLabel();
	RefreshSetupValidation();
	setupLoading_ = false;
}

void MainWindow::RefreshSetupValidation() {
	if (!validationLabel_) return;
	const plugin::ExportReport report =
		plugin::ValidateExport(controller_.GetProject().description);
	if (report.IsOk()) {
		validationLabel_->setText(
			QStringLiteral("\u2714 Ready to export - all required fields are valid"));
		validationLabel_->setStyleSheet(
			"QLabel { font-size:13px; padding:8px 10px; border-radius:8px;"
			" background:#e7f6ef; color:#0e6b45; }");
		return;
	}
	QStringList lines;
	for (plugin::ExportIssue issue : report.issues) {
		lines << QString::fromUtf8(plugin::ToString(issue));
	}
	validationLabel_->setText(
		QStringLiteral("\u26A0 Fix before export:\n\u2022 ") + lines.join("\n\u2022 "));
	validationLabel_->setStyleSheet(
		"QLabel { font-size:13px; padding:8px 10px; border-radius:8px;"
		" background:#fdecea; color:#a4262c; }");
}

void MainWindow::RefreshAssets() {
	// Clear the existing cards.
	ClearLayoutItems(assetGrid_);

	// Show every generated Plugin UI (session variation) at its original
	// dimensions. The newest (first) one is the Master and gets a ribbon.
	const usize n = session_->NumVariations();
	if (n == 0) {
		auto* empty = new QLabel("No Plugin UIs yet - generate one in the Designer",
								 assetGallery_);
		empty->setStyleSheet("color:#8a8a8f; font-size:14px;");
		empty->setAlignment(Qt::AlignHCenter);
		assetGrid_->addWidget(empty);
		assetGrid_->addStretch();
		return;
	}

	auto* row = new QHBoxLayout();
	row->setSpacing(14);
	int colCount = 0;
	for (usize i = 0; i < n; ++i) {
		const ai::Variation* var = session_->VariationAt(i);
		if (!var) continue;
		const std::vector<u8>& img = VariationImage(var->id);

		auto* card = new QFrame(assetGallery_);
		card->setStyleSheet("QFrame { border:none; }");
		auto* cv = new QVBoxLayout(card);
		cv->setContentsMargins(10, 10, 10, 10);
		cv->setSpacing(6);

		// Thumbnail at the variation's original pixel size (scaled down only if
		// it is larger than the gallery cell).
		auto* thumb = new QLabel(card);
		QPixmap pm = QPixmap::fromImage(
			QImage::fromData(img.data(), static_cast<int>(img.size())));
		if (!pm.isNull()) {
			const int maxW = 260, maxH = 200;
			if (pm.width() > maxW || pm.height() > maxH)
				pm = pm.scaled(maxW, maxH, Qt::KeepAspectRatio,
							   Qt::SmoothTransformation);
			thumb->setPixmap(pm);
		} else {
			thumb->setText("no preview");
			thumb->setStyleSheet("color:#8a8a8f; font-size:12px;");
		}
		thumb->setAlignment(Qt::AlignCenter);
		cv->addWidget(thumb, 0, Qt::AlignHCenter);

		QString proj = Qs(controller_.GetProject().description.name).trimmed();
		if (proj.isEmpty()) proj = QStringLiteral("Untitled");
		QString cap = QStringLiteral("%1-%2").arg(proj).arg(var->id);
		if (var->width > 0 && var->height > 0)
			cap += QStringLiteral("  (%1 x %2)")
					   .arg(var->width)
					   .arg(var->height);
		auto* caption = new QLabel(cap, card);
		caption->setStyleSheet("color:#202123; font-size:12px;");
		caption->setAlignment(Qt::AlignHCenter);
		cv->addWidget(caption);

		row->addWidget(card);
		if (++colCount >= 4) {
			assetGrid_->addLayout(row);
			row = new QHBoxLayout();
			row->setSpacing(14);
			colCount = 0;
		}
	}
	if (colCount > 0) assetGrid_->addLayout(row);
	assetGrid_->addStretch();
}

void MainWindow::OnAttachReference() {
	const QString file = QFileDialog::getOpenFileName(
		this, "Attach Plugin UI Reference", QString(),
		"Images (*.png *.jpg *.jpeg *.webp *.bmp)");
	if (file.isEmpty()) return;

	QFile f(file);
	if (!f.open(QIODevice::ReadOnly)) {
		SetStatus("Could not read the selected image");
		return;
	}
	const QByteArray bytes = f.readAll();
	f.close();
	if (bytes.isEmpty()) {
		SetStatus("The selected image is empty");
		return;
	}
	SetAttachment(std::vector<u8>(bytes.begin(), bytes.end()),
				  QFileInfo(file).fileName());
}

void MainWindow::SetAttachment(const std::vector<u8>& pngBytes,
							   const QString& label) {
	// Guard against empty / undecodable data: an invalid reference makes the
	// edit request fail locally (status 0) instead of reaching Fal.
	QImage img = pngBytes.empty()
					 ? QImage()
					 : QImage::fromData(pngBytes.data(),
										static_cast<int>(pngBytes.size()));
	if (img.isNull()) {
		SetStatus("Could not use that image as a reference");
		return;
	}
	// Downscale very large references before sending: a full-resolution
	// generated PNG becomes a multi-MB base64 body that the HTTP upload can
	// abort (status 0). A reference only needs to convey layout/colors, so cap
	// the longest edge and re-encode as PNG.
	const int kMaxRefEdge = 1280;
	const int longest = std::max(img.width(), img.height());
	std::vector<u8> sendBytes = pngBytes;
	if (longest > kMaxRefEdge) {
		img = img.scaledToWidth(
				  img.width() >= img.height() ? kMaxRefEdge
											  : std::max(1, kMaxRefEdge * img.width() / img.height()),
				  Qt::SmoothTransformation);
		if (img.height() > kMaxRefEdge)
			img = img.scaledToHeight(kMaxRefEdge, Qt::SmoothTransformation);
		QByteArray ba;
		QBuffer buf(&ba);
		buf.open(QIODevice::WriteOnly);
		img.save(&buf, "PNG");
		sendBytes.assign(ba.begin(), ba.end());
	}
	uploadedReferencePng_ = sendBytes;

	// Attaching a reference implies an edit: switch the model picker to the
	// matching edit variant of the current family when one is available.
	if (modelCombo_) {
		const QString cur = modelCombo_->currentData().toString();
		if (!cur.contains("/edit") && !cur.endsWith("/edit-image")) {
			const QString editId = cur + "/edit";
			for (int i = 0; i < modelCombo_->count(); ++i) {
				if (modelCombo_->itemData(i).toString() == editId) {
					modelCombo_->setCurrentIndex(i);
					break;
				}
			}
		}
	}
	if (attachHint_) {
		attachHint_->setText(QStringLiteral("\u2713 ") + label);
		attachHint_->setVisible(true);
	}
	if (attachPreview_) {
		QPixmap pm = QPixmap::fromImage(img);
		if (!pm.isNull())
			pm = pm.scaled(attachPreview_->size(), Qt::KeepAspectRatio,
						   Qt::SmoothTransformation);
		if (!pm.isNull()) {
			attachPreview_->setPixmap(pm);
			attachPreview_->setVisible(true);
			if (attachModule_)
				attachModule_->show();
			PositionAttachPreview();
		}
	}
	SetStatus("Reference attached - describe the changes and Generate");
}

void MainWindow::ClearAttachment() {
	uploadedReferencePng_.clear();
	if (attachHint_) {
		attachHint_->clear();
		attachHint_->setVisible(false);
	}
	if (attachPreview_) {
		attachPreview_->clear();
		attachPreview_->setVisible(false);
	}
	if (attachModule_)
		attachModule_->hide();
}

void MainWindow::OnGenerate() {
	const QString promptText = promptEdit_->text();
	if (promptText.isEmpty()) {
		SetStatus("Enter a prompt first");
		return;
	}
	// Not connected: the offline stub provider serves generation (demo mode).
	// Show the fractal-noise loading animation in the center while the (blocking)
	// generation runs, so the user sees the process has started.
	preview_->StartLoading(selectedRatioW(), selectedRatioH());
	SetStatus("Generating...");
	QApplication::processEvents();
	// Honor the chosen Plugin Ratio: the decoded image (and thus the decomposed
	// root panel + preview) takes the selected aspect ratio. For real
	// gpt-image-2 custom sizes the provider returns a PNG at this ratio too.
	pipeline_->SetDecoder(RatioDecoder(selectedRatioW(), selectedRatioH()));
	// Send the chosen preset/custom size to the model so the generated PNG is
	// produced at exactly these dimensions (not just resized locally).
	// The selected model decides text-to-image vs edit: the edit model needs the
	// current (selected) variation's PNG as a reference image.
	const String model = modelCombo_
							   ? modelCombo_->currentData().toString().toStdString()
							   : String("openai/gpt-image-2");
	const bool isEdit = model.Std().find("/edit") != std::string::npos;
	std::vector<u8> referencePng;
	if (!uploadedReferencePng_.empty()) {
		// A user-attached reference always wins: send it to the edit model.
		referencePng = uploadedReferencePng_;
	} else if (isEdit) {
		const ai::Variation* sel = session_->Selected();
		if (!sel) sel = session_->NumVariations() > 0
							? session_->VariationAt(session_->NumVariations() - 1)
							: nullptr;
		if (sel) referencePng = VariationImage(sel->id);
		if (referencePng.empty()) {
			SetStatus("Generate an image first before using the edit model");
			return;
		}
	}
	// Capture the generation inputs by value so the worker never touches UI
	// members after we re-enter the event loop below.
	const String genPrompt = String(promptText.toStdString());
	const int genW = static_cast<int>(selectedRatioW());
	const int genH = static_cast<int>(selectedRatioH());
	const int genPreset = selectedRatio_;
	const String genQuality =
		qualityCombo_ ? qualityCombo_->currentData().toString().toStdString()
					  : String();
	auto genFuture = std::async(
		std::launch::async, [this, genPrompt, model, genW, genH, genQuality,
							 referencePng, genPreset]() {
			return session_->Generate(genPrompt, model, genW, genH, genQuality,
									  referencePng, genPreset);
		});
	// Keep the main event loop running so the fractal-noise animation keeps
	// painting while the worker performs the (long) blocking generation.
	while (genFuture.wait_for(std::chrono::seconds(0)) !=
		   std::future_status::ready) {
		QApplication::processEvents(QEventLoop::AllEvents, 50);
		QThread::msleep(16);
	}
	auto id = genFuture.get();
	if (!id) {
		// Surface the real reason in the chat (not just the status bar) so a
		// failed generation never looks like "nothing happened".
		preview_->StopLoading();
		const QString err = QString::fromStdString(id.Error().Message().Std());
		chatLog_->append("? Generation failed: " + err);
		SetStatus("Generation failed: " + err);
		return;
	}
	hasGenerated_ = true;
	preview_->StopLoading();

	// Persist the library + PNGs first, then reload the on-disk images into the
	// side map so the freshly written "<Project>-<id>.png" is available to the
	// strip and center preview even when the provider left pngBytes empty.
	SaveSession();
	ReloadVariationImages();
	// Rebuild the carousel with the newest variation at the left.
	RebuildVariationList(true);
	// Show the freshly generated image in the center preview.
	RefreshDesigner();
	promptEdit_->clear();
	// The attached reference is consumed by this edit; reset the composer.
	ClearAttachment();
}

void MainWindow::UpdateSessionPath() {
	// Keep the .aigen library next to the project it belongs to. When a project
	// file is saved, key the library on the .aeproj file STEM (stable across
	// name edits) so the same library is found again on reopen - otherwise the
	// id counter would reset and new images would overwrite old ones. With no
	// saved project, fall back to a per-project file under the working directory
	// keyed by the project name.
	if (!projectPath_.Empty()) {
		QString stem = QString::fromUtf8(projectPath_.Stem().CStr()).trimmed();
		if (stem.isEmpty()) stem = QStringLiteral("Untitled");
		stem.replace(QRegularExpression(QStringLiteral("[^A-Za-z0-9._-]+")),
					 QStringLiteral("_"));
		sessionPath_ =
			Path(projectPath_.Parent()).Child(String(stem.toStdString() + ".aigen"));
		return;
	}
	const auto& desc = controller_.GetProject().description;
	QString name = Qs(desc.name).trimmed();
	if (name.isEmpty()) name = QStringLiteral("Untitled");
	name.replace(QRegularExpression(QStringLiteral("[^A-Za-z0-9._-]+")),
				 QStringLiteral("_"));
	const Path dir = File::CurrentWorkingDirectory().Value();
	sessionPath_ = dir.Child(String(name.toStdString() + ".aigen"));
}

void MainWindow::LoadSession() {
	// Backgrounds live on disk beside the project (independent of the .aigen
	// manifest), so always reload them for the current project.
	LoadBackgrounds();
	LoadElements();
	LoadCustomElements();
	if (sessionPath_.Empty() || !File::Exists(sessionPath_)) return;
	auto res = session_->Load(sessionPath_);
	if (res) {
		// The manifest no longer embeds full PNGs (that made it huge/slow); the
		// images live as files in "UI Generation/<Project>DesigneUi". Reload each
		// variation's full bytes from disk so the strip thumbnails and center
		// preview work after reopening a project.
		ReloadVariationImages();
		// A restored library means we have real variations to show: switch the
		// center out of the pre-generation concept placeholder and onto the
		// newest variation's image.
		if (session_->NumVariations() > 0) hasGenerated_ = true;
		// The carousel may not exist yet during construction; the caller
		// rebuilds it after the page is built.
		if (variationList_) RebuildVariationList(false);
	} else {
		SetStatus("Could not load variation history");
	}
}

void MainWindow::ReloadVariationImages() {
	// The session stores variations as const pointers, so we cannot mutate their
	// pngBytes in place. Instead, match each on-disk "<Project>-<id>.<ext>" file
	// back to its variation and stash the bytes in a side map keyed by id; the
	// strip/preview consult this map when a variation's own bytes are empty.
	loadedImages_.clear();
	const Path genDir = UiGenDir();
	if (genDir.Empty()) return;
	auto& desc = controller_.GetProject().description;
	QString name = Qs(desc.name).trimmed();
	if (name.isEmpty()) name = QStringLiteral("Untitled");
	name.replace(QRegularExpression(QStringLiteral("[^A-Za-z0-9._-]+")),
				 QStringLiteral("_"));
	const std::string stem = name.toStdString();
	for (usize i = 0; i < session_->NumVariations(); ++i) {
		const ai::Variation* var = session_->VariationAt(i);
		if (!var) continue;
		for (const char* ext : { "png", "jpg" }) {
			const std::string file = stem + "-" + std::to_string(var->id) +
									 "." + ext;
			const Path p = genDir.Child(String(file));
			if (!File::Exists(p)) continue;
			auto bytes = File::ReadAllBytes(p);
			if (bytes.HasValue() && !bytes.Value().empty()) {
				loadedImages_[var->id] = std::move(bytes.Value());
			}
			break;
		}
	}
}

const std::vector<u8>& MainWindow::VariationImage(u32 id) const {
	static const std::vector<u8> kEmpty;
	auto it = loadedImages_.find(id);
	if (it != loadedImages_.end()) return it->second;
	// Freshly generated variations still hold their bytes in memory (the side
	// map is only populated from disk on reopen).
	for (usize i = 0; i < session_->NumVariations(); ++i) {
		const ai::Variation* var = session_->VariationAt(i);
		if (var && var->id == id) return var->pngBytes;
	}
	return kEmpty;
}

void MainWindow::SaveSession() {
	if (sessionPath_.Empty()) return;
	auto res = session_->Save(sessionPath_);
	if (!res) SetStatus("Could not save variation history");

	// Also write every generated image as a real .png into the per-project
	// "UI Generation/<Project>DesigneUi" folder so the art is usable outside
	// the app (not only embedded in the .aigen library).
	const Path genDir = UiGenDir();
	if (genDir.Empty()) return;
	// Project name stem for the file names (same sanitizing as UiGenDir).
	auto& desc = controller_.GetProject().description;
	QString name = Qs(desc.name).trimmed();
	if (name.isEmpty()) name = QStringLiteral("Untitled");
	name.replace(QRegularExpression(QStringLiteral("[^A-Za-z0-9._-]+")),
				 QStringLiteral("_"));
	for (usize i = 0; i < session_->NumVariations(); ++i) {
		const ai::Variation* var = session_->VariationAt(i);
		if (!var || var->pngBytes.empty()) continue;
		// Name files "<Project>-<id>.<ext>". We request PNG from the models, but
		// detect the real format from the bytes so a JPEG (or other) result is
		// still saved with the correct extension.
		std::string ext = "png";
		const auto& b = var->pngBytes;
		if (b.size() >= 3 && b[0] == 0xFF && b[1] == 0xD8 && b[2] == 0xFF)
			ext = "jpg";
		else if (b.size() >= 8 && b[0] == 0x89 && b[1] == 'P' && b[2] == 'N' &&
				 b[3] == 'G')
			ext = "png";
		const std::string file = name.toStdString() + "-" +
								 std::to_string(var->id) + "." + ext;
		File::WriteAllBytes(genDir.Child(String(file)), var->pngBytes);
	}
}

Path MainWindow::UiGenDir() {
	// Base directory: beside the saved .aeproj when one exists, else the working
	// directory (mirrors UpdateSessionPath).
	Path base = !projectPath_.Empty()
					? projectPath_.Parent()
					: File::CurrentWorkingDirectory().Value();
	// Project name for the inner folder.
	auto& desc = controller_.GetProject().description;
	QString name = Qs(desc.name).trimmed();
	if (name.isEmpty()) name = QStringLiteral("Untitled");
	name.replace(QRegularExpression(QStringLiteral("[^A-Za-z0-9._-]+")),
				 QStringLiteral("_"));
	const Path genRoot = base.Child(String("UI Generation"));
	const Path inner = genRoot.Child(String(name.toStdString() + "DesigneUi"));
	if (!File::CreateDirectories(inner)) return Path();
	return inner;
}

Path MainWindow::UiBackgroundsDir() {
	// Sibling of "<Project>DesigneUi": "UI Generation/Ui Backgrounds".
	Path base = !projectPath_.Empty()
					? projectPath_.Parent()
					: File::CurrentWorkingDirectory().Value();
	const Path genRoot = base.Child(String("UI Generation"));
	const Path dir = genRoot.Child(String("Ui Backgrounds"));
	if (!File::CreateDirectories(dir)) return Path();
	return dir;
}

void MainWindow::LoadBackgrounds() {
	backgrounds_.clear();
	const Path dir = UiBackgroundsDir();
	if (dir.Empty()) return;
	auto& desc = controller_.GetProject().description;
	QString name = Qs(desc.name).trimmed();
	if (name.isEmpty()) name = QStringLiteral("Untitled");
	name.replace(QRegularExpression(QStringLiteral("[^A-Za-z0-9._-]+")),
				 QStringLiteral("_"));
	const std::string stem = name.toStdString();
	// Discover "<Project>-bg-<n>.<ext>" files, ordered by n ascending.
	std::vector<std::pair<int, Path>> found;
	int lastFoundN = 0;
	for (int n = 1; n < 100000; ++n) {
		bool any = false;
		for (const char* ext : { "png", "jpg" }) {
			const std::string file = stem + "-bg-" + std::to_string(n) + "." + ext;
			const Path p = dir.Child(String(file));
			if (!File::Exists(p)) continue;
			found.emplace_back(n, p);
			any = true;
			break;
		}
		if (any) {
			lastFoundN = n;
		} else if (n > lastFoundN + 4) {
			// Allow sparse ids but stop a little past the last known file.
			break;
		}
	}
	for (auto& kv : found) {
		auto bytes = File::ReadAllBytes(kv.second);
		if (bytes.HasValue() && !bytes.Value().empty())
			backgrounds_.push_back(std::move(bytes.Value()));
	}
	RefreshBackgrounds();
}

void MainWindow::LoadElements() {
	elements_.clear();
	const Path dir = UiElementsDir();
	if (dir.Empty()) return;
	auto& desc = controller_.GetProject().description;
	QString name = Qs(desc.name).trimmed();
	if (name.isEmpty()) name = QStringLiteral("Untitled");
	name.replace(QRegularExpression(QStringLiteral("[^A-Za-z0-9._-]+"))
				 , QStringLiteral("_"));
	const std::string stem = name.toStdString();
	// Discover "<Project>-el-<n>.<ext>" files, ordered by n ascending.
	std::vector<std::pair<int, Path>> found;
	int lastFoundN = 0;
	for (int n = 1; n < 100000; ++n) {
		bool any = false;
		for (const char* ext : { "png", "jpg" }) {
			const std::string file = stem + "-el-" + std::to_string(n) + "." + ext;
			const Path p = dir.Child(String(file));
			if (!File::Exists(p)) continue;
			found.emplace_back(n, p);
			any = true;
			break;
		}
		if (any) {
			lastFoundN = n;
		} else if (n > lastFoundN + 4) {
			// Allow sparse ids but stop a little past the last known file.
			break;
		}
	}
	for (auto& kv : found) {
		auto bytes = File::ReadAllBytes(kv.second);
		if (bytes.HasValue() && !bytes.Value().empty())
			elements_.push_back(std::move(bytes.Value()));
	}
	RefreshElements();
}

void MainWindow::SaveBackground(const std::vector<u8>& png) {
	const Path dir = UiBackgroundsDir();
	if (dir.Empty()) return;
	auto& desc = controller_.GetProject().description;
	QString name = Qs(desc.name).trimmed();
	if (name.isEmpty()) name = QStringLiteral("Untitled");
	name.replace(QRegularExpression(QStringLiteral("[^A-Za-z0-9._-]+")),
				 QStringLiteral("_"));
	std::string ext = "png";
	const auto& b = png;
	if (b.size() >= 3 && b[0] == 0xFF && b[1] == 0xD8 && b[2] == 0xFF)
		ext = "jpg";
	// Pick the next number from the files actually on disk (highest existing
	// number + 1), never from the in-memory count: numbering can have gaps
	// (e.g. no bg-1/bg-3), which made count-based numbering overwrite an
	// existing background. Never overwrite an existing file.
	const std::string stem = name.toStdString();
	auto bgPath = [&dir, &stem](int num, const char* e) {
		return dir.Child(String(stem + "-bg-" + std::to_string(num) + "." + e));
	};
	int maxN = 0;
	for (int num = 1; num < 100000; ++num) {
		if (File::Exists(bgPath(num, "png")) || File::Exists(bgPath(num, "jpg")))
			maxN = num;
		else if (num > maxN + 4)
			break;
	}
	int n = maxN + 1;
	while (File::Exists(bgPath(n, "png")) || File::Exists(bgPath(n, "jpg")))
		++n;
	const std::string file = stem + "-bg-" + std::to_string(n) + "." + ext;
	File::WriteAllBytes(dir.Child(String(file)), png);
}

Path MainWindow::UiElementsDir() {
	// Sibling of "<Project>DesigneUi": "UI Generation/Ui Elements".
	Path base = !projectPath_.Empty()
					? projectPath_.Parent()
					: File::CurrentWorkingDirectory().Value();
	const Path genRoot = base.Child(String("UI Generation"));
	const Path dir = genRoot.Child(String("Ui Elements"));
	if (!File::CreateDirectories(dir)) return Path();
	return dir;
}

void MainWindow::SaveElements(const std::vector<u8>& png) {
	const Path dir = UiElementsDir();
	if (dir.Empty()) return;
	auto& desc = controller_.GetProject().description;
	QString name = Qs(desc.name).trimmed();
	if (name.isEmpty()) name = QStringLiteral("Untitled");
	name.replace(QRegularExpression(QStringLiteral("[^A-Za-z0-9._-]+"))
				 , QStringLiteral("_"));
	std::string ext = "png";
	const auto& b = png;
	if (b.size() >= 3 && b[0] == 0xFF && b[1] == 0xD8 && b[2] == 0xFF)
		ext = "jpg";
	// Same never-overwrite disk numbering as SaveBackground (see there).
	const std::string stem = name.toStdString();
	auto elPath = [&dir, &stem](int num, const char* e) {
		return dir.Child(String(stem + "-el-" + std::to_string(num) + "." + e));
	};
	int maxN = 0;
	for (int num = 1; num < 100000; ++num) {
		if (File::Exists(elPath(num, "png")) || File::Exists(elPath(num, "jpg")))
			maxN = num;
		else if (num > maxN + 4)
			break;
	}
	int n = maxN + 1;
	while (File::Exists(elPath(n, "png")) || File::Exists(elPath(n, "jpg")))
		++n;
	const std::string file = stem + "-el-" + std::to_string(n) + "." + ext;
	File::WriteAllBytes(dir.Child(String(file)), png);
}

void MainWindow::RefreshBackgrounds() {
	if (!bgGrid_) return;
	ClearLayoutItems(bgGrid_);
	if (backgrounds_.empty()) {
		auto* empty = new QLabel("No backgrounds yet - hover a variation and "
								 "click Extract Background",
								 bgGallery_);
		empty->setStyleSheet("color:#8a8a8f; font-size:14px;");
		bgGrid_->addWidget(empty);
		bgGrid_->addStretch();
		return;
	}
	auto* row = new QHBoxLayout();
	row->setSpacing(14);
	int colCount = 0;
	for (const auto& img : backgrounds_) {
		auto* card = new QFrame(bgGallery_);
		card->setStyleSheet("QFrame { border:none; }");
		auto* cv = new QVBoxLayout(card);
		cv->setContentsMargins(10, 10, 10, 10);
		cv->setSpacing(6);

		auto* thumb = new QLabel(card);
		QPixmap pm = QPixmap::fromImage(
			QImage::fromData(img.data(), static_cast<int>(img.size())));
		if (!pm.isNull()) {
			const int maxW = 260, maxH = 200;
			if (pm.width() > maxW || pm.height() > maxH)
				pm = pm.scaled(maxW, maxH, Qt::KeepAspectRatio,
							   Qt::SmoothTransformation);
			thumb->setPixmap(pm);
		} else {
			thumb->setText("no preview");
			thumb->setStyleSheet("color:#8a8a8f; font-size:12px;");
		}
		thumb->setAlignment(Qt::AlignCenter);
		cv->addWidget(thumb, 0, Qt::AlignHCenter);

		QString proj = Qs(controller_.GetProject().description.name).trimmed();
		if (proj.isEmpty()) proj = QStringLiteral("Untitled");
		auto* caption = new QLabel(proj + "-bg", card);
		caption->setStyleSheet("color:#202123; font-size:12px;");
		caption->setAlignment(Qt::AlignHCenter);
		cv->addWidget(caption);

		row->addWidget(card);
		if (++colCount >= 4) {
			bgGrid_->addLayout(row);
			row = new QHBoxLayout();
			row->setSpacing(14);
			colCount = 0;
		}
	}
	if (colCount > 0) bgGrid_->addLayout(row);
	bgGrid_->addStretch();
}

void MainWindow::RefreshElements() {
	if (!elGrid_) return;
	ClearLayoutItems(elGrid_);
	if (elements_.empty()) {
		auto* empty = new QLabel("No UI elements yet - hover a variation and "
								 "click Extract Ui Elements",
								 elGallery_);
		empty->setStyleSheet("color:#8a8a8f; font-size:14px;");
		elGrid_->addWidget(empty);
		elGrid_->addStretch();
		return;
	}
	auto* row = new QHBoxLayout();
	row->setSpacing(14);
	int colCount = 0;
	for (const auto& img : elements_) {
		auto* card = new QFrame(elGallery_);
		card->setStyleSheet("QFrame { border:none; }");
		auto* cv = new QVBoxLayout(card);
		cv->setContentsMargins(10, 10, 10, 10);
		cv->setSpacing(6);

		auto* thumb = new QLabel(card);
		QPixmap pm = QPixmap::fromImage(
			QImage::fromData(img.data(), static_cast<int>(img.size())));
		if (!pm.isNull()) {
			const int maxW = 260, maxH = 200;
			if (pm.width() > maxW || pm.height() > maxH)
				pm = pm.scaled(maxW, maxH, Qt::KeepAspectRatio,
							   Qt::SmoothTransformation);
			thumb->setPixmap(pm);
		} else {
			thumb->setText("no preview");
			thumb->setStyleSheet("color:#8a8a8f; font-size:12px;");
		}
		thumb->setAlignment(Qt::AlignCenter);
		cv->addWidget(thumb, 0, Qt::AlignHCenter);

		QString proj = Qs(controller_.GetProject().description.name).trimmed();
		if (proj.isEmpty()) proj = QStringLiteral("Untitled");
		auto* caption = new QLabel(proj + "-el", card);
		caption->setStyleSheet("color:#202123; font-size:12px;");
		caption->setAlignment(Qt::AlignHCenter);
		cv->addWidget(caption);

		row->addWidget(card);
		if (++colCount >= 4) {
			elGrid_->addLayout(row);
			row = new QHBoxLayout();
			row->setSpacing(14);
			colCount = 0;
		}
	}
	if (colCount > 0) elGrid_->addLayout(row);
	elGrid_->addStretch();
}

Path MainWindow::CustomUiElementsDir() {
	// Sibling of "<Project>DesigneUi": "UI Generation/Custom Ui Elements".
	Path base = !projectPath_.Empty()
					? projectPath_.Parent()
					: File::CurrentWorkingDirectory().Value();
	const Path genRoot = base.Child(String("UI Generation"));
	const Path dir = genRoot.Child(String("Custom Ui Elements"));
	if (!File::CreateDirectories(dir)) return Path();
	return dir;
}

void MainWindow::LoadCustomElements() {
	customElements_.clear();
	const Path dir = CustomUiElementsDir();
	if (dir.Empty()) return;
	auto entries = File::ListDirectory(dir);
	if (!entries.HasValue()) {
		RefreshCustomElements();
		return;
	}
	auto isImageExt = [](const QString& ext) {
		const QString e = ext.toLower();
		return e == QStringLiteral(".png") || e == QStringLiteral(".jpg") ||
			   e == QStringLiteral(".jpeg") || e == QStringLiteral(".webp");
	};
	for (const Path& p : entries.Value()) {
		if (File::IsDirectory(p)) {
			// PNG sequence subfolder: read its sequence.json manifest.
			CustomElement el;
			el.isSequence = true;
			el.path = p;
			el.fps = 24;
			el.name = Qs(p.Filename());
			QString firstFrame;
			const Path manifest = p.Child(String("sequence.json"));
			if (File::Exists(manifest)) {
				if (auto bytes = File::ReadAllBytes(manifest);
					bytes.HasValue() && !bytes.Value().empty()) {
					const QJsonDocument doc = QJsonDocument::fromJson(
						QByteArray(reinterpret_cast<const char*>(
								   bytes.Value().data()),
								   static_cast<int>(bytes.Value().size())));
					const QJsonObject obj = doc.object();
					if (!obj.isEmpty()) {
						el.name = obj.value("name").toString(el.name);
						el.fps = obj.value("fps").toInt(24);
						const QJsonArray frames = obj.value("frames").toArray();
						el.frameCount = frames.size();
						if (!frames.isEmpty())
							firstFrame = frames.first().toString();
					}
				}
			}
			if (firstFrame.isEmpty()) {
				// Fallback: first image file in the folder (sorted).
				if (auto sub = File::ListDirectory(p); sub.HasValue()) {
					QStringList names;
					for (const Path& fp : sub.Value()) {
						if (File::IsDirectory(fp)) continue;
						if (isImageExt(Qs(fp.Extension())))
							names << Qs(fp.Filename());
					}
					names.sort();
					if (!names.isEmpty()) firstFrame = names.first();
					el.frameCount = qMax(1, static_cast<int>(names.size()));
				}
			}
			if (!firstFrame.isEmpty()) {
				if (auto fb = File::ReadAllBytes(
						p.Child(String(firstFrame.toStdString())));
					fb.HasValue() && !fb.Value().empty())
					el.thumbPng = std::move(fb.Value());
			}
			if (el.frameCount < 1) el.frameCount = 1;
			customElements_.push_back(std::move(el));
		} else {
			if (!isImageExt(Qs(p.Extension()))) continue;
			CustomElement el;
			el.name = Qs(p.Stem());
			el.path = p;
			el.frameCount = 1;
			if (auto bytes = File::ReadAllBytes(p);
				bytes.HasValue() && !bytes.Value().empty())
				el.thumbPng = std::move(bytes.Value());
			customElements_.push_back(std::move(el));
		}
	}
	std::sort(customElements_.begin(), customElements_.end(),
			  [](const CustomElement& a, const CustomElement& b) {
				  return a.name.toLower() < b.name.toLower();
			  });
	RefreshCustomElements();
}

void MainWindow::RefreshCustomElements() {
	if (!cuGrid_) return;
	ClearLayoutItems(cuGrid_);
	// Big centered "+" upload button with an "Upload" caption below it.
	auto makeUploadWidget = [this]() {
		auto* wrap = new QWidget(cuGallery_);
		auto* wl = new QVBoxLayout(wrap);
		wl->setContentsMargins(0, 0, 0, 0);
		wl->setSpacing(8);
		auto* plus = new QPushButton(wrap);
		plus->setFixedSize(72, 72);
		plus->setIcon(MakePlusIcon(72, QColor("#555555"), QColor("#ffffff")));
		plus->setIconSize(QSize(72, 72));
		plus->setCursor(Qt::PointingHandCursor);
		plus->setStyleSheet(
			"QPushButton { background:#e8e8e8; border:none; padding:0px;"
			" border-radius:36px; }"
			"QPushButton:hover { background:#e6e2df; }");
		wl->addWidget(plus, 0, Qt::AlignHCenter);
		auto* label = new QLabel("Upload", wrap);
		label->setStyleSheet("color:#202123; font-size:13px; font-weight:700;");
		label->setAlignment(Qt::AlignCenter);
		wl->addWidget(label);
		connect(plus, &QPushButton::clicked, this,
				[this] { OnUploadCustomElements(); });
		return wrap;
	};
	if (customElements_.empty()) {
		// Empty block: fixed 666px tall area with the upload button centered.
		cuGallery_->setFixedHeight(666);
		cuGrid_->addStretch();
		cuGrid_->addWidget(makeUploadWidget(), 0, Qt::AlignHCenter);
		cuGrid_->addStretch();
		return;
	}
	cuGallery_->setFixedHeight(QWIDGETSIZE_MAX);
	auto* row = new QHBoxLayout();
	row->setSpacing(14);
	int colCount = 0;
	for (const auto& el : customElements_) {
		auto* card = new QFrame(cuGallery_);
		card->setStyleSheet("QFrame { border:none; }");
		auto* cv = new QVBoxLayout(card);
		cv->setContentsMargins(10, 10, 10, 10);
		cv->setSpacing(6);

		// Close (x) button at the card's top-right corner: deletes this
		// asset (single file, or the whole sequence folder) from disk.
		{
			auto* topRow = new QHBoxLayout();
			topRow->setContentsMargins(0, 0, 0, 0);
			topRow->setSpacing(0);
			topRow->addStretch();
			auto* closeBtn = new QPushButton(QStringLiteral("\u00D7"), card);
			closeBtn->setFixedSize(24, 24);
			closeBtn->setCursor(Qt::PointingHandCursor);
			closeBtn->setToolTip("Delete this custom UI element");
			closeBtn->setStyleSheet(
				"QPushButton { background:transparent; color:#8a8a8f; border:none;"
				" border-radius:12px; font-size:17px; font-weight:700; padding:0px; }"
				"QPushButton:hover { background:#fdecea; color:#a4262c; }");
			const Path elPath = el.path;
			const QString elName = el.name;
			const bool isSeq = el.isSequence;
			connect(closeBtn, &QPushButton::clicked, this,
					[this, elPath, elName, isSeq] {
						auto res = isSeq ? File::RemoveAll(elPath)
										 : File::Remove(elPath);
						if (!res) {
							SetStatus("Could not delete '" + elName +
									  "': " + Qs(res.Error().Message()));
							return;
						}
						LoadCustomElements();
						SetStatus(QString("Deleted custom UI element '%1'")
									  .arg(elName));
					});
			topRow->addWidget(closeBtn);
			cv->addLayout(topRow);
		}

		auto* thumb = new QLabel(card);
		QPixmap pm = QPixmap::fromImage(QImage::fromData(
			el.thumbPng.data(), static_cast<int>(el.thumbPng.size())));
		if (!pm.isNull()) {
			const int maxW = 260, maxH = 200;
			if (pm.width() > maxW || pm.height() > maxH)
				pm = pm.scaled(maxW, maxH, Qt::KeepAspectRatio,
							   Qt::SmoothTransformation);
			thumb->setPixmap(pm);
		} else {
			thumb->setText("no preview");
			thumb->setStyleSheet("color:#8a8a8f; font-size:12px;");
		}
		thumb->setAlignment(Qt::AlignCenter);
		cv->addWidget(thumb, 0, Qt::AlignHCenter);

		auto* caption = new QLabel(el.name, card);
		caption->setStyleSheet("color:#202123; font-size:12px;");
		caption->setAlignment(Qt::AlignHCenter);
		cv->addWidget(caption);

		if (el.isSequence) {
			auto* badge = new QLabel(
				QStringLiteral("PNG SEQUENCE \u2022 %1 frames @%2fps")
					.arg(el.frameCount)
					.arg(el.fps),
				card);
			badge->setStyleSheet(
				"color:#0e8e6d; font-size:10px; font-weight:700;");
			badge->setAlignment(Qt::AlignCenter);
			cv->addWidget(badge);
		}

		row->addWidget(card);
		if (++colCount >= 4) {
			cuGrid_->addLayout(row);
			row = new QHBoxLayout();
			row->setSpacing(14);
			colCount = 0;
		}
	}
	if (colCount > 0) cuGrid_->addLayout(row);
	// Upload button trails the existing content, shifting down as assets grow.
	cuGrid_->addWidget(makeUploadWidget(), 0, Qt::AlignHCenter);
	cuGrid_->addStretch();
}

void MainWindow::OnUploadCustomElements() {
	QDialog dlg(this);
	dlg.setWindowTitle("Upload Custom UI Elements");
	dlg.setMinimumSize(480, 400);
	auto* layout = new QVBoxLayout(&dlg);

	auto* hint = new QLabel(
		"Select PNG/JPEG/WebP images. For a PNG Sequence, select all frames "
		"and check the box - they are imported as one animated element.",
		&dlg);
	hint->setWordWrap(true);
	hint->setStyleSheet("color:#6e6e6e; font-size:11px;");
	layout->addWidget(hint);

	auto* seqCheck = new QCheckBox("PNG Sequence", &dlg);
	layout->addWidget(seqCheck);

	auto* fpsRow = new QHBoxLayout();
	auto* fpsLabel = new QLabel("FPS:", &dlg);
	auto* fpsSpin = new QSpinBox(&dlg);
	fpsSpin->setRange(1, 240);
	fpsSpin->setValue(24);
	fpsSpin->setEnabled(false);
	fpsLabel->setEnabled(false);
	fpsRow->addWidget(fpsLabel);
	fpsRow->addWidget(fpsSpin);
	fpsRow->addStretch();
	layout->addLayout(fpsRow);
	connect(seqCheck, &QCheckBox::toggled, this,
			[fpsSpin, fpsLabel](bool on) {
				fpsSpin->setEnabled(on);
				fpsLabel->setEnabled(on);
			});

	auto* list = new QListWidget(&dlg);
	list->setMinimumHeight(140);
	layout->addWidget(list);

	auto* chooseBtn = new QPushButton("Choose Files...", &dlg);
	layout->addWidget(chooseBtn);

	auto* btnRow = new QHBoxLayout();
	btnRow->addStretch();
	auto* cancelBtn = new QPushButton("Cancel", &dlg);
	auto* addBtn = new QPushButton("Add", &dlg);
	addBtn->setDefault(true);
	addBtn->setEnabled(false);
	btnRow->addWidget(cancelBtn);
	btnRow->addWidget(addBtn);
	layout->addLayout(btnRow);

	QStringList paths;
	connect(chooseBtn, &QPushButton::clicked, this, [&] {
		const QStringList picked = QFileDialog::getOpenFileNames(
			this, "Choose UI Element Images", QString(),
			"Images (*.png *.jpg *.jpeg *.webp)");
		if (picked.isEmpty()) return;
		paths = picked;
		list->clear();
		for (const QString& p : paths)
			list->addItem(QFileInfo(p).fileName());
		addBtn->setEnabled(true);
	});
	connect(cancelBtn, &QPushButton::clicked, &dlg, &QDialog::reject);
	connect(addBtn, &QPushButton::clicked, &dlg, &QDialog::accept);

	if (dlg.exec() != QDialog::Accepted || paths.isEmpty()) return;

	const Path dir = CustomUiElementsDir();
	if (dir.Empty()) {
		SetStatus("Could not open the Custom Ui Elements folder");
		return;
	}
	auto sanitize = [](QString s) {
		s.replace(QRegularExpression(QStringLiteral("[^A-Za-z0-9._-]+"))
				  , QStringLiteral("_"));
		return s;
	};
	// First free destination path for fileName inside folder (never overwrite).
	auto dedupePath = [](const Path& folder, const QString& fileName) {
		const QFileInfo fi(fileName);
		QString candidate = fileName;
		int n = 2;
		while (File::Exists(folder.Child(String(candidate.toStdString())))) {
			candidate = fi.completeBaseName() + QStringLiteral("_") +
						QString::number(n++) +
						(fi.suffix().isEmpty()
							 ? QString()
							 : QStringLiteral(".") + fi.suffix());
		}
		return folder.Child(String(candidate.toStdString()));
	};

	if (seqCheck->isChecked() && paths.size() > 1) {
		// Frame-aware sort: common prefix, numeric frame number, extension.
		struct FrameKey {
			QString base;
			qint64 num = 0;
			QString ext;
			QString path;
		};
		auto frameKey = [](const QString& p) {
			const QFileInfo fi(p);
			const QString stem = fi.completeBaseName();
			int split = static_cast<int>(stem.size());
			while (split > 0 && stem[split - 1].isDigit()) --split;
			FrameKey k;
			k.base = stem.left(split);
			k.num = (split < stem.size()) ? stem.mid(split).toLongLong() : 0;
			k.ext = fi.suffix();
			k.path = p;
			return k;
		};
		std::vector<FrameKey> frames;
		for (const QString& p : paths) frames.push_back(frameKey(p));
		std::sort(frames.begin(), frames.end(),
				  [](const FrameKey& a, const FrameKey& b) {
					  if (a.base != b.base)
						  return a.base.toLower() < b.base.toLower();
					  if (a.num != b.num) return a.num < b.num;
					  return a.ext.toLower() < b.ext.toLower();
				  });
		// Display name: first frame base with trailing separators trimmed.
		QString seqName = frames.front().base;
		while (!seqName.isEmpty() &&
			   (seqName.endsWith('_') || seqName.endsWith('-') ||
				seqName.endsWith(' ')))
			seqName.chop(1);
		if (seqName.isEmpty())
			seqName = QFileInfo(frames.front().path).completeBaseName();
		seqName = sanitize(seqName);
		Path seqDir = dir.Child(String(seqName.toStdString()));
		int suffixN = 2;
		while (File::Exists(seqDir)) {
			seqDir = dir.Child(
				String((seqName + "_" + QString::number(suffixN++)).toStdString()));
		}
		if (!File::CreateDirectories(seqDir)) {
			SetStatus("Could not create the sequence folder");
			return;
		}
		QStringList frameNames;
		for (const FrameKey& f : frames) {
			const QString fn = sanitize(QFileInfo(f.path).fileName());
			const Path dst = dedupePath(seqDir, fn);
			if (QFile::copy(f.path, Qs(dst.Native())))
				frameNames << Qs(dst.Filename());
		}
		if (frameNames.isEmpty()) {
			SetStatus("Could not copy sequence frames");
			return;
		}
		QJsonObject obj;
		obj["name"] = seqName;
		obj["fps"] = fpsSpin->value();
		QJsonArray arr;
		for (const QString& fn : frameNames) arr.append(fn);
		obj["frames"] = arr;
		const QImage firstImg(frames.front().path);
		obj["width"] = firstImg.width();
		obj["height"] = firstImg.height();
		const QByteArray json = QJsonDocument(obj).toJson(QJsonDocument::Indented);
		File::WriteAllBytes(seqDir.Child(String("sequence.json")),
							std::vector<u8>(json.constData(),
										  json.constData() + json.size()));
		LoadCustomElements();
		SetStatus(QString("PNG Sequence '%1' added (%2 frames @%3fps)")
					  .arg(seqName)
					  .arg(frameNames.size())
					  .arg(fpsSpin->value()));
		return;
	}

	int added = 0;
	for (const QString& p : paths) {
		const QString fn = sanitize(QFileInfo(p).fileName());
		const Path dst = dedupePath(dir, fn);
		if (QFile::copy(p, Qs(dst.Native()))) ++added;
	}
	LoadCustomElements();
	SetStatus(QString("Added %1 custom UI element(s)").arg(added));
}

void MainWindow::OnExtractBackground(int row) {
	if (!providerConnected_) {
		SetStatus("Fal.ai key not connected - connect on the AI Provider page to extract");
		return;
	}
	// Check that the currently selected model is an edit model.
	const QString selectedModel = modelCombo_
		? modelCombo_->currentData().toString()
		: QString();
	if (!selectedModel.contains("/edit", Qt::CaseInsensitive)) {
		// Show a green popup message asking the user to choose an edit model.
		QMessageBox msgBox(this);
		msgBox.setWindowTitle("Edit Model Required");
		msgBox.setText("Please Choose one of Edit Models in Model Picker");
		msgBox.setIcon(QMessageBox::Information);
		msgBox.setStandardButtons(QMessageBox::Ok);
		msgBox.exec();
		return;
	}

	const ai::Variation* var = session_->VariationAt(row);
	if (!var) return;

	// Nano Banana 3 variations only exist at fixed 1K ratio sizes, and only a
	// nano edit model can reproduce those exact sizes (and vice versa: a nano
	// model would snap a non-nano variation to a different size). Restrict
	// extraction to the matching model family so every extracted background
	// has exactly the same size as its source variation.
	const bool varNano = var->model.StartsWith("google/nano-banana-3") ||
						 var->ratioPreset >= kNanoIdOffset;
	if (varNano != nanoMode_) {
		QMessageBox msgBox(this);
		msgBox.setWindowTitle("Matching Model Required");
		msgBox.setText(varNano
						   ? QStringLiteral("This variation was generated with Nano Banana 3, which only produces fixed sizes. To extract a background at the exact same size, please select 'nano-banana-3 (edit)' in the Model Picker.")
						   : QStringLiteral("This variation was not generated with Nano Banana 3, so a Nano Banana model cannot reproduce its exact size. Please select a non-Nano edit model in the Model Picker."));
		msgBox.setIcon(QMessageBox::Information);
		msgBox.setStandardButtons(QMessageBox::Ok);
		msgBox.exec();
		return;
	}

	// 8-second throttle between extractions.
	const auto now = std::chrono::steady_clock::now();
	if (lastExtractTime_ != std::chrono::steady_clock::time_point{} &&
		std::chrono::duration_cast<std::chrono::milliseconds>(now -
															   lastExtractTime_)
				.count() < 8000) {
		SetStatus("Please wait a few seconds before extracting another background");
		return;
	}
	lastExtractTime_ = now;

	const std::vector<u8> ref = VariationImage(var->id);
	if (ref.empty()) {
		SetStatus("That variation has no image to extract from");
		return;
	}

	// Use the currently selected model from the picker.
	const String model = String(selectedModel.toStdString());
	// Background-extraction prompt history (kept for reference/rollback):
	// v1 (original): worked well in general and preserved panel structure,
	// but its "keep knob tick rings" instruction made models convert knob
	// value arcs into invented dashed tick rings:
	// "Reconstruct this image as a clean, empty plugin front-panel background
	// ONLY. Completely remove and erase every functional and interactive
	// control: all knobs, rotary dials, faders, sliders, buttons, switches,
	// LEDs, meters, and every knob cap and pointer. Also remove ALL text,
	// fonts, labels, titles, numbers, values, logos, icons, gain lines,
	// waveforms and visual EQ curves. The result must contain NO controls and
	// NO text of any kind. Keep ONLY the static background plate: base color,
	// gradients, texture, panel outlines and frames. Keep decorative
	// non-interactive markings that are part of the panel itself, such as
	// slider slot tracks, tick marks, knob tick rings, dial markings, scale
	// dots, graduations and radial scales. Do NOT add any new dots, controls,
	// icons or text that are not already in the original. Preserve the exact
	// layout, colors and dimensions of the original background."
	// v2 (strict scale-aware): fixed the invented rings, but its strict
	// remove-everything wording over-flattened the panel (top bars, display
	// recesses and meter scales were deleted; value-arc ghosts remained):
	// "Reconstruct this image as a clean, empty plugin front-panel background
	// ONLY. Completely remove and erase every functional and interactive
	// control: all knobs, rotary dials, faders, sliders, buttons, switches,
	// LEDs, meters, and every knob cap and pointer. Also remove ALL text,
	// fonts, labels, titles, numbers, values, logos, icons, gain lines,
	// waveforms and visual EQ curves. The result must contain NO controls and
	// NO text of any kind. Keep ONLY the static background plate: base color,
	// gradients, texture, panel outlines and frames. Keep ONLY static printed
	// panel markings that are already in the original and are independent of
	// any control's current value: for example meter scales, slider slot
	// tracks, and printed knob scales - a complete, evenly spaced ring or arc
	// of identical dots, dashes or tick marks around a knob, or a thin printed
	// arc line with a fixed tick, drawn flat on the panel surface. Preserve
	// such printed scales exactly as they are (same position, size, spacing
	// and style - dots stay dots, dashes stay dashes); remove only their
	// numbers and text labels. REMOVE every knob's colored value/indicator
	// arc - the single continuous glowing or colored segment attached to the
	// knob whose length or endpoint shows its current setting. Do NOT turn a
	// value arc into tick marks, and do NOT invent, complete or add any dots,
	// dashes, tick rings or scales around a knob that does not already have a
	// printed scale in the original - leave that area as plain empty panel.
	// If a circular marking is a single continuous segment, treat it as a
	// value arc and remove it. Do NOT add any new dots, controls, icons or
	// text that are not already in the original. Preserve the exact layout,
	// colors and dimensions of the original background."
	// v3 (universal, active): keep the panel exactly, only empty the controls.
	const String genPrompt = String(
		"Recreate this exact plugin panel as a clean, empty background plate. "
		"Keep the panel itself exactly as it is - every fixed shape, plate, bar, "
		"frame, section, recess, slot, track and printed marking stays in the "
		"same place, size and style, only emptied of content. Remove only the "
		"interactive controls and everything that shows their current state: all "
		"knobs, dials, faders, sliders, buttons, switches and toggles, their caps "
		"and pointers, all value/indicator arcs (the single colored segment "
		"around a knob showing its current setting - remove it completely, "
		"leaving plain panel with no arc, outline or ring), all LED and meter "
		"level fills, all displayed values, and all dynamic graphics such as EQ "
		"curves, waveforms and spectrum displays. Remove all text, numbers, "
		"labels, titles, logos and icons wherever they appear, including inside "
		"bars and displays - but keep the underlying empty plates, bars and "
		"display recesses themselves. Printed static scales that are part of the "
		"panel (meter tick scales, slider slot tracks, and printed knob scales - "
		"a complete evenly spaced ring/arc of identical dots, dashes or ticks, or "
		"a thin printed arc line with a fixed tick, drawn flat on the panel) stay "
		"exactly as they are; remove only their numbers. Do not invent, complete "
		"or add any dots, dashes, tick rings, scales or outlines around controls "
		"that do not already have a printed scale in the original. Do not "
		"flatten, merge or redesign panel areas, and do not leave ghost outlines "
		"of removed controls. Preserve the exact layout, colors, gradients, "
		"textures and dimensions of the original panel.");
	// Match the SOURCE variation's actual created size, not the current preset
	// (which may be a different orientation). The PNG's real pixel size is the
	// ground truth: the stored width/height are the REQUESTED dims, which can
	// differ from what the model returned (nano-banana snaps to its nearest
	// allowed ratio, and legacy variations predate the true-size presets).
	// Fall back to the stored dims, then to the active preset, only if the
	// image cannot be decoded.
	int genW = 0;
	int genH = 0;
	{
		QImage dim = QImage::fromData(ref.data(), static_cast<int>(ref.size()));
		if (!dim.isNull()) {
			genW = dim.width();
			genH = dim.height();
		}
	}
	if (genW <= 0 || genH <= 0) {
		genW = var->width;
		genH = var->height;
	}
	if (genW <= 0 || genH <= 0) {
		genW = static_cast<int>(selectedRatioW());
		genH = static_cast<int>(selectedRatioH());
	}
	const String genQuality =
		qualityCombo_ ? qualityCombo_->currentData().toString().toStdString()
					  : String();

	preview_->StartLoading(genW, genH);
	SetStatus("Extracting background...");
	QApplication::processEvents();

	auto fut = std::async(std::launch::async,
						  [this, genPrompt, model, genW, genH, genQuality,
						   ref]() {
							  ai::GenerationRequest req;
							  req.prompt = genPrompt;
							  req.model = model;
							  req.transparent = true;
							  req.referencePng = ref;
							  req.width = genW;
							  req.height = genH;
							  req.quality = genQuality;
							  return pipeline_->GenerateUi(req);
						  });
	while (fut.wait_for(std::chrono::seconds(0)) !=
		   std::future_status::ready) {
		QApplication::processEvents(QEventLoop::AllEvents, 50);
		QThread::msleep(16);
	}
	auto res = fut.get();
	preview_->StopLoading();
	if (!res) {
		SetStatus("Background extraction failed: " +
				  QString::fromStdString(res.Error().Message().Std()));
		return;
	}
	backgrounds_.push_back(res.Value().pngBytes);
	SaveBackground(res.Value().pngBytes);
	RefreshBackgrounds();
	// Show the freshly extracted background in the center preview (without
	// adding it to the variations carousel).
	preview_->SetImage(res.Value().pngBytes);
	SetStatus("Background added to Assets > UI Backgrounds");
}

void MainWindow::OnExtractElements(int row) {
	if (!providerConnected_) {
		SetStatus("Fal.ai key not connected - connect on the AI Provider page to extract");
		return;
	}
	// Check that the currently selected model is an edit model.
	const QString selectedModel = modelCombo_
		? modelCombo_->currentData().toString()
		: QString();
	if (!selectedModel.contains("/edit", Qt::CaseInsensitive)) {
		QMessageBox msgBox(this);
		msgBox.setWindowTitle("Edit Model Required");
		msgBox.setText("Please Choose one of Edit Models in Model Picker");
		msgBox.setIcon(QMessageBox::Information);
		msgBox.setStandardButtons(QMessageBox::Ok);
		msgBox.exec();
		return;
	}

	const ai::Variation* var = session_->VariationAt(row);
	if (!var) return;

	// Same model-family restriction as background extraction: only the
	// matching family can reproduce the variation's exact size.
	const bool varNano = var->model.StartsWith("google/nano-banana-3") ||
						 var->ratioPreset >= kNanoIdOffset;
	if (varNano != nanoMode_) {
		QMessageBox msgBox(this);
		msgBox.setWindowTitle("Matching Model Required");
		msgBox.setText(varNano
						   ? QStringLiteral("This variation was generated with Nano Banana 3, which only produces fixed sizes. To extract its UI elements at the exact same size, please select 'nano-banana-3 (edit)' in the Model Picker.")
						   : QStringLiteral("This variation was not generated with Nano Banana 3, so a Nano Banana model cannot reproduce its exact size. Please select a non-Nano edit model in the Model Picker."));
		msgBox.setIcon(QMessageBox::Information);
		msgBox.setStandardButtons(QMessageBox::Ok);
		msgBox.exec();
		return;
	}

	// UI elements need true transparent output; only gpt-image-2 and
	// nano-banana-3 edit endpoints support it (Flux has no such parameter).
	const bool supportsTransparent =
		selectedModel.startsWith("openai/gpt-image-2") ||
		selectedModel.startsWith("google/nano-banana-3");
	if (!supportsTransparent) {
		QMessageBox msgBox(this);
		msgBox.setWindowTitle("Transparent Output Required");
		msgBox.setText("Extract UI Elements needs a model with transparent PNG output. Please select 'gpt-image-2 (edit)' or 'nano-banana-3 (edit)' in the Model Picker.");
		msgBox.setIcon(QMessageBox::Information);
		msgBox.setStandardButtons(QMessageBox::Ok);
		msgBox.exec();
		return;
	}

	// 8-second throttle between extractions.
	const auto now = std::chrono::steady_clock::now();
	if (lastElementsTime_ != std::chrono::steady_clock::time_point{} &&
		std::chrono::duration_cast<std::chrono::milliseconds>(now -
														   lastElementsTime_)
				.count() < 8000) {
		SetStatus("Please wait a few seconds before extracting another set of UI elements");
		return;
	}
	lastElementsTime_ = now;

	const std::vector<u8> ref = VariationImage(var->id);
	if (ref.empty()) {
		SetStatus("That variation has no image to extract from");
		return;
	}

	const String model = String(selectedModel.toStdString());
	// Mirror of the background prompt: keep only the functional elements,
	// cut out in place onto transparency (printed panel markings stay on the
	// background layer, value arcs stay with the elements).
	const String genPrompt = String(
		"Cut out only the functional UI elements from this plugin panel and "
		"place them on a fully transparent background (true alpha channel - "
		"not white, black, checkerboard or any painted background). Keep "
		"every element exactly as it is, in the same position, size, "
		"orientation and appearance as in the original - do not move, "
		"resize, rotate, redraw or reinterpret anything - so this layer "
		"aligns pixel-perfectly over the original panel. Keep only the "
		"interactive controls and everything that shows their current "
		"state: all knobs and dials with their caps, pointers and colored "
		"value/indicator arcs, all fader and slider handles, all buttons, "
		"switches and toggles, all lit LEDs and indicator lights, all meter "
		"faces, needles and level fills, and all dynamic display graphics "
		"such as EQ curves, waveforms and spectrum displays. Remove "
		"everything else completely: the entire panel background with all "
		"plates, bars, frames, sections, recesses, slots, tracks, printed "
		"scales, tick marks, screws, decorative lines and cast shadows. "
		"Remove all text, numbers, labels, titles, logos and icons wherever "
		"they appear, including printed scale numbers, displayed values and "
		"text on buttons. Do not add any new elements, markings or "
		"outlines, and do not leave ghost outlines of removed parts. "
		"Preserve each element's exact colors, shading and highlights. The "
		"result must contain only the functional elements, floating on "
		"transparency, in their original positions.");
	// Match the SOURCE variation's actual created size (same rule as
	// background extraction): actual PNG pixels first, then stored dims,
	// then the active preset only as a last resort.
	int genW = 0;
	int genH = 0;
	{
		QImage dim = QImage::fromData(ref.data(), static_cast<int>(ref.size()));
		if (!dim.isNull()) {
			genW = dim.width();
			genH = dim.height();
		}
	}
	if (genW <= 0 || genH <= 0) {
		genW = var->width;
		genH = var->height;
	}
	if (genW <= 0 || genH <= 0) {
		genW = static_cast<int>(selectedRatioW());
		genH = static_cast<int>(selectedRatioH());
	}
	const String genQuality =
		qualityCombo_ ? qualityCombo_->currentData().toString().toStdString()
					  : String();

	preview_->StartLoading(genW, genH);
	SetStatus("Extracting UI elements...");
	QApplication::processEvents();

	auto fut = std::async(std::launch::async,
						  [this, genPrompt, model, genW, genH, genQuality,
						   ref]() {
							  ai::GenerationRequest req;
							  req.prompt = genPrompt;
							  req.model = model;
							  req.transparent = true;
							  req.transparentBackground = true;
							  req.referencePng = ref;
							  req.width = genW;
							  req.height = genH;
							  req.quality = genQuality;
							  return pipeline_->GenerateUi(req);
						  });
	while (fut.wait_for(std::chrono::seconds(0)) !=
		   std::future_status::ready) {
		QApplication::processEvents(QEventLoop::AllEvents, 50);
		QThread::msleep(16);
	}
	auto res = fut.get();
	preview_->StopLoading();
	if (!res) {
		SetStatus("UI elements extraction failed: " +
				  QString::fromStdString(res.Error().Message().Std()));
		return;
	}
	elements_.push_back(res.Value().pngBytes);
	SaveElements(res.Value().pngBytes);
	RefreshElements();
	// Show the freshly extracted elements in the center preview (without
	// adding them to the variations carousel).
	preview_->SetImage(res.Value().pngBytes);
	SetStatus("UI Elements added to Assets > UI Elements");
}

void MainWindow::RebuildVariationList(bool selectNewest) {
	if (!variationList_ || !slotRow_) return;
	// The QListWidget is retained only as a controller hook; the visible strip is
	// a plain row of child widgets so no viewport background can appear.
	variationList_->clear();
	while (QLayoutItem* item = slotRow_->takeAt(0)) {
		if (QWidget* w = item->widget()) w->deleteLater();
		delete item;
	}

	// Newest variation leftmost; older ones shift right.
	const usize n = session_->NumVariations();
	for (usize i = n; i-- > 0;) {
		const ai::Variation* var = session_->VariationAt(i);
		if (!var) continue;

		// Prefer the size the user actually requested for this generation; for
		// legacy variations that predate stored dimensions, recover the real
		// pixel size from the PNG itself (not the decomposer's panel size, which
		// can differ from the generated image).
		f32 vw = var->width > 0 ? static_cast<f32>(var->width) : 0.0f;
		f32 vh = var->height > 0 ? static_cast<f32>(var->height) : 0.0f;
		const std::vector<u8>& img = VariationImage(var->id);
		// Skip blank variations (e.g. created by the offline stub provider
		// before a key was connected): no decodable image, no card.
		if (img.empty() ||
			QImage::fromData(img.data(), static_cast<int>(img.size())).isNull())
			continue;
		if (vw <= 0.0f || vh <= 0.0f) {
			QImage dim = QImage::fromData(img.data(),
								  static_cast<int>(img.size()));
			if (!dim.isNull()) {
				vw = static_cast<f32>(dim.width());
				vh = static_cast<f32>(dim.height());
			}
		}
		if (vw <= 0.0f || vh <= 0.0f) {
			vw = var->tree.root.w;
			vh = var->tree.root.h;
		}
		if (vw <= 0.0f || vh <= 0.0f) {
			vw = selectedRatioW();
			vh = selectedRatioH();
		}
		// Title = "<Project>-<id>.<ext>" (same naming as the exported files).
		QString proj = Qs(controller_.GetProject().description.name).trimmed();
		if (proj.isEmpty()) proj = QStringLiteral("Untitled");
		proj.replace(QRegularExpression(QStringLiteral("[^A-Za-z0-9._-]+")),
					 QStringLiteral("_"));
		std::string ext = "png";
		const auto& b = img;
		if (b.size() >= 3 && b[0] == 0xFF && b[1] == 0xD8 && b[2] == 0xFF)
			ext = "jpg";
		const QString caption = QStringLiteral("%1-%2.%3")
									.arg(proj)
									.arg(var->id)
									.arg(QString::fromStdString(ext));
		slotRow_->addWidget(MakeSlot(caption, Qs(var->prompt),
									 static_cast<int>(i), img));
	}
	// NOTE: the slot's "row" property stores the LIBRARY index directly (the
	// loop already visits newest-first for display), so SelectVariation must not
	// reverse it again.

	// Empty state: five gray 16:9 placeholders.
	for (int i = 0; i < 5 && n == 0; ++i)
		slotRow_->addWidget(MakeSlot(QString(), QString(), -1));

	// The scroll area does not resize its content widget, so size it explicitly
	// to the full tiles extent: the width makes the horizontal scrollbar appear
	// when tiles overflow, and the full height keeps tall tiles from cropping.
	{
		int totalW = 0, maxH = 0;
		for (int i = 0; i < slotRow_->count(); ++i) {
			QWidget* w = slotRow_->itemAt(i)->widget();
			if (!w) continue;
			const QSize s = w->sizeHint();
			totalW += s.width() + slotRow_->spacing();
			maxH = qMax(maxH, s.height());
		}
		if (slotRow_->count() > 0) totalW -= slotRow_->spacing();
		slotStrip_->setFixedSize(qMax(totalW, 1), qMax(maxH, 1));
		// Also pin the strip widget itself to the tiles height (plus the 60px
		// top band and room for the slim scrollbar) so the enclosing layout can
		// never squeeze it into a shorter box. The +16 leaves a 6px gap between
		// the tiles and the horizontal scrollbar at the bottom.
		if (slotScroll_) {
			const int mTop = slotScroll_->contentsMargins().top();
			const int mBot = slotScroll_->contentsMargins().bottom();
			slotScroll_->setFixedHeight(qMax(maxH, 68) + mTop + mBot + 16);
		}
	}

	if (selectNewest && variationList_->count() > 0)
		variationList_->setCurrentRow(0);
}

QWidget* MainWindow::MakeSlot(const QString& caption, const QString& tip,
								 int row,
								 const std::vector<unsigned char>& pngBytes) {
	// A variation tile is the generated image at its own aspect ratio (scaled
	// thumbnail, no surrounding box) with a small light-grey title (file name +
	// extension) underneath. Empty-state placeholders stay as plain grey tiles.
	QImage img = pngBytes.empty()
					 ? QImage()
					 : QImage::fromData(pngBytes.data(),
										static_cast<int>(pngBytes.size()));
	if (img.isNull()) {
		auto* slot = new QLabel(slotStrip_);
		slot->setFixedSize(QSize(120, 68));
		slot->setAlignment(Qt::AlignCenter);
		slot->setStyleSheet(
			"QLabel { background:#f7f7f8; border:1px solid #c8c8ce;"
			" border-radius:6px; color:#9a9a9f; font-size:11px; }");
		slot->setText(caption);
		if (!tip.isEmpty()) slot->setToolTip(tip);
		if (row >= 0) {
			slot->setCursor(Qt::PointingHandCursor);
			slot->setProperty("variationRow", row);
			slot->installEventFilter(this);
		}
		return slot;
	}

	// Image scaled to a fixed thumbnail width, preserving the original ratio.
	const int thumbW = 120;
	const int maxThumbH = 120;
	QPixmap pm = QPixmap::fromImage(img).scaled(
		thumbW, maxThumbH, Qt::KeepAspectRatio, Qt::SmoothTransformation);

	auto* tile = new QWidget(slotStrip_);
	tile->setStyleSheet("QWidget { background:transparent; }");
	auto* v = new QVBoxLayout(tile);
	// Reserve room at the top of the tile for the hover buttons so they sit
	// above the image without being clipped by the scroll viewport.
	v->setContentsMargins(0, 64, 0, 0);
	v->setSpacing(4);
	v->setAlignment(Qt::AlignHCenter | Qt::AlignTop);

	auto* imgLabel = new QLabel(tile);
	imgLabel->setPixmap(pm);
	// Pin the label to the thumbnail size so the layout never shrinks it and
	// clips the pixmap (which looked like a cropped image).
	imgLabel->setFixedSize(pm.size());
	imgLabel->setAlignment(Qt::AlignCenter);
	imgLabel->setStyleSheet("QLabel { background:transparent; border:none; }");
	v->addWidget(imgLabel);

	auto* titleLabel = new QLabel(caption, tile);
	titleLabel->setAlignment(Qt::AlignCenter);
	titleLabel->setStyleSheet(
		"QLabel { color:#9a9a9f; font-size:10px; background:transparent;"
		" border:none; }");
	titleLabel->hide();
	v->addWidget(titleLabel);

	// Fix the tile width to the thumbnail so the row doesn't stretch it; the
	// height includes the 64px top band (for the hover buttons) + thumbnail + spacing.
	const int capH = 0; // caption hidden
	const int topBand = 64; // reserved for "Extract Ui Elements" + "Extract Background" hover buttons
	tile->setFixedSize(thumbW, topBand + pm.height() + 4 + capH);

	if (!tip.isEmpty()) tile->setToolTip(tip);
	if (row >= 0) {
		imgLabel->setCursor(Qt::PointingHandCursor);
		imgLabel->setProperty("variationRow", row);
		imgLabel->installEventFilter(this);
		titleLabel->setCursor(Qt::PointingHandCursor);
		titleLabel->setProperty("variationRow", row);
		titleLabel->installEventFilter(this);

		// "Extract Background" overlay button (top-left), shown on tile hover.
		auto* extractBtn = new QPushButton("Extract Background", tile);
		extractBtn->setObjectName(QStringLiteral("extractBtn"));
		extractBtn->setProperty("extractRow", row);
		extractBtn->setCursor(Qt::PointingHandCursor);
		extractBtn->setStyleSheet(
			"QPushButton { background:rgba(32,33,35,0.85); color:#ffffff;"
			" border:none; border-radius:11px; padding:4px 14px; font-size:10px;"
			" font-weight:700; }"
			"QPushButton:hover { background:rgba(14,142,109,0.95); }");
		extractBtn->adjustSize();
		// Centered over the image, inside the tile's reserved top band,
		// 8px above the image.
		extractBtn->move((thumbW - extractBtn->width()) / 2,
						 topBand - extractBtn->height() - 8);
		extractBtn->raise();
		extractBtn->hide();
		extractBtn->installEventFilter(this);
		connect(extractBtn, &QPushButton::clicked, this,
				[this, row] { OnExtractBackground(row); });

		// "Extract Ui Elements" overlay button (top-left, above Extract
		// Background), shown on tile hover.
		auto* elementsBtn = new QPushButton("Extract Ui Elements", tile);
		elementsBtn->setObjectName(QStringLiteral("elementsBtn"));
		elementsBtn->setProperty("elementsRow", row);
		elementsBtn->setCursor(Qt::PointingHandCursor);
		elementsBtn->setStyleSheet(
			"QPushButton { background:rgba(32,33,35,0.85); color:#ffffff;"
			" border:none; border-radius:11px; padding:4px 14px; font-size:10px;"
			" font-weight:700; }"
			"QPushButton:hover { background:rgba(14,142,109,0.95); }");
		elementsBtn->adjustSize();
		elementsBtn->move((thumbW - elementsBtn->width()) / 2,
						  extractBtn->y() - elementsBtn->height() - 4);
		elementsBtn->raise();
		elementsBtn->hide();
		elementsBtn->installEventFilter(this);
		connect(elementsBtn, &QPushButton::clicked, this,
				[this, row] { OnExtractElements(row); });
		tile->installEventFilter(this);
	}
	return tile;
}

void MainWindow::OnSettingsChanged() {
	if (setupLoading_) return;
	auto& desc = controller_.GetProject().description;
	desc.name = String(nameEdit_->text().toStdString());
	desc.vendor = String(vendorEdit_->text().toStdString());
	desc.version = String(versionEdit_->text().toStdString());
	desc.bundleId = String(bundleEdit_->text().toStdString());
	desc.uniqueId = String(uniqueEdit_->text().toStdString());
	desc.pluginDescription = String(descEdit_->text().toStdString());
	desc.copyright = String(copyrightEdit_->text().toStdString());
	desc.website = String(websiteEdit_->text().toStdString());
	desc.email = String(emailEdit_->text().toStdString());
	desc.manufacturerCode = String(manufCodeEdit_->text().toStdString());
	desc.auExportPrefix = String(auPrefixEdit_->text().toStdString());
	desc.lv2Uri = String(lv2UriEdit_->text().toStdString());
	desc.auSubtype = String(auSubtypeEdit_->text().toStdString());
	desc.clapFeatures = String(clapFeaturesEdit_->text().toStdString());
	desc.teamId = String(teamIdEdit_->text().toStdString());
	desc.minMacOs = String(minMacOsEdit_->text().toStdString());
	desc.minWindows = String(minWindowsEdit_->text().toStdString());
	if (projectFolderEdit_) {
		auto& build = controller_.GetProject().build;
		const String newFolder =
			String(projectFolderEdit_->text().toStdString());
		if (newFolder != build.projectFolder) {
			build.projectFolder = newFolder;
			build.activeIde = String(); // new folder: no IDE attached yet
			RefreshProjectIdeLabel();
		}
	}
	if (buildTypeCombo_)
		controller_.GetProject().build.buildType =
			String(buildTypeCombo_->currentText().toStdString());
	if (vst3SdkEdit_)
		controller_.GetProject().build.vst3SdkDir =
			String(vst3SdkEdit_->text().toStdString());
	if (aaxSdkEdit_)
		controller_.GetProject().build.aaxSdkDir =
			String(aaxSdkEdit_->text().toStdString());
	if (clapSdkEdit_)
		controller_.GetProject().build.clapSdkDir =
			String(clapSdkEdit_->text().toStdString());
	if (auSdkEdit_)
		controller_.GetProject().build.auSdkDir =
			String(auSdkEdit_->text().toStdString());
	if (aaxManufSpin_) desc.aaxManufacturerId = static_cast<u32>(aaxManufSpin_->value());
	if (aaxProdSpin_) desc.aaxProductId = static_cast<u32>(aaxProdSpin_->value());
	if (latencySpin_) desc.latencySamples = static_cast<u32>(latencySpin_->value());
	if (tailSpin_) desc.tailSamples = static_cast<u32>(tailSpin_->value());
	if (presetsCheck_) desc.supportsPresets = presetsCheck_->isChecked();
	if (layoutCombo_) desc.channelLayout = String(layoutCombo_->currentText().toStdString());
	if (auMainTypeCombo_) desc.auMainType = String(auMainTypeCombo_->currentText().toStdString());
	{
		QStringList vst3Sel;
		for (QCheckBox* c : vst3CatChecks_)
			if (c->isChecked()) vst3Sel << c->text();
		desc.vst3Category = String(vst3Sel.join(",").toStdString());
		QStringList aaxSel;
		for (QCheckBox* c : aaxCatChecks_)
			if (c->isChecked()) aaxSel << c->text();
		desc.aaxCategory = String(aaxSel.join(",").toStdString());
	}
	if (numInputsSpin_) desc.numInputs = static_cast<u32>(numInputsSpin_->value());
	if (numOutputsSpin_) desc.numOutputs = static_cast<u32>(numOutputsSpin_->value());
	if (synthCheck_) desc.isSynth = synthCheck_->isChecked();
	if (midiInSpin_) desc.midiInputs = static_cast<u32>(midiInSpin_->value());
	if (midiOutSpin_) desc.midiOutputs = static_cast<u32>(midiOutSpin_->value());
	if (midiInCheck_) desc.midiInput = midiInCheck_->isChecked() || (midiInSpin_ && midiInSpin_->value() > 0);
	if (midiOutCheck_) desc.midiOutput = midiOutCheck_->isChecked() || (midiOutSpin_ && midiOutSpin_->value() > 0);

	plugin::PluginFormat f = plugin::PluginFormat::None;
	if (fmtVst3_ && fmtVst3_->isChecked()) f = f | plugin::PluginFormat::Vst3;
	if (fmtAu_ && fmtAu_->isChecked()) f = f | plugin::PluginFormat::AudioUnit;
	if (fmtAax_ && fmtAax_->isChecked()) f = f | plugin::PluginFormat::Aax;
	if (fmtClap_ && fmtClap_->isChecked()) f = f | plugin::PluginFormat::Clap;
	if (fmtStandalone_ && fmtStandalone_->isChecked())
		f = f | plugin::PluginFormat::Standalone;
	desc.formats = f;

	// Keep the Identity "Formats" summary label in sync with the checkboxes.
	{
		QString fmts;
		if (desc.HasFormat(plugin::PluginFormat::Vst3)) fmts += "VST3 ";
		if (desc.HasFormat(plugin::PluginFormat::Clap)) fmts += "CLAP ";
		if (desc.HasFormat(plugin::PluginFormat::AudioUnit)) fmts += "AU ";
		if (desc.HasFormat(plugin::PluginFormat::Aax)) fmts += "AAX ";
		if (desc.HasFormat(plugin::PluginFormat::Standalone)) fmts += "Standalone ";
		if (formatsLabel_) formatsLabel_->setText(fmts.trimmed());
	}

	// The library file is keyed by project name; retarget it and re-save so the
	// history stays with the project after a rename.
	UpdateSessionPath();
	SaveSession();

	// Auto-save the project file when one already exists; otherwise keep the
	// in-memory project dirty so the next explicit Save writes it out.
	if (!projectPath_.Empty()) {
		if (controller_.SaveProject(projectPath_)) {
			projectDirty_ = false;
			AddRecentProject(projectPath_);
		} else {
			projectDirty_ = true;
		}
	} else {
		projectDirty_ = true;
	}
	UpdateWindowTitle();
	RefreshSetupValidation();
}

void MainWindow::OnExport() {
	const plugin::ExportReport report =
		plugin::ValidateExport(controller_.GetProject().description);
	if (!report.IsOk()) {
		QStringList lines;
		for (plugin::ExportIssue issue : report.issues)
			lines << QString::fromUtf8(plugin::ToString(issue));
		SetStatus("Cannot export - " + lines.join(", "));
		RefreshSetupValidation();
		return;
	}

	// Let the user choose where the export bundle goes (a persistent folder,
	// not a temp dir that vanishes on reboot). The bundle lands in a
	// <chosen>/<PluginName> subfolder so re-exporting never clobbers
	// unrelated files in the chosen folder.
	const String pf = controller_.GetProject().build.projectFolder;
	const QString defaultDir = !pf.Empty()
								   ? Qs(pf)
								   : (!projectPath_.Empty()
										  ? Qs(projectPath_.Parent())
										  : QString());
	const QString chosen = QFileDialog::getExistingDirectory(
		this, "Choose Export Folder", defaultDir);
	if (chosen.isEmpty()) return; // cancelled
	const QString pluginName =
		Qs(controller_.GetProject().description.name).trimmed();
	const std::string folderName = pluginName.isEmpty()
									   ? std::string("Plugin")
									   : pluginName.toStdString();
	const Path work = Path(chosen.toStdString()).Child(String(folderName));
	File::RemoveAll(work);
	File::CreateDirectories(work);

	ExportRequest req;
	req.project = controller_.GetProject();
	req.aeu = controller_.GetAeu();
	req.outputDir = work;
	req.clapIncludeDir = FindClapIncludeDir();
	auto manifest = ExportBundle::Export(req);
	if (!manifest) {
		SetStatus("Export failed: " + Qs(manifest.Error().Message()));
		return;
	}
	SetStatus("Exported build skeleton to " + Qs(work.ToString()));
}

void MainWindow::SetStatus(const QString& text) {
	statusBar()->showMessage(text);
}

bool MainWindow::eventFilter(QObject* watched, QEvent* event) {
	// Clicking the reference thumbnail clears the attachment (change your mind
	// before sending).
	if (watched == attachPreview_ &&
		event->type() == QEvent::MouseButtonRelease) {
		ClearAttachment();
		return true;
	}
	// Variation tile hover: show the Extract buttons only on the tile the
	// mouse is currently over. Recompute on Enter/Leave/MouseMove and hide
	// every other tile's buttons, so a tile can never be left showing its
	// buttons after the mouse has moved on to a neighbouring tile.
	if ((event->type() == QEvent::Enter || event->type() == QEvent::Leave ||
		 event->type() == QEvent::MouseMove) &&
		!hoverUpdating_) {
		if (QWidget* w = qobject_cast<QWidget*>(watched)) {
			QWidget* host = nullptr;
			if (w->parentWidget() == slotStrip_)
				host = w; // the tile itself
			else if (w->parentWidget() &&
					 w->parentWidget()->parentWidget() == slotStrip_)
				host = w->parentWidget(); // tile child (button/label)
			if (host && slotStrip_) {
				// Showing/hiding buttons under the cursor synchronously
				// delivers nested Enter/Leave events; the guard makes those
				// no-ops, and only buttons whose state actually changes are
				// touched, so the update always terminates.
				hoverUpdating_ = true;
				const bool inside = host->rect().contains(
					host->mapFromGlobal(QCursor::pos()));
				auto applyButtons = [&](const char* name) {
					for (QPushButton* b : slotStrip_->findChildren<QPushButton*>(
							 QString::fromLatin1(name))) {
						const bool want =
							inside && b->parentWidget() == host;
						if (b->isVisible() != want) b->setVisible(want);
					}
				};
				applyButtons("extractBtn");
				applyButtons("elementsBtn");
				hoverUpdating_ = false;
				if (event->type() != QEvent::MouseMove) return true;
			}
		}
	}
	// The Extract buttons themselves start an extraction.
	if (event->type() == QEvent::MouseButtonRelease) {
		if (QPushButton* btn = qobject_cast<QPushButton*>(watched)) {
			if (btn->objectName() == QStringLiteral("extractBtn")) {
				OnExtractBackground(btn->property("extractRow").toInt());
				return true;
			}
			if (btn->objectName() == QStringLiteral("elementsBtn")) {
				OnExtractElements(btn->property("elementsRow").toInt());
				return true;
			}
		}
	}
	// Clicking a variation slot selects it, mirroring the old list behaviour.
	if (event->type() == QEvent::MouseButtonRelease) {
		const int row = watched->property("variationRow").toInt();
		if (watched->property("variationRow").isValid()) SelectVariation(row);
	}
	return QMainWindow::eventFilter(watched, event);
}

void MainWindow::PositionAttachPreview() {
	// Overlay: the module is not part of any layout (reserves zero height, so it
	// can never make the page scroll). Anchor it to the composer: same width,
	// sitting directly above it, then raise it above the chat.
	if (!attachModule_ || !composerWidget_)
		return;
	const QWidget* anchor = composerWidget_;
	QPoint topLeft = anchor->mapTo(attachModule_->parentWidget(),
									QPoint(0, 0));
	attachModule_->setGeometry(
		QRect(topLeft.x(), topLeft.y() - attachModule_->height(),
			  attachModule_->width(), attachModule_->height()));
	attachModule_->raise();
}

void MainWindow::resizeEvent(QResizeEvent* event) {
	QMainWindow::resizeEvent(event);
	PositionAttachPreview();
}

} // namespace ae::designer

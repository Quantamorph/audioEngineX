// audioEngine Designer - Designer page implementation.

#include "DesignerPage.h"
#include "FlowLayout.h"
#include "PreviewCanvas.h"
#include "RatioBox.h"

#include <QAbstractButton>
#include <QBuffer>
#include <QButtonGroup>
#include <QColor>
#include <QComboBox>
#include <QCursor>
#include <QEvent>
#include <QFrame>
#include <QGradient>
#include <QHBoxLayout>
#include <QIcon>
#include <QImage>
#include <QLabel>
#include <QLayout>
#include <QLineEdit>
#include <QListWidget>
#include <QPainter>
#include <QPainterPath>
#include <QPaintEvent>
#include <QPixmap>
#include <QPushButton>
#include <QScrollArea>
#include <QScrollBar>
#include <QSignalBlocker>
#include <QTextEdit>
#include <QVBoxLayout>
#include <QWheelEvent>

#include <ae/core/String.h>

#include <algorithm>
#include <cmath>
#include <iterator>
#include <utility>

namespace ae::designer {

namespace {

[[maybe_unused]] QString Qs(const ae::String& s) { return QString::fromStdString(s.Std()); }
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

// A single-row strip of variation thumbnails with horizontal scrolling.
// Tiles are laid out in a QHBoxLayout inside a QScrollArea so the strip never
// grows wider than its max width вЂ” instead a horizontal scrollbar appears.
// Vertical mouse wheel is translated to horizontal scroll for a ChatGPT-like feel.
// Edge fade gradients hint that more tiles exist off-screen.
class VariationStrip final : public QWidget {
public:
	explicit VariationStrip(QWidget* parent)
		: QWidget(parent) {
		// Hard cap: ~6 tiles visible (6 * 120 + 5 * 20 = 820). Beyond that the
		// strip scrolls horizontally instead of pushing the dimension card.
		kMaxWidth_ = 820;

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
		layout_->setSpacing(20);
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
		// Never demand more than kMaxWidth_ вЂ” this is the key fix that prevents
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

// AI model (gpt-image-2) size limits enforced by FalImageProvider: each edge
// is rounded to a multiple of 16 within [16, 3840] and the total pixel count
// must stay within [655360, 8294400]; smaller requests are scaled up to the
// minimum pixel budget (preserving aspect) before sending.
static constexpr double kMinModelPixels = 655360.0;
static constexpr int kMinModelEdge = 16;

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

} // namespace

DesignerPage::DesignerPage(QWidget* parent)
	: QWidget(parent) {
	auto* page = this;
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
	slotScroll->setMaximumWidth(820);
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
	// Below-minimum warning for custom sizes (shown by UpdateCustomSizeHint
	// while the typed W x H is under the AI model's minimum).
	customSizeHint_ = new QLabel(customBox);
	customSizeHint_->setWordWrap(true);
	customSizeHint_->setAlignment(Qt::AlignHCenter);
	customSizeHint_->setStyleSheet(
		"QLabel { background:transparent; color:#b3261e; font-size:11px; }");
	customSizeHint_->setVisible(false);
	customCol->addWidget(customSizeHint_);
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
			[this]() { emit attachReferenceRequested(); });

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

	connect(genBtn, &QPushButton::clicked, this, [this]() { emit generateRequested(); });
	connect(promptEdit_, &QLineEdit::returnPressed, this, [this]() { emit generateRequested(); });
	connect(ratioGroup_, &QButtonGroup::idToggled, this, [this](int id, bool on) {
		if (on) OnRatioSelected(id);
	});
	// Switching to/from a nano-banana model swaps the preset grid between the
	// exact-size presets and nano's fixed ratios (and greys out Quality/Custom).
	connect(modelCombo_, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
			[this](int) { OnModelChanged(); });
	connect(customWEdit_, &QLineEdit::textChanged, this, &DesignerPage::OnCustomRatioChanged);
	connect(customHEdit_, &QLineEdit::textChanged, this, &DesignerPage::OnCustomRatioChanged);

	// Sync the initial state: the default preset box (1072 x 624) is checked
	// but the signal is attached above, so apply it explicitly (loads the
	// preset dimensions into W/H and shows the concept preset card).
	OnRatioSelected(kDefaultRatioIndex);
	connect(variationList_, &QListWidget::currentRowChanged, this,
			[this](int row) { emit variationSelected(row); });
}

QString DesignerPage::PromptText() const {
	return promptEdit_ ? promptEdit_->text() : QString();
}

void DesignerPage::ClearPrompt() {
	if (promptEdit_) promptEdit_->clear();
}

QString DesignerPage::ModelId() const {
	return modelCombo_ ? modelCombo_->currentData().toString() : QString();
}

QString DesignerPage::QualityId() const {
	return qualityCombo_ ? qualityCombo_->currentData().toString() : QString();
}

void DesignerPage::AppendChat(const QString& text) {
	if (chatLog_) chatLog_->append(text);
}

bool DesignerPage::IsNanoRatioPreset(int preset) {
	return preset >= kNanoIdOffset;
}

bool DesignerPage::IsValidRatioPreset(int preset) {
	return (preset >= 0 && preset <= kCustomRatioIndex) ||
		   (preset >= kNanoIdOffset &&
			preset < kNanoIdOffset + kNanoRatioCount);
}

f32 DesignerPage::SelectedRatioW() const {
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

f32 DesignerPage::SelectedRatioH() const {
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

void DesignerPage::ApplyConceptPreview() {
	f32 w = SelectedRatioW();
	f32 h = SelectedRatioH();
	if (w <= 0.0f) w = 1.0f;
	if (h <= 0.0f) h = 1.0f;
	// The ratio frame is only the pre-generation placeholder; once a design is
	// generated the preview shows the real view-model instead.
	preview_->SetAspectConcept(w, h);
}

void DesignerPage::OnRatioSelected(int index) {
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
	UpdateCustomSizeHint();
	ApplyConceptPreview();
}

void DesignerPage::OnCustomRatioChanged() {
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
	UpdateCustomSizeHint();
	ApplyConceptPreview();
}

void DesignerPage::UpdateCustomSizeHint() {
	if (!customSizeHint_) return;
	QString msg;
	if (customRatio_ && !nanoMode_ && customWEdit_ && customHEdit_) {
		const double w = customWEdit_->text().toDouble();
		const double h = customHEdit_->text().toDouble();
		if (w > 0.0 && h > 0.0) {
			if (w < kMinModelEdge || h < kMinModelEdge) {
				msg = QStringLiteral(
					"Too small for the AI model: each side must be at least "
					"16 px.");
			} else if (w * h < kMinModelPixels) {
				msg = QStringLiteral(
					"Too small for the AI model: minimum total size is "
					"655,360 pixels (e.g. 816 \u00D7 816). Smaller sizes are "
					"scaled up automatically.");
			}
		}
	}
	customSizeHint_->setText(msg);
	customSizeHint_->setVisible(!msg.isEmpty());
}

bool DesignerPage::IsNanoModel() const {
	if (!modelCombo_) return false;
	return modelCombo_->currentData().toString().startsWith(
		QStringLiteral("google/nano-banana-3"));
}

void DesignerPage::RebuildPresetGrid() {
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

void DesignerPage::OnModelChanged() {
	const bool nano = IsNanoModel();
	if (nano == nanoMode_) return; // e.g. nano <-> nano-edit: grid unchanged
	if (nano) {
		// Leaving exact mode: remember its selection (and custom W/H text),
		// then map the current size to the nearest nano ratio.
		const float w = SelectedRatioW();
		const float h = SelectedRatioH();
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

void DesignerPage::SetAttachment(const std::vector<u8>& pngBytes,
							   const QString& label) {
	// Guard against empty / undecodable data: an invalid reference makes the
	// edit request fail locally (status 0) instead of reaching Fal.
	QImage img = pngBytes.empty()
					 ? QImage()
					 : QImage::fromData(pngBytes.data(),
										static_cast<int>(pngBytes.size()));
	if (img.isNull()) {
		emit statusMessage("Could not use that image as a reference");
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
	emit statusMessage("Reference attached - describe the changes and Generate");
}

void DesignerPage::ClearAttachment() {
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

void DesignerPage::RebuildVariationList(
							  const std::vector<VariationCard>& cards, bool selectNewest) {
	if (!variationList_ || !slotRow_) return;
	// The QListWidget is retained only as a controller hook; the visible strip is
	// a plain row of child widgets so no viewport background can appear.
	variationList_->clear();
	while (QLayoutItem* item = slotRow_->takeAt(0)) {
		// Delete immediately (not deleteLater): deferred deletion leaves the
		// old tiles painted at their old positions until the event loop runs,
		// so the previous placeholders show through above the new tiles
		// during loading.
		if (QWidget* w = item->widget()) delete w;
		delete item;
	}

	for (const VariationCard& card : cards)
		slotRow_->addWidget(MakeSlot(card.caption, card.tip, card.row,
										 card.image));
	// NOTE: the slot's "row" property stores the LIBRARY index directly (the
	// caller already visits newest-first for display), so SelectVariation must
	// not reverse it again.

	// Empty state: five gray 16:9 placeholders.
	for (int i = 0; i < 5 && cards.empty(); ++i)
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

QWidget* DesignerPage::MakeSlot(const QString& caption, const QString& tip,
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
	// Fixed tile width so the gap between thumbnails is consistent regardless
	// of each image's aspect ratio (portrait images would otherwise make
	// narrow tiles and appear to crowd their neighbours).
	tile->setFixedWidth(thumbW);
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
			"QPushButton { background:#97e35d; color:#202123;"
			" border:none; border-radius:11px; padding:4px 14px; font-size:10px;"
			" font-weight:700; }"
			"QPushButton:hover { background:#80c14f; }");
		extractBtn->adjustSize();
		// Centered over the image, inside the tile's reserved top band,
		// 8px above the image.
		extractBtn->move((thumbW - extractBtn->width()) / 2,
						 topBand - extractBtn->height() - 8);
		extractBtn->raise();
		extractBtn->hide();
		extractBtn->installEventFilter(this);
		connect(extractBtn, &QPushButton::clicked, this,
				[this, row] { emit extractBackgroundRequested(row); });

		// "Extract Ui Elements" overlay button (top-left, above Extract
		// Background), shown on tile hover.
		auto* elementsBtn = new QPushButton("Extract Ui Elements", tile);
		elementsBtn->setObjectName(QStringLiteral("elementsBtn"));
		elementsBtn->setProperty("elementsRow", row);
		elementsBtn->setCursor(Qt::PointingHandCursor);
		elementsBtn->setStyleSheet(
			"QPushButton { background:#5dcae3; color:#202123;"
			" border:none; border-radius:11px; padding:4px 14px; font-size:10px;"
			" font-weight:700; }"
			"QPushButton:hover { background:#4facc1; }");
		elementsBtn->adjustSize();
		elementsBtn->move((thumbW - elementsBtn->width()) / 2,
						  extractBtn->y() - elementsBtn->height() - 4);
		elementsBtn->raise();
		elementsBtn->hide();
		elementsBtn->installEventFilter(this);
		connect(elementsBtn, &QPushButton::clicked, this,
				[this, row] { emit extractElementsRequested(row); });
		tile->installEventFilter(this);
	}
	return tile;
}

bool DesignerPage::eventFilter(QObject* watched, QEvent* event) {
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
				emit extractBackgroundRequested(btn->property("extractRow").toInt());
				return true;
			}
			if (btn->objectName() == QStringLiteral("elementsBtn")) {
				emit extractElementsRequested(btn->property("elementsRow").toInt());
				return true;
			}
		}
	}
	// Clicking a variation slot selects it, mirroring the old list behaviour.
	if (event->type() == QEvent::MouseButtonRelease) {
		const int row = watched->property("variationRow").toInt();
		if (watched->property("variationRow").isValid()) emit variationSelected(row);
	}
	return QWidget::eventFilter(watched, event);
}

void DesignerPage::PositionAttachPreview() {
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

} // namespace ae::designer

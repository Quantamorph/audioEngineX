// audioEngine Designer - sidebar implementation.

#include "SidebarWidget.h"

#include <QCursor>
#include <QHBoxLayout>
#include <QLabel>
#include <QPainter>
#include <QPixmap>
#include <QPushButton>
#include <QSvgRenderer>
#include <QVBoxLayout>

namespace ae::designer {

namespace {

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

SidebarWidget::SidebarWidget(QWidget* parent)
	: QWidget(parent) {
	setFixedWidth(248);
	setStyleSheet("QWidget#sidebar { background:#f7f7f8; }");
	setObjectName("sidebar");
	auto* v = new QVBoxLayout(this);
	v->setContentsMargins(12, 14, 12, 14);
	v->setSpacing(6);

	// Top header: the AEX core logo mark (copied into the app resources as
	// assets/AEX_CORE_FILL.svg) next to the product name.
	auto* navHeader = new QWidget(this);
	navHeader->setToolTip(QStringLiteral("audioEngine X"));
	{
		auto* hh = new QHBoxLayout(navHeader);
		hh->setContentsMargins(0, 0, 0, 0);
		hh->setSpacing(8);
		auto* logo = new QLabel(navHeader);
		QSvgRenderer renderer(QStringLiteral(":/assets/AEX_CORE_FILL.svg"));
		if (renderer.isValid()) {
			const QSizeF vb = renderer.viewBoxF().size();
			const qreal dpr = logo->devicePixelRatioF();
			const int logicalH = 44;
			const int logicalW =
				static_cast<int>(logicalH * vb.width() / vb.height() + 0.5);
			QPixmap pix(static_cast<int>(logicalW * dpr + 0.5),
						static_cast<int>(logicalH * dpr + 0.5));
			pix.setDevicePixelRatio(dpr);
			pix.fill(Qt::transparent);
			QPainter p(&pix);
			renderer.render(&p, QRectF(0, 0, logicalW, logicalH));
			p.end();
			logo->setPixmap(pix);
		}
		hh->addWidget(logo);
		auto* name = new QLabel(QStringLiteral("audioEngine X"), navHeader);
		name->setStyleSheet(
			"color:#333a42; font-size:19px; font-weight:700;");
		hh->addWidget(name);
		hh->addStretch();
	}
	navHeader->setStyleSheet("padding:4px 0px 30px;");
	v->addWidget(navHeader);

	auto* designerBtn = NavButton("Designer", this);
	auto* setupBtn = NavButton("Plugin Setup", this);
	auto* assetsBtn = NavButton("Assets", this);
	auto* providerBtn = NavButton("AI Provider", this);
	auto* exporterBtn = NavButton("Exporter", this);
	v->addWidget(designerBtn);
	v->addWidget(setupBtn);
	v->addWidget(assetsBtn);
	v->addWidget(providerBtn);
	v->addWidget(exporterBtn);

	connect(designerBtn, &QPushButton::clicked, this, [this]() { emit pageSelected(0); });
	connect(setupBtn, &QPushButton::clicked, this, [this]() { emit pageSelected(1); });
	connect(assetsBtn, &QPushButton::clicked, this, [this]() { emit pageSelected(2); });
	connect(providerBtn, &QPushButton::clicked, this, [this]() { emit pageSelected(3); });
	connect(exporterBtn, &QPushButton::clicked, this, [this]() { emit pageSelected(4); });

	// SetCurrentPage() keeps the checked (highlighted) button in sync, whether
	// the page was chosen here or from the View menu.
	navButtons_ = { designerBtn, setupBtn, assetsBtn, providerBtn, exporterBtn };
	designerBtn->setChecked(true);

	v->addStretch();

	// Bottom-of-sidebar IDE launcher: shows the chosen IDE's logo + name and
	// launches it (with a freshly exported build bundle) when clicked.
	ideLauncher_ = new QPushButton(this);
	ideLauncher_->setCursor(Qt::PointingHandCursor);
	ideLauncher_->setStyleSheet(
		"QPushButton { text-align:left; border:1px solid #d9d9e0; border-radius:10px;"
		" padding:10px 12px; font-size:13px; color:#202123; background:#ffffff; }"
		"QPushButton:hover { background:#f0f0f3; }");
	connect(ideLauncher_, &QPushButton::clicked, this, [this]() { emit launchIdeRequested(); });
	v->addWidget(ideLauncher_);
}

void SidebarWidget::SetCurrentPage(int index) {
	for (int i = 0; i < static_cast<int>(navButtons_.size()); ++i)
		navButtons_[i]->setChecked(i == index);
}

} // namespace ae::designer

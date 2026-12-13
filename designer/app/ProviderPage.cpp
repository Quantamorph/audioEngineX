// audioEngine Designer - AI Provider page implementation.

#include "ProviderPage.h"

#include <QFormLayout>
#include <QFrame>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QVBoxLayout>

namespace ae::designer {

ProviderPage::ProviderPage(QWidget* parent)
	: QWidget(parent) {
	setStyleSheet("QWidget { background:#ffffff; }");
	auto* v = new QVBoxLayout(this);
	v->setAlignment(Qt::AlignHCenter);
	v->setContentsMargins(24, 40, 24, 24);
	v->setSpacing(18);

	auto* title = new QLabel("AI Provider", this);
	title->setStyleSheet("color:#202123; font-size:22px; font-weight:600;");
	v->addWidget(title);

	auto* sub = new QLabel("Connect your own Fal.ai account (BYOK) to generate plugin UIs",
						   this);
	sub->setStyleSheet("color:#8a8a8f; font-size:14px;");
	v->addWidget(sub);

	auto* card = new QFrame(this);
	card->setMaximumWidth(560);
	card->setStyleSheet(
		"QFrame { background:transparent; border:none; }");
	auto* form = new QFormLayout(card);
	form->setContentsMargins(28, 28, 28, 28);
	form->setSpacing(14);
	form->setLabelAlignment(Qt::AlignRight);

	auto mk = [this](const QString& ph) {
		auto* e = new QLineEdit(this);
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

	statusLabel_ = new QLabel(card);
	statusLabel_->setStyleSheet("color:#8a8a8f; font-size:13px;");

	form->addRow("API Key", apiKeyEdit_);
	form->addRow("Base URL", baseUrlEdit_);
	form->addRow("Status", statusLabel_);
	v->addWidget(card);

	auto* connectBtn = new QPushButton("Connect", this);
	connectBtn->setMaximumWidth(560);
	connectBtn->setStyleSheet(
		"QPushButton { background:#10a37f; color:white; border:none; border-radius:10px;"
		" padding:11px; font-size:15px; font-weight:600; }"
		"QPushButton:hover { background:#0e8e6d; }");
	v->addWidget(connectBtn);
	connect(connectBtn, &QPushButton::clicked, this, &ProviderPage::connectRequested);

	auto* testBtn = new QPushButton("Test Key", this);
	testBtn->setMaximumWidth(560);
	testBtn->setStyleSheet(
		"QPushButton { background:#ffffff; color:#202123; border:1px solid #d9d9e0;"
		" border-radius:10px; padding:11px; font-size:15px; }"
		"QPushButton:hover { background:#f0f0f3; }");
	v->addWidget(testBtn);
	connect(testBtn, &QPushButton::clicked, this, &ProviderPage::testRequested);

	v->addStretch();
}

QString ProviderPage::ApiKey() const {
	return apiKeyEdit_->text();
}

QString ProviderPage::BaseUrl() const {
	return baseUrlEdit_->text();
}

void ProviderPage::SetConnected(bool connected) {
	connected_ = connected;
	RefreshStatus();
}

void ProviderPage::RefreshStatus() {
	if (!statusLabel_) return;
	if (connected_)
		statusLabel_->setText("Connected - the Designer chat now uses Fal.ai");
	else
		statusLabel_->setText("Not connected - using the offline demo provider");
}

void ProviderPage::ShowError(const QString& text) {
	statusLabel_->setStyleSheet("color:#c0392b; font-size:13px;");
	statusLabel_->setText(text);
}

void ProviderPage::ShowOk(const QString& text) {
	statusLabel_->setStyleSheet("color:#10a37f; font-size:13px;");
	statusLabel_->setText(text);
}

} // namespace ae::designer

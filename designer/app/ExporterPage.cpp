// audioEngine Designer - Exporter page implementation.

#include "ExporterPage.h"

#include <QColor>
#include <QDir>
#include <QFileIconProvider>
#include <QFileInfo>
#include <QFont>
#include <QFrame>
#include <QIcon>
#include <QLabel>
#include <QPainter>
#include <QPixmap>
#include <QProcess>
#include <QPushButton>
#include <QStandardPaths>
#include <QVBoxLayout>

namespace ae::designer {
namespace {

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

} // namespace

ExporterPage::ExporterPage(QWidget* parent)
	: QWidget(parent) {
	setStyleSheet("QWidget { background:#ffffff; }");
	auto* v = new QVBoxLayout(this);
	v->setAlignment(Qt::AlignHCenter);
	v->setContentsMargins(24, 40, 24, 24);
	v->setSpacing(18);

	auto* title = new QLabel("Exporter", this);
	title->setStyleSheet("color:#202123; font-size:22px; font-weight:600;");
	v->addWidget(title);

	auto* sub = new QLabel(
		"Pick an installed IDE. Clicking its logo in the sidebar exports the "
		"plugin into its project folder (Plugin Setup) and opens the IDE on it.",
		this);
	sub->setStyleSheet("color:#8a8a8f; font-size:14px;");
	v->addWidget(sub);

	auto* card = new QFrame(this);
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
	connect(rescanBtn, &QPushButton::clicked, this, [this]() { ScanForIdes(); });
	cardLay->addWidget(rescanBtn);

	v->addWidget(card);
	v->addStretch();
}

void ExporterPage::SetLauncherButton(QPushButton* button) {
	ideLauncher_ = button;
}

const ExporterPage::IdeChoice* ExporterPage::SelectedIde() const {
	if (selectedIde_ < 0 || selectedIde_ >= ides_.size() ||
		!ides_[selectedIde_].found)
		return nullptr;
	return &ides_[selectedIde_];
}

int ExporterPage::IndexOfIde(const QString& id) const {
	for (int i = 0; i < ides_.size(); ++i)
		if (ides_[i].id == id) return i;
	return -1;
}

QString ExporterPage::DisplayName(const QString& id) const {
	for (const IdeChoice& c : ides_)
		if (c.id == id) return c.name;
	if (id == QStringLiteral("vscode"))
		return QStringLiteral("Visual Studio Code");
	if (id == QStringLiteral("vs2026"))
		return QStringLiteral("Visual Studio 2026");
	if (id == QStringLiteral("xcode")) return QStringLiteral("Xcode");
	return id;
}

void ExporterPage::SetSelectedIndex(int index) {
	selectedIde_ = index;
	RefreshIdeLauncher(projectFolderHint_);
}

void ExporterPage::ScanForIdes() {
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

	RefreshIdeLauncher(projectFolderHint_);
}

void ExporterPage::RefreshIdeLauncher(const QString& projectFolder) {
	projectFolderHint_ = projectFolder;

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
			connect(row, &QPushButton::clicked, this, [this, i]() {
				if (i < 0 || i >= ides_.size() || !ides_[i].found) return;
				selectedIde_ = i;
				RefreshIdeLauncher(projectFolderHint_);
				emit ideSelected(i);
			});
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
			ideLauncher_->setToolTip(
				projectFolder.isEmpty()
					? QStringLiteral("Export and open %1").arg(ide.name)
					: QStringLiteral("Export to %1 and open %2")
						  .arg(projectFolder, ide.name));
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

} // namespace ae::designer

// audioEngine Designer - menu bar implementation.

#include "AppMenuBar.h"

#include <QAction>
#include <QDate>
#include <QDialog>
#include <QLabel>
#include <QMenu>
#include <QMenuBar>
#include <QPainter>
#include <QPixmap>
#include <QPushButton>
#include <QVBoxLayout>
#include <QWidget>
#include <QSvgRenderer>

#include <algorithm>

// App version for the About dialog. Set by CMake from AE_VERSION (release
// tag) or PROJECT_VERSION; the fallback keeps any target that compiles this
// file without the define building.
#ifndef AE_APP_VERSION
#define AE_APP_VERSION "1.1.14"
#endif

namespace ae::designer {

namespace {

// Modal About dialog: logo, version, release date (the build date - release
// builds are built at release time), description, project link, copyright.
void ShowAboutDialog(QWidget* parent) {
	QDialog dlg(parent);
	dlg.setWindowTitle(QStringLiteral("About audioEngine X"));
	dlg.setMinimumWidth(400);

	QVBoxLayout* layout = new QVBoxLayout(&dlg);
	layout->setContentsMargins(28, 24, 28, 20);
	layout->setSpacing(6);

	// Logo mark (same AEX core resource as the window icon), centered at
	// the top. Expanding width guarantees the label spans the dialog so
	// the center alignment always takes effect.
	QLabel* logo = new QLabel(&dlg);
	logo->setAlignment(Qt::AlignCenter);
	logo->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
	{
		QSvgRenderer renderer(QStringLiteral(":/assets/AEX_CORE.svg"));
		if (renderer.isValid()) {
			QPixmap pix(96, 96);
			pix.fill(Qt::transparent);
			QPainter p(&pix);
			renderer.render(&p);
			p.end();
			logo->setPixmap(pix);
		}
	}
	layout->addWidget(logo);

	QLabel* title = new QLabel(QStringLiteral("audioEngine X"), &dlg);
	title->setAlignment(Qt::AlignCenter);
	title->setStyleSheet("font-size:20px; font-weight:bold; color:#1a1a1e;");
	layout->addWidget(title);

	QLabel* version = new QLabel(QStringLiteral("Version %1").arg(QStringLiteral(AE_APP_VERSION)), &dlg);
	version->setAlignment(Qt::AlignCenter);
	version->setStyleSheet("color:#55555c;");
	layout->addWidget(version);

	// __DATE__ is "Mmm dd yyyy" (day space-padded); simplified() collapses
	// the padding so "MMM d yyyy" parses it. Falls back to the raw string.
	const QString buildDate = QStringLiteral(__DATE__);
	const QDate parsed = QDate::fromString(buildDate.simplified(), QStringLiteral("MMM d yyyy"));
	const QString releaseDate = parsed.isValid() ? parsed.toString(QStringLiteral("MMMM d, yyyy")) : buildDate;
	QLabel* date = new QLabel(QStringLiteral("Release date: %1").arg(releaseDate), &dlg);
	date->setAlignment(Qt::AlignCenter);
	date->setStyleSheet("color:#55555c;");
	layout->addWidget(date);

	QLabel* desc = new QLabel(
		QStringLiteral("AI-powered audio plugin creation environment.\n"
					   "Design, build and export VST3, CLAP, AAX, AU and Standalone plugins."),
		&dlg);
	desc->setAlignment(Qt::AlignCenter);
	desc->setWordWrap(true);
	layout->addWidget(desc);

	QLabel* link = new QLabel(
		QStringLiteral("<a href=\"https://github.com/Quantamorph/audioEngineX\">"
					   "github.com/Quantamorph/audioEngineX</a>"),
		&dlg);
	link->setAlignment(Qt::AlignCenter);
	link->setOpenExternalLinks(true);
	layout->addWidget(link);

	QLabel* copyright = new QLabel(QStringLiteral("© 2026 Quantamorph"), &dlg);
	copyright->setAlignment(Qt::AlignCenter);
	copyright->setStyleSheet("color:#8a8a8f; font-size:11px;");
	layout->addWidget(copyright);

	QPushButton* ok = new QPushButton(QStringLiteral("OK"), &dlg);
	ok->setDefault(true);
	QObject::connect(ok, &QPushButton::clicked, &dlg, &QDialog::accept);
	layout->addWidget(ok);

	dlg.exec();
}

} // namespace

AppMenuBar::AppMenuBar(QMenuBar* bar, QObject* parent)
	: QObject(parent) {
	// A slim, audioEngine-tailored menu bar. Height is kept compact so it blends
	// with the 48px sidebar and does not push the page into a scrollbar.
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
	file->addAction("New Project", this, [this] { emit newProjectRequested(); });
	file->addAction("Open Project", this, [this] { emit openProjectRequested(); });
	recentMenu_ = file->addMenu("Open Recent");
	file->addSeparator();
	file->addAction("Save", this, [this] { emit saveProjectRequested(); });
	file->addAction("Save As", this, [this] { emit saveProjectAsRequested(); });
	file->addSeparator();
	file->addAction("Close Project", this, [this] { emit closeProjectRequested(); });
	RefreshRecentMenu();

	// ---- View (workspace navigation) ----
	QMenu* view = bar->addMenu("View");
	view->addAction("Designer", this, [this] { emit pageSelected(0); });
	view->addAction("Plugin Setup", this, [this] { emit pageSelected(1); });
	view->addAction("Assets", this, [this] { emit pageSelected(2); });
	view->addAction("AI Provider", this, [this] { emit pageSelected(3); });
	view->addAction("Exporter", this, [this] { emit pageSelected(4); });

	// ---- Project ----
	QMenu* project = bar->addMenu("Project");
	project->addAction("Export Build Bundle", this, [this] { emit exportRequested(); });

	// ---- Licencing ----
	QMenu* licencing = bar->addMenu("Licencing");
	licencing->addAction("License Plugin", this, [this] { emit licensePluginRequested(); });

	// ---- Help ----
	QMenu* help = bar->addMenu("Help");
	help->addAction("About", this, [this] {
		ShowAboutDialog(qobject_cast<QWidget*>(this->parent()));
	});
}

void AppMenuBar::RefreshRecentMenu() {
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
			emit recentProjectSelected(label);
		});
	}
}

void AppMenuBar::AddRecentProject(const Path& path) {
	if (path.Empty()) return;
	// De-dupe (most-recent-first), then cap.
	recentProjects_.erase(
		std::remove(recentProjects_.begin(), recentProjects_.end(), path),
		recentProjects_.end());
	recentProjects_.insert(recentProjects_.begin(), path);
	if (recentProjects_.size() > 8) recentProjects_.resize(8);
	RefreshRecentMenu();
}

} // namespace ae::designer

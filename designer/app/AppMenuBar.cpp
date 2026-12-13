// audioEngine Designer - menu bar implementation.

#include "AppMenuBar.h"

#include <QAction>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QWidget>

#include <algorithm>

namespace ae::designer {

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
	help->addAction("About audioEngine Designer", this, [this] {
		QMessageBox::about(qobject_cast<QWidget*>(this->parent()), "About audioEngine Designer",
						   "audioEngine Designer\n\n"
						   "A reference host that drives the generation UI and "
						   "persists a plugin project (.aeproj).");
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

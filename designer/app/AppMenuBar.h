// audioEngine Designer - top menu bar (File / View / Project / Licencing / Help).
//
// Builds the slim menu bar on the given QMenuBar and owns the Open Recent
// submenu state (most-recent-first, capped at 8). Actions emit signals;
// MainWindow connects them to the project-lifecycle slots and ShowPage().
// It knows nothing about the controller/session: recent entries are plain
// project paths handed back as strings.

#pragma once

#include <ae/core/Path.h>

#include <QList>
#include <QObject>
#include <QString>

class QMenu;
class QMenuBar;

namespace ae::designer {

class AppMenuBar final : public QObject {
	Q_OBJECT

public:
	AppMenuBar(QMenuBar* bar, QObject* parent = nullptr);

	// Record a project in Open Recent (de-duped, most-recent-first, capped).
	void AddRecentProject(const Path& path);
	[[nodiscard]] const QList<Path>& RecentProjects() const {
		return recentProjects_;
	}

signals:
	void newProjectRequested();
	void openProjectRequested();
	void saveProjectRequested();
	void saveProjectAsRequested();
	void closeProjectRequested();
	void exportRequested();
	void licensePluginRequested();
	// View-menu navigation (stacked-page index).
	void pageSelected(int index);
	// An Open Recent entry was chosen (project path as UTF-8 string).
	void recentProjectSelected(const QString& path);

private:
	void RefreshRecentMenu(); // rebuild the Open Recent submenu

	QMenu* recentMenu_ = nullptr; // Open Recent submenu (rebuilt dynamically)
	QList<Path> recentProjects_;  // most-recent-first, capped
};

} // namespace ae::designer

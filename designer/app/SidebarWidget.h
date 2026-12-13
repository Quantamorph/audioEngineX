// audioEngine Designer - left sidebar (logo + page nav + IDE launcher).
//
// Owns the sidebar chrome that sits left of the stacked pages: the
// audioEngine X header, the five checkable page buttons (Designer /
// Plugin Setup / Assets / AI Provider / Exporter) and the bottom IDE
// launcher button. MainWindow connects pageSelected() to its ShowPage()
// and launchIdeRequested() to its IDE launch flow; the Exporter page
// drives the launcher button's icon/text via LauncherButton().

#pragma once

#include <QWidget>

#include <vector>

class QPushButton;

namespace ae::designer {

class SidebarWidget final : public QWidget {
	Q_OBJECT

public:
	explicit SidebarWidget(QWidget* parent = nullptr);

	// Bottom IDE launcher button (text/icon owned by the Exporter page).
	[[nodiscard]] QPushButton* LauncherButton() const { return ideLauncher_; }

	// Sync the checked (highlighted) nav button with the visible page,
	// whether the page was chosen here or from the View menu.
	void SetCurrentPage(int index);

signals:
	// A nav button was clicked (stacked-page index).
	void pageSelected(int index);
	// The IDE launcher button was clicked.
	void launchIdeRequested();

private:
	std::vector<QPushButton*> navButtons_; // page buttons, in page order
	QPushButton* ideLauncher_ = nullptr;   // bottom-of-sidebar launch button
};

} // namespace ae::designer

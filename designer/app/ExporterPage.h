// audioEngine Designer - Exporter page (installed-IDE scan + launch target).
//
// Owns the IDE list rows and the selection state. The sidebar launcher
// button is created by MainWindow's sidebar; the page adopts it via
// SetLauncherButton() and keeps its icon/text/tooltip in sync. Picking a
// row emits ideSelected(); MainWindow persists the choice into the
// project's build config.

#pragma once

#include <QList>
#include <QWidget>

class QPushButton;
class QVBoxLayout;

namespace ae::designer {

class ExporterPage final : public QWidget {
	Q_OBJECT

public:
	// A detected IDE the Exporter can launch (Visual Studio / VS Code / Xcode).
	struct IdeChoice {
		QString name;     // "Visual Studio 2026"
		QString id;       // "vs2026" | "vscode" | "xcode"
		QString exePath;  // resolved executable / app (empty if not found)
		QString logo;     // short glyph shown in the launcher button
		bool found = false;
	};

	explicit ExporterPage(QWidget* parent = nullptr);

	// Adopt the sidebar launcher button (may be nullptr before the sidebar
	// exists; MainWindow re-sets it once the button is created).
	void SetLauncherButton(QPushButton* button);

	[[nodiscard]] const QList<IdeChoice>& Ides() const { return ides_; }
	[[nodiscard]] int SelectedIndex() const { return selectedIde_; }
	// The selected IDE, or nullptr when none/invalid/not found.
	[[nodiscard]] const IdeChoice* SelectedIde() const;
	[[nodiscard]] int IndexOfIde(const QString& id) const;
	[[nodiscard]] QString DisplayName(const QString& id) const;

	void ScanForIdes(); // probe the system for installed IDEs, then refresh
	// Rebuild the IDE rows + launcher button. projectFolder feeds the
	// launcher tooltip ("Export to <folder> and open <IDE>").
	void RefreshIdeLauncher(const QString& projectFolder);
	// Programmatic selection (no signal): set + refresh.
	void SetSelectedIndex(int index);

signals:
	void ideSelected(int index); // user picked a row

private:
	QList<IdeChoice> ides_;      // detected IDEs, in display order
	int selectedIde_ = -1;       // index into ides_, or -1 for none
	QWidget* ideListHost_ = nullptr;   // IDE rows container
	QVBoxLayout* ideListLayout_ = nullptr;
	QPushButton* ideLauncher_ = nullptr; // adopted sidebar launcher button
	QString projectFolderHint_;        // last folder passed to RefreshIdeLauncher
};

} // namespace ae::designer

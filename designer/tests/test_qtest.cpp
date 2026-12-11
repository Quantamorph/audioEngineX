// QTest smoke tests for the Designer shell.
//
// Covers the two areas the hand-rolled harness in test_qt_app.cpp does not:
//   * navigation - sidebar buttons and View-menu actions switch the stacked
//     page and keep the sidebar highlight in sync (ShowPage/SetCurrentPage);
//   * settings persistence - editing a Plugin Setup field autosaves the
//     project (OnSettingsChanged -> PersistBuildSettings), and reopening the
//     project restores the edited values into the form and window title.
//
// Built only when Qt6 (incl. Test) is found; runs offscreen like the other
// Qt app test.

#include "MainWindow.h"

#include <ae/core/Path.h>
#include <ae/designer/DesignerController.h>

#include <QApplication>
#include <QFileInfo>
#include <QLibraryInfo>
#include <QLineEdit>
#include <QMenu>
#include <QMenuBar>
#include <QPushButton>
#include <QStackedWidget>
#include <QTemporaryDir>
#include <QTest>

using namespace ae;

namespace {

QPushButton* NavButton(ae::designer::MainWindow& window, const QString& text) {
	for (QPushButton* b : window.findChildren<QPushButton*>()) {
		if (b->isCheckable() && b->text() == text) return b;
	}
	return nullptr;
}

QLineEdit* NameEdit(ae::designer::MainWindow& window) {
	for (QLineEdit* e : window.findChildren<QLineEdit*>()) {
		if (e->placeholderText() == QStringLiteral("Plugin name")) return e;
	}
	return nullptr;
}

// LoadProjectPath is a private slot taking ae::Path; invoke it through the
// meta-object (the type is registered in main()).
bool LoadViaSlot(ae::designer::MainWindow& window, const Path& path) {
	return QMetaObject::invokeMethod(&window, "LoadProjectPath",
									 Q_ARG(ae::Path, path));
}

} // namespace

class TestDesignerQTest : public QObject {
	Q_OBJECT

private slots:
	void navigationViaSidebar() {
		ae::designer::MainWindow window;
		window.show();
		QVERIFY(QTest::qWaitForWindowExposed(&window));

		auto* stack = window.findChild<QStackedWidget*>();
		QVERIFY(stack != nullptr);
		QCOMPARE(stack->currentIndex(), 0);

		const struct {
			const char* text;
			int index;
		} kPages[] = {
			{ "Designer", 0 },
			{ "Plugin Setup", 1 },
			{ "Assets", 2 },
			{ "AI Provider", 3 },
			{ "Exporter", 4 },
		};
		for (const auto& page : kPages) {
			auto* btn = NavButton(window, QString::fromLatin1(page.text));
			QVERIFY(btn != nullptr);
			QTest::mouseClick(btn, Qt::LeftButton);
			QCOMPARE(stack->currentIndex(), page.index);
			QVERIFY(btn->isChecked());
		}
	}

	void navigationViaViewMenu() {
		ae::designer::MainWindow window;
		window.show();
		QVERIFY(QTest::qWaitForWindowExposed(&window));

		auto* stack = window.findChild<QStackedWidget*>();
		QVERIFY(stack != nullptr);

		QMenu* viewMenu = nullptr;
		for (QAction* a : window.menuBar()->actions()) {
			if (a->text() == QStringLiteral("View")) viewMenu = a->menu();
		}
		QVERIFY(viewMenu != nullptr);

		QAction* assetsAction = nullptr;
		for (QAction* a : viewMenu->actions()) {
			if (a->text() == QStringLiteral("Assets")) assetsAction = a;
		}
		QVERIFY(assetsAction != nullptr);
		assetsAction->trigger();

		QCOMPARE(stack->currentIndex(), 2);
		auto* assetsBtn = NavButton(window, QStringLiteral("Assets"));
		QVERIFY(assetsBtn != nullptr);
		QVERIFY(assetsBtn->isChecked());
	}

	void settingsPersistAcrossReopen() {
		QTemporaryDir temp;
		QVERIFY(temp.isValid());
		const Path projPath =
			Path(temp.path().toStdString()).Child(String("QTestPersist.aeproj"));
		{
			ae::designer::DesignerController tmp;
			tmp.NewProject("QTestPersist");
			QVERIFY(bool(tmp.SaveProject(projPath)));
		}

		ae::designer::MainWindow window;
		window.show();
		QVERIFY(QTest::qWaitForWindowExposed(&window));
		QVERIFY(LoadViaSlot(window, projPath));
		QVERIFY(window.windowTitle().contains(QStringLiteral("QTestPersist")));

		auto* nameEdit = NameEdit(window);
		QVERIFY(nameEdit != nullptr);
		QCOMPARE(nameEdit->text(), QStringLiteral("QTestPersist"));

		// Edit the name: textChanged -> OnSettingsChanged -> autosave.
		nameEdit->setText(QStringLiteral("QTestPersistRenamed"));
		QCoreApplication::processEvents();

		// The edit reached the .aeproj on disk.
		{
			ae::designer::DesignerController loaded;
			QVERIFY(bool(loaded.LoadProject(projPath)));
			QCOMPARE(QString::fromStdString(
						 loaded.GetProject().description.name.Std()),
					 QStringLiteral("QTestPersistRenamed"));
		}

		// Reopening restores the persisted value into the form and title.
		QVERIFY(LoadViaSlot(window, projPath));
		QCOMPARE(nameEdit->text(), QStringLiteral("QTestPersistRenamed"));
		QVERIFY(window.windowTitle().contains(QStringLiteral("QTestPersistRenamed")));
	}
};

int main(int argc, char** argv) {
	// Prefer the offscreen platform so the test runs without a display server,
	// but only when the plugin ships with this Qt install (QApplication aborts
	// if the requested plugin is missing); otherwise use the native platform.
	// (Mirrors test_qt_app.cpp; must run before QApplication is created.)
	const QString exeDir =
		QFileInfo(QString::fromLocal8Bit(argv[0])).absolutePath();
	const QString offscreenPlugin =
		QLibraryInfo::path(QLibraryInfo::PluginsPath) +
		QStringLiteral("/platforms/qoffscreen.dll");
	const QString deployedPlugin =
		exeDir + QStringLiteral("/platforms/qoffscreen.dll");
	if (QFileInfo::exists(deployedPlugin) || QFileInfo::exists(offscreenPlugin))
		qputenv("QT_QPA_PLATFORM", "offscreen");

	QApplication app(argc, argv);
	qRegisterMetaType<ae::Path>("ae::Path");
	TestDesignerQTest test;
	return QTest::qExec(&test, argc, argv);
}

#include "test_qtest.moc"

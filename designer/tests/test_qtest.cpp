// QTest smoke tests for the Designer shell.
//
// Covers the two areas the hand-rolled harness in test_qt_app.cpp does not:
//   * navigation - sidebar buttons and View-menu actions switch the stacked
//     page and keep the sidebar highlight in sync (ShowPage/SetCurrentPage);
//   * settings persistence - editing a Plugin Setup field autosaves the
//     project (OnSettingsChanged -> PersistBuildSettings), and reopening the
//     project restores the edited values into the form and window title;
//   * custom SVG elements - an .svg dropped into the Custom Ui Elements
//     library loads with a rendered preview and an "SVG" badge, is listed
//     in assets-index.json, and resolves under the project folder when
//     one is set as the assets base;
//   * blank project - shows the default preset card (1072 x 624) with no
//     generated image and an empty Assets gallery (no phantom cards).
//
// Built only when Qt6 (incl. Test) is found; runs offscreen like the other
// Qt app test.

#include "AssetsPage.h"
#include "DesignerPage.h"
#include "MainWindow.h"

#include <ae/core/Path.h>
#include <ae/designer/DesignerController.h>

#include <QApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QLabel>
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

	void customSvgElementLoadsWithPreview() {
		QTemporaryDir temp;
		QVERIFY(temp.isValid());
		const Path projPath =
			Path(temp.path().toStdString()).Child(String("QTestSvg.aeproj"));

		// Drop a valid SVG (and an ignored .txt) into the project's
		// "UI Generation/Custom Ui Elements" library folder.
		const QString libDir = temp.path() +
							   QStringLiteral("/UI Generation/Custom Ui Elements");
		QVERIFY(QDir().mkpath(libDir));
		{
			QFile f(libDir + QStringLiteral("/knob.svg"));
			QVERIFY(f.open(QIODevice::WriteOnly));
			f.write("<svg xmlns=\"http://www.w3.org/2000/svg\" "
					"viewBox=\"0 0 100 50\">"
					"<rect width=\"100\" height=\"50\" fill=\"#5A5A6F\"/>"
					"</svg>");
		}
		{
			QFile f(libDir + QStringLiteral("/notes.txt"));
			QVERIFY(f.open(QIODevice::WriteOnly));
			f.write("not an element");
		}

		ae::designer::AssetsPage page;
		page.SetProjectContext(projPath, QStringLiteral("QTestSvg"));
		page.LoadCustomElements();

		bool sawCaption = false;
		bool sawSvgBadge = false;
		bool sawPixmap = false;
		for (QLabel* label : page.findChildren<QLabel*>()) {
			if (label->text() == QStringLiteral("knob")) sawCaption = true;
			if (label->text() == QStringLiteral("SVG")) sawSvgBadge = true;
			if (!label->pixmap(Qt::ReturnByValue).isNull()) sawPixmap = true;
		}
		QVERIFY(sawCaption);
		QVERIFY(sawSvgBadge);
		QVERIFY(sawPixmap);

		// The machine-readable asset index (for IDE AI assistants) lists
		// the SVG with its kind and dimensions.
		QFile index(temp.path() +
					QStringLiteral("/UI Generation/assets-index.json"));
		QVERIFY(index.exists());
		QVERIFY(index.open(QIODevice::ReadOnly));
		const QString indexText = QString::fromUtf8(index.readAll());
		QVERIFY(indexText.contains(QStringLiteral("knob.svg")));
		QVERIFY(indexText.contains(QStringLiteral("custom-svg")));
		QVERIFY(indexText.contains(QStringLiteral("\"width\": 100")));
	}

	void customElementsUseProjectFolderBase() {
		// With an explicit assets base (the project folder), the libraries
		// resolve under it - not beside the .aeproj - so an IDE/AI opened
		// on the project folder sees the same assets as the Designer.
		QTemporaryDir temp;
		QVERIFY(temp.isValid());
		const QString baseDir = temp.path() + QStringLiteral("/PluginFolder");
		const QString libDir =
			baseDir + QStringLiteral("/UI Generation/Custom Ui Elements");
		QVERIFY(QDir().mkpath(libDir));
		{
			QFile f(libDir + QStringLiteral("/slider.svg"));
			QVERIFY(f.open(QIODevice::WriteOnly));
			f.write("<svg xmlns=\"http://www.w3.org/2000/svg\" "
					"viewBox=\"0 0 40 12\">"
					"<rect width=\"40\" height=\"12\" fill=\"#5A5A6F\"/>"
					"</svg>");
		}
		const Path projPath =
			Path(temp.path().toStdString()).Child(String("Elsewhere.aeproj"));

		ae::designer::AssetsPage page;
		page.SetProjectContext(projPath, QStringLiteral("Elsewhere"),
							   Path(baseDir.toStdString()));
		page.LoadCustomElements();

		bool sawCaption = false;
		for (QLabel* label : page.findChildren<QLabel*>()) {
			if (label->text() == QStringLiteral("slider")) sawCaption = true;
		}
		QVERIFY(sawCaption);

		QFile index(baseDir +
					QStringLiteral("/UI Generation/assets-index.json"));
		QVERIFY(index.exists());
	}

	void blankProjectShowsDefaultPresetCard() {
		// A fresh project has no generated image: the Designer preview
		// shows the default preset card (1072 x 624) and Assets shows the
		// empty state - never a phantom "no preview" variation card.
		QTemporaryDir temp;
		QVERIFY(temp.isValid());
		const Path projPath =
			Path(temp.path().toStdString()).Child(String("QTestBlank.aeproj"));
		{
			ae::designer::DesignerController tmp;
			tmp.NewProject("QTestBlank");
			QVERIFY(bool(tmp.SaveProject(projPath)));
		}

		ae::designer::MainWindow window;
		window.show();
		QVERIFY(QTest::qWaitForWindowExposed(&window));
		QVERIFY(LoadViaSlot(window, projPath));

		auto* designer = window.findChild<ae::designer::DesignerPage*>();
		QVERIFY(designer != nullptr);
		QCOMPARE(designer->SelectedRatio(),
				 ae::designer::DesignerPage::kDefaultRatioIndex);
		QCOMPARE(designer->SelectedRatioW(), 1072.0f);
		QCOMPARE(designer->SelectedRatioH(), 624.0f);

		QLineEdit* wEdit = nullptr;
		QLineEdit* hEdit = nullptr;
		for (QLineEdit* e : window.findChildren<QLineEdit*>()) {
			if (e->placeholderText() == QStringLiteral("W")) wEdit = e;
			if (e->placeholderText() == QStringLiteral("H")) hEdit = e;
		}
		QVERIFY(wEdit != nullptr && hEdit != nullptr);
		QCOMPARE(wEdit->text(), QStringLiteral("1072"));
		QCOMPARE(hEdit->text(), QStringLiteral("624"));

		bool sawEmpty = false;
		bool sawNoPreview = false;
		for (QLabel* label : window.findChildren<QLabel*>()) {
			if (label->text().contains(QStringLiteral("No Plugin UIs yet")))
				sawEmpty = true;
			if (label->text() == QStringLiteral("no preview"))
				sawNoPreview = true;
		}
		QVERIFY(sawEmpty);
		QVERIFY(!sawNoPreview);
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

// audioEngine Designer - Qt desktop app entry point (optional).
//
// This is the ONLY translation unit that pulls in Qt. It is compiled only when
// Qt6 is found (see designer/CMakeLists.txt). The real UI (the three-ribbon
// ChatGPT-style shell: Designer / Settings / Assets) lives in MainWindow and is
// built on the Qt-free ae::designer core.

#include "MainWindow.h"

#include <QApplication>

int main(int argc, char* argv[]) {
	QApplication app(argc, argv);
	ae::designer::MainWindow window;
	// Open maximized: the state is set before the window is shown so the first
	// paint already fills the screen.
	window.setWindowState(Qt::WindowMaximized);
	window.show();
	return app.exec();
}
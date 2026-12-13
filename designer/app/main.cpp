// audioEngine Designer - Qt desktop app entry point (optional).
//
// This is the ONLY translation unit that pulls in Qt. It is compiled only when
// Qt6 is found (see designer/CMakeLists.txt). The real UI (the three-ribbon
// ChatGPT-style shell: Designer / Settings / Assets) lives in MainWindow and is
// built on the Qt-free ae::designer core.

#include "MainWindow.h"

#include <QApplication>
#include <cstdio>

#if defined(Q_OS_WIN)
#include <windows.h>
#endif

int main(int argc, char* argv[]) {
#if defined(Q_OS_WIN)
	// The app is a GUI-subsystem executable (WIN32_EXECUTABLE in
	// designer/CMakeLists.txt), so end users never see a console window.
	// Developers can set AE_DESIGNER_CONSOLE=1 to attach the parent
	// terminal and see stdout/stderr (qDebug, printf) while debugging.
	if (qEnvironmentVariableIsSet("AE_DESIGNER_CONSOLE")) {
		if (AttachConsole(ATTACH_PARENT_PROCESS)) {
			FILE* dummy = nullptr;
			freopen_s(&dummy, "CONOUT$", "w", stdout);
			freopen_s(&dummy, "CONOUT$", "w", stderr);
		}
	}
#endif
	QApplication app(argc, argv);
	ae::designer::MainWindow window;
	// Open maximized: the state is set before the window is shown so the first
	// paint already fills the screen.
	window.setWindowState(Qt::WindowMaximized);
	window.show();
	return app.exec();
}
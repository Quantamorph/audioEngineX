// audioEngine Designer - slice review dialog.
//
// Visual editor for an ae_ui_slice manifest: shows the elements layer
// with every control's box + pivot overlaid; boxes and pivots can be
// dragged with the mouse. "Re-slice" writes the manifest back and runs
// ae_ui_slice (when found next to the Designer executable) so the
// Custom Ui Elements update live via the Assets watcher. "Import to
// Design" hands the manifest + slice-report to MainWindow, which
// imports them into the AEUIS via DesignerController.

#pragma once

#include <ae/core/Path.h>

#include <QDialog>
#include <QPoint>
#include <QRect>
#include <QString>

#include <vector>

class QListWidget;

namespace ae::designer {

struct SliceControl {
	QString name;
	QString type;
	QRect box;	 // image coordinates
	QPoint pivot; // image coordinates (valid when hasPivot)
	bool hasPivot = false;
};

class SliceCanvas; // defined in SliceReviewDialog.cpp

class SliceReviewDialog final : public QDialog {
	Q_OBJECT

public:
	SliceReviewDialog(const ae::Path& manifestPath,
					  const ae::Path& elementsPath,
					  const ae::Path& customDir, QWidget* parent = nullptr);

signals:
	void statusMessage(const QString& text);
	// Import the current manifest + slice-report into the design.
	void importRequested(const QString& manifestPath,
						 const QString& reportPath);

private:
	void LoadManifest();
	void SaveManifest();
	void Reslice();
	void SyncListSelection();

	ae::Path manifestPath_;
	ae::Path elementsPath_;
	ae::Path customDir_;

	std::vector<SliceControl> controls_;
	int selected_ = -1;

	SliceCanvas* canvas_ = nullptr;
	QListWidget* list_ = nullptr;
};

} // namespace ae::designer

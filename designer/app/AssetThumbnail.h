// audioEngine Designer - Qt asset thumbnail (M14).
//
// One segmented element of the approved plugin (the Assets ribbon). Each AEUIS
// node is "cut out" as its own item: the thumbnail paints just that widget's
// resolved style so the user sees the segmented building blocks the AI models
// would extract from the approved design.

#pragma once

#include <ae/designer/DesignerViewModel.h>

#include <QWidget>

namespace ae::designer {

class AssetThumbnail final : public QWidget {
	Q_OBJECT

public:
	explicit AssetThumbnail(const ViewItem& item, QWidget* parent = nullptr);

private:
	void paintEvent(QPaintEvent* ev) override;

	ViewItem item_;
};

} // namespace ae::designer
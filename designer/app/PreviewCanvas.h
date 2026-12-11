// audioEngine Designer - Qt preview canvas (M14).
//
// Renders a Qt-free DesignerViewModel (flat, absolute-rect items) with QPainter.
// This is the "actual Plugin Generated Result" pane of the Designer ribbon: it
// paints each item's background, text, and a simple knob/slider glyph so the user
// sees the generated interface without any platform GUI toolkit in the core.

#pragma once

#include <ae/designer/DesignerViewModel.h>

#include <QWidget>
#include <QString>
#include <QImage>
#include <QTimer>
#include <vector>

namespace ae::designer {

class PreviewCanvas final : public QWidget {
	Q_OBJECT

public:
	explicit PreviewCanvas(QWidget* parent = nullptr);

	// Replace the rendered view-model. The canvas resizes to the design viewport.
	void SetViewModel(const DesignerViewModel& vm);

	// Concept mode: show a single empty frame at the given aspect ratio (w:h)
	// instead of the decomposed items. Used before the first generation so the
	// center shows a shape that tracks the chosen Plugin Ratio.
	void SetAspectConcept(f32 aspectW, f32 aspectH);

	// Leave concept mode and return to an empty canvas.
	void ClearConcept();

	// Image mode: show the actual generated PNG (the real AI result) fitted into
	// the widget at its own aspect ratio, replacing the ratio placeholder. Pass
	// empty bytes to drop back to the decomposed view-model rendering. Returns
	// true when the image decoded and is now shown; false when the bytes were
	// empty or not decodable (the previous mode is kept).
	bool SetImage(const std::vector<unsigned char>& pngBytes);

	// Loading mode: paint an animated fractal-noise grid of pastel squares while a
	// generation is in progress. The aspect ratio matches the chosen Plugin Ratio.
	void StartLoading(f32 aspectW, f32 aspectH);
	void StopLoading();

private:
	void paintEvent(QPaintEvent* ev) override;
	void onAnimTick();

	std::vector<ViewItem> items_;
	f32 width_ = 0.0f;
	f32 height_ = 0.0f;
	bool concept_ = false;
	f32 conceptW_ = 3.0f;
	f32 conceptH_ = 2.0f;
	QString conceptLabel_;

	bool imageMode_ = false;
	QImage image_;
	// When a ratio preset is picked while an image is shown, the frame reshapes
	// to the new aspect and the current image is fitted inside it.
	bool imageAspect_ = false;
	f32 imageAspectW_ = 3.0f;
	f32 imageAspectH_ = 2.0f;

	bool loading_ = false;
	f32 loadingW_ = 3.0f;
	f32 loadingH_ = 2.0f;
	double animPhase_ = 0.0;
	QTimer* animTimer_ = nullptr;
};

} // namespace ae::designer
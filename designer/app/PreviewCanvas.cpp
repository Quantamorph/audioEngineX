// audioEngine Designer - Qt preview canvas implementation (M14).

#include "PreviewCanvas.h"

#include <QPainter>
#include <QPaintEvent>
#include <cmath>

namespace ae::designer {

PreviewCanvas::PreviewCanvas(QWidget* parent) : QWidget(parent) {
	setMinimumSize(400, 300);
	setAutoFillBackground(false);
	// No fixed size: the canvas follows the Designer page so the preview scales
	// with the window instead of staying at a hard-coded box.
	setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
	animTimer_ = new QTimer(this);
	animTimer_->setInterval(120);
	connect(animTimer_, &QTimer::timeout, this, &PreviewCanvas::onAnimTick);
}

void PreviewCanvas::StartLoading(f32 aspectW, f32 aspectH) {
	loadingW_ = aspectW > 0.0f ? aspectW : 3.0f;
	loadingH_ = aspectH > 0.0f ? aspectH : 2.0f;
	loading_ = true;
	imageMode_ = false;
	concept_ = false;
	animPhase_ = 0.0;
	if (!animTimer_->isActive()) animTimer_->start();
	update();
}

void PreviewCanvas::StopLoading() {
	loading_ = false;
	if (animTimer_->isActive()) animTimer_->stop();
	update();
}

void PreviewCanvas::onAnimTick() {
	animPhase_ += 0.35;
	update();
}

void PreviewCanvas::SetViewModel(const DesignerViewModel& vm) {
	items_ = vm.Items();
	width_ = vm.Width();
	height_ = vm.Height();
	concept_ = false;
	update();
}

void PreviewCanvas::SetAspectConcept(f32 aspectW, f32 aspectH) {
	concept_ = true;
	conceptW_ = aspectW > 0.0f ? aspectW : 3.0f;
	conceptH_ = aspectH > 0.0f ? aspectH : 2.0f;
	conceptLabel_ = QString::number(conceptW_) + " \u00d7 " +
					QString::number(conceptH_);
	// Picking a ratio preset means "start a new blank size": drop any currently
	// shown generated image and show the empty ratio placeholder instead. The
	// real image only comes back when its variation thumbnail is clicked.
	imageMode_ = false;
	imageAspect_ = false;
	image_ = QImage();
	items_.clear();
	width_ = conceptW_;
	height_ = conceptH_;
	// The ratio-shaped frame is fitted inside whatever box the layout gives the
	// widget, so the shape tracks the chosen ratio at any window size.
	update();
}

void PreviewCanvas::ClearConcept() {
	concept_ = false;
	conceptLabel_.clear();
	items_.clear();
	update();
}

bool PreviewCanvas::SetImage(const std::vector<unsigned char>& pngBytes) {
	if (pngBytes.empty()) {
		imageMode_ = false;
		image_ = QImage();
		update();
		return false;
	}
	QImage img = QImage::fromData(pngBytes.data(),
								  static_cast<int>(pngBytes.size()));
	if (img.isNull()) {
		// Not a decodable image: keep the previous mode rather than blanking out.
		return false;
	}
	image_ = std::move(img);
	imageMode_ = true;
	concept_ = false;
	update();
	return true;
}

static QColor ToQ(u32 argb) {
	const int a = (argb >> 24) & 0xFF;
	const int r = (argb >> 16) & 0xFF;
	const int g = (argb >> 8) & 0xFF;
	const int b = argb & 0xFF;
	return QColor(r, g, b, a);
}

void PreviewCanvas::paintEvent(QPaintEvent*) {
	QPainter p(this);

	// Loading mode: an animated fractal-noise grid of pastel squares. Each cell's
	// color index is chosen by layered value noise over (cellX, cellY, phase), so
	// squares flicker and coalesce randomly while a generation runs.
	if (loading_) {
		// Fill the whole widget so no unpainted (black) area shows around the
		// ratio-shaped grid.
		p.fillRect(rect(), QColor(0xff, 0xff, 0xff));
		const f32 boxW = static_cast<f32>(width());
		const f32 boxH = static_cast<f32>(height());
		const f32 ar = loadingW_ / loadingH_;
		f32 fw = boxW;
		f32 fh = fw / ar;
		if (fh > boxH) { fh = boxH; fw = fh * ar; }
		const QRectF r((boxW - fw) * 0.5, (boxH - fh) * 0.5, fw, fh);

		static const QColor kPastels[3] = {
			QColor(0xf6, 0xc9, 0xd6), // pastel pink
			QColor(0xc9, 0xe4, 0xf6), // pastel blue
			QColor(0xd6, 0xf6, 0xcf), // pastel green
		};

		const int cols = 14;
		const int rows = std::max(4, static_cast<int>(cols / (ar > 0 ? ar : 1.0f)));
		const double cw = fw / cols;
		const double ch = fh / rows;

		p.setRenderHint(QPainter::Antialiasing, false);
		auto hash = [](int x, int y, int t) {
			unsigned int h = static_cast<unsigned int>(x * 73856093) ^
							 static_cast<unsigned int>(y * 19349663) ^
							 static_cast<unsigned int>(t * 83492791);
			h ^= h >> 13; h *= 0x5bd1e995; h ^= h >> 15;
			return h;
		};
		const int t = static_cast<int>(animPhase_);
		for (int gy = 0; gy < rows; ++gy) {
			for (int gx = 0; gx < cols; ++gx) {
				// Two noise octaves: a slow drift + a fast flicker.
				const unsigned int n1 = hash(gx, gy, t / 3);
				const unsigned int n2 = hash(gx, gy, t);
				const int idx = static_cast<int>((n1 ^ (n2 & 0xFF)) % 3u);
				p.fillRect(QRectF(r.x() + gx * cw, r.y() + gy * ch, cw + 1.0,
								  ch + 1.0),
						   kPastels[idx]);
			}
		}
		// Subtle rounded outline to match the rest of the module.
		p.setPen(QPen(QColor(0xc8, 0xc8, 0xce), 1));
		p.setBrush(Qt::NoBrush);
		p.drawRoundedRect(r, 6.0, 6.0);
		return;
	}

	// Image mode: draw the actual generated PNG fitted into the widget at its
	// own aspect ratio. This is the real AI result shown in place of the ratio
	// placeholder once a generation succeeds.
	if (imageMode_ && !image_.isNull()) {
		const QSizeF isz(image_.width(), image_.height());
		const f32 boxW = static_cast<f32>(width());
		const f32 boxH = static_cast<f32>(height());
		// The frame the image is fitted into: either the widget box, or a
		// ratio-shaped rect (when a preset was picked after generation).
		f32 frameW = boxW;
		f32 frameH = boxH;
		if (imageAspect_ && imageAspectW_ > 0.0f && imageAspectH_ > 0.0f) {
			const f32 ar = imageAspectW_ / imageAspectH_;
			frameW = boxW;
			frameH = boxW / ar;
			if (frameH > boxH) {
				frameH = boxH;
				frameW = boxH * ar;
			}
		}
		f32 scale = 1.0f;
		if (isz.width() > 0.0 && isz.height() > 0.0) {
			scale = frameW / static_cast<f32>(isz.width());
			if (isz.height() * scale > frameH)
				scale = frameH / static_cast<f32>(isz.height());
		}
		const f32 dw = static_cast<f32>(isz.width()) * scale;
		const f32 dh = static_cast<f32>(isz.height()) * scale;
		const QRectF target((boxW - dw) * 0.5, (boxH - dh) * 0.5, dw, dh);
		p.setRenderHint(QPainter::SmoothPixmapTransform, true);
		p.drawImage(target, image_);
		return;
	}

	// Concept mode: a single neutral frame sized to the chosen Plugin Ratio,
	// scaled to fill the widget box. The widget backdrop is left unpainted (the
	// page behind it is white) so no dark box surrounds the shape.
	if (concept_) {
		const f32 boxW = static_cast<f32>(width());
		const f32 boxH = static_cast<f32>(height());
		const f32 ar = conceptW_ / conceptH_;
		f32 fw = boxW;
		f32 fh = fw / ar;
		if (fh > boxH) { fh = boxH; fw = fh * ar; }
		const QRectF r((boxW - fw) * 0.5, (boxH - fh) * 0.5, fw, fh);
		// Match the preset module: gray fill with the same 1px rounded outline.
		p.setRenderHint(QPainter::Antialiasing, true);
		p.setPen(QPen(QColor(0xc8, 0xc8, 0xce), 1));
		p.setBrush(QColor(0xe6, 0xe2, 0xdf));
		p.drawRoundedRect(r, 6.0, 6.0);
		p.setPen(QColor(0x50, 0x50, 0x56));
		const QFont f = p.font();
		p.setFont(QFont(f.family(), 11, QFont::DemiBold));
		p.drawText(r, Qt::AlignCenter, conceptLabel_);
		return;
	}

	// Normal mode: fit the design viewport into the widget, preserving its aspect
	// ratio, and scale every item by the same factor. This keeps the preview
	// adapting to the window size.
	const f32 boxW = static_cast<f32>(width());
	const f32 boxH = static_cast<f32>(height());
	f32 scale = 1.0f;
	f32 offX = 0.0f;
	f32 offY = 0.0f;
	if (width_ > 0.0f && height_ > 0.0f) {
		scale = boxW / width_;
		if (height_ * scale > boxH) scale = boxH / height_;
		offX = (boxW - width_ * scale) * 0.5;
		offY = (boxH - height_ * scale) * 0.5;
	}

	p.save();
	p.translate(offX, offY);
	p.scale(scale, scale);

	for (const ViewItem& it : items_) {
		const QRectF r(it.x, it.y, it.w, it.h);
		switch (it.kind) {
			case ViewItemKind::Panel:
				p.fillRect(r, ToQ(it.background));
				break;
			case ViewItemKind::Label:
				p.setPen(ToQ(it.foreground));
				p.drawText(r, Qt::AlignLeft | Qt::AlignVCenter,
						   QString::fromStdString(it.text.Std()));
				break;
			case ViewItemKind::Button:
				p.fillRect(r, ToQ(it.background));
				p.setPen(ToQ(it.foreground));
				p.drawText(r, Qt::AlignCenter,
						   QString::fromStdString(it.text.Std()));
				break;
			case ViewItemKind::Slider: {
				p.fillRect(r, ToQ(it.background));
				const QRectF fill(r.x(), r.y(), r.width() * 0.5, r.height());
				p.fillRect(fill, ToQ(it.foreground));
				break;
			}
			case ViewItemKind::Knob: {
				p.setBrush(ToQ(it.background));
				p.setPen(ToQ(it.foreground));
				p.drawEllipse(r);
				break;
			}
		}
	}

	// Outline the design viewport.
	p.setPen(QColor(0x40, 0x40, 0x40));
	p.drawRect(QRectF(0, 0, width_, height_));
	p.restore();
}

} // namespace ae::designer
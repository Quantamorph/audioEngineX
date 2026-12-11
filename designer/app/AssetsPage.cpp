// audioEngine Designer - Assets page implementation (MASTER PLUGIN UI galleries).

#include "AssetsPage.h"

#include <ae/core/File.h>

#include <QCheckBox>
#include <QDialog>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QFrame>
#include <QHBoxLayout>
#include <QIcon>
#include <QImage>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QLayout>
#include <QListWidget>
#include <QPainter>
#include <QPixmap>
#include <QPushButton>
#include <QRegularExpression>
#include <QSpinBox>
#include <QStringList>
#include <QVBoxLayout>

#include <algorithm>
#include <string>
#include <utility>

using namespace ae;

namespace {

QString Qs(const ae::String& s) { return QString::fromStdString(s.Std()); }

// Remove every item from a layout, recursively deleting widgets held by
// nested row layouts too (deleting a layout alone orphans its widgets,
// leaving stale cards visible behind freshly built ones).
void ClearLayoutItems(QLayout* lay) {
	QLayoutItem* item = nullptr;
	while ((item = lay->takeAt(0)) != nullptr) {
		if (QWidget* w = item->widget())
			w->deleteLater();
		else if (QLayout* sub = item->layout())
			ClearLayoutItems(sub);
		delete item;
	}
}

// Painter-drawn "+" icon, geometrically centered in its pixmap (font glyph
// centering in QPushButton text drifts off-center, so draw the plus instead).
QIcon MakePlusIcon(int buttonSize, const QColor& normalColor,
				   const QColor& activeColor) {
	auto makePixmap = [&](const QColor& c) {
		const int px = buttonSize * 2; // 2x for crispness
		QPixmap pm(px, px);
		pm.fill(Qt::transparent);
		QPainter p(&pm);
		p.setRenderHint(QPainter::Antialiasing);
		p.setPen(Qt::NoPen);
		p.setBrush(c);
		const double len = px * 0.44;
		const double thick = px * 0.08;
		const double x = (px - len) / 2.0;
		const double y = (px - thick) / 2.0;
		const double r = thick / 2.0;
		p.drawRoundedRect(QRectF(x, y, len, thick), r, r);
		p.drawRoundedRect(QRectF(y, x, thick, len), r, r);
		return pm;
	};
	QIcon icon;
	icon.addPixmap(makePixmap(normalColor), QIcon::Normal);
	icon.addPixmap(makePixmap(activeColor), QIcon::Active);
	return icon;
}

} // namespace

namespace ae::designer {

AssetsPage::AssetsPage(QWidget* parent)
	: QWidget(parent) {
	setStyleSheet("QWidget { background:#ffffff; }");
	auto* v = new QVBoxLayout(this);
	v->setAlignment(Qt::AlignHCenter);
	v->setContentsMargins(24, 151, 24, 24);
	v->setSpacing(18);

	auto* title = new QLabel("MASTER PLUGIN UI", this);
	title->setAlignment(Qt::AlignLeft);
	title->setStyleSheet("color:#6e6e6e; font-size:11px; font-weight:700;");
	v->addWidget(title);

	// Card-style gallery (ChatGPT grid), rebuilt in RefreshAssets.
	assetGallery_ = new QWidget(this);
	assetGrid_ = new QVBoxLayout(assetGallery_);
	assetGrid_->setAlignment(Qt::AlignTop | Qt::AlignHCenter);
	assetGrid_->setSpacing(14);
	v->addWidget(assetGallery_, 1);

	auto* bgTitle = new QLabel("UI BACKGROUNDS", this);
	bgTitle->setAlignment(Qt::AlignLeft);
	bgTitle->setStyleSheet("color:#6e6e6e; font-size:11px; font-weight:700;");
	v->addWidget(bgTitle);

	auto* bgGallery = new QWidget(this);
	auto* bgGrid = new QVBoxLayout(bgGallery);
	bgGrid->setAlignment(Qt::AlignTop | Qt::AlignHCenter);
	bgGrid->setSpacing(14);
	v->addWidget(bgGallery, 1);
	bgGallery_ = bgGallery;
	bgGrid_ = bgGrid;

	auto* elTitle = new QLabel("UI ELEMENTS", this);
	elTitle->setAlignment(Qt::AlignLeft);
	elTitle->setStyleSheet("color:#6e6e6e; font-size:11px; font-weight:700;");
	v->addWidget(elTitle);

	auto* elGallery = new QWidget(this);
	auto* elGrid = new QVBoxLayout(elGallery);
	elGrid->setAlignment(Qt::AlignTop | Qt::AlignHCenter);
	elGrid->setSpacing(14);
	v->addWidget(elGallery, 1);
	elGallery_ = elGallery;
	elGrid_ = elGrid;

	auto* cuTitle = new QLabel("CUSTOM UI ELEMENTS", this);
	cuTitle->setStyleSheet("color:#6e6e6e; font-size:11px; font-weight:700;");
	v->addWidget(cuTitle);

	auto* cuGallery = new QWidget(this);
	auto* cuGrid = new QVBoxLayout(cuGallery);
	cuGrid->setAlignment(Qt::AlignTop | Qt::AlignHCenter);
	cuGrid->setSpacing(14);
	v->addWidget(cuGallery, 1);
	cuGallery_ = cuGallery;
	cuGrid_ = cuGrid;
}

void AssetsPage::SetProjectContext(const Path& projectPath,
							const QString& projectName) {
	projectPath_ = projectPath;
	projectName_ = projectName;
}

std::string AssetsPage::ProjectStem() const {
	QString name = projectName_.trimmed();
	if (name.isEmpty()) name = QStringLiteral("Untitled");
	name.replace(QRegularExpression(QStringLiteral("[^A-Za-z0-9._-]+")),
				 QStringLiteral("_"));
	return name.toStdString();
}

QString AssetsPage::DisplayName() const {
	QString name = projectName_.trimmed();
	if (name.isEmpty()) name = QStringLiteral("Untitled");
	return name;
}

void AssetsPage::RefreshAssets(const std::vector<VariationCard>& cards) {
	// Clear the existing cards.
	ClearLayoutItems(assetGrid_);

	// Show every generated Plugin UI (session variation) at its original
	// dimensions. The newest (first) one is the Master and gets a ribbon.
	if (cards.empty()) {
		auto* empty = new QLabel("No Plugin UIs yet - generate one in the Designer",
						assetGallery_);
		empty->setStyleSheet("color:#8a8a8f; font-size:14px;");
		empty->setAlignment(Qt::AlignHCenter);
		assetGrid_->addWidget(empty);
		assetGrid_->addStretch();
		return;
	}

	auto* row = new QHBoxLayout();
	row->setSpacing(14);
	int colCount = 0;
	for (const auto& cardData : cards) {
		auto* card = new QFrame(assetGallery_);
		card->setStyleSheet("QFrame { border:none; }");
		auto* cv = new QVBoxLayout(card);
		cv->setContentsMargins(10, 10, 10, 10);
		cv->setSpacing(6);

		// Thumbnail at the variation's original pixel size (scaled down only if
		// it is larger than the gallery cell).
		auto* thumb = new QLabel(card);
		QPixmap pm = QPixmap::fromImage(
			QImage::fromData(cardData.image.data(),
						static_cast<int>(cardData.image.size())));
		if (!pm.isNull()) {
			const int maxW = 260, maxH = 200;
			if (pm.width() > maxW || pm.height() > maxH)
				pm = pm.scaled(maxW, maxH, Qt::KeepAspectRatio,
						Qt::SmoothTransformation);
			thumb->setPixmap(pm);
	} else {
			thumb->setText("no preview");
			thumb->setStyleSheet("color:#8a8a8f; font-size:12px;");
	}
		thumb->setAlignment(Qt::AlignCenter);
		cv->addWidget(thumb, 0, Qt::AlignHCenter);

		auto* caption = new QLabel(cardData.caption, card);
		caption->setStyleSheet("color:#202123; font-size:12px;");
		caption->setAlignment(Qt::AlignHCenter);
		cv->addWidget(caption);

		row->addWidget(card);
		if (++colCount >= 4) {
			assetGrid_->addLayout(row);
			row = new QHBoxLayout();
			row->setSpacing(14);
			colCount = 0;
		}
	}
	if (colCount > 0) assetGrid_->addLayout(row);
	assetGrid_->addStretch();
}

void AssetsPage::AddBackground(const std::vector<u8>& png) {
	backgrounds_.push_back(png);
}

void AssetsPage::AddElements(const std::vector<u8>& png) {
	elements_.push_back(png);
}

Path AssetsPage::UiBackgroundsDir() {
	// Sibling of "<Project>DesigneUi": "UI Generation/Ui Backgrounds".
	Path base = !projectPath_.Empty()
					? projectPath_.Parent()
					: File::CurrentWorkingDirectory().Value();
	const Path genRoot = base.Child(String("UI Generation"));
	const Path dir = genRoot.Child(String("Ui Backgrounds"));
	if (!File::CreateDirectories(dir)) return Path();
	return dir;
}

void AssetsPage::LoadBackgrounds() {
	backgrounds_.clear();
	const Path dir = UiBackgroundsDir();
	if (dir.Empty()) return;
	const std::string stem = ProjectStem();
	// Discover "<Project>-bg-<n>.<ext>" files, ordered by n ascending.
	std::vector<std::pair<int, Path>> found;
	int lastFoundN = 0;
	for (int n = 1; n < 100000; ++n) {
		bool any = false;
		for (const char* ext : { "png", "jpg" }) {
			const std::string file = stem + "-bg-" + std::to_string(n) + "." + ext;
			const Path p = dir.Child(String(file));
			if (!File::Exists(p)) continue;
			found.emplace_back(n, p);
			any = true;
			break;
		}
		if (any) {
			lastFoundN = n;
		} else if (n > lastFoundN + 4) {
			// Allow sparse ids but stop a little past the last known file.
			break;
		}
	}
	for (auto& kv : found) {
		auto bytes = File::ReadAllBytes(kv.second);
		if (bytes.HasValue() && !bytes.Value().empty())
			backgrounds_.push_back(std::move(bytes.Value()));
	}
	RefreshBackgrounds();
}

void AssetsPage::LoadElements() {
	elements_.clear();
	const Path dir = UiElementsDir();
	if (dir.Empty()) return;
	const std::string stem = ProjectStem();
	// Discover "<Project>-el-<n>.<ext>" files, ordered by n ascending.
	std::vector<std::pair<int, Path>> found;
	int lastFoundN = 0;
	for (int n = 1; n < 100000; ++n) {
		bool any = false;
		for (const char* ext : { "png", "jpg" }) {
			const std::string file = stem + "-el-" + std::to_string(n) + "." + ext;
			const Path p = dir.Child(String(file));
			if (!File::Exists(p)) continue;
			found.emplace_back(n, p);
			any = true;
			break;
		}
		if (any) {
			lastFoundN = n;
		} else if (n > lastFoundN + 4) {
			// Allow sparse ids but stop a little past the last known file.
			break;
		}
	}
	for (auto& kv : found) {
		auto bytes = File::ReadAllBytes(kv.second);
		if (bytes.HasValue() && !bytes.Value().empty())
			elements_.push_back(std::move(bytes.Value()));
	}
	RefreshElements();
}

void AssetsPage::SaveBackground(const std::vector<u8>& png) {
	const Path dir = UiBackgroundsDir();
	if (dir.Empty()) return;
	const std::string stem = ProjectStem();
	std::string ext = "png";
	const auto& b = png;
	if (b.size() >= 3 && b[0] == 0xFF && b[1] == 0xD8 && b[2] == 0xFF)
		ext = "jpg";
	// Pick the next number from the files actually on disk (highest existing
	// number + 1), never from the in-memory count: numbering can have gaps
	// (e.g. no bg-1/bg-3), which made count-based numbering overwrite an
	// existing background. Never overwrite an existing file.
	auto bgPath = [&dir, &stem](int num, const char* e) {
		return dir.Child(String(stem + "-bg-" + std::to_string(num) + "." + e));
	};
	int maxN = 0;
	for (int num = 1; num < 100000; ++num) {
		if (File::Exists(bgPath(num, "png")) || File::Exists(bgPath(num, "jpg")))
			maxN = num;
		else if (num > maxN + 4)
			break;
	}
	int n = maxN + 1;
	while (File::Exists(bgPath(n, "png")) || File::Exists(bgPath(n, "jpg")))
		++n;
	const std::string file = stem + "-bg-" + std::to_string(n) + "." + ext;
	File::WriteAllBytes(dir.Child(String(file)), png);
}

Path AssetsPage::UiElementsDir() {
	// Sibling of "<Project>DesigneUi": "UI Generation/Ui Elements".
	Path base = !projectPath_.Empty()
					? projectPath_.Parent()
					: File::CurrentWorkingDirectory().Value();
	const Path genRoot = base.Child(String("UI Generation"));
	const Path dir = genRoot.Child(String("Ui Elements"));
	if (!File::CreateDirectories(dir)) return Path();
	return dir;
}

void AssetsPage::SaveElements(const std::vector<u8>& png) {
	const Path dir = UiElementsDir();
	if (dir.Empty()) return;
	const std::string stem = ProjectStem();
	std::string ext = "png";
	const auto& b = png;
	if (b.size() >= 3 && b[0] == 0xFF && b[1] == 0xD8 && b[2] == 0xFF)
		ext = "jpg";
	// Same never-overwrite disk numbering as SaveBackground (see there).
	auto elPath = [&dir, &stem](int num, const char* e) {
		return dir.Child(String(stem + "-el-" + std::to_string(num) + "." + e));
	};
	int maxN = 0;
	for (int num = 1; num < 100000; ++num) {
		if (File::Exists(elPath(num, "png")) || File::Exists(elPath(num, "jpg")))
			maxN = num;
		else if (num > maxN + 4)
			break;
	}
	int n = maxN + 1;
	while (File::Exists(elPath(n, "png")) || File::Exists(elPath(n, "jpg")))
		++n;
	const std::string file = stem + "-el-" + std::to_string(n) + "." + ext;
	File::WriteAllBytes(dir.Child(String(file)), png);
}

void AssetsPage::RefreshBackgrounds() {
	if (!bgGrid_) return;
	ClearLayoutItems(bgGrid_);
	if (backgrounds_.empty()) {
		auto* empty = new QLabel("No backgrounds yet - hover a variation and "
								 "click Extract Background",
								 bgGallery_);
		empty->setStyleSheet("color:#8a8a8f; font-size:14px;");
		bgGrid_->addWidget(empty);
		bgGrid_->addStretch();
		return;
	}
	auto* row = new QHBoxLayout();
	row->setSpacing(14);
	int colCount = 0;
	for (const auto& img : backgrounds_) {
		auto* card = new QFrame(bgGallery_);
		card->setStyleSheet("QFrame { border:none; }");
		auto* cv = new QVBoxLayout(card);
		cv->setContentsMargins(10, 10, 10, 10);
		cv->setSpacing(6);

		auto* thumb = new QLabel(card);
		QPixmap pm = QPixmap::fromImage(
			QImage::fromData(img.data(), static_cast<int>(img.size())));
		if (!pm.isNull()) {
			const int maxW = 260, maxH = 200;
			if (pm.width() > maxW || pm.height() > maxH)
				pm = pm.scaled(maxW, maxH, Qt::KeepAspectRatio,
							   Qt::SmoothTransformation);
			thumb->setPixmap(pm);
		} else {
			thumb->setText("no preview");
			thumb->setStyleSheet("color:#8a8a8f; font-size:12px;");
		}
		thumb->setAlignment(Qt::AlignCenter);
		cv->addWidget(thumb, 0, Qt::AlignHCenter);

		const QString proj = DisplayName();
		auto* caption = new QLabel(proj + "-bg", card);
		caption->setStyleSheet("color:#202123; font-size:12px;");
		caption->setAlignment(Qt::AlignHCenter);
		cv->addWidget(caption);

		row->addWidget(card);
		if (++colCount >= 4) {
			bgGrid_->addLayout(row);
			row = new QHBoxLayout();
			row->setSpacing(14);
			colCount = 0;
		}
	}
	if (colCount > 0) bgGrid_->addLayout(row);
	bgGrid_->addStretch();
}

void AssetsPage::RefreshElements() {
	if (!elGrid_) return;
	ClearLayoutItems(elGrid_);
	if (elements_.empty()) {
		auto* empty = new QLabel("No UI elements yet - hover a variation and "
								 "click Extract Ui Elements",
								 elGallery_);
		empty->setStyleSheet("color:#8a8a8f; font-size:14px;");
		elGrid_->addWidget(empty);
		elGrid_->addStretch();
		return;
	}
	auto* row = new QHBoxLayout();
	row->setSpacing(14);
	int colCount = 0;
	for (const auto& img : elements_) {
		auto* card = new QFrame(elGallery_);
		card->setStyleSheet("QFrame { border:none; }");
		auto* cv = new QVBoxLayout(card);
		cv->setContentsMargins(10, 10, 10, 10);
		cv->setSpacing(6);

		auto* thumb = new QLabel(card);
		QPixmap pm = QPixmap::fromImage(
			QImage::fromData(img.data(), static_cast<int>(img.size())));
		if (!pm.isNull()) {
			const int maxW = 260, maxH = 200;
			if (pm.width() > maxW || pm.height() > maxH)
				pm = pm.scaled(maxW, maxH, Qt::KeepAspectRatio,
							   Qt::SmoothTransformation);
			thumb->setPixmap(pm);
		} else {
			thumb->setText("no preview");
			thumb->setStyleSheet("color:#8a8a8f; font-size:12px;");
		}
		thumb->setAlignment(Qt::AlignCenter);
		cv->addWidget(thumb, 0, Qt::AlignHCenter);

		const QString proj = DisplayName();
		auto* caption = new QLabel(proj + "-el", card);
		caption->setStyleSheet("color:#202123; font-size:12px;");
		caption->setAlignment(Qt::AlignHCenter);
		cv->addWidget(caption);

		row->addWidget(card);
		if (++colCount >= 4) {
			elGrid_->addLayout(row);
			row = new QHBoxLayout();
			row->setSpacing(14);
			colCount = 0;
		}
	}
	if (colCount > 0) elGrid_->addLayout(row);
	elGrid_->addStretch();
}

Path AssetsPage::CustomUiElementsDir() {
	// Sibling of "<Project>DesigneUi": "UI Generation/Custom Ui Elements".
	Path base = !projectPath_.Empty()
					? projectPath_.Parent()
					: File::CurrentWorkingDirectory().Value();
	const Path genRoot = base.Child(String("UI Generation"));
	const Path dir = genRoot.Child(String("Custom Ui Elements"));
	if (!File::CreateDirectories(dir)) return Path();
	return dir;
}

void AssetsPage::LoadCustomElements() {
	customElements_.clear();
	const Path dir = CustomUiElementsDir();
	if (dir.Empty()) return;
	auto entries = File::ListDirectory(dir);
	if (!entries.HasValue()) {
		RefreshCustomElements();
		return;
	}
	auto isImageExt = [](const QString& ext) {
		const QString e = ext.toLower();
		return e == QStringLiteral(".png") || e == QStringLiteral(".jpg") ||
			   e == QStringLiteral(".jpeg") || e == QStringLiteral(".webp");
	};
	for (const Path& p : entries.Value()) {
		if (File::IsDirectory(p)) {
			// PNG sequence subfolder: read its sequence.json manifest.
			CustomElement el;
			el.isSequence = true;
			el.path = p;
			el.fps = 24;
			el.name = Qs(p.Filename());
			QString firstFrame;
			const Path manifest = p.Child(String("sequence.json"));
			if (File::Exists(manifest)) {
				if (auto bytes = File::ReadAllBytes(manifest);
					bytes.HasValue() && !bytes.Value().empty()) {
					const QJsonDocument doc = QJsonDocument::fromJson(
						QByteArray(reinterpret_cast<const char*>(
								   bytes.Value().data()),
								   static_cast<int>(bytes.Value().size())));
					const QJsonObject obj = doc.object();
					if (!obj.isEmpty()) {
						el.name = obj.value("name").toString(el.name);
						el.fps = obj.value("fps").toInt(24);
						const QJsonArray frames = obj.value("frames").toArray();
						el.frameCount = frames.size();
						if (!frames.isEmpty())
							firstFrame = frames.first().toString();
					}
				}
			}
			if (firstFrame.isEmpty()) {
				// Fallback: first image file in the folder (sorted).
				if (auto sub = File::ListDirectory(p); sub.HasValue()) {
					QStringList names;
					for (const Path& fp : sub.Value()) {
						if (File::IsDirectory(fp)) continue;
						if (isImageExt(Qs(fp.Extension())))
							names << Qs(fp.Filename());
					}
					names.sort();
					if (!names.isEmpty()) firstFrame = names.first();
					el.frameCount = qMax(1, static_cast<int>(names.size()));
				}
			}
			if (!firstFrame.isEmpty()) {
				if (auto fb = File::ReadAllBytes(
						p.Child(String(firstFrame.toStdString())));
					fb.HasValue() && !fb.Value().empty())
					el.thumbPng = std::move(fb.Value());
			}
			if (el.frameCount < 1) el.frameCount = 1;
			customElements_.push_back(std::move(el));
		} else {
			if (!isImageExt(Qs(p.Extension()))) continue;
			CustomElement el;
			el.name = Qs(p.Stem());
			el.path = p;
			el.frameCount = 1;
			if (auto bytes = File::ReadAllBytes(p);
				bytes.HasValue() && !bytes.Value().empty())
				el.thumbPng = std::move(bytes.Value());
			customElements_.push_back(std::move(el));
		}
	}
	std::sort(customElements_.begin(), customElements_.end(),
			  [](const CustomElement& a, const CustomElement& b) {
				  return a.name.toLower() < b.name.toLower();
			  });
	RefreshCustomElements();
}

void AssetsPage::RefreshCustomElements() {
	if (!cuGrid_) return;
	ClearLayoutItems(cuGrid_);
	// Big centered "+" upload button with an "Upload" caption below it.
	auto makeUploadWidget = [this]() {
		auto* wrap = new QWidget(cuGallery_);
		auto* wl = new QVBoxLayout(wrap);
		wl->setContentsMargins(0, 0, 0, 0);
		wl->setSpacing(8);
		auto* plus = new QPushButton(wrap);
		plus->setFixedSize(72, 72);
		plus->setIcon(MakePlusIcon(72, QColor("#555555"), QColor("#ffffff")));
		plus->setIconSize(QSize(72, 72));
		plus->setCursor(Qt::PointingHandCursor);
		plus->setStyleSheet(
			"QPushButton { background:#e8e8e8; border:none; padding:0px;"
			" border-radius:36px; }"
			"QPushButton:hover { background:#e6e2df; }");
		wl->addWidget(plus, 0, Qt::AlignHCenter);
		auto* label = new QLabel("Upload", wrap);
		label->setStyleSheet("color:#202123; font-size:13px; font-weight:700;");
		label->setAlignment(Qt::AlignCenter);
		wl->addWidget(label);
		connect(plus, &QPushButton::clicked, this,
				[this] { UploadCustomElements(); });
		return wrap;
	};
	if (customElements_.empty()) {
		// Empty block: fixed 666px tall area with the upload button centered.
		cuGallery_->setFixedHeight(666);
		cuGrid_->addStretch();
		cuGrid_->addWidget(makeUploadWidget(), 0, Qt::AlignHCenter);
		cuGrid_->addStretch();
		return;
	}
	cuGallery_->setFixedHeight(QWIDGETSIZE_MAX);
	auto* row = new QHBoxLayout();
	row->setSpacing(14);
	int colCount = 0;
	for (const auto& el : customElements_) {
		auto* card = new QFrame(cuGallery_);
		card->setStyleSheet("QFrame { border:none; }");
		auto* cv = new QVBoxLayout(card);
		cv->setContentsMargins(10, 10, 10, 10);
		cv->setSpacing(6);

		// Close (x) button at the card's top-right corner: deletes this
		// asset (single file, or the whole sequence folder) from disk.
		{
			auto* topRow = new QHBoxLayout();
			topRow->setContentsMargins(0, 0, 0, 0);
			topRow->setSpacing(0);
			topRow->addStretch();
			auto* closeBtn = new QPushButton(QStringLiteral("\u00D7"), card);
			closeBtn->setFixedSize(24, 24);
			closeBtn->setCursor(Qt::PointingHandCursor);
			closeBtn->setToolTip("Delete this custom UI element");
			closeBtn->setStyleSheet(
				"QPushButton { background:transparent; color:#8a8a8f; border:none;"
				" border-radius:12px; font-size:17px; font-weight:700; padding:0px; }"
				"QPushButton:hover { background:#fdecea; color:#a4262c; }");
			const Path elPath = el.path;
			const QString elName = el.name;
			const bool isSeq = el.isSequence;
			connect(closeBtn, &QPushButton::clicked, this,
					[this, elPath, elName, isSeq] {
						auto res = isSeq ? File::RemoveAll(elPath)
										 : File::Remove(elPath);
						if (!res) {
							emit statusMessage("Could not delete '" + elName +
									  "': " + Qs(res.Error().Message()));
							return;
						}
						LoadCustomElements();
						emit statusMessage(QString("Deleted custom UI element '%1'")
									  .arg(elName));
					});
			topRow->addWidget(closeBtn);
			cv->addLayout(topRow);
		}

		auto* thumb = new QLabel(card);
		QPixmap pm = QPixmap::fromImage(QImage::fromData(
			el.thumbPng.data(), static_cast<int>(el.thumbPng.size())));
		if (!pm.isNull()) {
			const int maxW = 260, maxH = 200;
			if (pm.width() > maxW || pm.height() > maxH)
				pm = pm.scaled(maxW, maxH, Qt::KeepAspectRatio,
							   Qt::SmoothTransformation);
			thumb->setPixmap(pm);
		} else {
			thumb->setText("no preview");
			thumb->setStyleSheet("color:#8a8a8f; font-size:12px;");
		}
		thumb->setAlignment(Qt::AlignCenter);
		cv->addWidget(thumb, 0, Qt::AlignHCenter);

		auto* caption = new QLabel(el.name, card);
		caption->setStyleSheet("color:#202123; font-size:12px;");
		caption->setAlignment(Qt::AlignHCenter);
		cv->addWidget(caption);

		if (el.isSequence) {
			auto* badge = new QLabel(
				QStringLiteral("PNG SEQUENCE \u2022 %1 frames @%2fps")
					.arg(el.frameCount)
					.arg(el.fps),
				card);
			badge->setStyleSheet(
				"color:#0e8e6d; font-size:10px; font-weight:700;");
			badge->setAlignment(Qt::AlignCenter);
			cv->addWidget(badge);
		}

		row->addWidget(card);
		if (++colCount >= 4) {
			cuGrid_->addLayout(row);
			row = new QHBoxLayout();
			row->setSpacing(14);
			colCount = 0;
		}
	}
	if (colCount > 0) cuGrid_->addLayout(row);
	// Upload button trails the existing content, shifting down as assets grow.
	cuGrid_->addWidget(makeUploadWidget(), 0, Qt::AlignHCenter);
	cuGrid_->addStretch();
}

void AssetsPage::UploadCustomElements() {
	QDialog dlg(this);
	dlg.setWindowTitle("Upload Custom UI Elements");
	dlg.setMinimumSize(480, 400);
	auto* layout = new QVBoxLayout(&dlg);

	auto* hint = new QLabel(
		"Select PNG/JPEG/WebP images. For a PNG Sequence, select all frames "
		"and check the box - they are imported as one animated element.",
		&dlg);
	hint->setWordWrap(true);
	hint->setStyleSheet("color:#6e6e6e; font-size:11px;");
	layout->addWidget(hint);

	auto* seqCheck = new QCheckBox("PNG Sequence", &dlg);
	layout->addWidget(seqCheck);

	auto* fpsRow = new QHBoxLayout();
	auto* fpsLabel = new QLabel("FPS:", &dlg);
	auto* fpsSpin = new QSpinBox(&dlg);
	fpsSpin->setRange(1, 240);
	fpsSpin->setValue(24);
	fpsSpin->setEnabled(false);
	fpsLabel->setEnabled(false);
	fpsRow->addWidget(fpsLabel);
	fpsRow->addWidget(fpsSpin);
	fpsRow->addStretch();
	layout->addLayout(fpsRow);
	connect(seqCheck, &QCheckBox::toggled, this,
			[fpsSpin, fpsLabel](bool on) {
				fpsSpin->setEnabled(on);
				fpsLabel->setEnabled(on);
			});

	auto* list = new QListWidget(&dlg);
	list->setMinimumHeight(140);
	layout->addWidget(list);

	auto* chooseBtn = new QPushButton("Choose Files...", &dlg);
	layout->addWidget(chooseBtn);

	auto* btnRow = new QHBoxLayout();
	btnRow->addStretch();
	auto* cancelBtn = new QPushButton("Cancel", &dlg);
	auto* addBtn = new QPushButton("Add", &dlg);
	addBtn->setDefault(true);
	addBtn->setEnabled(false);
	btnRow->addWidget(cancelBtn);
	btnRow->addWidget(addBtn);
	layout->addLayout(btnRow);

	QStringList paths;
	connect(chooseBtn, &QPushButton::clicked, this, [&] {
		const QStringList picked = QFileDialog::getOpenFileNames(
			this, "Choose UI Element Images", QString(),
			"Images (*.png *.jpg *.jpeg *.webp)");
		if (picked.isEmpty()) return;
		paths = picked;
		list->clear();
		for (const QString& p : paths)
			list->addItem(QFileInfo(p).fileName());
		addBtn->setEnabled(true);
	});
	connect(cancelBtn, &QPushButton::clicked, &dlg, &QDialog::reject);
	connect(addBtn, &QPushButton::clicked, &dlg, &QDialog::accept);

	if (dlg.exec() != QDialog::Accepted || paths.isEmpty()) return;

	const Path dir = CustomUiElementsDir();
	if (dir.Empty()) {
		emit statusMessage("Could not open the Custom Ui Elements folder");
		return;
	}
	auto sanitize = [](QString s) {
		s.replace(QRegularExpression(QStringLiteral("[^A-Za-z0-9._-]+"))
				  , QStringLiteral("_"));
		return s;
	};
	// First free destination path for fileName inside folder (never overwrite).
	auto dedupePath = [](const Path& folder, const QString& fileName) {
		const QFileInfo fi(fileName);
		QString candidate = fileName;
		int n = 2;
		while (File::Exists(folder.Child(String(candidate.toStdString())))) {
			candidate = fi.completeBaseName() + QStringLiteral("_") +
						QString::number(n++) +
						(fi.suffix().isEmpty()
							 ? QString()
							 : QStringLiteral(".") + fi.suffix());
		}
		return folder.Child(String(candidate.toStdString()));
	};

	if (seqCheck->isChecked() && paths.size() > 1) {
		// Frame-aware sort: common prefix, numeric frame number, extension.
		struct FrameKey {
			QString base;
			qint64 num = 0;
			QString ext;
			QString path;
		};
		auto frameKey = [](const QString& p) {
			const QFileInfo fi(p);
			const QString stem = fi.completeBaseName();
			int split = static_cast<int>(stem.size());
			while (split > 0 && stem[split - 1].isDigit()) --split;
			FrameKey k;
			k.base = stem.left(split);
			k.num = (split < stem.size()) ? stem.mid(split).toLongLong() : 0;
			k.ext = fi.suffix();
			k.path = p;
			return k;
		};
		std::vector<FrameKey> frames;
		for (const QString& p : paths) frames.push_back(frameKey(p));
		std::sort(frames.begin(), frames.end(),
				  [](const FrameKey& a, const FrameKey& b) {
					  if (a.base != b.base)
						  return a.base.toLower() < b.base.toLower();
					  if (a.num != b.num) return a.num < b.num;
					  return a.ext.toLower() < b.ext.toLower();
				  });
		// Display name: first frame base with trailing separators trimmed.
		QString seqName = frames.front().base;
		while (!seqName.isEmpty() &&
			   (seqName.endsWith('_') || seqName.endsWith('-') ||
				seqName.endsWith(' ')))
			seqName.chop(1);
		if (seqName.isEmpty())
			seqName = QFileInfo(frames.front().path).completeBaseName();
		seqName = sanitize(seqName);
		Path seqDir = dir.Child(String(seqName.toStdString()));
		int suffixN = 2;
		while (File::Exists(seqDir)) {
			seqDir = dir.Child(
				String((seqName + "_" + QString::number(suffixN++)).toStdString()));
		}
		if (!File::CreateDirectories(seqDir)) {
			emit statusMessage("Could not create the sequence folder");
			return;
		}
		QStringList frameNames;
		for (const FrameKey& f : frames) {
			const QString fn = sanitize(QFileInfo(f.path).fileName());
			const Path dst = dedupePath(seqDir, fn);
			if (QFile::copy(f.path, Qs(dst.Native())))
				frameNames << Qs(dst.Filename());
		}
		if (frameNames.isEmpty()) {
			emit statusMessage("Could not copy sequence frames");
			return;
		}
		QJsonObject obj;
		obj["name"] = seqName;
		obj["fps"] = fpsSpin->value();
		QJsonArray arr;
		for (const QString& fn : frameNames) arr.append(fn);
		obj["frames"] = arr;
		const QImage firstImg(frames.front().path);
		obj["width"] = firstImg.width();
		obj["height"] = firstImg.height();
		const QByteArray json = QJsonDocument(obj).toJson(QJsonDocument::Indented);
		File::WriteAllBytes(seqDir.Child(String("sequence.json")),
							std::vector<u8>(json.constData(),
										  json.constData() + json.size()));
		LoadCustomElements();
		emit statusMessage(QString("PNG Sequence '%1' added (%2 frames @%3fps)")
					  .arg(seqName)
					  .arg(frameNames.size())
					  .arg(fpsSpin->value()));
		return;
	}

	int added = 0;
	for (const QString& p : paths) {
		const QString fn = sanitize(QFileInfo(p).fileName());
		const Path dst = dedupePath(dir, fn);
		if (QFile::copy(p, Qs(dst.Native()))) ++added;
	}
	LoadCustomElements();
	emit statusMessage(QString("Added %1 custom UI element(s)").arg(added));
}

} // namespace ae::designer

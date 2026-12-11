// audioEngine Designer - Assets page (MASTER PLUGIN UI galleries).
//
// Owns the four Assets galleries (generated Plugin UIs, extracted UI
// Backgrounds, extracted UI Elements, uploaded Custom UI Elements) and
// their on-disk libraries under "UI Generation/". MainWindow feeds it the
// current project context (path + name) and the variation cards; the
// extract actions that need the AI pipeline stay in MainWindow and call
// back into Add*/Save*/Refresh* here.

#pragma once

#include <ae/core/Path.h>
#include <ae/core/Types.h>

#include <QWidget>

#include <vector>

class QVBoxLayout;

namespace ae::designer {

class AssetsPage final : public QWidget {
	Q_OBJECT

public:
	// One generated Plugin UI card in the MASTER PLUGIN UI gallery.
	struct VariationCard {
		QString caption;           // "GOTOR-3  (816 x 816)"
		std::vector<ae::u8> image; // PNG/JPEG bytes (may be empty)
	};

	explicit AssetsPage(QWidget* parent = nullptr);

	// Point the on-disk libraries at the current project (its .aeproj path
	// and display name). Called whenever the project changes.
	void SetProjectContext(const ae::Path& projectPath,
						   const QString& projectName);

	// Rebuild the MASTER PLUGIN UI gallery from the given variation cards.
	void RefreshAssets(const std::vector<VariationCard>& cards);

	// (Re)load the extracted/uploaded asset libraries from disk and refresh
	// their galleries.
	void LoadBackgrounds();
	void LoadElements();
	void LoadCustomElements();

	void RefreshBackgrounds(); // rebuild the UI Backgrounds gallery
	void RefreshElements();    // rebuild the UI Elements gallery
	void RefreshCustomElements(); // rebuild the Custom UI Elements gallery

	// Append a freshly extracted image to the in-memory library (the caller
	// then persists it with Save* and refreshes).
	void AddBackground(const std::vector<ae::u8>& png);
	void AddElements(const std::vector<ae::u8>& png);

	// Write one extracted image into the library folder (never overwrites).
	void SaveBackground(const std::vector<ae::u8>& png);
	void SaveElements(const std::vector<ae::u8>& png);

signals:
	// Status-line messages for MainWindow to show.
	void statusMessage(const QString& text);

private:
	// Upload dialog (images / PNG sequence) for Custom UI Elements.
	void UploadCustomElements();

	// Resolve/create the library folders beside the current project.
	[[nodiscard]] ae::Path UiBackgroundsDir();
	[[nodiscard]] ae::Path UiElementsDir();
	[[nodiscard]] ae::Path CustomUiElementsDir();

	// Sanitized project stem for asset file names ("<stem>-bg-<n>.png").
	[[nodiscard]] std::string ProjectStem() const;
	// Trimmed project name for gallery captions ("Untitled" when empty).
	[[nodiscard]] QString DisplayName() const;

	// Current project context (see SetProjectContext).
	ae::Path projectPath_;
	QString projectName_;

	// Galleries.
	QWidget* assetGallery_ = nullptr;
	QVBoxLayout* assetGrid_ = nullptr;
	QWidget* bgGallery_ = nullptr; // UI Backgrounds gallery container
	QVBoxLayout* bgGrid_ = nullptr;
	QWidget* elGallery_ = nullptr; // UI Elements gallery container
	QVBoxLayout* elGrid_ = nullptr;
	QWidget* cuGallery_ = nullptr; // Custom UI Elements gallery container
	QVBoxLayout* cuGrid_ = nullptr;

	// Asset libraries (image bytes / custom element descriptors).
	std::vector<std::vector<ae::u8>> backgrounds_; // extracted background PNGs
	std::vector<std::vector<ae::u8>> elements_;    // extracted UI element PNGs
	struct CustomElement {
		QString name;
		bool isSequence = false;
		int fps = 0;
		int frameCount = 1;
		std::vector<ae::u8> thumbPng; // image bytes or first-frame bytes
		ae::Path path; // file (single image) or folder (PNG sequence) on disk
	};
	std::vector<CustomElement> customElements_;
};

} // namespace ae::designer

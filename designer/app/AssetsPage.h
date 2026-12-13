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

#include <functional>
#include <vector>

class QFileSystemWatcher;
class QTimer;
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
	// and display name). assetsBaseDir, when set, is the folder the
	// "UI Generation" libraries live under (the project folder, so IDEs and
	// their AI assistants opened on it can see the assets); empty falls
	// back to beside the .aeproj. Called whenever the project changes.
	void SetProjectContext(const ae::Path& projectPath,
						   const QString& projectName,
						   const ae::Path& assetsBaseDir = ae::Path());

	// Rebuild the MASTER PLUGIN UI gallery from the given variation cards.
	void RefreshAssets(const std::vector<VariationCard>& cards);

	// (Re)load the extracted/uploaded asset libraries from disk and refresh
	// their galleries.
	void LoadBackgrounds();
	void LoadElements();
	void LoadCustomElements();

	// Loading progress: while a (possibly long) load runs, MainWindow sets a
	// callback invoked per item from the load/refresh loops so its progress
	// dialog can advance (and pump events). Nullptr clears it.
	void SetProgressCallback(
		std::function<void(int value, int maximum, const QString& step)> cb) {
		progressCallback_ = std::move(cb);
	}
	// While true, watcher-triggered reloads are ignored (a load is already
	// running and will pick up the current on-disk state).
	void SetLoading(bool loading) { loading_ = loading; }
	[[nodiscard]] bool Loading() const { return loading_; }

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
	// A slice manifest was reviewed and "Import to Design" was clicked:
	// MainWindow imports manifest + slice-report into the AEUIS.
	void slicesImported(const QString& manifestPath,
						const QString& reportPath);

private:
	// Upload dialog (images / SVG files / PNG sequence) for Custom UI Elements.
	void UploadCustomElements();

	// Slice review dialog (drag boxes/pivots over the elements layer,
	// re-slice, import to design) for the first *.manifest.json found in
	// the Ui Elements library.
	void OpenSliceReview();

	// Resolve/create the library folders under the assets base (project
	// folder when set, else beside the .aeproj).
	[[nodiscard]] ae::Path AssetsBase();
	[[nodiscard]] ae::Path UiBackgroundsDir();
	[[nodiscard]] ae::Path UiElementsDir();
	[[nodiscard]] ae::Path CustomUiElementsDir();

	// Point the filesystem watcher at the current library folders
	// (called on construction and whenever the project context changes).
	void UpdateWatchDirs();
	// Reload all three libraries from disk (watcher debounce target).
	void ReloadLibrariesFromDisk();

	// Write "UI Generation/assets-index.json": a machine-readable inventory
	// (kind/path/dimensions/fps) of every library, for AI assistants and
	// scripts opened on the project folder. Called after each load.
	void WriteAssetsIndex();

	// Sanitized project stem for asset file names ("<stem>-bg-<n>.png").
	[[nodiscard]] std::string ProjectStem() const;
	// Trimmed project name for gallery captions ("Untitled" when empty).
	[[nodiscard]] QString DisplayName() const;

	// Current project context (see SetProjectContext).
	ae::Path projectPath_;
	QString projectName_;
	ae::Path assetsBaseDir_; // UI Generation root's parent (empty = derive)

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
		bool isSvg = false;
		int fps = 0;
		int frameCount = 1;
		std::vector<ae::u8> thumbPng; // image/SVG bytes or first-frame bytes
		ae::Path path; // file (single image/SVG) or folder (PNG sequence) on disk
	};
	std::vector<CustomElement> customElements_;

	// Live updates: watches the library folders; directory changes restart
	// the debounce timer, whose timeout reloads the galleries (so files
	// dropped in by external tools - e.g. ae_ui_slice - appear instantly).
	QFileSystemWatcher* watcher_ = nullptr;
	QTimer* reloadTimer_ = nullptr;

	std::function<void(int, int, const QString&)> progressCallback_;
	bool loading_ = false; // a load is running; watcher reloads are ignored
	void ReportProgress(int value, int maximum, const QString& step) const {
		if (progressCallback_) progressCallback_(value, maximum, step);
	}
};

} // namespace ae::designer

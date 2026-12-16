// audioEngine Designer - Qt main window (M14, ChatGPT-style shell).
//
// A ChatGPT-like desktop shell: a slim LEFT SIDEBAR (New Chat + navigation:
// Designer / Plugin Setup / Assets) swaps a centered MAIN PANEL:
//
//   * Designer      - the AI plugin preview on top, a chat composer docked at
//                     the bottom to write prompts that generate new plugins.
//   * Plugin Setup  - a centered settings form for the plugin identity/formats.
//   * Assets        - a centered gallery of the segmented approved-plugin
//                     elements, ChatGPT card-style.
//   * AI Provider   - BYOK settings to connect the user's own Fal.ai account
//                     (key + model) so the Designer chat drives real generation.
//
// This is the ONLY area that pulls in Qt; all logic lives in the Qt-free
// ae::designer / ae::ai / ae::project cores. The window owns a DesignerController
// and a GenerationSession (offline stub provider + heuristic decomposer) so the
// chat produces variations with no network or model SDK. UI-thread only.

#pragma once

#include <ae/ai/FalImageProvider.h>
#include <ae/ai/GenerationSession.h>
#include <ae/ai/HttpClient.h>
#include <ae/core/Path.h>
#include <ae/designer/DesignerController.h>

#include <QMainWindow>
#include <QStringList>
#include <chrono>
#include <memory>
#include <unordered_map>
#include <vector>

class QLineEdit;
class QFileSystemWatcher;
class QComboBox;
class QMenu;
class QAction;
class QTextEdit;
class QListWidget;
class QLabel;
class QPushButton;
class QButtonGroup;
class QStackedWidget;
class QVBoxLayout;
class QHBoxLayout;
class QWidget;
class QNetworkAccessManager;
class QNetworkReply;
class QProgressDialog;
class QScrollArea;
class QSpinBox;
class QCheckBox;

template <typename T>
class QList;

namespace ae::designer {

class PreviewCanvas;   // renders a DesignerViewModel with QPainter
class ExporterPage;    // installed-IDE scan + launch target (Exporter page)
class ProviderPage;    // BYOK Fal.ai connection form (AI Provider page)
class AssetsPage;     // MASTER PLUGIN UI galleries (Assets page)
class DesignerPage;   // Designer page (preview + composer + ratios)
class SetupPage;
class SidebarWidget;  // left nav + IDE launcher button
class AppMenuBar;     // top menu bar + Open Recent submenu

class MainWindow final : public QMainWindow {
	Q_OBJECT

public:
	explicit MainWindow(QWidget* parent = nullptr);

	// Test seam: read-only access to the underlying controller so tests can assert
	// the active project's name/state after menu-driven lifecycle actions.
	const DesignerController& Controller() const { return controller_; }

protected:
	bool eventFilter(QObject* watched, QEvent* event) override;
	void resizeEvent(QResizeEvent* event) override;

private slots:
	void OnGenerate();          // Designer: prompt -> new variation
	void OnAttachReference();   // Designer: pick a Plugin UI reference image
	void OnSettingsChanged();   // Plugin Setup: write fields into the project
	void OnExport();            // write a build skeleton via ExportBundle
	void OnConnectProvider();   // AI Provider: build the Fal.ai pipeline from BYOK
	void OnTestProvider();      // AI Provider: validate the key via Fal.ai
	void OnLaunchIde();         // Exporter: export the bundle and open the chosen IDE
	void OnBrowseProjectFolder(); // Plugin Setup: pick the project folder
	void OnDownloadVst3Sdk();     // Plugin Setup: first-run VST3 SDK downloader

	// Project lifecycle (File menu) - thin slots over DesignerController.
	void OnNewProject();        // prompt for a name, start a fresh project
	void OnOpenProject();       // pick a .aeproj, load it
	void OnSaveProject();       // save to the current path (or Save As)
	void OnSaveProjectAs();     // pick a path, save
	void OnCloseProject();      // reset to an empty "Untitled" start state
	void OnOpenRecent();        // reopen a recent .aeproj
	void LoadProjectPath(const Path& path); // shared open/load routine
	void SaveProjectTo(const Path& path, bool deriveName); // shared save routine

private:
	void BuildSidebar();          // left nav: Designer/Setup/Assets/AI Provider
	void BuildMenuBar();          // top menu: File / View / Project / Help
	void UpdateWindowTitle();     // "<Project> - audioEngine Designer"
	void SetCurrentProject(const Path& path, const QString& name);
	void BuildDesignerPage();     // preview on top + chat composer docked bottom
	void BuildSetupPage();        // centered plugin settings form
	void BuildAssetsPage();       // centered segmented-element gallery
	void BuildProviderPage();     // BYOK Fal.ai connection form
	void BuildExporterPage();     // scan installed IDEs + launch the chosen one
	void ShowPage(int index);     // switch the stacked main panel
	void RefreshDesigner();       // rebuild view-model + preview
	void RefreshAssets();         // rebuild the asset gallery
void SyncAssetsContext();     // push project path/name into the Assets page
	void RefreshSetup();          // load project fields into the form
	void UpdateProjectFileWatcher(); // watch projectPath_ for external edits
	void OnProjectFileChangedExternally(const QString& path);
	void SelectIde(int index);    // mark an IDE as the launch target
	// Export a build bundle into folder, return it (empty on failure, with
	// the export error optionally reported through errorOut).
	Path ExportForIde(const Path& folder, const QString& ideId,
					  QString* errorOut = nullptr);
	// The plugin development folder: build.projectFolder, or prompt the user
	// to choose one (stored back into the project). Empty Path = cancelled.
	Path ResolveProjectFolder();
	void PersistBuildSettings(); // save project (or mark dirty) after build-config edits
	void RefreshProjectIdeLabel(); // Plugin Setup: folder + attached-IDE status line
	void EnsureVsCodeExtensions(const QString& codeExe); // first-launch: offer to install missing VS Code extensions
	void SetStatus(const QString& text);

	// Variation history (carousel) persistence + rendering.
	void UpdateSessionPath();     // point sessionPath_ at the current project
	void LoadSession();           // restore variations from sessionPath_
	void SaveSession();           // persist variations to sessionPath_
	// Variations no longer embed their PNG in the (potentially huge) .aigen
	// manifest. Images live as "<Project>-<id>.<ext>" files in the UI Generation
	// folder; these load them lazily into loadedImages_ and look them up by id.
	void ReloadVariationImages();
	const std::vector<u8>& VariationImage(u32 id) const;
	// Resolve (and create) the per-project "UI Generation/<Project>DesigneUi"
	// folder that every generated image is written into. Empty Path if none.
	Path UiGenDir();
	// Folder the "UI Generation" asset libraries live under: the project
	// folder when one is set (so IDEs/AI opened on it see the assets), else
	// beside the .aeproj, else the working directory.
	Path AssetsBaseDir();
	Path UiGenerationRoot(); // AssetsBaseDir()/"UI Generation" (not created)
	// Re-point the Assets page at AssetsBaseDir() (migrating a legacy
	// beside-.aeproj library into the project folder on first use) and
	// reload every gallery + the variation images from disk.
	void ReloadAssetsFromDisk();
	// Loading progress dialog: shown while a big project/assets load runs
	// (many image decodes on the UI thread). Begin/Update/End bracket the
	// load; UpdateLoading advances the bar and pumps events (user input
	// excluded) so the window stays responsive instead of hanging.
	void BeginLoading(const QString& title);
	void UpdateLoading(const QString& step, int value, int maximum);
	void EndLoading();
	void SelectVariation(int row);   // load a variation into the controller
	void RebuildVariationList(bool selectNewest); // refill the carousel

	// Extract Background: run an edit-model generation on a variation to produce a
	// background-only image, saved to "UI Generation/Ui Backgrounds" and shown in
	// the Assets > UI Backgrounds gallery (never added to the variation list).
	void OnExtractBackground(int row);
	// Extract UI Elements: cut out only the functional elements onto a
	// transparent PNG, saved to "UI Generation/Ui Elements" (never added to
	// the variation list).
	void OnExtractElements(int row);

	DesignerController controller_;
	std::unique_ptr<ai::AiPipeline> pipeline_;
	std::unique_ptr<ai::GenerationSession> session_;

	// Where the variation library (.aigen) is persisted for this project.
	Path sessionPath_;

	// Variation id -> full PNG/JPEG bytes reloaded from the UI Generation folder
	// (the .aigen manifest no longer embeds them). Const session variations keep
	// their bytes here so the UI can show thumbnails after reopening a project.
	std::unordered_map<u32, std::vector<u8>> loadedImages_;

	// Active project file (.aeproj) and saved-state tracking for the File menu.
	Path projectPath_;            // empty until the project is saved once
	bool projectDirty_ = false;   // unsaved changes since last save/load
	QFileSystemWatcher* projectWatcher_ = nullptr; // external .aeproj edits (AI in IDE)
	QProgressDialog* loadProgress_ = nullptr; // shown during big project loads
	bool projectLoading_ = false; // true between BeginLoading/EndLoading

	// VST3 SDK first-run downloader state (sequential tag-zip downloads).
	QNetworkAccessManager* sdkNet_ = nullptr;
	QNetworkReply* sdkDlReply_ = nullptr;
	QProgressDialog* sdkDlProgress_ = nullptr;
	QString sdkDlTempDir_;
	int sdkDlIndex_ = 0;
	bool sdkDlActive_ = false;
	void StartNextVst3SdkPart();
	void HandleVst3SdkPartFinished(QNetworkReply* reply);
	void FinishVst3SdkDownload(bool success, const QString& error);

	// BYOK Fal.ai connection (owned here; the pipeline holds a reference).
	std::unique_ptr<ai::IHttpClient> http_;
	std::unique_ptr<ai::FalImageProvider> falProvider_;
	std::unique_ptr<ai::IUiDecomposer> decomposer_;

	QStackedWidget* stack_ = nullptr;
	SidebarWidget* sidebar_ = nullptr; // left nav + IDE launcher button
	AppMenuBar* appMenuBar_ = nullptr; // top menu bar + Open Recent state

	// Designer page (preview + chat composer + Plugin Ratios + variation strip).
	DesignerPage* designerPage_ = nullptr;
	bool hasGenerated_ = false;  // flips to true after the first generation

	// Plugin Setup page (identity/formats/build settings form).
	SetupPage* setupPage_ = nullptr;

	// Assets page (galleries + on-disk asset libraries).
	AssetsPage* assetsPage_ = nullptr;
	std::chrono::steady_clock::time_point lastExtractTime_ {}; // 8s throttle
	std::chrono::steady_clock::time_point lastElementsTime_ {}; // 8s throttle

	// AI Provider page (BYOK Fal.ai).
	ProviderPage* providerPage_ = nullptr;

	// Exporter page (IDE scan + launch).
	ExporterPage* exporterPage_ = nullptr;
};

} // namespace ae::designer

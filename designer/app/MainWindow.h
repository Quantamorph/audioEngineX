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
class QScrollArea;
class QSpinBox;
class QCheckBox;

template <typename T>
class QList;

namespace ae::designer {

class PreviewCanvas;   // renders a DesignerViewModel with QPainter

class MainWindow final : public QMainWindow {
	Q_OBJECT

public:
	explicit MainWindow(QWidget* parent = nullptr);

	// Test seam: read-only access to the underlying controller so tests can assert
	// the active project's name/state after menu-driven lifecycle actions.
	const DesignerController& Controller() const { return controller_; }

	// A detected IDE the Exporter can launch (Visual Studio / VS Code / Xcode).
	struct IdeChoice {
		QString name;     // "Visual Studio 2026"
		QString id;       // "vs2026" | "vscode" | "xcode"
		QString exePath;  // resolved executable / app (empty if not found)
		QString logo;     // short glyph shown in the launcher button
		bool found = false;
	};

protected:
	bool eventFilter(QObject* watched, QEvent* event) override;
	void resizeEvent(QResizeEvent* event) override;

private slots:
	void OnGenerate();          // Designer: prompt -> new variation
	void OnAttachReference();   // Designer: pick a Plugin UI reference image
	void SetAttachment(const std::vector<u8>& pngBytes, const QString& label);
	void ClearAttachment();     // Designer: drop the attached reference image
	void OnSettingsChanged();   // Plugin Setup: write fields into the project
	void OnExport();            // write a build skeleton via ExportBundle
	void OnConnectProvider();   // AI Provider: build the Fal.ai pipeline from BYOK
	void OnTestProvider();      // AI Provider: validate the key via Fal.ai
	void OnLaunchIde();         // Exporter: export the bundle and open the chosen IDE
	void OnBrowseProjectFolder(); // Plugin Setup: pick the project folder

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
	void AddRecentProject(const Path& path);
	void RefreshRecentMenu();     // rebuild the Open Recent submenu
	void BuildDesignerPage();     // preview on top + chat composer docked bottom
	void BuildSetupPage();        // centered plugin settings form
	void BuildAssetsPage();       // centered segmented-element gallery
	void BuildProviderPage();     // BYOK Fal.ai connection form
	void BuildExporterPage();     // scan installed IDEs + launch the chosen one
	void ShowPage(int index);     // switch the stacked main panel
	void RefreshDesigner();       // rebuild view-model + preview
	void ApplyConceptPreview();    // reshape the center preview to the chosen ratio
	void OnRatioSelected(int index); // a Plugin Ratio preset was chosen
	void OnCustomRatioChanged();   // custom width/height edited
	[[nodiscard]] bool IsNanoModel() const; // nano-banana-3 (fixed-ratio) model picked
	void OnModelChanged();         // swap preset grid exact <-> nano ratios
	void RebuildPresetGrid();      // rebuild preset boxes for the active mode
	[[nodiscard]] f32 selectedRatioW() const; // active ratio width  (> 0)
	[[nodiscard]] f32 selectedRatioH() const; // active ratio height (> 0)
	void RefreshAssets();         // rebuild the asset gallery
	void RefreshSetup();          // load project fields into the form
	void RefreshSetupValidation(); // reflect export-readiness in the form
	void PositionAttachPreview();  // keep the reference thumbnail pinned
	void RefreshProvider();       // reflect connection status in the form
	void ScanForIdes();           // probe the system for installed IDEs
	void SelectIde(int index);    // mark an IDE as the launch target
	void RefreshIdeLauncher();    // update the sidebar launcher + exporter list
	Path ExportForIde(const Path& folder); // export a build bundle into folder, return it
	// The plugin development folder: build.projectFolder, or prompt the user
	// to choose one (stored back into the project). Empty Path = cancelled.
	Path ResolveProjectFolder();
	void PersistBuildSettings(); // save project (or mark dirty) after build-config edits
	[[nodiscard]] QString IdeDisplayName(const QString& id) const; // id -> display name
	[[nodiscard]] int IndexOfIde(const QString& id) const;          // id -> ides_ index or -1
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
	QWidget* MakeSlot(const QString& caption, const QString& tip, int row,
					  const std::vector<unsigned char>& pngBytes = {});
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
	void LoadBackgrounds();       // reload extracted backgrounds from disk
	void LoadElements();          // reload extracted UI elements from disk
	void RefreshBackgrounds();    // rebuild the UI Backgrounds gallery
	void RefreshElements();       // rebuild the UI Elements gallery
	void SaveBackground(const std::vector<u8>& png); // write one bg file to disk
	Path UiBackgroundsDir();      // resolve/create "UI Generation/Ui Backgrounds"
	void SaveElements(const std::vector<u8>& png); // write one elements file to disk
	Path UiElementsDir();       // resolve/create "UI Generation/Ui Elements"
	Path CustomUiElementsDir(); // resolve/create "UI Generation/Custom Ui Elements"
	void LoadCustomElements();  // reload custom UI elements from disk
	void RefreshCustomElements(); // rebuild the Custom UI Elements gallery
	void OnUploadCustomElements(); // upload dialog (images / PNG sequence)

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
	QList<Path> recentProjects_;  // most-recent-first, capped
	QMenu* recentMenu_ = nullptr; // Open Recent submenu (rebuilt dynamically)

	// BYOK Fal.ai connection (owned here; the pipeline holds a reference).
	std::unique_ptr<ai::IHttpClient> http_;
	std::unique_ptr<ai::FalImageProvider> falProvider_;
	std::unique_ptr<ai::IUiDecomposer> decomposer_;

	QStackedWidget* stack_ = nullptr;
	QWidget* sidebar_ = nullptr;
	std::vector<QPushButton*> navButtons_; // sidebar page buttons, in page order

	// Designer page.
	PreviewCanvas* preview_ = nullptr;
	QTextEdit* chatLog_ = nullptr;
	QLineEdit* promptEdit_ = nullptr;
	QComboBox* qualityCombo_ = nullptr;
	QComboBox* modelCombo_ = nullptr;
	QPushButton* attachBtn_ = nullptr;      // composer "+" reference-upload button
	std::vector<u8> uploadedReferencePng_;  // user-picked reference image bytes
	QLabel* attachHint_ = nullptr;          // shows the attached file name
	QLabel* attachPreview_ = nullptr;       // floating thumbnail of the reference
	QWidget* attachModule_ = nullptr;       // overlay row holding preview + caption
	QWidget* composerWidget_ = nullptr;     // composer pill, anchor for the overlay
	QListWidget* variationList_ = nullptr;
	QWidget* slotStrip_ = nullptr;
	QLayout* slotRow_ = nullptr;
	QWidget* slotScroll_ = nullptr;

	// Plugin Ratios module (right of the preview).
	QButtonGroup* ratioGroup_ = nullptr;
	QWidget* presetHost_ = nullptr;   // host widget for the preset boxes
	QLayout* presetFlow_ = nullptr;   // flow layout packing the preset boxes
	QPushButton* customTitle_ = nullptr; // "Custom" toggle above the W/H fields
	QLineEdit* customWEdit_ = nullptr;
	QLineEdit* customHEdit_ = nullptr;
	int selectedRatio_ = 0;      // index into the preset ratio table
	bool customRatio_ = false;   // true when the Custom row is active
	// Nano-banana mode: the grid shows that model's fixed ratios at 1K instead
	// of the exact-size presets. Each mode remembers its own selection.
	bool nanoMode_ = false;
	int lastExactRatio_ = 0;     // remembered exact-preset selection
	int lastNanoRatio_ = 5;      // remembered nano selection (1:1)
	QString savedCustomW_;       // custom W/H text preserved across nano mode
	QString savedCustomH_;
	bool hasGenerated_ = false;  // flips to true after the first generation

	// Plugin Setup page.
	QLineEdit* nameEdit_ = nullptr;
	QLineEdit* vendorEdit_ = nullptr;
	QLineEdit* versionEdit_ = nullptr;
	QLineEdit* bundleEdit_ = nullptr;
	QLineEdit* uniqueEdit_ = nullptr;
	QLabel* formatsLabel_ = nullptr;
	QLineEdit* projectFolderEdit_ = nullptr; // Plugin Setup: dev folder on disk
	QComboBox* buildTypeCombo_ = nullptr; // Plugin Setup: Release/Debug default
	QLineEdit* vst3SdkEdit_ = nullptr; // Plugin Setup: optional VST3 SDK root
	QLineEdit* aaxSdkEdit_ = nullptr; // Plugin Setup: optional AAX SDK root
	QLineEdit* clapSdkEdit_ = nullptr; // Plugin Setup: optional CLAP headers dir
	QLineEdit* auSdkEdit_ = nullptr; // Plugin Setup: optional AudioUnitSDK root
	QLabel* projectIdeLabel_ = nullptr;      // Plugin Setup: folder/IDE status

	// Extended plugin-developer fields.
	QLineEdit* copyrightEdit_ = nullptr;
	QLineEdit* websiteEdit_ = nullptr;
	QLineEdit* emailEdit_ = nullptr;
	QLineEdit* descEdit_ = nullptr;
	QLineEdit* manufCodeEdit_ = nullptr;
	QLineEdit* auPrefixEdit_ = nullptr;
	QComboBox* auMainTypeCombo_ = nullptr;
	QLineEdit* lv2UriEdit_ = nullptr;
	QSpinBox* numInputsSpin_ = nullptr;
	QSpinBox* numOutputsSpin_ = nullptr;
	QSpinBox* midiInSpin_ = nullptr;
	QSpinBox* midiOutSpin_ = nullptr;
	QLineEdit* auSubtypeEdit_ = nullptr;
	QSpinBox* aaxManufSpin_ = nullptr;
	QSpinBox* aaxProdSpin_ = nullptr;
	QComboBox* layoutCombo_ = nullptr;
	QSpinBox* latencySpin_ = nullptr;
	QSpinBox* tailSpin_ = nullptr;
	QLineEdit* clapFeaturesEdit_ = nullptr;
	QLineEdit* teamIdEdit_ = nullptr;
	QLineEdit* minMacOsEdit_ = nullptr;
	QLineEdit* minWindowsEdit_ = nullptr;
	QCheckBox* presetsCheck_ = nullptr;
	QCheckBox* synthCheck_ = nullptr;
	QCheckBox* midiInCheck_ = nullptr;
	QCheckBox* midiOutCheck_ = nullptr;
	QCheckBox* fmtVst3_ = nullptr;
	QCheckBox* fmtAu_ = nullptr;
	QCheckBox* fmtAax_ = nullptr;
	QCheckBox* fmtClap_ = nullptr;
	QCheckBox* fmtStandalone_ = nullptr;
	QList<QCheckBox*> vst3CatChecks_;
	QList<QCheckBox*> aaxCatChecks_;
	QLabel* validationLabel_ = nullptr;
	bool setupLoading_ = false; // guard: suppress auto-save while loading fields

	// Assets page.
	QWidget* assetGallery_ = nullptr;
	QVBoxLayout* assetGrid_ = nullptr;
	QWidget* bgGallery_ = nullptr;        // UI Backgrounds gallery container
	QVBoxLayout* bgGrid_ = nullptr;
	std::vector<std::vector<u8>> backgrounds_; // extracted background PNGs
	QWidget* elGallery_ = nullptr;        // UI Elements gallery container
	QVBoxLayout* elGrid_ = nullptr;
	std::vector<std::vector<u8>> elements_; // extracted UI element PNGs
	struct CustomElement {
		QString name;
		bool isSequence = false;
		int fps = 0;
		int frameCount = 1;
		std::vector<u8> thumbPng; // image bytes or first-frame bytes
		Path path; // file (single image) or folder (PNG sequence) on disk
	};
	QWidget* cuGallery_ = nullptr;        // Custom UI Elements gallery container
	QVBoxLayout* cuGrid_ = nullptr;
	std::vector<CustomElement> customElements_;
	std::chrono::steady_clock::time_point lastExtractTime_ {}; // 8s throttle
	std::chrono::steady_clock::time_point lastElementsTime_ {}; // 8s throttle
	bool hoverUpdating_ = false; // reentrancy guard for hover button updates

	// AI Provider page (BYOK Fal.ai).
	QLineEdit* apiKeyEdit_ = nullptr;
	QLineEdit* baseUrlEdit_ = nullptr;
	QLabel* providerStatus_ = nullptr;
	bool providerConnected_ = false;

	// Exporter page (IDE scan + launch) and the sidebar launcher button.
	QList<IdeChoice> ides_;      // detected IDEs, in display order
	int selectedIde_ = -1;       // index into ides_, or -1 for none
	QWidget* ideListHost_ = nullptr;   // Exporter page IDE rows container
	QVBoxLayout* ideListLayout_ = nullptr;
	QPushButton* ideLauncher_ = nullptr; // bottom-of-sidebar launch button
};

} // namespace ae::designer
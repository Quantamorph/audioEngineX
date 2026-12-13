// audioEngine Designer - Designer page (preview + chat composer + ratios).
//
// Owns every Designer-page widget: the center preview, the variation strip,
// the Plugin UI Dimension (ratio) card, the chat log and the docked composer
// (prompt, model/quality pickers, reference attach). MainWindow keeps the
// session/pipeline and drives generation/extraction; this page only emits
// signals for those actions and exposes getters for the chosen prompt,
// model, quality and ratio. It must not depend on the session/controller:
// MainWindow builds VariationCards and hands them to RebuildVariationList().

#pragma once

#include <ae/core/Types.h>

#include <QWidget>

#include <vector>

class QButtonGroup;
class QComboBox;
class QLayout;
class QLineEdit;
class QListWidget;
class QLabel;
class QPushButton;
class QScrollArea;
class QTextEdit;

namespace ae::designer {

class PreviewCanvas; // renders the generated Plugin UI / concept frame

class DesignerPage final : public QWidget {
	Q_OBJECT

public:
	// One variation tile in the strip, built by MainWindow from the session
	// (caption/tip/row/image plus the resolved vw/vh fallbacks).
	struct VariationCard {
		QString caption;           // "<Project>-<id>.<ext>"
		QString tip;               // generation prompt
		int row = -1;              // library index (SelectVariation key)
		std::vector<ae::u8> image; // PNG/JPEG bytes (may be empty)
		float vw = 0.0f;           // resolved width fallback chain
		float vh = 0.0f;           // resolved height fallback chain
	};

	explicit DesignerPage(QWidget* parent = nullptr);

	// Default exact preset for a fresh project: 1072 x 624 (landscape
	// plugin UI), shown as the concept card before the first generation.
	static constexpr int kDefaultRatioIndex = 1;

	// Ratio-preset id helpers (ids encode exact vs nano tables; see .cpp).
	[[nodiscard]] static bool IsNanoRatioPreset(int preset);
	[[nodiscard]] static bool IsValidRatioPreset(int preset);

	// Widgets / state MainWindow reads while generating or extracting.
	[[nodiscard]] PreviewCanvas* Preview() const { return preview_; }
	[[nodiscard]] QTextEdit* ChatLog() const { return chatLog_; }
	void AppendChat(const QString& text);
	[[nodiscard]] QString PromptText() const;
	void ClearPrompt();
	// Current picker ids (empty/null when no picker exists yet).
	[[nodiscard]] QString ModelId() const;
	[[nodiscard]] QString QualityId() const;
	[[nodiscard]] ae::f32 SelectedRatioW() const;
	[[nodiscard]] ae::f32 SelectedRatioH() const;
	[[nodiscard]] int SelectedRatio() const { return selectedRatio_; }
	[[nodiscard]] const std::vector<ae::u8>& UploadedReferencePng() const {
		return uploadedReferencePng_;
	}
	[[nodiscard]] bool IsNanoModel() const;

	// Reference attachment (composer "+" / variation click).
	void SetAttachment(const std::vector<ae::u8>& pngBytes, const QString& label);
	void ClearAttachment();

	// Ratio selection (also driven by MainWindow::SelectVariation).
	void OnRatioSelected(int index);
	// Reshape the center preview to the chosen ratio (pre-generation frame).
	void ApplyConceptPreview();
	// Keep the floating reference thumbnail pinned above the composer.
	void PositionAttachPreview();

	// Rebuild the variation strip from MainWindow-built cards (newest first
	// as supplied); shows empty-state placeholders when the list is empty.
	void RebuildVariationList(const std::vector<VariationCard>& cards,
							  bool selectNewest);

signals:
	// Generate button / prompt Enter pressed.
	void generateRequested();
	// Composer "+" button pressed (MainWindow opens the file dialog).
	void attachReferenceRequested();
	// A variation tile was clicked (library row).
	void variationSelected(int row);
	// A tile's "Extract Background" button was clicked (library row).
	void extractBackgroundRequested(int row);
	// A tile's "Extract Ui Elements" button was clicked (library row).
	void extractElementsRequested(int row);
	// Status-line messages for MainWindow to show.
	void statusMessage(const QString& text);

protected:
	bool eventFilter(QObject* watched, QEvent* event) override;

private:
	void OnCustomRatioChanged(); // custom width/height edited
	void UpdateCustomSizeHint(); // below-minimum warning under the W/H fields
	void OnModelChanged();       // swap preset grid exact <-> nano ratios
	void RebuildPresetGrid();    // rebuild preset boxes for the active mode
	QWidget* MakeSlot(const QString& caption, const QString& tip, int row,
					  const std::vector<unsigned char>& pngBytes = {});

	// Designer page widgets.
	PreviewCanvas* preview_ = nullptr;
	QTextEdit* chatLog_ = nullptr;
	QLineEdit* promptEdit_ = nullptr;
	QComboBox* qualityCombo_ = nullptr;
	QComboBox* modelCombo_ = nullptr;
	QPushButton* attachBtn_ = nullptr;      // composer "+" reference-upload button
	std::vector<ae::u8> uploadedReferencePng_; // user-picked reference image bytes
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
	QLabel* customSizeHint_ = nullptr; // AI-model minimum-size warning
	int selectedRatio_ = kDefaultRatioIndex; // index into the preset ratio table
	bool customRatio_ = false;   // true when the Custom row is active
	// Nano-banana mode: the grid shows that model's fixed ratios at 1K instead
	// of the exact-size presets. Each mode remembers its own selection.
	bool nanoMode_ = false;
	int lastExactRatio_ = kDefaultRatioIndex; // remembered exact-preset selection
	int lastNanoRatio_ = 5;      // remembered nano selection (1:1)
	QString savedCustomW_;       // custom W/H text preserved across nano mode
	QString savedCustomH_;
	bool hoverUpdating_ = false; // reentrancy guard for hover button updates
};

} // namespace ae::designer

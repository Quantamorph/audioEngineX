// audioEngine Designer - Plugin Setup page (identity/formats/build form).
//
// Owns every Plugin Setup widget and the field <-> project mapping helpers
// (LoadFromProject / RefreshValidation). MainWindow keeps the autosave
// policy: the page emits settingsChanged() on any field edit and
// MainWindow::OnSettingsChanged writes the values (via the getters here)
// into the project and persists it.

#pragma once

#include <ae/plugin/PluginDescription.h>
#include <ae/project/AeuIS.h>
#include <ae/project/Project.h>

#include <QList>
#include <QStringList>
#include <QWidget>

#include <vector>

class QCheckBox;
class QComboBox;
class QDoubleSpinBox;
class QLabel;
class QLineEdit;
class QSpinBox;
class QVBoxLayout;

namespace ae::designer {

class SetupPage final : public QWidget {
	Q_OBJECT

public:
	explicit SetupPage(QWidget* parent = nullptr);

	// Populate every field from the project (suppresses autosave while loading).
	void LoadFromProject(const ae::Project& project);
	// Recompute the validation label from the description.
	void RefreshValidation(const ae::plugin::PluginDescription& desc);
	// "VST3 CLAP AU ..." summary label from the description's format flags.
	void SetFormatsSummary(const ae::plugin::PluginDescription& desc);
	// Folder/IDE status line under the Project Folder field.
	void SetIdeStatusText(const QString& text);
	// Plain setter: fires textChanged (autosave stores it). Used by Browse.
	void SetProjectFolderText(const QString& text);
	// Plain setter for the VST3 SDK dir (used after a successful download).
	void SetVst3SdkDirText(const QString& text);

	// One knob/slider parameter row (mirrors a UI-tree Knob/Slider node).
	// defaultValue is a REAL-WORLD value inside [minValue, maxValue]; the
	// node stores it normalized and MainWindow converts on apply.
	struct ParameterEdit {
		QString name;
		double minValue = 0.0;
		double maxValue = 1.0;
		double defaultValue = 0.0;
		QString unit;
	};
	// Rebuild the Parameters section rows from the UI tree (knob/slider
	// nodes in tree order, matching the export parameter collection).
	void SetParameters(const ae::AeuTree& tree);
	// Current row values, in tree order, for MainWindow::OnSettingsChanged.
	[[nodiscard]] std::vector<ParameterEdit> ParameterEdits() const;

	// Autosave suppression while fields are loaded programmatically.
	void SetLoading(bool loading) { loading_ = loading; }
	[[nodiscard]] bool Loading() const { return loading_; }

	// Field values for MainWindow::OnSettingsChanged.
	[[nodiscard]] QString Name() const;
	[[nodiscard]] QString Vendor() const;
	[[nodiscard]] QString Version() const;
	[[nodiscard]] QString BundleId() const;
	[[nodiscard]] QString UniqueId() const;
	[[nodiscard]] QString Description() const;
	[[nodiscard]] QString Copyright() const;
	[[nodiscard]] QString Website() const;
	[[nodiscard]] QString Email() const;
	[[nodiscard]] QString ManufacturerCode() const;
	[[nodiscard]] QString AuExportPrefix() const;
	[[nodiscard]] QString Lv2Uri() const;
	[[nodiscard]] QString AuSubtype() const;
	[[nodiscard]] QString ClapFeatures() const;
	[[nodiscard]] QString TeamId() const;
	[[nodiscard]] QString MinMacOs() const;
	[[nodiscard]] QString MinWindows() const;
	[[nodiscard]] QString ProjectFolder() const;
	[[nodiscard]] QString Vst3SdkDir() const;
	[[nodiscard]] QString AaxSdkDir() const;
	[[nodiscard]] QString ClapSdkDir() const;
	[[nodiscard]] QString AuSdkDir() const;
	[[nodiscard]] QString BuildType() const;
	[[nodiscard]] QString ChannelLayout() const;
	[[nodiscard]] QString AuMainType() const;
	[[nodiscard]] int AaxManufacturerId() const;
	[[nodiscard]] int AaxProductId() const;
	[[nodiscard]] int LatencySamples() const;
	[[nodiscard]] int TailSamples() const;
	[[nodiscard]] int NumInputs() const;
	[[nodiscard]] int NumOutputs() const;
	[[nodiscard]] int MidiInputs() const;
	[[nodiscard]] int MidiOutputs() const;
	[[nodiscard]] bool SupportsPresets() const;
	[[nodiscard]] bool IsSynth() const;
	[[nodiscard]] bool MidiInput() const;
	[[nodiscard]] bool MidiOutput() const;
	[[nodiscard]] bool FmtVst3() const;
	[[nodiscard]] bool FmtAu() const;
	[[nodiscard]] bool FmtAax() const;
	[[nodiscard]] bool FmtClap() const;
	[[nodiscard]] bool FmtStandalone() const;
	[[nodiscard]] QStringList Vst3Categories() const;
	[[nodiscard]] QStringList AaxCategories() const;

signals:
	// Any setup field changed (autosave trigger).
	void settingsChanged();
	// The Project Folder "Browse..." button was clicked.
	void browseProjectFolderRequested();
	// The VST3 SDK "Download..." button was clicked (first-run downloader).
	void vst3SdkDownloadRequested();

private:
	[[nodiscard]] QStringList CheckedTexts(
		const QList<QCheckBox*>& checks) const;

	// Plugin Setup widgets.
	QLineEdit* nameEdit_ = nullptr;
	QLineEdit* vendorEdit_ = nullptr;
	QLineEdit* versionEdit_ = nullptr;
	QLineEdit* bundleEdit_ = nullptr;
	QLineEdit* uniqueEdit_ = nullptr;
	QLabel* formatsLabel_ = nullptr;
	QLineEdit* projectFolderEdit_ = nullptr; // dev folder on disk
	QComboBox* buildTypeCombo_ = nullptr; // Release/Debug default
	QLineEdit* vst3SdkEdit_ = nullptr; // optional VST3 SDK root
	QLineEdit* aaxSdkEdit_ = nullptr; // optional AAX SDK root
	QLineEdit* clapSdkEdit_ = nullptr; // optional CLAP headers dir
	QLineEdit* auSdkEdit_ = nullptr; // optional AudioUnitSDK root
	QLabel* projectIdeLabel_ = nullptr; // folder/IDE status line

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
	bool loading_ = false; // guard: suppress auto-save while loading fields

	// Parameters section: one editable row per knob/slider node.
	struct ParamRow {
		QLineEdit* nameEdit = nullptr;
		QDoubleSpinBox* minSpin = nullptr;
		QDoubleSpinBox* maxSpin = nullptr;
		QDoubleSpinBox* defaultSpin = nullptr;
		QLineEdit* unitEdit = nullptr;
	};
	std::vector<ParamRow> paramRows_;
	QVBoxLayout* paramRowsLayout_ = nullptr;
	QLabel* paramEmptyLabel_ = nullptr;
};

} // namespace ae::designer

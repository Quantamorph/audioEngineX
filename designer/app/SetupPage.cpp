// audioEngine Designer - Plugin Setup page implementation.

#include "SetupPage.h"

#include <ae/plugin/ExportValidation.h>

#include <QCheckBox>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QDir>
#include <QFileDialog>
#include <QFormLayout>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPainter>
#include <QPainterPath>
#include <QPen>
#include <QPixmap>
#include <QPolygonF>
#include <QPushButton>
#include <QScrollArea>
#include <QSpinBox>
#include <QVBoxLayout>

#include <initializer_list>
#include <utility>

namespace {

QString Qs(const ae::String& s) { return QString::fromStdString(s.Std()); }


// Painter-drawn triangle (up or down) with rounded corners, for spinbox
// up/down arrows and combobox dropdown arrows. Drawn at 2x for crispness.
QPixmap MakeTrianglePixmap(bool up, const QColor& color) {
	const int w = 24, h = 16;
	QPixmap pm(w, h);
	pm.fill(Qt::transparent);
	QPainter p(&pm);
	p.setRenderHint(QPainter::Antialiasing);
	QPolygonF poly;
	if (up)
		poly << QPointF(4, 11) << QPointF(20, 11) << QPointF(12, 5);
	else
		poly << QPointF(4, 5) << QPointF(20, 5) << QPointF(12, 11);
	QPainterPath path;
	path.addPolygon(poly);
	path.closeSubpath();
	p.setPen(QPen(color, 2.5, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
	p.setBrush(color);
	p.drawPath(path);
	return pm;
}


} // namespace

namespace ae::designer {

SetupPage::SetupPage(QWidget* parent)
	: QWidget(parent) {
	setStyleSheet("QWidget { background:#ffffff; }");
	auto* v = new QVBoxLayout(this);
	v->setAlignment(Qt::AlignTop);
	v->setContentsMargins(24, 40, 24, 24);
	v->setSpacing(18);

	auto* title = new QLabel("Plugin Setup", this);
	title->setAlignment(Qt::AlignHCenter);
	title->setStyleSheet("color:#202123; font-size:22px; font-weight:600;");
	v->addWidget(title);

	// Page-filling scroll area: the sections stack vertically and the whole page
	// scrolls (like a regular software settings page), not a small inner window.
	auto* scroll = new QScrollArea(this);
	scroll->setWidgetResizable(true);
	scroll->setFrameShape(QFrame::NoFrame);
	// Full-width scroll area so the scrollbar sits at the right edge of the
	// window; the 840px settings column is centered inside the content.
	scroll->setStyleSheet(
		"QScrollArea { background:transparent; }"
		"QScrollArea > QWidget > QWidget { background:transparent; }"
		"QScrollBar:vertical { background:transparent; width:6px; }"
		"QScrollBar::handle:vertical { background:#c8c8ce; border-radius:3px;"
		" min-height:30px; }"
		"QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical { height:0; }"
		"QScrollBar::add-page:vertical, QScrollBar::sub-page:vertical { background:transparent; }");
	auto* host = new QWidget(scroll);
	auto* hostV = new QVBoxLayout(host);
	hostV->setContentsMargins(0, 0, 0, 0);
	hostV->setSpacing(16);
	hostV->setAlignment(Qt::AlignTop | Qt::AlignHCenter);
	auto* content = new QWidget(host);
	content->setMaximumWidth(840);
	auto* contentV = new QVBoxLayout(content);
	contentV->setContentsMargins(0, 0, 0, 0);
	contentV->setSpacing(16);
	contentV->setAlignment(Qt::AlignTop);
	hostV->addWidget(content);
	scroll->setWidget(host);
	v->addWidget(scroll, 1);

	// Triangle arrow icons (rounded corners) for spinbox up/down buttons and
	// combobox dropdowns, drawn once and referenced from the stylesheets.
	const QString arrowDir =
		QDir::tempPath() + QStringLiteral("/ae_designer_icons");
	QDir().mkpath(arrowDir);
	const QString upArrowFile = arrowDir + QStringLiteral("/arrow_up.png");
	const QString downArrowFile = arrowDir + QStringLiteral("/arrow_down.png");
	MakeTrianglePixmap(true, QColor("#5a5a5f")).save(upArrowFile);
	MakeTrianglePixmap(false, QColor("#5a5a5f")).save(downArrowFile);
	QString upArrowPath = upArrowFile;
	upArrowPath.replace('\\', '/');
	QString downArrowPath = downArrowFile;
	downArrowPath.replace('\\', '/');
	const QString upArrowUrl =
		QStringLiteral("url(") + upArrowPath + QStringLiteral(")");
	const QString downArrowUrl =
		QStringLiteral("url(") + downArrowPath + QStringLiteral(")");

	auto mkEdit = [host](const QString& ph) {
		auto* e = new QLineEdit(host);
		e->setPlaceholderText(ph);
		e->setStyleSheet(
			"QLineEdit { background:#ffffff; border:1px solid #c2c2c8; border-radius:8px;"
			" padding:8px 12px; color:#202123; font-size:14px; }"
			"QLineEdit:focus { border:1px solid #10a37f; }");
		return e;
	};
	auto mkCombo = [host, downArrowUrl](const QStringList& items) {
		auto* c = new QComboBox(host);
		c->addItems(items);
		c->setStyleSheet(
			QStringLiteral(
				"QComboBox { background:#ffffff; border:1px solid #c2c2c8; border-radius:8px;"
				" padding:8px 24px 8px 12px; color:#202123; font-size:14px; }"
				"QComboBox:focus { border:1px solid #10a37f; }"
				"QComboBox::drop-down { subcontrol-origin:padding;"
				" subcontrol-position:top right; width:20px; border:none;"
				" background:transparent; }"
				"QComboBox::drop-down:hover { background:#eef0f2;"
				" border-top-right-radius:7px; border-bottom-right-radius:7px; }"
				"QComboBox::down-arrow { image:%1; width:12px; height:8px; }")
				.arg(downArrowUrl));
		return c;
	};
	auto mkSpin = [host, upArrowUrl, downArrowUrl](int maxv) {
		auto* s = new QSpinBox(host);
		s->setRange(0, maxv);
		s->setStyleSheet(
			QStringLiteral(
				"QSpinBox { background:#ffffff; border:1px solid #c2c2c8; border-radius:8px;"
				" padding:6px 20px 6px 8px; color:#202123; font-size:14px; }"
				"QSpinBox:focus { border:1px solid #10a37f; }"
				"QSpinBox::up-button { subcontrol-origin:padding;"
				" subcontrol-position:top right; width:18px; border:none;"
				" background:transparent; }"
				"QSpinBox::down-button { subcontrol-origin:padding;"
				" subcontrol-position:bottom right; width:18px; border:none;"
				" background:transparent; }"
				"QSpinBox::up-button:hover { background:#eef0f2;"
				" border-top-right-radius:7px; }"
				"QSpinBox::down-button:hover { background:#eef0f2;"
				" border-bottom-right-radius:7px; }"
				"QSpinBox::up-arrow { image:%1; width:12px; height:8px; }"
				"QSpinBox::down-arrow { image:%2; width:12px; height:8px; }")
				.arg(upArrowUrl)
				.arg(downArrowUrl));
		return s;
	};
	auto mkCheck = [host](const QString& text) {
		auto* c = new QCheckBox(text, host);
		c->setStyleSheet("QCheckBox { color:#202123; font-size:14px; }");
		return c;
	};

	// Grouped card factory: a titled section with a form inside.
	auto makeSection = [host](const QString& heading,
		std::initializer_list<std::pair<QString, QWidget*>> rows) {
		auto* card = new QFrame(host);
		card->setStyleSheet(
			"QFrame { background:#f7f7f8; border:1px solid #d9d9e0; border-radius:14px; }"
			"QLabel { border:none; background:transparent; }");
		auto* cv = new QVBoxLayout(card);
		cv->setContentsMargins(24, 18, 24, 22);
		cv->setSpacing(12);
		auto* h = new QLabel(heading, card);
		h->setStyleSheet("color:#10a37f; font-size:15px; font-weight:700;");
		cv->addWidget(h);
		auto* form = new QFormLayout();
		form->setContentsMargins(0, 0, 0, 0);
		form->setSpacing(12);
		form->setLabelAlignment(Qt::AlignRight);
		for (const auto& kv : rows) form->addRow(kv.first, kv.second);
		cv->addLayout(form);
		cv->addStretch();
		return card;
	};

	// --- Identity ---
	nameEdit_ = mkEdit("Plugin name");
	vendorEdit_ = mkEdit("Vendor");
	versionEdit_ = mkEdit("1.0.0");
	bundleEdit_ = mkEdit("com.vendor.plugin");
	uniqueEdit_ = mkEdit("4-char id");
	descEdit_ = mkEdit("Short plugin description");
	copyrightEdit_ = mkEdit("Vendor All Rights Reserved");
	websiteEdit_ = mkEdit("vendor.com");
	emailEdit_ = mkEdit("dev@vendor.com");
	formatsLabel_ = new QLabel(host);
	formatsLabel_->setStyleSheet("color:#10a37f; font-size:14px; font-weight:600;");

	contentV->addWidget(makeSection("Identity", {
		{"Name", nameEdit_},
		{"Vendor", vendorEdit_},
		{"Version", versionEdit_},
		{"Bundle Id", bundleEdit_},
		{"Unique Id", uniqueEdit_},
		{"Description", descEdit_},
		{"Copyright", copyrightEdit_},
		{"Website", websiteEdit_},
		{"Email", emailEdit_},
		{"Formats", formatsLabel_},
	}));

	// --- Project Folder ---
	// The on-machine development folder: plugin sources, the .code-workspace
	// file and build outputs all live here. Empty = asked on first IDE launch.
	{
		auto* card = makeSection("Project Folder", {});
		auto* cv = qobject_cast<QVBoxLayout*>(card->layout());
		auto* rowHost = new QWidget(card);
		auto* rh = new QHBoxLayout(rowHost);
		rh->setContentsMargins(0, 0, 0, 0);
		rh->setSpacing(8);
		projectFolderEdit_ = new QLineEdit(rowHost);
		projectFolderEdit_->setPlaceholderText(
			"Not set - chosen on first IDE launch");
		auto* browseBtn = new QPushButton("Browse...", rowHost);
		browseBtn->setCursor(Qt::PointingHandCursor);
		connect(browseBtn, &QPushButton::clicked, this,
				[this]() { emit browseProjectFolderRequested(); });
		rh->addWidget(projectFolderEdit_);
		rh->addWidget(browseBtn);
		cv->addWidget(rowHost);
		projectIdeLabel_ = new QLabel(card);
		projectIdeLabel_->setWordWrap(true);
		projectIdeLabel_->setStyleSheet(
			"QLabel { color:#6e6e6e; font-size:12px; border:none; background:transparent; }");
		cv->addWidget(projectIdeLabel_);
		auto* cfgHost = new QWidget(card);
		auto* cfgLayout = new QHBoxLayout(cfgHost);
		cfgLayout->setContentsMargins(0, 0, 0, 0);
		cfgLayout->setSpacing(8);
		auto* cfgLabel = new QLabel("Build configuration", cfgHost);
		buildTypeCombo_ = mkCombo({"Release", "Debug"});
		buildTypeCombo_->setToolTip(
			"Default configuration for IDE builds (CMake presets). "
			"Visual Studio multi-config builds can still switch Debug/Release in the IDE.");
		cfgLayout->addWidget(cfgLabel);
		cfgLayout->addWidget(buildTypeCombo_);
		cfgLayout->addStretch();
		cv->addWidget(cfgHost);
		// Browse... button for an SDK dir row: picks a folder and writes it
		// into the edit (textChanged then flows through settingsChanged).
		auto mkSdkBrowseBtn = [this](QLineEdit* edit, const QString& tip) {
			auto* btn = new QPushButton("Browse...", edit->parentWidget());
			btn->setToolTip(tip);
			btn->setCursor(Qt::PointingHandCursor);
			btn->setFocusPolicy(Qt::NoFocus);
			connect(btn, &QPushButton::clicked, this, [this, edit]() {
				const QString start = edit->text().trimmed();
				const QString dir = QFileDialog::getExistingDirectory(
					this, "Choose SDK Folder",
					QDir(start).exists() ? start : QString());
				if (!dir.isEmpty())
					edit->setText(QDir(dir).absolutePath());
			});
			return btn;
		};
		auto* clapSdkHost = new QWidget(card);
		auto* clapSdkLayout = new QHBoxLayout(clapSdkHost);
		clapSdkLayout->setContentsMargins(0, 0, 0, 0);
		clapSdkLayout->setSpacing(8);
		auto* clapSdkLabel = new QLabel("CLAP SDK dir", clapSdkHost);
		clapSdkEdit_ = new QLineEdit(clapSdkHost);
		clapSdkLayout->addWidget(clapSdkLabel);
		clapSdkLayout->addWidget(clapSdkEdit_);
		clapSdkLayout->addWidget(mkSdkBrowseBtn(
			clapSdkEdit_,
			"Choose the CLAP headers folder (containing clap/clap.h); "
			"empty = vendored headers"));
		cv->addWidget(clapSdkHost);
		auto* sdkHost = new QWidget(card);
		auto* sdkLayout = new QHBoxLayout(sdkHost);
		sdkLayout->setContentsMargins(0, 0, 0, 0);
		sdkLayout->setSpacing(8);
		auto* sdkLabel = new QLabel("VST3 SDK dir", sdkHost);
		vst3SdkEdit_ = new QLineEdit(sdkHost);
		sdkLayout->addWidget(sdkLabel);
		sdkLayout->addWidget(vst3SdkEdit_);
		sdkLayout->addWidget(mkSdkBrowseBtn(
			vst3SdkEdit_,
			"Choose the Steinberg VST3 SDK folder "
			"(containing CMakeLists.txt)"));
		auto* sdkDownloadBtn = new QPushButton("Download...", sdkHost);
		sdkDownloadBtn->setToolTip(
			"Download the Steinberg VST3 SDK (v3.8.1) into your local "
			"audioEngine X data folder and set it here");
		sdkDownloadBtn->setCursor(Qt::PointingHandCursor);
		sdkDownloadBtn->setFocusPolicy(Qt::NoFocus);
		connect(sdkDownloadBtn, &QPushButton::clicked, this,
				[this] { emit vst3SdkDownloadRequested(); });
		sdkLayout->addWidget(sdkDownloadBtn);
		cv->addWidget(sdkHost);
		auto* aaxSdkHost = new QWidget(card);
		auto* aaxSdkLayout = new QHBoxLayout(aaxSdkHost);
		aaxSdkLayout->setContentsMargins(0, 0, 0, 0);
		aaxSdkLayout->setSpacing(8);
		auto* aaxSdkLabel = new QLabel("AAX SDK dir", aaxSdkHost);
		aaxSdkEdit_ = new QLineEdit(aaxSdkHost);
		aaxSdkLayout->addWidget(aaxSdkLabel);
		aaxSdkLayout->addWidget(aaxSdkEdit_);
		aaxSdkLayout->addWidget(mkSdkBrowseBtn(
			aaxSdkEdit_,
			"Choose the Avid AAX SDK folder "
			"(containing Interfaces/AAX.h)"));
		cv->addWidget(aaxSdkHost);
		auto* auSdkHost = new QWidget(card);
		auto* auSdkLayout = new QHBoxLayout(auSdkHost);
		auSdkLayout->setContentsMargins(0, 0, 0, 0);
		auSdkLayout->setSpacing(8);
		auto* auSdkLabel = new QLabel("AU SDK dir", auSdkHost);
		auSdkEdit_ = new QLineEdit(auSdkHost);
		auSdkLayout->addWidget(auSdkLabel);
		auSdkLayout->addWidget(auSdkEdit_);
		auSdkLayout->addWidget(mkSdkBrowseBtn(
			auSdkEdit_,
			"Choose the Apple AudioUnitSDK folder "
			"(containing include/AudioUnitSDK)"));
		cv->addWidget(auSdkHost);
		contentV->addWidget(card);
	}

	// --- Formats & Characteristics ---
	fmtVst3_ = mkCheck("VST3");
	fmtAu_ = mkCheck("AU");
	fmtAax_ = mkCheck("AAX");
	fmtClap_ = mkCheck("CLAP");
	fmtStandalone_ = mkCheck("Standalone");
	fmtStandalone_->setToolTip(
		"Standalone console app: renders/processes WAV files without a DAW "
		"(no audio device needed). Run it with no arguments to render a demo "
		"signal through the plugin.");
	synthCheck_ = mkCheck("Plugin is a Synth");
	midiInCheck_ = mkCheck("MIDI Input");
	midiOutCheck_ = mkCheck("MIDI Output");
	{
		auto* card = makeSection("Formats & Characteristics", {});
		auto* cv = qobject_cast<QVBoxLayout*>(card->layout());
		// Replace the empty form with checkbox rows.
		auto* gridHost = new QWidget(card);
		auto* gh = new QHBoxLayout(gridHost);
		gh->setContentsMargins(0, 0, 0, 0);
		gh->setSpacing(10);
		for (QCheckBox* c : {fmtVst3_, fmtAu_, fmtAax_, fmtClap_, fmtStandalone_})
			gh->addWidget(c);
		gh->addStretch();
		cv->addWidget(gridHost);
		auto* gh2Host = new QWidget(card);
		auto* gh2 = new QHBoxLayout(gh2Host);
		gh2->setContentsMargins(0, 0, 0, 0);
		gh2->setSpacing(10);
		for (QCheckBox* c : {synthCheck_, midiInCheck_, midiOutCheck_})
			gh2->addWidget(c);
		gh2->addStretch();
		cv->addWidget(gh2Host);
		contentV->addWidget(card);
	}

	// --- Plugin Codes & IDs ---
	manufCodeEdit_ = mkEdit("4-char manufacturer code");
	auPrefixEdit_ = mkEdit("AU export prefix");
	auSubtypeEdit_ = mkEdit("4-char AU subtype");
	aaxManufSpin_ = mkSpin(2147483647);
	aaxProdSpin_ = mkSpin(2147483647);
	lv2UriEdit_ = mkEdit("https://vendor.com/plugins/myplugin");
	lv2UriEdit_->setEnabled(false);
	lv2UriEdit_->setToolTip(
		"LV2 export is coming soon. This field is reserved for the LV2 "
		"plugin URI and is not used yet.");
	contentV->addWidget(makeSection("Codes & IDs", {
		{"Manufacturer Code", manufCodeEdit_},
		{"AU Export Prefix", auPrefixEdit_},
		{"AU Subtype", auSubtypeEdit_},
		{"AAX Manufacturer ID", aaxManufSpin_},
		{"AAX Product ID", aaxProdSpin_},
		{"LV2 URI (coming soon)", lv2UriEdit_},
	}));

	// --- Categories & AU ---
	auMainTypeCombo_ = mkCombo({
		"kAudioUnitType_Effect", "kAudioUnitType_FormatConverter",
		"kAudioUnitType_Generator", "kAudioUnitType_MIDIProcessor"});

	// VST3 / AAX categories are multi-select checkbox grids.
	auto mkCatGrid = [host, &mkCheck](const QStringList& cats) {
		auto* gridHost = new QWidget(host);
		auto* g = new QGridLayout(gridHost);
		g->setContentsMargins(0, 0, 0, 0);
		g->setSpacing(8);
		QList<QCheckBox*> checks;
		const int cols = 3;
		for (int i = 0; i < cats.size(); ++i) {
			auto* c = mkCheck(cats[i]);
			g->addWidget(c, i / cols, i % cols);
			checks.push_back(c);
		}
		return std::make_pair(gridHost, checks);
	};
	{
		auto vst3 = mkCatGrid({
			"Fx", "Instrument", "Analyzer", "Delay", "Distortion", "Drum",
			"Dynamics", "EQ", "External", "Filter", "Generator", "Mastering",
			"Modulation", "Mono", "Network", "Pitch Shift", "Reverb", "Sampler",
			"Spatial", "Stereo", "Surround", "Synth", "Tools"});
		vst3CatChecks_ = vst3.second;
		auto aax = mkCatGrid({
			"Effect", "Delay", "Dither", "Dynamics", "EQ", "HW", "Generators",
			"Harmonic", "MIDI", "Modulation", "NoiseReduction", "None",
			"PitchShift", "Reverb", "SWGenerators", "SoundField",
			"WrappedPlugin"});
		aaxCatChecks_ = aax.second;

		auto* card = makeSection("Categories & AU", {});
		auto* cv = qobject_cast<QVBoxLayout*>(card->layout());
		auto* auRowHost = new QWidget(card);
		auto* auRow = new QHBoxLayout(auRowHost);
		auRow->setContentsMargins(0, 0, 0, 0);
		auRow->addWidget(new QLabel("AU Main Type", card));
		auRow->addWidget(auMainTypeCombo_);
		auRow->addStretch();
		cv->addWidget(auRowHost);
		auto* vst3Lbl = new QLabel("VST3 Category", card);
		vst3Lbl->setStyleSheet("color:#202123; font-size:14px;");
		cv->addWidget(vst3Lbl);
		cv->addWidget(vst3.first);
		auto* aaxLbl = new QLabel("AAX Category", card);
		aaxLbl->setStyleSheet("color:#202123; font-size:14px;");
		cv->addWidget(aaxLbl);
		cv->addWidget(aax.first);
		contentV->addWidget(card);
	}

	// --- Channels & MIDI ---
	numInputsSpin_ = mkSpin(256);
	numOutputsSpin_ = mkSpin(256);
	midiInSpin_ = mkSpin(256);
	midiOutSpin_ = mkSpin(256);
	layoutCombo_ = mkCombo({"Mono", "Stereo", "2.1", "5.0", "5.1", "7.1", "7.1.4"});
	contentV->addWidget(makeSection("Channels & MIDI", {
		{"Audio Inputs", numInputsSpin_},
		{"Audio Outputs", numOutputsSpin_},
		{"MIDI Inputs", midiInSpin_},
		{"MIDI Outputs", midiOutSpin_},
		{"Layout", layoutCombo_},
	}));

	// --- Framework ---
	latencySpin_ = mkSpin(2147483647);
	tailSpin_ = mkSpin(2147483647);
	clapFeaturesEdit_ = mkEdit("e.g. audio-effect, synth");
	teamIdEdit_ = mkEdit("Apple Team ID (10 chars)");
	minMacOsEdit_ = mkEdit("10.15");
	minWindowsEdit_ = mkEdit("10");
	presetsCheck_ = mkCheck("Supports Presets");
	contentV->addWidget(makeSection("Framework", {
		{"Latency (samples)", latencySpin_},
		{"Tail (samples)", tailSpin_},
		{"CLAP Features", clapFeaturesEdit_},
		{"Team ID", teamIdEdit_},
		{"Min macOS", minMacOsEdit_},
		{"Min Windows", minWindowsEdit_},
		{"Presets", presetsCheck_},
	}));

	// --- Parameters (knob/slider ranges from the UI tree) ---
	// One editable row per Knob/Slider node, in tree order (the same order
	// the exporter collects parameters). Rows are rebuilt by SetParameters
	// whenever the project/tree changes; edits flow through settingsChanged
	// like every other field and MainWindow writes them back to the nodes.
	{
		auto* card = makeSection("Parameters", {});
		auto* cv = qobject_cast<QVBoxLayout*>(card->layout());
		auto* hint = new QLabel(
			"Ranges for the knobs/sliders in the generated UI. Default is a "
			"real-world value inside [Min, Max] (e.g. 1000 for a 20-20000 Hz "
			"frequency knob).",
			card);
		hint->setWordWrap(true);
		hint->setStyleSheet(
			"QLabel { color:#6e6e6e; font-size:12px; border:none; background:transparent; }");
		cv->addWidget(hint);
		paramRowsLayout_ = new QVBoxLayout();
		paramRowsLayout_->setContentsMargins(0, 0, 0, 0);
		paramRowsLayout_->setSpacing(8);
		cv->addLayout(paramRowsLayout_);
		paramEmptyLabel_ = new QLabel(
			"No parameters yet - generate or slice a UI with knobs/sliders.",
			card);
		paramEmptyLabel_->setStyleSheet(
			"QLabel { color:#6e6e6e; font-size:13px; border:none; background:transparent; }");
		paramRowsLayout_->addWidget(paramEmptyLabel_);
		contentV->addWidget(card);
	}

	validationLabel_ = new QLabel(host);
	validationLabel_->setMaximumWidth(560);
	validationLabel_->setWordWrap(true);
	validationLabel_->setStyleSheet(
		"QLabel { font-size:13px; padding:8px 10px; border-radius:8px; }");
	contentV->addWidget(validationLabel_);

	// Auto-save: persist the project whenever any setup field changes.
	auto wire = [this](QWidget* w) {
		if (auto* le = qobject_cast<QLineEdit*>(w))
			connect(le, &QLineEdit::textChanged, this,
					[this] { emit settingsChanged(); });
		else if (auto* cb = qobject_cast<QCheckBox*>(w))
			connect(cb, &QCheckBox::toggled, this,
					[this] { emit settingsChanged(); });
		else if (auto* sp = qobject_cast<QSpinBox*>(w))
			connect(sp, QOverload<int>::of(&QSpinBox::valueChanged), this,
					[this] { emit settingsChanged(); });
		else if (auto* cbo = qobject_cast<QComboBox*>(w))
			connect(cbo, QOverload<int>::of(&QComboBox::currentIndexChanged),
					this, [this] { emit settingsChanged(); });
	};
	for (QLineEdit* e : {nameEdit_, vendorEdit_, versionEdit_, bundleEdit_,
						 uniqueEdit_, descEdit_, copyrightEdit_, websiteEdit_,
						 emailEdit_, manufCodeEdit_, auPrefixEdit_, lv2UriEdit_,
						 auSubtypeEdit_, clapFeaturesEdit_, teamIdEdit_,
						 minMacOsEdit_, minWindowsEdit_, projectFolderEdit_,
						 vst3SdkEdit_, aaxSdkEdit_, clapSdkEdit_, auSdkEdit_})
		wire(e);
	for (QCheckBox* c : {fmtVst3_, fmtAu_, fmtAax_, fmtClap_, fmtStandalone_,
						 synthCheck_, midiInCheck_, midiOutCheck_, presetsCheck_})
		wire(c);
	for (QCheckBox* c : vst3CatChecks_) wire(c);
	for (QCheckBox* c : aaxCatChecks_) wire(c);
	for (QSpinBox* s : {numInputsSpin_, numOutputsSpin_, midiInSpin_, midiOutSpin_,
						aaxManufSpin_, aaxProdSpin_, latencySpin_, tailSpin_})
		wire(s);
	wire(auMainTypeCombo_);
	wire(layoutCombo_);
	wire(buildTypeCombo_);

	contentV->addStretch();
}


void SetupPage::LoadFromProject(const ae::Project& project) {
	loading_ = true;
	const auto& desc = project.description;
	// Projects created before AAX/AU support have zero ids / empty subtype;
	// show the values export will derive so the fields are never blank.
	plugin::PluginDescription derived = desc;
	plugin::EnsureDerivedIds(derived);
	nameEdit_->setText(Qs(desc.name));
	vendorEdit_->setText(Qs(desc.vendor));
	versionEdit_->setText(Qs(desc.version));
	bundleEdit_->setText(Qs(desc.bundleId));
	uniqueEdit_->setText(Qs(desc.uniqueId));
	descEdit_->setText(Qs(desc.pluginDescription));
	copyrightEdit_->setText(Qs(desc.copyright));
	websiteEdit_->setText(Qs(desc.website));
	emailEdit_->setText(Qs(desc.email));
	manufCodeEdit_->setText(Qs(desc.manufacturerCode));
	auPrefixEdit_->setText(Qs(desc.auExportPrefix));
	lv2UriEdit_->setText(Qs(desc.lv2Uri));
	auSubtypeEdit_->setText(Qs(derived.auSubtype));
	clapFeaturesEdit_->setText(Qs(desc.clapFeatures));
	teamIdEdit_->setText(Qs(desc.teamId));
	minMacOsEdit_->setText(Qs(desc.minMacOs));
	minWindowsEdit_->setText(Qs(desc.minWindows));
	if (aaxManufSpin_) aaxManufSpin_->setValue(static_cast<int>(derived.aaxManufacturerId));
	if (aaxProdSpin_) aaxProdSpin_->setValue(static_cast<int>(derived.aaxProductId));
	if (latencySpin_) latencySpin_->setValue(static_cast<int>(desc.latencySamples));
	if (tailSpin_) tailSpin_->setValue(static_cast<int>(desc.tailSamples));
	if (presetsCheck_) presetsCheck_->setChecked(desc.supportsPresets);
	if (layoutCombo_)
		layoutCombo_->setCurrentText(desc.channelLayout.Empty()
										? QStringLiteral("Stereo")
										: Qs(desc.channelLayout));
	if (auMainTypeCombo_) auMainTypeCombo_->setCurrentText(Qs(desc.auMainType));
	{
		const QStringList vst3Sel = Qs(desc.vst3Category).split(",",
			Qt::SkipEmptyParts);
		for (QCheckBox* c : vst3CatChecks_) {
			c->setChecked(vst3Sel.contains(c->text(), Qt::CaseInsensitive));
		}
		const QStringList aaxSel = Qs(desc.aaxCategory).split(",",
			Qt::SkipEmptyParts);
		for (QCheckBox* c : aaxCatChecks_) {
			c->setChecked(aaxSel.contains(c->text(), Qt::CaseInsensitive));
		}
	}
	if (numInputsSpin_) numInputsSpin_->setValue(static_cast<int>(desc.numInputs));
	if (numOutputsSpin_) numOutputsSpin_->setValue(static_cast<int>(desc.numOutputs));
	if (midiInSpin_) midiInSpin_->setValue(desc.midiInputs > 0 ? static_cast<int>(desc.midiInputs) : (desc.midiInput ? 16 : 0));
	if (midiOutSpin_) midiOutSpin_->setValue(desc.midiOutputs > 0 ? static_cast<int>(desc.midiOutputs) : (desc.midiOutput ? 16 : 0));
	if (synthCheck_) synthCheck_->setChecked(desc.isSynth);
	if (midiInCheck_) midiInCheck_->setChecked(desc.midiInput);
	if (midiOutCheck_) midiOutCheck_->setChecked(desc.midiOutput);
	if (fmtVst3_) fmtVst3_->setChecked(desc.HasFormat(plugin::PluginFormat::Vst3));
	if (fmtAu_) fmtAu_->setChecked(desc.HasFormat(plugin::PluginFormat::AudioUnit));
	if (fmtAax_) fmtAax_->setChecked(desc.HasFormat(plugin::PluginFormat::Aax));
	if (fmtClap_) fmtClap_->setChecked(desc.HasFormat(plugin::PluginFormat::Clap));
	if (fmtStandalone_)
		fmtStandalone_->setChecked(desc.HasFormat(plugin::PluginFormat::Standalone));
	SetFormatsSummary(desc);
	if (projectFolderEdit_)
		projectFolderEdit_->setText(
			Qs(project.build.projectFolder));
	if (buildTypeCombo_) {
		const String bt = project.build.buildType;
		buildTypeCombo_->setCurrentText(
			bt.Std() == "Debug" ? QStringLiteral("Debug")
								: QStringLiteral("Release"));
	}
	if (vst3SdkEdit_)
		vst3SdkEdit_->setText(
			Qs(project.build.vst3SdkDir));
	if (aaxSdkEdit_)
		aaxSdkEdit_->setText(
			Qs(project.build.aaxSdkDir));
	if (clapSdkEdit_)
		clapSdkEdit_->setText(
			Qs(project.build.clapSdkDir));
	if (auSdkEdit_)
		auSdkEdit_->setText(
			Qs(project.build.auSdkDir));
	loading_ = false;
}

namespace {

// Knob/Slider nodes in tree order (mirrors the exporter's parameter
// collection in CollectParamInfos).
void CollectParamNodes(const ae::AeuNode& n,
					   std::vector<const ae::AeuNode*>& out) {
	if (n.kind == ae::AeuNodeKind::Knob || n.kind == ae::AeuNodeKind::Slider)
		out.push_back(&n);
	for (const ae::AeuNode& ch : n.children) CollectParamNodes(ch, out);
}

} // namespace

void SetupPage::SetParameters(const ae::AeuTree& tree) {
	if (!paramRowsLayout_) return;
	const bool wasLoading = loading_;
	loading_ = true;
	paramRows_.clear();
	while (QLayoutItem* item = paramRowsLayout_->takeAt(0)) {
		if (QWidget* w = item->widget()) delete w;
		delete item;
	}
	paramEmptyLabel_ = nullptr;

	std::vector<const ae::AeuNode*> params;
	CollectParamNodes(tree.root, params);
	if (params.empty()) {
		paramEmptyLabel_ = new QLabel(
			QStringLiteral(
				"No parameters yet - generate or slice a UI with knobs/sliders."),
			this);
		paramEmptyLabel_->setStyleSheet(
			"QLabel { color:#6e6e6e; font-size:13px; border:none; background:transparent; }");
		paramRowsLayout_->addWidget(paramEmptyLabel_);
		loading_ = wasLoading;
		return;
	}

	const QString editStyle =
		"QLineEdit { background:#ffffff; border:1px solid #c2c2c8; border-radius:8px;"
		" padding:6px 8px; color:#202123; font-size:14px; }"
		"QLineEdit:focus { border:1px solid #10a37f; }";
	const QString spinStyle =
		"QDoubleSpinBox { background:#ffffff; border:1px solid #c2c2c8; border-radius:8px;"
		" padding:6px 8px; color:#202123; font-size:14px; }"
		"QDoubleSpinBox:focus { border:1px solid #10a37f; }";
	auto mkSpin = [this, &spinStyle](double v) {
		auto* s = new QDoubleSpinBox(this);
		s->setRange(-1e9, 1e9);
		s->setDecimals(4);
		s->setSingleStep(0.1);
		s->setFixedWidth(110);
		s->setStyleSheet(spinStyle);
		s->setValue(v);
		return s;
	};
	auto mkLabel = [this](const QString& t) {
		auto* l = new QLabel(t, this);
		l->setStyleSheet(
			"QLabel { color:#6e6e6e; font-size:12px; font-weight:600; border:none; background:transparent; }");
		return l;
	};

	// Column headers.
	{
		auto* head = new QWidget(this);
		auto* hh = new QHBoxLayout(head);
		hh->setContentsMargins(0, 0, 0, 0);
		hh->setSpacing(8);
		hh->addWidget(mkLabel(QStringLiteral("Name")), 1);
		auto* lMin = mkLabel(QStringLiteral("Min"));
		lMin->setFixedWidth(110);
		hh->addWidget(lMin);
		auto* lMax = mkLabel(QStringLiteral("Max"));
		lMax->setFixedWidth(110);
		hh->addWidget(lMax);
		auto* lDef = mkLabel(QStringLiteral("Default"));
		lDef->setFixedWidth(110);
		hh->addWidget(lDef);
		auto* lUnit = mkLabel(QStringLiteral("Unit"));
		lUnit->setFixedWidth(70);
		hh->addWidget(lUnit);
		paramRowsLayout_->addWidget(head);
	}

	for (std::size_t i = 0; i < params.size(); ++i) {
		const ae::AeuNode& n = *params[i];
		auto* rowHost = new QWidget(this);
		auto* rh = new QHBoxLayout(rowHost);
		rh->setContentsMargins(0, 0, 0, 0);
		rh->setSpacing(8);
		auto* nameEdit = new QLineEdit(rowHost);
		nameEdit->setText(Qs(n.text));
		nameEdit->setPlaceholderText(
			QStringLiteral("Parameter %1").arg(static_cast<int>(i + 1)));
		nameEdit->setStyleSheet(editStyle);
		rh->addWidget(nameEdit, 1);
		auto* minSpin = mkSpin(n.minValue);
		auto* maxSpin = mkSpin(n.maxValue);
		// Default shows the REAL-WORLD value (node stores it normalized).
		auto* defaultSpin = mkSpin(n.ToReal(n.defaultValue));
		rh->addWidget(minSpin);
		rh->addWidget(maxSpin);
		rh->addWidget(defaultSpin);
		auto* unitEdit = new QLineEdit(rowHost);
		unitEdit->setText(Qs(n.unit));
		unitEdit->setPlaceholderText(QStringLiteral("Hz"));
		unitEdit->setFixedWidth(70);
		unitEdit->setStyleSheet(editStyle);
		rh->addWidget(unitEdit);
		connect(nameEdit, &QLineEdit::textChanged, this,
				[this] { emit settingsChanged(); });
		connect(unitEdit, &QLineEdit::textChanged, this,
				[this] { emit settingsChanged(); });
		connect(minSpin, QOverload<double>::of(&QDoubleSpinBox::valueChanged),
				this, [this] { emit settingsChanged(); });
		connect(maxSpin, QOverload<double>::of(&QDoubleSpinBox::valueChanged),
				this, [this] { emit settingsChanged(); });
		connect(defaultSpin,
				QOverload<double>::of(&QDoubleSpinBox::valueChanged), this,
				[this] { emit settingsChanged(); });
		paramRows_.push_back({nameEdit, minSpin, maxSpin, defaultSpin, unitEdit});
		paramRowsLayout_->addWidget(rowHost);
	}
	loading_ = wasLoading;
}

std::vector<SetupPage::ParameterEdit> SetupPage::ParameterEdits() const {
	std::vector<ParameterEdit> out;
	out.reserve(paramRows_.size());
	for (const ParamRow& r : paramRows_) {
		ParameterEdit e;
		e.name = r.nameEdit ? r.nameEdit->text() : QString();
		e.minValue = r.minSpin ? r.minSpin->value() : 0.0;
		e.maxValue = r.maxSpin ? r.maxSpin->value() : 1.0;
		e.defaultValue = r.defaultSpin ? r.defaultSpin->value() : e.minValue;
		e.unit = r.unitEdit ? r.unitEdit->text() : QString();
		out.push_back(std::move(e));
	}
	return out;
}

void SetupPage::RefreshValidation(const ae::plugin::PluginDescription& desc) {
	if (!validationLabel_) return;
	// Validate the effective identity: unset AAX ids / AU subtype are
	// auto-derived at export, so they must not show as errors here.
	plugin::PluginDescription effective = desc;
	plugin::EnsureDerivedIds(effective);
	const plugin::ExportReport report =
		plugin::ValidateExport(effective);
	if (report.IsOk()) {
		validationLabel_->setText(
			QStringLiteral("\u2714 Ready to export - all required fields are valid"));
		validationLabel_->setStyleSheet(
			"QLabel { font-size:13px; padding:8px 10px; border-radius:8px;"
			" background:#e7f6ef; color:#0e6b45; }");
		return;
	}
	QStringList lines;
	for (plugin::ExportIssue issue : report.issues) {
		lines << QString::fromUtf8(plugin::ToString(issue));
	}
	validationLabel_->setText(
		QStringLiteral("\u26A0 Fix before export:\n\u2022 ") + lines.join("\n\u2022 "));
	validationLabel_->setStyleSheet(
		"QLabel { font-size:13px; padding:8px 10px; border-radius:8px;"
		" background:#fdecea; color:#a4262c; }");
}


void SetupPage::SetFormatsSummary(const plugin::PluginDescription& desc) {
	QString fmts;
	if (desc.HasFormat(plugin::PluginFormat::Vst3)) fmts += "VST3 ";
	if (desc.HasFormat(plugin::PluginFormat::Clap)) fmts += "CLAP ";
	if (desc.HasFormat(plugin::PluginFormat::AudioUnit)) fmts += "AU ";
	if (desc.HasFormat(plugin::PluginFormat::Aax)) fmts += "AAX ";
	if (desc.HasFormat(plugin::PluginFormat::Standalone)) fmts += "Standalone ";
	formatsLabel_->setText(fmts.trimmed());
}

void SetupPage::SetIdeStatusText(const QString& text) {
	if (projectIdeLabel_) projectIdeLabel_->setText(text);
}

void SetupPage::SetProjectFolderText(const QString& text) {
	if (projectFolderEdit_) projectFolderEdit_->setText(text);
}

void SetupPage::SetVst3SdkDirText(const QString& text) {
	if (vst3SdkEdit_) vst3SdkEdit_->setText(text);
}

QStringList SetupPage::CheckedTexts(const QList<QCheckBox*>& checks) const {
	QStringList out;
	for (QCheckBox* c : checks)
		if (c->isChecked()) out << c->text();
	return out;
}

QString SetupPage::Name() const { return nameEdit_->text(); }
QString SetupPage::Vendor() const { return vendorEdit_->text(); }
QString SetupPage::Version() const { return versionEdit_->text(); }
QString SetupPage::BundleId() const { return bundleEdit_->text(); }
QString SetupPage::UniqueId() const { return uniqueEdit_->text(); }
QString SetupPage::Description() const { return descEdit_->text(); }
QString SetupPage::Copyright() const { return copyrightEdit_->text(); }
QString SetupPage::Website() const { return websiteEdit_->text(); }
QString SetupPage::Email() const { return emailEdit_->text(); }
QString SetupPage::ManufacturerCode() const { return manufCodeEdit_->text(); }
QString SetupPage::AuExportPrefix() const { return auPrefixEdit_->text(); }
QString SetupPage::Lv2Uri() const { return lv2UriEdit_->text(); }
QString SetupPage::AuSubtype() const { return auSubtypeEdit_->text(); }
QString SetupPage::ClapFeatures() const { return clapFeaturesEdit_->text(); }
QString SetupPage::TeamId() const { return teamIdEdit_->text(); }
QString SetupPage::MinMacOs() const { return minMacOsEdit_->text(); }
QString SetupPage::MinWindows() const { return minWindowsEdit_->text(); }
QString SetupPage::ProjectFolder() const { return projectFolderEdit_->text(); }
QString SetupPage::Vst3SdkDir() const { return vst3SdkEdit_->text(); }
QString SetupPage::AaxSdkDir() const { return aaxSdkEdit_->text(); }
QString SetupPage::ClapSdkDir() const { return clapSdkEdit_->text(); }
QString SetupPage::AuSdkDir() const { return auSdkEdit_->text(); }
QString SetupPage::BuildType() const { return buildTypeCombo_->currentText(); }
QString SetupPage::ChannelLayout() const { return layoutCombo_->currentText(); }
QString SetupPage::AuMainType() const { return auMainTypeCombo_->currentText(); }
int SetupPage::AaxManufacturerId() const { return aaxManufSpin_->value(); }
int SetupPage::AaxProductId() const { return aaxProdSpin_->value(); }
int SetupPage::LatencySamples() const { return latencySpin_->value(); }
int SetupPage::TailSamples() const { return tailSpin_->value(); }
int SetupPage::NumInputs() const { return numInputsSpin_->value(); }
int SetupPage::NumOutputs() const { return numOutputsSpin_->value(); }
int SetupPage::MidiInputs() const { return midiInSpin_->value(); }
int SetupPage::MidiOutputs() const { return midiOutSpin_->value(); }
bool SetupPage::SupportsPresets() const { return presetsCheck_->isChecked(); }
bool SetupPage::IsSynth() const { return synthCheck_->isChecked(); }
bool SetupPage::MidiInput() const { return midiInCheck_->isChecked(); }
bool SetupPage::MidiOutput() const { return midiOutCheck_->isChecked(); }
bool SetupPage::FmtVst3() const { return fmtVst3_->isChecked(); }
bool SetupPage::FmtAu() const { return fmtAu_->isChecked(); }
bool SetupPage::FmtAax() const { return fmtAax_->isChecked(); }
bool SetupPage::FmtClap() const { return fmtClap_->isChecked(); }
bool SetupPage::FmtStandalone() const { return fmtStandalone_->isChecked(); }
QStringList SetupPage::Vst3Categories() const { return CheckedTexts(vst3CatChecks_); }
QStringList SetupPage::AaxCategories() const { return CheckedTexts(aaxCatChecks_); }

} // namespace ae::designer

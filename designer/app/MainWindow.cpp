// audioEngine Designer - Qt main window implementation (M14, ChatGPT-style).

#include "MainWindow.h"
#include "AppMenuBar.h"
#include "AssetThumbnail.h"
#include "AssetsPage.h"
#include "DesignerPage.h"
#include "ExporterPage.h"
#include "FlowLayout.h"
#include "PreviewCanvas.h"
#include "ProviderPage.h"
#include "RatioBox.h"
#include "SetupPage.h"
#include "SidebarWidget.h"

// App version for the status-bar label (bottom-right). Set by CMake from
// AE_VERSION (release tag) or PROJECT_VERSION; the fallback keeps any
// target that compiles this file without the define building.
#ifndef AE_APP_VERSION
#define AE_APP_VERSION "1.1.14"
#endif

#include <ae/ai/AiPipeline.h>
#include <ae/ai/FalImageProvider.h>
#include <ae/core/File.h>
#include <ae/plugin/ExportValidation.h>
#include <ae/project/ExportBundle.h>

#include <QApplication>
#include <QButtonGroup>
#include <QCheckBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QPushButton>
#include <QRegularExpression>
#include <QSignalBlocker>
#include <QStandardPaths>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QDebug>
#include <QDir>
#include <QEventLoop>
#include <QFile>
#include <QCoreApplication>
#include <QFileDialog>
#include <QFileSystemWatcher>
#include <QFileInfo>
#include <QFrame>
#include <QFormLayout>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QBuffer>
#include <QIcon>
#include <QImage>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QComboBox>
#include <QListWidget>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QPainter>
#include <QPainterPath>
#include <QFileIconProvider>
#include <QPixmap>
#include <QSvgRenderer>
#include <QProcess>
#include <QProcessEnvironment>
#include <QProgressDialog>
#include <QPushButton>
#include <QSet>
#include <QCursor>
#include <QThread>
#include <QRegularExpression>
#include <QScrollBar>
#include <QScrollArea>
#include <QSignalBlocker>
#include <QWheelEvent>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <future>
#include <memory>
#include <utility>
#include <QSettings>
#include <QSpinBox>
#include <QStandardPaths>
#include <QStatusBar>
#include <QStackedWidget>
#include <QTextEdit>
#include <QTimer>
#include <QDesktopServices>
#include <QUrl>
#include <QVBoxLayout>
#include <QWidget>

#include <algorithm>
#include <filesystem>

namespace ae::designer {

namespace {

// Network-free provider so the Designer chat produces real variations offline.
// Real providers (Ideogram 4 Transparent, etc.) swap in behind IImageProvider.
class LocalStubProvider final : public ai::IImageProvider {
public:
	[[nodiscard]] const char* Name() const noexcept override { return "local-stub"; }
	Result<ai::GenerationResult> Generate(const ai::GenerationRequest& req) override {
		if (req.prompt.Empty()) return Error(String("empty prompt"));
		ai::GenerationResult r;
		r.model = req.model;
		// A real (decodable) PNG at the requested size: the variation strip
		// skips undecodable images, and the decomposer analyzes real pixels.
		const int w = req.width > 0 ? std::min(req.width, 2048) : 64;
		const int h = req.height > 0 ? std::min(req.height, 2048) : 64;
		QImage img(w, h, QImage::Format_RGB32);
		img.fill(QColor(0x2b, 0x2b, 0x30));
		{
			// Panel + a few elements so the decomposer segments real children.
			QPainter p(&img);
			p.fillRect(QRectF(w * 0.08, h * 0.08, w * 0.84, h * 0.84),
					   QColor(0x8a, 0x7f, 0xd6));
			p.setBrush(QColor(0xff, 0xd1, 0x66));
			p.setPen(Qt::NoPen);
			for (int i = 0; i < 3; ++i) {
				const qreal cx = w * (0.25 + 0.25 * i);
				const qreal cy = h * 0.5;
				const qreal r = std::min(w, h) * 0.07;
				p.drawEllipse(QPointF(cx, cy), r, r);
			}
		}
		QByteArray bytes;
		QBuffer buffer(&bytes);
		buffer.open(QIODevice::WriteOnly);
		img.save(&buffer, "PNG");
		r.pngBytes.assign(bytes.begin(), bytes.end());
		return r;
	}
};

QString Qs(const ae::String& s) { return QString::fromStdString(s.Std()); }

// Where the first-run downloader installs the VST3 SDK: a per-user data
// folder (writable even for a Program Files install), independent of the
// executable location.
QString DownloadedVst3SdkDir() {
	return QStandardPaths::writableLocation(
			   QStandardPaths::GenericDataLocation) +
		   QStringLiteral("/audioEngineX/third_party/vst3sdk");
}

// Steinberg VST3 SDK first-run download: the SDK is a git repo with seven
// submodules (base, cmake, doc, pluginterfaces, public.sdk, tutorials,
// vstgui), and GitHub tag archives exclude submodule contents - so the
// downloader fetches one tag zip per repo (all share the same tag) and
// assembles the full tree. Pinned to the version the engine is tested with.
constexpr const char* kVst3SdkTag = "v3.8.1_build_84";
struct Vst3SdkPart {
	const char* repo;
	const char* dest; // submodule path inside the SDK root (empty = root)
};
constexpr Vst3SdkPart kVst3SdkParts[] = {
	{"vst3sdk", ""},
	{"vst3_base", "base"},
	{"vst3_cmake", "cmake"},
	{"vst3_doc", "doc"},
	{"vst3_pluginterfaces", "pluginterfaces"},
	{"vst3_public_sdk", "public.sdk"},
	{"vst3_tutorials", "tutorials"},
	{"vstgui", "vstgui4"},
};
constexpr int kNumVst3SdkParts =
	static_cast<int>(sizeof(kVst3SdkParts) / sizeof(kVst3SdkParts[0]));

// Extract a zip with the platform tool (PowerShell on Windows, ditto on
// macOS, unzip on Linux). Synchronous; the caller pumps progress between
// parts. Returns false with a message on failure.
bool ExtractZipFile(const QString& zip, const QString& destDir, QString& error) {
	QDir().mkpath(destDir);
	QProcess proc;
#if defined(Q_OS_WIN)
	proc.setProgram(QStringLiteral("powershell"));
	proc.setArguments(
		{QStringLiteral("-NoProfile"), QStringLiteral("-ExecutionPolicy"),
		 QStringLiteral("Bypass"), QStringLiteral("-Command"),
		 QStringLiteral("Expand-Archive -LiteralPath '%1' "
						"-DestinationPath '%2' -Force")
			 .arg(zip, destDir)});
#elif defined(Q_OS_MACOS)
	proc.setProgram(QStringLiteral("ditto"));
	proc.setArguments({QStringLiteral("-x"), QStringLiteral("-k"), zip, destDir});
#else
	proc.setProgram(QStringLiteral("unzip"));
	proc.setArguments(
		{QStringLiteral("-q"), QStringLiteral("-o"), zip,
		 QStringLiteral("-d"), destDir});
#endif
	proc.start();
	if (!proc.waitForStarted(10000)) {
		error = QStringLiteral("Could not start the extraction tool (%1)")
					.arg(proc.program());
		return false;
	}
	proc.waitForFinished(-1);
	if (proc.exitStatus() != QProcess::NormalExit || proc.exitCode() != 0) {
		error = QString::fromUtf8(proc.readAllStandardError()).trimmed();
		if (error.isEmpty())
			error = QStringLiteral("Extraction failed for %1").arg(zip);
		return false;
	}
	return true;
}

// First existing VST3 SDK location, probed in order: the first-run
// download folder, the AE_VST3_SDK_DIR env var, then third_party/vst3sdk
// walking up from the executable directory. The walk covers every layout:
// Windows/Linux install (<install>/bin -> <install>/third_party, the SDK
// bundled with audioEngine X), macOS bundle (<App>.app/Contents/MacOS ->
// Contents/third_party inside the bundle, or <install>/third_party next
// to the .app) and repo dev builds (<repo>/build/<preset>/bin ->
// <repo>/third_party). Empty when no SDK is installed anywhere.
QString FindVst3SdkDir() {
	const QStringList fixed = {
		DownloadedVst3SdkDir(),
		qEnvironmentVariable("AE_VST3_SDK_DIR"),
	};
	for (const QString& cand : fixed) {
		if (!cand.isEmpty() &&
			QFileInfo::exists(cand + QStringLiteral("/CMakeLists.txt")) &&
			QFileInfo::exists(cand + QStringLiteral("/public.sdk"))) {
			return QDir::cleanPath(cand);
		}
	}
	QDir dir(QCoreApplication::applicationDirPath());
	for (int i = 0; i < 6; ++i) {
		if (!dir.cdUp()) break;
		const QString cand =
			dir.absoluteFilePath(QStringLiteral("third_party/vst3sdk"));
		if (QFileInfo::exists(cand + QStringLiteral("/CMakeLists.txt")) &&
			QFileInfo::exists(cand + QStringLiteral("/public.sdk"))) {
			return QDir::cleanPath(cand);
		}
	}
	return QString();
}

// Locate a bundled Skia install (tools/skia/ next to the Designer, or
// AE_SKIA_DIR env var). Returns empty when Skia is not available.
QString FindSkiaDir() {
	const QString envCand = qEnvironmentVariable("AE_SKIA_DIR");
	if (!envCand.isEmpty() &&
		QFileInfo::exists(envCand + QStringLiteral("/include/core/SkCanvas.h"))) {
		return QDir::cleanPath(envCand);
	}
	QDir dir(QCoreApplication::applicationDirPath());
	for (int i = 0; i < 6; ++i) {
		if (!dir.cdUp()) break;
		const QString cand =
			dir.absoluteFilePath(QStringLiteral("tools/skia"));
		if (QFileInfo::exists(cand + QStringLiteral("/include/core/SkCanvas.h"))) {
			return QDir::cleanPath(cand);
		}
	}
	return QString();
}

// Default SDK locations (see FindVst3SdkDir). Fills empty build settings so
// exported bundles build .vst3/.aaxplugin without manual path setup.
void ApplyDefaultSdkDirs(designer::DesignerController& controller) {
	auto& build = controller.GetProject().build;
	if (build.vst3SdkDir.Empty()) {
		const QString found = FindVst3SdkDir();
		if (!found.isEmpty())
			build.vst3SdkDir = String(found.toStdString());
	}
	if (build.aaxSdkDir.Empty()) {
		// Same walk-up probe as the VST3 SDK (install layout, macOS bundle,
		// repo dev builds), plus the AE_AAX_SDK_DIR env var.
		const QString envCand = qEnvironmentVariable("AE_AAX_SDK_DIR");
		if (!envCand.isEmpty() &&
			QFileInfo::exists(envCand + QStringLiteral("/Interfaces/AAX.h"))) {
			build.aaxSdkDir = String(QDir::cleanPath(envCand).toStdString());
		} else {
			QDir dir(QCoreApplication::applicationDirPath());
			for (int i = 0; i < 6 && build.aaxSdkDir.Empty(); ++i) {
				if (!dir.cdUp()) break;
				const QString cand = dir.absoluteFilePath(
					QStringLiteral("third_party/aaxsdk"));
				if (QFileInfo::exists(
						cand + QStringLiteral("/Interfaces/AAX.h"))) {
					build.aaxSdkDir =
						String(QDir::cleanPath(cand).toStdString());
				}
			}
		}
	}
	if (build.skiaDir.Empty()) {
		const QString found = FindSkiaDir();
		if (!found.isEmpty())
			build.skiaDir = String(found.toStdString());
	}
}

// Recursively copy a directory tree (used to migrate a legacy beside-.aeproj
// UI Generation library into the project folder). Overwrites same-name files.
bool CopyTreeRecursive(const Path& from, const Path& to) {
	std::error_code ec;
	const std::filesystem::path src(from.ToString().Std());
	const std::filesystem::path dst(to.ToString().Std());
	std::filesystem::create_directories(dst, ec);
	if (ec) return false;
	for (auto it = std::filesystem::recursive_directory_iterator(src, ec);
		 !ec && it != std::filesystem::recursive_directory_iterator();
		 it.increment(ec)) {
		const std::filesystem::path rel =
			std::filesystem::relative(it->path(), src, ec);
		if (ec) return false;
		const std::filesystem::path target = dst / rel;
		if (it->is_directory(ec)) {
			std::filesystem::create_directories(target, ec);
			if (ec) return false;
		} else if (it->is_regular_file(ec)) {
			std::filesystem::create_directories(target.parent_path(), ec);
			std::filesystem::copy_file(
				it->path(), target,
				std::filesystem::copy_options::overwrite_existing, ec);
			if (ec) return false;
		}
	}
	return !ec;
}

bool DirectoryIsEmpty(const Path& dir) {
	auto entries = File::ListDirectory(dir);
	return !entries.HasValue() || entries.Value().empty();
}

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



// Build a decoder that produces a decoded image at the given aspect ratio, so the
// decomposer's root panel (and the preview) take that shape. gpt-image-2 custom
// sizes flow through the same path: the provider returns a PNG at the requested
// ratio and this keeps the offline stub consistent with it.
ai::AiPipeline::Decoder RatioDecoder(f32 aspectW, f32 aspectH) {
	return [aspectW, aspectH](const std::vector<u8>&) -> Result<gfx::Image> {
		gfx::Image img;
		const f32 aw = aspectW > 0.0f ? aspectW : 3.0f;
		const f32 ah = aspectH > 0.0f ? aspectH : 2.0f;
		i32 w = 360;
		i32 h = static_cast<i32>(360.0f * (ah / aw));
		if (h < 1) h = 1;
		img.Resize(w, h);
		return img;
	};
}

// Minimal synchronous QNetworkAccessManager-backed IHttpClient for the Fal.ai
// adapter. The engine stays Qt-free; this adapter lives only in the Qt app and is
// never called from the RT thread. UI/setup-thread only.
class QtHttpClient final : public ai::IHttpClient {
public:
	Result<ai::HttpResponse> Execute(const ai::HttpRequest& req) override {
		// Follow redirects (Fal's queue/status endpoints commonly 307/303 to a
		// CDN) and retry a few times on transient transport errors so a single
		// blip during status polling does not abort the whole job.
		const int attempts = 6;
		QString lastErr;
		for (int attempt = 0; attempt < attempts; ++attempt) {
			QNetworkRequest qreq(QUrl(QString::fromStdString(req.url.Std())));
			qreq.setTransferTimeout(config_timeoutMs);
			qreq.setAttribute(QNetworkRequest::RedirectPolicyAttribute,
							  QNetworkRequest::NoLessSafeRedirectPolicy);
			qreq.setAttribute(QNetworkRequest::Http2AllowedAttribute, false);

			// Apply the caller's headers (Authorization, Content-Type, etc.).
			// Without this the request goes out unauthenticated and Fal returns
			// 401 "Authentication is required" even with a valid key.
			for (const auto& h : req.headers) {
				qreq.setRawHeader(
					QByteArray::fromStdString(h.first.Std()),
					QByteArray::fromStdString(h.second.Std()));
			}

			// A fresh manager per attempt (Execute may run on a worker thread, so
			// parenting to a main-thread QObject would warn about cross-thread
			// parenting). Keep it alive until the reply is fully read below.
			auto mgr = std::make_unique<QNetworkAccessManager>();
			QNetworkReply* reply = mgr->sendCustomRequest(
				qreq, QByteArray::fromStdString(req.method.Std()),
				QByteArray::fromStdString(req.body.Std()));

			QEventLoop loop;
			QObject::connect(reply, &QNetworkReply::finished, &loop,
							 &QEventLoop::quit);
			QTimer timer;
			timer.setSingleShot(true);
			QObject::connect(&timer, &QTimer::timeout, reply, &QNetworkReply::abort);
			QObject::connect(&timer, &QTimer::timeout, &loop, &QEventLoop::quit);
			timer.start(240000);
			loop.exec();

			const int err = reply->error();
			const QString errStr = reply->errorString();
			const int sc =
				reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();

			ai::HttpResponse resp;
			resp.statusCode = sc;
			// Only read the body when the transport succeeded. Reading a reply
			// whose device never opened (connection reset / canceled) is what
			// produces the misleading "QIODevice::read ... device not open"
			// warning and hides the real transport error.
			if (err == QNetworkReply::NoError || (sc >= 100 && sc < 600))
				resp.body = String(std::string(reply->readAll().toStdString()));
			reply->deleteLater();

			// Wire logging to stderr (visible in the console window) so the exact
			// Fal submit/status exchange can be diagnosed. Body is truncated.
			{
				const std::string b = resp.body.Std();
				const std::string head =
					b.size() > 600 ? b.substr(0, 600) + "..." : b;
				std::fprintf(stderr, "[fal] %s %s -> %d : %s\n",
							 req.method.Std().c_str(), req.url.Std().c_str(),
							 resp.statusCode, head.c_str());
			}

			if (err == QNetworkReply::NoError) return resp;

			// A server-side answer (any HTTP status) is still a real response;
			// hand it back so the adapter can report the status/body precisely.
			if (resp.statusCode >= 100 && resp.statusCode < 600) return resp;

			lastErr = errStr.isEmpty()
						  ? QStringLiteral("HTTP %1").arg(resp.statusCode)
						  : errStr;
			// Exponential backoff before retrying transient transport errors
			// (connection reset / "device not open" / "operation canceled"):
			// 500ms, 1s, 2s, 4s, 8s...
			if (attempt + 1 < attempts) {
				QThread::msleep(static_cast<unsigned long>(
					500 * (1 << attempt)));
			}
		}
		return Error(String("Fal.ai network error: " + lastErr.toStdString()));
	}

	int config_timeoutMs = 30000;
};

} // namespace

MainWindow::MainWindow(QWidget* parent) : QMainWindow(parent) {

	// Window icon in the title bar (left of "<Project> - audioEngine"): the
	// AEX core logo mark from the app resources (assets/AEX_CORE.svg).
	{
		QSvgRenderer renderer(QStringLiteral(":/assets/AEX_CORE.svg"));
		if (renderer.isValid()) {
			const QSizeF vb = renderer.viewBoxF().size();
			QIcon icon;
			for (int s : {16, 24, 32, 48, 64, 128, 256}) {
				QPixmap pix(s, s);
				pix.fill(Qt::transparent);
				const qreal scale =
					qMin(static_cast<qreal>(s) / vb.width(),
						 static_cast<qreal>(s) / vb.height());
				QRectF target(0, 0, vb.width() * scale, vb.height() * scale);
				target.moveCenter(QPointF(s / 2.0, s / 2.0));
				QPainter p(&pix);
				renderer.render(&p, target);
				p.end();
				icon.addPixmap(pix);
			}
			setWindowIcon(icon);
		}
	}

	// Open maximized: the Designer fills the whole screen on launch. The show() in
	// main.cpp is what makes the window visible, so the maximized state is applied
	// there through setWindowState() rather than by showing it from the ctor.
	controller_.NewProject("Untitled");
	ApplyDefaultSdkDirs(controller_);

	decomposer_ = std::make_unique<ai::DefaultHeuristicDecomposer>();
	pipeline_ = std::make_unique<ai::AiPipeline>(
		[]() -> ai::IImageProvider& { static LocalStubProvider p; return p; }(),
		*decomposer_, ai::DecomposeHint{});
	pipeline_->SetDecoder(RatioDecoder(3.0f, 2.0f));
	session_ = std::make_unique<ai::GenerationSession>(*pipeline_);

	// Restore the variation history that belongs to this project (if any).
	UpdateSessionPath();
	LoadSession();

	// Top menu bar (File / View / Project / Help). Built early so the window
	// title reflects the freshly-created Untitled project from the start.
	BuildMenuBar();
	UpdateWindowTitle();

	BuildSidebar();

	// Main: a centered stacked panel to the right of the sidebar.
	stack_ = new QStackedWidget(this);
	BuildDesignerPage();
	BuildSetupPage();
	BuildAssetsPage();
	BuildProviderPage();
	BuildExporterPage();

	// Now that the carousel widget exists, populate it (empty-state slots or
	// restored history).
	RebuildVariationList(false);

	auto* central = new QWidget(this);
	auto* h = new QHBoxLayout(central);
	h->setContentsMargins(0, 0, 0, 0);
	h->setSpacing(0);
	h->addWidget(sidebar_);
	h->addWidget(stack_, 1);
	setCentralWidget(central);

	ShowPage(0);
	RefreshDesigner();
	RefreshSetup();
	RefreshAssets();
	if (providerPage_) providerPage_->RefreshStatus();
	SetStatus(projectDirty_ ? "Ready (unsaved changes)" : "Ready");
}

void MainWindow::BuildMenuBar() {
	appMenuBar_ = new AppMenuBar(menuBar(), this);
	connect(appMenuBar_, &AppMenuBar::newProjectRequested, this, &MainWindow::OnNewProject);
	connect(appMenuBar_, &AppMenuBar::openProjectRequested, this, &MainWindow::OnOpenProject);
	connect(appMenuBar_, &AppMenuBar::saveProjectRequested, this, &MainWindow::OnSaveProject);
	connect(appMenuBar_, &AppMenuBar::saveProjectAsRequested, this, &MainWindow::OnSaveProjectAs);
	connect(appMenuBar_, &AppMenuBar::closeProjectRequested, this, &MainWindow::OnCloseProject);
	connect(appMenuBar_, &AppMenuBar::exportRequested, this, &MainWindow::OnExport);
	connect(appMenuBar_, &AppMenuBar::licensePluginRequested, this, [this] {
		QDesktopServices::openUrl(
			QUrl(QStringLiteral("https://www.audioenginex.com/license-your-plugin")));
	});
	connect(appMenuBar_, &AppMenuBar::pageSelected, this,
			[this](int i) { ShowPage(i); });
	connect(appMenuBar_, &AppMenuBar::recentProjectSelected, this,
			[this](const QString& p) { LoadProjectPath(Path(p.toUtf8().toStdString())); });
}

void MainWindow::UpdateWindowTitle() {
	const String name = controller_.GetProject().description.name;
	const QString qname = QString::fromUtf8(name.CStr());
	// A leading asterisk marks unsaved changes (ASCII so it renders everywhere).
	setWindowTitle((projectDirty_ ? "* " : "") + qname + " - audioEngine");
}


void MainWindow::SetCurrentProject(const Path& path, const QString& name) {
	Q_UNUSED(name);
	projectPath_ = path;
	UpdateProjectFileWatcher();
	SyncAssetsContext();
	projectDirty_ = false;
	if (!projectPath_.Empty()) if (appMenuBar_) appMenuBar_->AddRecentProject(projectPath_);
	UpdateWindowTitle();
}

void MainWindow::OnNewProject() {
	// Name + project folder up front: the folder is created and the
	// .aeproj saved into it immediately, so Assets/UI Generation and
	// IDE export have a real home from the start (previously this only
	// renamed the in-memory project and set no folder).
	QDialog dlg(this);
	dlg.setWindowTitle(QStringLiteral("New Project"));
	auto* form = new QFormLayout(&dlg);
	auto* nameEdit = new QLineEdit(QStringLiteral("Untitled"), &dlg);
	auto* folderEdit = new QLineEdit(&dlg);
	auto* browseBtn = new QPushButton(QStringLiteral("Browse..."), &dlg);
	auto* folderRow = new QHBoxLayout();
	folderRow->addWidget(folderEdit, 1);
	folderRow->addWidget(browseBtn);
	form->addRow(QStringLiteral("Project name:"), nameEdit);
	form->addRow(QStringLiteral("Project folder:"), folderRow);
	auto* buttons = new QDialogButtonBox(
		QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dlg);
	form->addRow(buttons);
	dlg.setMinimumWidth(480);

	const QString docsRoot =
		QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation) +
		QStringLiteral("/audioEngine Projects");
	auto sanitize = [](const QString& s) {
		QString out = s.trimmed();
		out.replace(QRegularExpression(R"([\\/:*?"<>|])"),
					QStringLiteral("_"));
		return out.isEmpty() ? QStringLiteral("Untitled") : out;
	};
	// The folder field is the PARENT folder; the project gets its own
	// subfolder named after it (...\audio plugins\SOTA 32\SOTA 32.aeproj).
	// A folder already ending in the project name is used as-is.
	auto withProjectSubfolder = [](const QString& folder,
								   const QString& projName) {
		QString clean = folder.trimmed();
		while (clean.endsWith(QLatin1Char('/')) ||
			   clean.endsWith(QLatin1Char('\\')))
			clean.chop(1);
		const QString last = clean.section(QLatin1Char('/'), -1)
							   .section(QLatin1Char('\\'), -1);
		return last == projName ? clean
								: clean + QLatin1Char('/') + projName;
	};
	bool folderEdited = false;
	auto syncFolder = [&]() {
		if (folderEdited) return;
		const QSignalBlocker block(folderEdit);
		folderEdit->setText(docsRoot + QLatin1Char('/') +
							sanitize(nameEdit->text()));
	};
	syncFolder();
	connect(nameEdit, &QLineEdit::textChanged, this,
			[&](const QString&) { syncFolder(); });
	connect(folderEdit, &QLineEdit::textChanged, this,
			[&](const QString&) { folderEdited = true; });
	connect(browseBtn, &QPushButton::clicked, this, [&]() {
		const QString dir = QFileDialog::getExistingDirectory(
			&dlg, QStringLiteral("Project Folder"), folderEdit->text());
		if (!dir.isEmpty()) {
			const QSignalBlocker block(folderEdit);
			folderEdited = true;
			folderEdit->setText(
				withProjectSubfolder(dir, sanitize(nameEdit->text())));
		}
	});
	connect(buttons, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
	connect(buttons, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
	if (dlg.exec() != QDialog::Accepted) return;

	const QString name = nameEdit->text().trimmed();
	const QString folder =
		withProjectSubfolder(folderEdit->text(), sanitize(name));
	if (name.isEmpty() || folder.isEmpty()) return;

	const Path folderPath(folder.toUtf8().toStdString());
	const Path projectFile = folderPath.Child(
		String(sanitize(name).toUtf8().toStdString() + ".aeproj"));
	if (File::Exists(projectFile) &&
		QMessageBox::question(
			this, QStringLiteral("New Project"),
			QStringLiteral("%1 already exists. Overwrite it?")
				.arg(QString::fromUtf8(projectFile.ToString().CStr())),
			QMessageBox::Yes | QMessageBox::No) != QMessageBox::Yes)
		return;
	if (auto r = File::CreateDirectories(folderPath); !r) {
		QMessageBox::warning(this, QStringLiteral("New Project"),
							 QStringLiteral("Could not create the project folder."));
		return;
	}

	controller_.NewProject(name.toUtf8().toStdString());
	ApplyDefaultSdkDirs(controller_);
	controller_.GetProject().build.projectFolder =
		String(folder.toUtf8().toStdString());
	projectPath_ = projectFile;
	projectDirty_ = false;
	session_.reset();
	UpdateSessionPath();
	session_ = std::make_unique<ai::GenerationSession>(*pipeline_);
	LoadSession();
	RebuildVariationList(false);
	hasGenerated_ = false;
	designerPage_->OnRatioSelected(DesignerPage::kDefaultRatioIndex); // fresh project: default preset card (1072x624), no image
	RefreshDesigner();
	RefreshSetup();
	RefreshAssets();
	if (providerPage_) providerPage_->RefreshStatus();
	ShowPage(0);
	UpdateWindowTitle();
	// Persist immediately so the folder is a real project home (asset
	// library root, external-edit watcher and IDE export attach to it).
	if (controller_.SaveProject(projectPath_)) {
		if (appMenuBar_) appMenuBar_->AddRecentProject(projectPath_);
		SetStatus(QStringLiteral("New project created in %1").arg(folder));
	} else {
		projectDirty_ = true;
		SetStatus(QStringLiteral("New project created (could not save to %1)")
					  .arg(folder));
	}
}

void MainWindow::OnOpenProject() {
	const QString startDir = projectPath_.Empty()
								 ? QString()
								 : QString::fromUtf8(projectPath_.Parent().CStr());
	const QString file = QFileDialog::getOpenFileName(
		this, "Open Project", startDir, "audioEngine project (*.aeproj)");
	if (file.isEmpty()) return;
	LoadProjectPath(Path(file.toUtf8().toStdString()));
}

void MainWindow::OnOpenRecent() {
	if (!appMenuBar_ || appMenuBar_->RecentProjects().isEmpty()) return;
	LoadProjectPath(appMenuBar_->RecentProjects().front());
}

void MainWindow::BeginLoading(const QString& title) {
	if (loadProgress_) return;
	loadProgress_ = new QProgressDialog(title, QString(), 0, 100, this);
	loadProgress_->setWindowTitle(QStringLiteral("audioEngine"));
	loadProgress_->setWindowModality(Qt::ApplicationModal);
	// Appear only for genuinely long loads; small projects never flash it.
	loadProgress_->setMinimumDuration(250);
	loadProgress_->setAutoClose(false);
	loadProgress_->setAutoReset(false);
	loadProgress_->setCancelButton(nullptr);
	loadProgress_->setValue(0);
	projectLoading_ = true;
	if (assetsPage_) {
		assetsPage_->SetLoading(true);
		assetsPage_->SetProgressCallback(
			[this](int value, int maximum, const QString& step) {
				UpdateLoading(step, value, maximum);
			});
	}
}

void MainWindow::UpdateLoading(const QString& step, int value, int maximum) {
	if (!loadProgress_) return;
	const int max = qMax(1, maximum);
	loadProgress_->setLabelText(step);
	loadProgress_->setMaximum(max);
	loadProgress_->setValue(qMin(value, max));
	// Repaint the dialog and keep the UI thread pumping (without delivering
	// user input, so clicks cannot re-enter the load) - the window stays
	// responsive instead of hanging on big media loads.
	QCoreApplication::processEvents(QEventLoop::ExcludeUserInputEvents);
}

void MainWindow::EndLoading() {
	if (assetsPage_) {
		assetsPage_->SetProgressCallback(nullptr);
		assetsPage_->SetLoading(false);
	}
	projectLoading_ = false;
	if (loadProgress_) {
		loadProgress_->close();
		delete loadProgress_;
		loadProgress_ = nullptr;
	}
}

void MainWindow::LoadProjectPath(const Path& path) {
	BeginLoading(QStringLiteral("Loading project..."));
	UpdateLoading(QStringLiteral("Loading project file..."), 0, 1);
	if (!controller_.LoadProject(path)) {
		EndLoading();
		QMessageBox::warning(this, "Open Project",
							 "Could not open the selected project file.");
		return;
	}
	UpdateLoading(QStringLiteral("Loading project file..."), 1, 1);
	ApplyDefaultSdkDirs(controller_);
	projectPath_ = path;
	projectDirty_ = false;
	if (appMenuBar_) appMenuBar_->AddRecentProject(path);

	// Rebuild the session bound to this project's own .aigen library.
	session_.reset();
	UpdateSessionPath();
	session_ = std::make_unique<ai::GenerationSession>(*pipeline_);
	hasGenerated_ = false; // LoadSession re-derives it from this project's variations
	UpdateLoading(QStringLiteral("Loading assets and generated images..."), 0, 1);
	LoadSession();
	UpdateLoading(QStringLiteral("Building variation thumbnails..."), 0, 1);
	RebuildVariationList(false);
	RefreshDesigner();
	RefreshSetup();
	UpdateLoading(QStringLiteral("Building asset gallery..."), 0, 1);
	RefreshAssets();
	if (providerPage_) providerPage_->RefreshStatus();
	ShowPage(0);
	UpdateWindowTitle();
	EndLoading();
	SetStatus("Opened project");
}

void MainWindow::OnSaveProject() {
	if (projectPath_.Empty()) { OnSaveProjectAs(); return; }
	SaveProjectTo(projectPath_, false);
}

void MainWindow::OnSaveProjectAs() {
	const QString startDir = projectPath_.Empty()
								 ? QString()
								 : QString::fromUtf8(projectPath_.Parent().CStr());
	QString file = QFileDialog::getSaveFileName(
		this, "Save Project As", startDir, "audioEngine project (*.aeproj)");
	if (file.isEmpty()) return;
	if (!file.endsWith(".aeproj", Qt::CaseInsensitive)) file += ".aeproj";
	SaveProjectTo(Path(file.toUtf8().toStdString()), true);
}

void MainWindow::SaveProjectTo(const Path& path, bool deriveName) {
	// On Save As, adopt the filename (without extension) as the project name so
	// the title bar reflects what the user just named the file.
	if (deriveName) {
		const QString stem =
			QString::fromUtf8(path.Stem().CStr()).trimmed();
		if (!stem.isEmpty())
			controller_.GetProject().description.name =
				String(stem.toUtf8().toStdString());
	}
	if (!controller_.SaveProject(path)) {
		QMessageBox::warning(this, "Save Project",
							 "Could not save the project file.");
		return;
	}
	projectPath_ = path;
	UpdateProjectFileWatcher();
	SyncAssetsContext();
	projectDirty_ = false;
	if (appMenuBar_) appMenuBar_->AddRecentProject(path);
	UpdateSessionPath(); // keep the .aigen beside the saved project
	SaveSession();
	UpdateWindowTitle();
	SetStatus("Saved " + QString::fromUtf8(path.ToString().CStr()));
}

void MainWindow::OnCloseProject() {
	controller_.NewProject("Untitled");
	ApplyDefaultSdkDirs(controller_);
	projectPath_ = Path();
	projectDirty_ = false;
	session_.reset();
	UpdateSessionPath();
	session_ = std::make_unique<ai::GenerationSession>(*pipeline_);
	LoadSession();
	RebuildVariationList(false);
	hasGenerated_ = false;
	designerPage_->OnRatioSelected(DesignerPage::kDefaultRatioIndex); // fresh project: default preset card (1072x624), no image
	RefreshDesigner();
	RefreshSetup();
	RefreshAssets();
	if (providerPage_) providerPage_->RefreshStatus();
	ShowPage(0);
	UpdateWindowTitle();
	SetStatus("Project closed");
}

void MainWindow::BuildSidebar() {
	sidebar_ = new SidebarWidget(this);
	connect(sidebar_, &SidebarWidget::pageSelected, this,
			[this](int i) { ShowPage(i); });
	connect(sidebar_, &SidebarWidget::launchIdeRequested, this, &MainWindow::OnLaunchIde);
	statusBar()->setStyleSheet("QStatusBar { background:transparent; color:#8a8a8f; }");
	// Version label pinned to the bottom-right of the status bar: small and
	// muted so it stays out of the way of the status messages on the left.
	auto* versionLabel = new QLabel(QStringLiteral("v") + QStringLiteral(AE_APP_VERSION), this);
	versionLabel->setStyleSheet("color:#8a8a8f; font-size:12px; padding-right:24px; padding-bottom:8px;");
	statusBar()->addPermanentWidget(versionLabel);
}

void MainWindow::BuildDesignerPage() {
	designerPage_ = new DesignerPage(stack_);
	stack_->addWidget(designerPage_);
	connect(designerPage_, &DesignerPage::generateRequested, this,
			&MainWindow::OnGenerate);
	connect(designerPage_, &DesignerPage::attachReferenceRequested, this,
			&MainWindow::OnAttachReference);
	connect(designerPage_, &DesignerPage::variationSelected, this,
			&MainWindow::SelectVariation);
	connect(designerPage_, &DesignerPage::extractBackgroundRequested, this,
			&MainWindow::OnExtractBackground);
	connect(designerPage_, &DesignerPage::extractElementsRequested, this,
			&MainWindow::OnExtractElements);
	connect(designerPage_, &DesignerPage::statusMessage, this, &MainWindow::SetStatus);
}

void MainWindow::SelectVariation(int row) {
	if (row < 0) return;
	// The slot's "row" property is the LIBRARY index (the carousel is built
	// newest-first but stores each slot's own library index), so use it directly.
	const usize index = static_cast<usize>(row);
	const ai::Variation* var = session_->VariationAt(index);
	if (!var) return;
	session_->Select(var->id);
	controller_.SetAeu(var->tree);
	// Restore the size preset this variation was created with so the next
	// generation defaults to the same preset/custom size (the user can still
	// pick a different one).
	if (DesignerPage::IsValidRatioPreset(var->ratioPreset))
		designerPage_->OnRatioSelected(var->ratioPreset); // maps across modes if needed
	// Use this variation's image as the chat reference so the user can describe
	// changes and Generate an edit directly from the thumbnail.
	const std::vector<u8>& img = VariationImage(var->id);
	if (!img.empty())
		designerPage_->SetAttachment(img, QStringLiteral("Variation #%1").arg(var->id));
	RefreshDesigner();
	RefreshAssets();
}

void MainWindow::BuildSetupPage() {
	setupPage_ = new SetupPage(stack_);
	stack_->addWidget(setupPage_);
	connect(setupPage_, &SetupPage::settingsChanged, this,
			&MainWindow::OnSettingsChanged);
	connect(setupPage_, &SetupPage::browseProjectFolderRequested, this,
			&MainWindow::OnBrowseProjectFolder);
	connect(setupPage_, &SetupPage::vst3SdkDownloadRequested, this,
			&MainWindow::OnDownloadVst3Sdk);
}

void MainWindow::SyncAssetsContext() {
	if (!assetsPage_) return;
	const Path folderBase(controller_.GetProject().build.projectFolder);
	// One-time migration: the asset libraries used to live beside the
	// .aeproj. When a project folder is set they belong inside it, so an
	// IDE (and its AI assistant) opened on that folder can see them. Copy
	// the legacy tree over when the new location has no library yet; the
	// legacy copy is left in place (never deleted).
	if (!folderBase.Empty() && !projectPath_.Empty()) {
		const Path legacyBase(projectPath_.Parent());
		if (!legacyBase.EqualsIgnoringCase(folderBase)) {
			const Path legacy = legacyBase.Child(String("UI Generation"));
			const Path dest = folderBase.Child(String("UI Generation"));
			if (File::Exists(legacy) && File::IsDirectory(legacy) &&
				(!File::Exists(dest) || DirectoryIsEmpty(dest)))
				CopyTreeRecursive(legacy, dest);
		}
	}
	assetsPage_->SetProjectContext(
		projectPath_, Qs(controller_.GetProject().description.name), folderBase);
}

Path MainWindow::AssetsBaseDir() {
	const String pf = controller_.GetProject().build.projectFolder;
	if (!pf.Empty()) return Path(pf);
	if (!projectPath_.Empty()) return Path(projectPath_.Parent());
	return File::CurrentWorkingDirectory().Value();
}

Path MainWindow::UiGenerationRoot() {
	return AssetsBaseDir().Child(String("UI Generation"));
}

void MainWindow::ReloadAssetsFromDisk() {
	if (projectLoading_) return; // a load is running; it sees current disk state
	BeginLoading(QStringLiteral("Loading assets..."));
	SyncAssetsContext();
	if (assetsPage_) {
		assetsPage_->LoadBackgrounds();
		assetsPage_->LoadElements();
		assetsPage_->LoadCustomElements();
	}
	ReloadVariationImages();
	EndLoading();
}

void MainWindow::BuildAssetsPage() {
	assetsPage_ = new AssetsPage(stack_);
	auto* scroll = new QScrollArea(stack_);
	scroll->setWidgetResizable(true);
	scroll->setFrameShape(QFrame::NoFrame);
	scroll->setWidget(assetsPage_);
	stack_->addWidget(scroll);
	connect(assetsPage_, &AssetsPage::statusMessage, this, &MainWindow::SetStatus);
	connect(assetsPage_, &AssetsPage::slicesImported, this,
			[this](const QString& manifest, const QString& report) {
				auto r = controller_.ImportSliceManifest(
					Path(manifest.toStdString()),
					Path(report.toStdString()),
					String("UI Generation/Custom Ui Elements"));
				if (!r) {
					SetStatus(QStringLiteral("Slice import failed: ") +
							  Qs(r.Error().Message()));
					return;
				}
				// Auto-save so the imported layout survives without a
				// manual Save step (only possible once the project has
				// a file path; unsaved projects stay dirty).
				if (!projectPath_.Empty() &&
					controller_.SaveProject(projectPath_)) {
					projectDirty_ = false;
					if (appMenuBar_)
						appMenuBar_->AddRecentProject(projectPath_);
					UpdateWindowTitle();
					SetStatus(QStringLiteral("Imported %1 sliced controls into the design (project saved)")
								  .arg(r.Value()));
				} else {
					projectDirty_ = true;
					SetStatus(QStringLiteral("Imported %1 sliced controls into the design (save the project to keep them)")
								  .arg(r.Value()));
				}
			});
	SyncAssetsContext();
}

void MainWindow::BuildProviderPage() {
	providerPage_ = new ProviderPage(stack_);
	connect(providerPage_, &ProviderPage::connectRequested, this, &MainWindow::OnConnectProvider);
	connect(providerPage_, &ProviderPage::testRequested, this, &MainWindow::OnTestProvider);
	stack_->addWidget(providerPage_);
}

void MainWindow::OnConnectProvider() {
	const String key(providerPage_->ApiKey().toStdString());
	// The model id comes from the Designer chat picker so it stays switchable;
	// fall back to a sensible default only if nothing is selected.
	String model = designerPage_ && !designerPage_->ModelId().isEmpty() ? String(designerPage_->ModelId().toStdString()) : String("openai/gpt-image-2");
	String base(providerPage_->BaseUrl().toStdString());
	if (base.Empty()) base = "https://queue.fal.run";

	ai::FalProviderConfig cfg;
	cfg.apiKey = key;
	cfg.modelId = model;
	cfg.baseUrl = base;
	if (auto v = cfg.Validate(); !v) {
		providerPage_->SetConnected(false);
		providerPage_->ShowError(QString::fromStdString(v.Error().Message().Std()));
		SetStatus("AI Provider: " + QString::fromStdString(v.Error().Message().Std()));
		return;
	}

	// Build a fresh pipeline backed by the Fal.ai provider (BYOK). Any Fal model
	// id works here (e.g. openai/gpt-image-2/edit). The key stays only in this
	// runtime config - it is never written to .aeproj/.aigen.
	http_ = std::make_unique<QtHttpClient>();
	{
		const std::string k = cfg.apiKey.Std();
		const std::string mask = k.size() > 8
									 ? k.substr(0, 4) + "..." + k.substr(k.size() - 4)
									 : std::string("(short)");
		std::fprintf(stderr, "[fal] Connect: len=%zu key=%s base=%s model=%s\n",
					 k.size(), mask.c_str(), cfg.baseUrl.Std().c_str(),
					 cfg.modelId.Std().c_str());
	}
	falProvider_ = std::make_unique<ai::FalImageProvider>(cfg, *http_);
	pipeline_ = std::make_unique<ai::AiPipeline>(*falProvider_, *decomposer_,
									 ai::DecomposeHint{});
	pipeline_->SetDecoder(RatioDecoder(designerPage_->SelectedRatioW(), designerPage_->SelectedRatioH()));
	session_ = std::make_unique<ai::GenerationSession>(*pipeline_);
	// Reconnecting rebuilds the session, which resets the id counter to 1 and
	// drops the in-memory variations. Reload the saved library so new
	// generations continue from the right id (no overwriting GOTOR-1.png) and
	// the existing variations reappear in the strip.
	LoadSession();
	if (designerPage_) RebuildVariationList(false);
	RefreshDesigner();

	providerPage_->SetConnected(true);
	providerPage_->ShowOk("Connected - the Designer chat now uses Fal.ai");
	SetStatus("AI Provider connected (Fal.ai)");
}

void MainWindow::OnTestProvider() {
	ai::FalProviderConfig cfg;
	cfg.apiKey = String(providerPage_->ApiKey().toStdString());
	// Validate against the currently selected chat model (switchable).
	cfg.modelId = designerPage_ && !designerPage_->ModelId().isEmpty() ? String(designerPage_->ModelId().toStdString()) : String("openai/gpt-image-2");
	cfg.baseUrl = providerPage_->BaseUrl().isEmpty()
					  ? String("https://queue.fal.run")
					  : String(providerPage_->BaseUrl().toStdString());
	if (auto v = cfg.Validate(); !v) {
		providerPage_->ShowError(QString::fromStdString(v.Error().Message().Std()));
		return;
	}
	QtHttpClient client;
	ai::FalImageProvider prov(cfg, client);
	auto r = prov.ValidateCredentials();
	{
		const std::string k = cfg.apiKey.Std();
		const std::string mask = k.size() > 8
										 ? k.substr(0, 4) + "..." + k.substr(k.size() - 4)
										 : std::string("(short)");
		std::fprintf(stderr, "[fal] Test Key: len=%zu key=%s base=%s model=%s\n",
					 k.size(), mask.c_str(),
					 cfg.baseUrl.Std().c_str(),
					 cfg.modelId.Std().c_str());
	}
	if (r) {
		providerPage_->ShowOk("Key valid - Fal.ai accepted the credentials");
	} else {
		providerPage_->ShowError(QString::fromStdString(r.Error().Message().Std()));
	}
}

void MainWindow::ShowPage(int index) {
	stack_->setCurrentIndex(index);
	if (sidebar_) sidebar_->SetCurrentPage(index);
}

void MainWindow::BuildExporterPage() {
	exporterPage_ = new ExporterPage(stack_);
	exporterPage_->SetLauncherButton(sidebar_->LauncherButton());
	connect(exporterPage_, &ExporterPage::ideSelected, this, &MainWindow::SelectIde);
	stack_->addWidget(exporterPage_);
	exporterPage_->ScanForIdes();
}

void MainWindow::SelectIde(int index) {
	if (index < 0 || index >= exporterPage_->Ides().size() ||
		!exporterPage_->Ides()[index].found)
		return;
	// Reflect the chosen IDE in the project's build config so the exported
	// bundle targets it.
	const QString id = exporterPage_->Ides()[index].id;
	String target = "none";
	if (id == QStringLiteral("vs2026")) target = "vs2026";
	else if (id == QStringLiteral("xcode")) target = "xcode";
	else if (id == QStringLiteral("vscode")) target = "CMake";
	controller_.GetProject().build.ideTarget = target;
	projectDirty_ = true;
	UpdateWindowTitle();
	SetStatus("Selected IDE: " + exporterPage_->Ides()[index].name);
}

// Locate the vendored CLAP headers (+ SDK layout) so exports can copy them
// into the bundle. Probes: AE_CLAP_INCLUDE_DIR env, the dev-build layout
// relative to the executable (build/<cfg>/bin -> repo root), then installed
// SDK layouts (<prefix>/include next to bin/, or the macOS bundle's sibling
// include/). Empty when not found.
static Path FindClapIncludeDir() {
	QStringList candidates;
	const QString env = qEnvironmentVariable("AE_CLAP_INCLUDE_DIR");
	if (!env.isEmpty()) candidates << env;
	const QString appDir = QCoreApplication::applicationDirPath();
	candidates << appDir + QStringLiteral("/../../../engine/Plugin/third_party/clap/include");
	candidates << appDir + QStringLiteral("/third_party/clap/include");
	candidates << appDir + QStringLiteral("/../third_party/clap/include");
	candidates << appDir + QStringLiteral("/../include");
	candidates << appDir + QStringLiteral("/../../../include");
	for (const QString& c : candidates) {
		if (QFileInfo::exists(c + QStringLiteral("/clap/clap.h")))
			return Path(QDir::cleanPath(c).toStdString());
	}
	return Path();
}

// Locate ae_ui_slice next to the Designer app so exports can copy it
// into the bundle (tools/) for AI assistants in the IDE workspace.
// Empty when not found (the tool is Windows-only for now).
static Path FindSliceToolPath() {
	QString candidate = QCoreApplication::applicationDirPath() +
						QStringLiteral("/ae_ui_slice");
#if defined(Q_OS_WIN)
	candidate += QStringLiteral(".exe");
#endif
	if (QFileInfo::exists(candidate)) return Path(candidate.toStdString());
	return Path();
}

// Locate a CMake executable for the pre-launch configure step. Probes, in
// order: the copy bundled with audioEngine X (tools/cmake/bin next to the
// install tree - see release.yml), PATH, then platform locations (VS-bundled
// CMake via vswhere on Windows, Xcode/CommandLineTools/Homebrew on macOS,
// /usr/bin on Linux). Empty when no CMake is available (the launch then
// falls back to opening the folder).
static QString FindCMakeExe() {
#if defined(Q_OS_WIN)
	const QString exeName = QStringLiteral("cmake.exe");
#else
	const QString exeName = QStringLiteral("cmake");
#endif
	// Bundled copy: walk up from the executable like FindVst3SdkDir.
	QDir dir(QCoreApplication::applicationDirPath());
	for (int i = 0; i < 6; ++i) {
		const QString cand =
			dir.absoluteFilePath(QStringLiteral("tools/cmake/bin/") + exeName);
		if (QFileInfo::exists(cand)) return QDir::cleanPath(cand);
		if (!dir.cdUp()) break;
	}
	// PATH.
	const QString onPath = QStandardPaths::findExecutable(QStringLiteral("cmake"));
	if (!onPath.isEmpty()) return onPath;
#if defined(Q_OS_WIN)
	// VS-bundled CMake via vswhere (fixed installer path).
	const QString vswhere = QStringLiteral(
		"C:/Program Files (x86)/Microsoft Visual Studio/Installer/vswhere.exe");
	if (QFileInfo::exists(vswhere)) {
		QProcess proc;
		proc.start(vswhere,
				   {QStringLiteral("-latest"),
					QStringLiteral("-requires"),
					QStringLiteral("Microsoft.VisualStudio.Component.VSCMake"),
					QStringLiteral("-property"),
					QStringLiteral("installationPath")});
		if (proc.waitForFinished(15000)) {
			const QString install =
				QString::fromUtf8(proc.readAllStandardOutput()).trimmed();
			const QString cand = install +
				QStringLiteral("/Common7/IDE/CommonExtensions/Microsoft/CMake/CMake/bin/cmake.exe");
			if (!install.isEmpty() && QFileInfo::exists(cand))
				return QDir::cleanPath(cand);
		}
	}
	const QString localAppData = qEnvironmentVariable("LOCALAPPDATA");
	for (const QString& cand :
		 {QStringLiteral("C:/Program Files/CMake/bin/cmake.exe"),
		  localAppData + QStringLiteral("/Programs/CMake/bin/cmake.exe")}) {
		if (QFileInfo::exists(cand)) return QDir::cleanPath(cand);
	}
#else
	for (const QString& cand :
		 {QStringLiteral("/Applications/Xcode.app/Contents/Developer/usr/bin/cmake"),
		  QStringLiteral("/Library/Developer/CommandLineTools/usr/bin/cmake"),
		  QStringLiteral("/opt/homebrew/bin/cmake"),
		  QStringLiteral("/usr/local/bin/cmake"),
		  QStringLiteral("/usr/bin/cmake")}) {
		if (QFileInfo::exists(cand)) return QDir::cleanPath(cand);
	}
#endif
	return QString();
}

// Run `cmake --preset <preset>` in the project folder (pre-launch configure
// so VS/Xcode open a real .sln/.xcodeproj). Returns true on success; on
// failure `errorOut` carries the first error line (or a generic message).
static bool RunCMakeConfigure(const QString& dir, const QString& preset,
							  QString* errorOut) {
	const QString cmake = FindCMakeExe();
	if (cmake.isEmpty()) {
		if (errorOut) *errorOut = QStringLiteral("CMake not found");
		return false;
	}
	QProcess proc;
	proc.setProgram(cmake);
	proc.setArguments({QStringLiteral("--preset"), preset});
	proc.setWorkingDirectory(dir);
	proc.start();
	if (!proc.waitForStarted(15000)) {
		if (errorOut) *errorOut = QStringLiteral("could not start CMake");
		return false;
	}
	if (!proc.waitForFinished(300000)) {
		proc.kill();
		if (errorOut) *errorOut = QStringLiteral("CMake configure timed out");
		return false;
	}
	if (proc.exitStatus() != QProcess::NormalExit || proc.exitCode() != 0) {
		const QString err = QString::fromUtf8(
			proc.readAllStandardError() + proc.readAllStandardOutput());
		QString first;
		for (const QString& line : err.split(QLatin1Char('\n'))) {
			const QString t = line.trimmed();
			if (t.isEmpty()) continue;
			if (first.isEmpty()) first = t;
			if (t.contains(QStringLiteral("error"), Qt::CaseInsensitive)) {
				first = t;
				break;
			}
		}
		if (first.isEmpty()) first = QStringLiteral("CMake configure failed");
		if (errorOut) *errorOut = first;
		return false;
	}
	return true;
}

Path MainWindow::ExportForIde(const Path& folder, const QString& ideId,
							   QString* errorOut) {
	// Export into the project folder without wiping it: generated files are
	// overwritten, but user edits, extra sources and build dirs (out/) stay.
	File::CreateDirectories(folder);

	// Fresh/empty designs get a starter Gain knob so export (and IDE
	// launch) works before any UI generation/import happened.
	if (controller_.EnsureStarterParameter()) projectDirty_ = true;

	ExportRequest req;
	req.project = controller_.GetProject();
	req.aeu = controller_.GetAeu();
	req.outputDir = folder;
	req.ideId = String(ideId.toStdString());
	req.clapIncludeDir = FindClapIncludeDir();
	req.uiGenerationDir = UiGenerationRoot();
	req.sliceToolPath = FindSliceToolPath();
	auto manifest = ExportBundle::Export(req);
	if (!manifest) {
		if (errorOut) *errorOut = Qs(manifest.Error().Message());
		return Path();
	}
	if (!manifest.Value().backedUpFiles.empty()) {
		QStringList names;
		for (const Path& bak : manifest.Value().backedUpFiles)
			names << Qs(bak.Filename());
		SetStatus(QStringLiteral("Exported. %1 file(s) had hand-fixes and were "
								 "backed up to .pre-export.bak: %2")
					  .arg(manifest.Value().backedUpFiles.size())
					  .arg(names.join(", ")));
	}
	return folder;
}

Path MainWindow::ResolveProjectFolder() {
	auto& build = controller_.GetProject().build;
	if (!build.projectFolder.Empty()) return Path(build.projectFolder);

	// First launch for this project: ask where the plugin development folder
	// lives. Everything plugin-related (sources, workspace, builds) goes there.
	const QString pluginName = Qs(controller_.GetProject().description.name);
	const QString def = !projectPath_.Empty()
							? Qs(projectPath_.Parent())
							: QStandardPaths::writableLocation(
								  QStandardPaths::DocumentsLocation);
	const QString chosen = QFileDialog::getExistingDirectory(
		this,
		QStringLiteral("Choose Project Folder for %1").arg(pluginName),
		def);
	if (chosen.isEmpty()) return Path();

	build.projectFolder = String(chosen.toStdString());
	build.activeIde = String(); // fresh folder: no IDE attached yet
	if (setupPage_) {
		setupPage_->SetLoading(true);
		setupPage_->SetProjectFolderText(chosen);
		setupPage_->SetLoading(false);
	}
	RefreshProjectIdeLabel();
	PersistBuildSettings();
	ReloadAssetsFromDisk(); // libraries now live under the project folder
	SetStatus("Project folder: " + chosen);
	return Path(build.projectFolder);
}

void MainWindow::PersistBuildSettings() {
	if (!projectPath_.Empty()) {
		if (controller_.SaveProject(projectPath_)) {
			projectDirty_ = false;
			if (appMenuBar_) appMenuBar_->AddRecentProject(projectPath_);
		} else {
			projectDirty_ = true;
		}
	} else {
		projectDirty_ = true;
	}
	UpdateWindowTitle();
}

void MainWindow::RefreshProjectIdeLabel() {
	if (!setupPage_) return;
	const auto& build = controller_.GetProject().build;
	if (build.projectFolder.Empty()) {
		setupPage_->SetIdeStatusText(QStringLiteral(
			"No project folder yet - you'll be asked to choose one on first "
			"IDE launch. Plugin sources, workspace file and builds live there."));
	} else if (build.activeIde.Empty()) {
		setupPage_->SetIdeStatusText(
			QStringLiteral("Folder: %1 - no IDE attached yet.")
				.arg(Qs(build.projectFolder)));
	} else {
		setupPage_->SetIdeStatusText(
			QStringLiteral("Folder: %1 - set up for %2.")
				.arg(Qs(build.projectFolder),
					 exporterPage_->DisplayName(Qs(build.activeIde))));
	}
}

void MainWindow::OnBrowseProjectFolder() {
	const QString cur =
		setupPage_ ? setupPage_->ProjectFolder() : QString();
	const QString def = !cur.isEmpty()
							? cur
							: (!projectPath_.Empty()
								   ? Qs(projectPath_.Parent())
								   : QStandardPaths::writableLocation(
										 QStandardPaths::DocumentsLocation));
	const QString chosen = QFileDialog::getExistingDirectory(
		this, QStringLiteral("Choose Project Folder"), def);
	if (chosen.isEmpty()) return;
	// Fires textChanged -> OnSettingsChanged stores it (and clears the IDE lock).
	if (setupPage_) setupPage_->SetProjectFolderText(chosen);
}

void MainWindow::OnDownloadVst3Sdk() {
	if (sdkDlActive_) return;
	const QString target = DownloadedVst3SdkDir();
	// Bundled with the installer (or downloaded earlier, or a repo checkout
	// in dev builds): nothing to download - just point the project at it.
	const QString existing = FindVst3SdkDir();
	if (!existing.isEmpty()) {
		if (setupPage_) setupPage_->SetVst3SdkDirText(existing);
		QMessageBox::information(
			this, QStringLiteral("VST3 SDK"),
			QStringLiteral("The VST3 SDK is already installed at:\n%1\n\n"
						   "It has been set as this project's VST3 SDK dir.")
				.arg(existing));
		return;
	}
	const auto answer = QMessageBox::question(
		this, QStringLiteral("Download VST3 SDK"),
		QStringLiteral("Download the Steinberg VST3 SDK (%1) from GitHub?\n\n"
					   "%2 archives (about 80 MB) will be downloaded and "
					   "assembled into:\n%3\n\n"
					   "The VST3 SDK is (c) Steinberg Media Technologies "
					   "GmbH, licensed under GPLv3 (see LICENSE.txt in the "
					   "SDK).")
			.arg(QString::fromLatin1(kVst3SdkTag))
			.arg(kNumVst3SdkParts)
			.arg(target));
	if (answer != QMessageBox::Yes) return;

	if (!sdkNet_) {
		sdkNet_ = new QNetworkAccessManager(this);
		connect(sdkNet_, &QNetworkAccessManager::finished, this,
				[this](QNetworkReply* reply) {
					HandleVst3SdkPartFinished(reply);
				});
	}
	sdkDlTempDir_ = QStandardPaths::writableLocation(
						QStandardPaths::TempLocation) +
					QStringLiteral("/audioEngineX-vst3sdk");
	QDir(sdkDlTempDir_).removeRecursively();
	QDir().mkpath(sdkDlTempDir_);
	sdkDlIndex_ = 0;
	sdkDlActive_ = true;
	sdkDlProgress_ = new QProgressDialog(
		QStringLiteral("Downloading VST3 SDK..."), QStringLiteral("Cancel"),
		0, kNumVst3SdkParts, this);
	sdkDlProgress_->setWindowTitle(QStringLiteral("audioEngine X"));
	sdkDlProgress_->setWindowModality(Qt::ApplicationModal);
	sdkDlProgress_->setMinimumDuration(0);
	sdkDlProgress_->setAutoClose(false);
	sdkDlProgress_->setAutoReset(false);
	connect(sdkDlProgress_, &QProgressDialog::canceled, this, [this] {
		if (sdkDlReply_) sdkDlReply_->abort();
	});
	StartNextVst3SdkPart();
}

void MainWindow::StartNextVst3SdkPart() {
	if (!sdkDlActive_) return;
	if (sdkDlIndex_ >= kNumVst3SdkParts) {
		FinishVst3SdkDownload(true, QString());
		return;
	}
	const Vst3SdkPart& part = kVst3SdkParts[sdkDlIndex_];
	if (sdkDlProgress_) {
		sdkDlProgress_->setLabelText(
			QStringLiteral("Downloading %1 (%2 of %3)...")
				.arg(QString::fromLatin1(part.repo))
				.arg(sdkDlIndex_ + 1)
				.arg(kNumVst3SdkParts));
		sdkDlProgress_->setValue(sdkDlIndex_);
	}
	const QUrl url(QStringLiteral(
					   "https://github.com/steinbergmedia/%1/archive/refs/"
					   "tags/%2.zip")
					   .arg(QString::fromLatin1(part.repo),
							QString::fromLatin1(kVst3SdkTag)));
	QNetworkRequest request(url);
	request.setHeader(QNetworkRequest::UserAgentHeader,
					  QStringLiteral("audioEngineX-Designer"));
	sdkDlReply_ = sdkNet_->get(request);
}

void MainWindow::HandleVst3SdkPartFinished(QNetworkReply* reply) {
	if (!sdkDlActive_) {
		reply->deleteLater();
		return;
	}
	sdkDlReply_ = nullptr;
	const bool cancelled = sdkDlProgress_ && sdkDlProgress_->wasCanceled();
	if (reply->error() != QNetworkReply::NoError) {
		const QString err = reply->errorString();
		reply->deleteLater();
		FinishVst3SdkDownload(
			false, cancelled ? QStringLiteral("cancelled") : err);
		return;
	}
	const Vst3SdkPart& part = kVst3SdkParts[sdkDlIndex_];
	const QString zipPath =
		sdkDlTempDir_ + QStringLiteral("/") +
		QString::fromLatin1(part.repo) + QStringLiteral(".zip");
	QFile file(zipPath);
	if (!file.open(QIODevice::WriteOnly) ||
		file.write(reply->readAll()) < 0) {
		reply->deleteLater();
		FinishVst3SdkDownload(
			false, QStringLiteral("Could not write %1").arg(zipPath));
		return;
	}
	file.close();
	reply->deleteLater();
	++sdkDlIndex_;
	if (sdkDlProgress_) sdkDlProgress_->setValue(sdkDlIndex_);
	StartNextVst3SdkPart();
}

void MainWindow::FinishVst3SdkDownload(bool success, const QString& error) {
	const bool cancelled = error == QStringLiteral("cancelled");
	sdkDlActive_ = false;
	sdkDlReply_ = nullptr;
	if (sdkDlProgress_) {
		sdkDlProgress_->close();
		delete sdkDlProgress_;
		sdkDlProgress_ = nullptr;
	}
	const QString tempDir = sdkDlTempDir_;
	if (!success) {
		QDir(tempDir).removeRecursively();
		if (cancelled) {
			SetStatus(QStringLiteral("VST3 SDK download cancelled"));
		} else {
			QMessageBox::warning(
				this, QStringLiteral("VST3 SDK download failed"),
				QStringLiteral("The download did not complete:\n%1\n\n"
							   "Check your internet connection and try "
							   "again.")
					.arg(error));
		}
		return;
	}

	// Extract every archive and assemble the SDK tree: the root archive
	// becomes the SDK root, each submodule archive replaces the matching
	// (empty) submodule directory inside it.
	const QString target = DownloadedVst3SdkDir();
	auto* progress = new QProgressDialog(
		QStringLiteral("Extracting VST3 SDK..."), QString(), 0,
		kNumVst3SdkParts, this);
	progress->setWindowTitle(QStringLiteral("audioEngine X"));
	progress->setWindowModality(Qt::ApplicationModal);
	progress->setMinimumDuration(0);
	progress->setAutoClose(false);
	progress->setAutoReset(false);
	progress->setCancelButton(nullptr);

	QString failError;
	QDir(target).removeRecursively();
	QDir().mkpath(QFileInfo(target).absolutePath());
	for (int i = 0; i < kNumVst3SdkParts && failError.isEmpty(); ++i) {
		const Vst3SdkPart& part = kVst3SdkParts[i];
		progress->setLabelText(
			QStringLiteral("Extracting %1 (%2 of %3)...")
				.arg(QString::fromLatin1(part.repo))
				.arg(i + 1)
				.arg(kNumVst3SdkParts));
		progress->setValue(i);
		QCoreApplication::processEvents(QEventLoop::ExcludeUserInputEvents);
		const QString extractDir = tempDir + QStringLiteral("/extract/") +
								   QString::fromLatin1(part.repo);
		const QString zipPath = tempDir + QStringLiteral("/") +
								QString::fromLatin1(part.repo) +
								QStringLiteral(".zip");
		QString err;
		if (!ExtractZipFile(zipPath, extractDir, err)) {
			failError = err;
			break;
		}
		// GitHub archives wrap contents in one top-level folder.
		const QStringList subdirs = QDir(extractDir)
										.entryList(QDir::Dirs |
													QDir::NoDotAndDotDot);
		const QString top = subdirs.size() == 1
								? extractDir + QStringLiteral("/") +
									  subdirs.first()
								: extractDir;
		const QString dest = part.dest[0] == '\0'
								 ? target
								 : target + QStringLiteral("/") +
									   QString::fromLatin1(part.dest);
		if (part.dest[0] != '\0') QDir(dest).removeRecursively();
		if (!CopyTreeRecursive(Path(top.toStdString()),
							   Path(dest.toStdString()))) {
			failError = QStringLiteral("Could not assemble %1")
							.arg(QString::fromLatin1(part.repo));
		}
	}
	progress->close();
	delete progress;
	QDir(tempDir).removeRecursively();

	const bool assembled =
		QFileInfo::exists(target + QStringLiteral("/CMakeLists.txt")) &&
		QFileInfo::exists(target + QStringLiteral("/public.sdk"));
	if (!failError.isEmpty() || !assembled) {
		QDir(target).removeRecursively();
		QMessageBox::warning(
			this, QStringLiteral("VST3 SDK download failed"),
			QStringLiteral("The SDK could not be assembled:\n%1\n\n"
						   "Try again, or download the SDK manually from "
						   "https://github.com/steinbergmedia/vst3sdk and "
						   "set its folder above.")
				.arg(failError.isEmpty()
						 ? QStringLiteral("Incomplete SDK tree")
						 : failError));
		return;
	}
	if (setupPage_)
		setupPage_->SetVst3SdkDirText(QDir::cleanPath(target));
	SetStatus(QStringLiteral("VST3 SDK installed to %1").arg(target));
	QMessageBox::information(
		this, QStringLiteral("VST3 SDK ready"),
		QStringLiteral("The VST3 SDK has been installed to:\n%1\n\n"
					   ".vst3 builds are now enabled for this project.")
			.arg(target));
}

void MainWindow::EnsureVsCodeExtensions(const QString& codeExe) {
	QSettings settings(QStringLiteral("audioEngine"), QStringLiteral("Designer"));
	if (settings.value(QStringLiteral("vscode/extensionsDismissed")).toBool())
		return;

	// Resolve the CLI command prefix. On Windows `code` is bin/code.cmd, a
	// batch shim that runs Code.exe as a Node CLI; invoking Code.exe directly
	// with --list-extensions would open the editor instead, so batch shims
	// must go through cmd.exe /c.
	QString cli = QStandardPaths::findExecutable(QStringLiteral("code"));
	if (cli.isEmpty() && !codeExe.isEmpty()) {
		const QString shim = QFileInfo(codeExe).absolutePath() +
							 QStringLiteral("/bin/code.cmd");
		if (QFileInfo::exists(shim)) cli = shim;
	}
	QStringList cliPrefix;
	if (!cli.isEmpty()) {
		const QString suffix = QFileInfo(cli).suffix().toLower();
		if (suffix == QStringLiteral("cmd") || suffix == QStringLiteral("bat")) {
			const QString comSpec =
				qEnvironmentVariable("ComSpec", QStringLiteral("cmd.exe"));
			cliPrefix << comSpec << QStringLiteral("/c") << cli;
		} else {
			cliPrefix << cli;
		}
	} else if (!codeExe.isEmpty()) {
		cliPrefix << codeExe;
	}
	if (cliPrefix.isEmpty()) return;

	struct Ext { const char* id; const char* name; bool essential; };
	const Ext required[] = {
		{ "ms-vscode.cmake-tools", "CMake Tools", true },
		{ "ms-vscode.cpptools", "C/C++", true },
		{ "vadimcn.vscode-lldb", "CodeLLDB", false },
	};

	QProcess listProc;
	QStringList listArgs = cliPrefix;
	listArgs << QStringLiteral("--list-extensions");
	listProc.start(listArgs.first(), listArgs.mid(1));
	if (!listProc.waitForFinished(15000) ||
		listProc.exitStatus() != QProcess::NormalExit)
		return; // cannot check - launch anyway; workspace recommendations still apply
	QSet<QString> installed;
	const QStringList lines =
		QString::fromUtf8(listProc.readAllStandardOutput())
			.split(QRegularExpression(QStringLiteral("[\\r\\n]+")),
				   Qt::SkipEmptyParts);
	for (const QString& line : lines)
		installed.insert(line.trimmed().toLower());

	QStringList missingIds;
	QString missingText;
	for (const Ext& e : required) {
		if (!installed.contains(QString::fromLatin1(e.id))) {
			missingIds << QString::fromLatin1(e.id);
			missingText += QStringLiteral("\u2022 %1 (%2)%3\n")
							   .arg(QString::fromLatin1(e.name),
									QString::fromLatin1(e.id),
									e.essential ? QStringLiteral(" - essential")
												: QString());
		}
	}
	if (missingIds.isEmpty()) {
		settings.setValue(QStringLiteral("vscode/extensionsChecked"), true);
		return;
	}

	QMessageBox msg(this);
	msg.setIcon(QMessageBox::Question);
	msg.setWindowTitle(QStringLiteral("Visual Studio Code extensions"));
	msg.setText(QStringLiteral(
		"Visual Studio Code is missing extensions needed for audio plugin "
		"development:\n\n%1\nInstall them now?")
					.arg(missingText));
	QPushButton* installBtn =
		msg.addButton(QStringLiteral("Install All"), QMessageBox::AcceptRole);
	msg.addButton(QStringLiteral("Skip"), QMessageBox::RejectRole);
	QPushButton* dontAskBtn =
		msg.addButton(QStringLiteral("Don't ask again"), QMessageBox::ActionRole);
	msg.exec();
	if (msg.clickedButton() == dontAskBtn) {
		settings.setValue(QStringLiteral("vscode/extensionsDismissed"), true);
		return;
	}
	if (msg.clickedButton() != installBtn)
		return; // Skip (or dialog closed): ask again next launch

	QProgressDialog progress(QString(), QString(), 0, missingIds.size(), this);
	progress.setWindowTitle(QStringLiteral("Installing VS Code extensions"));
	progress.setCancelButton(nullptr);
	progress.setMinimumDuration(0);
	progress.show();

	QStringList failed;
	for (int i = 0; i < missingIds.size(); ++i) {
		const QString id = missingIds[i];
		QString display = id;
		for (const Ext& e : required)
			if (id == QString::fromLatin1(e.id)) display = QString::fromLatin1(e.name);
		progress.setLabelText(QStringLiteral("Installing %1 (%2)...")
								  .arg(display, id));
		progress.setValue(i);

		QProcess proc;
		QStringList installArgs = cliPrefix;
		installArgs << QStringLiteral("--install-extension") << id;
		proc.start(installArgs.first(), installArgs.mid(1));
		QTimer timer;
		timer.setSingleShot(true);
		QEventLoop loop;
		connect(&proc, &QProcess::finished, &loop, &QEventLoop::quit);
		connect(&proc, &QProcess::errorOccurred, &loop, &QEventLoop::quit);
		connect(&timer, &QTimer::timeout, &loop, &QEventLoop::quit);
		timer.start(180000);
		loop.exec();

		if (proc.state() == QProcess::Running) {
			proc.kill();
			proc.waitForFinished(5000);
			failed << id;
		} else if (proc.exitStatus() != QProcess::NormalExit || proc.exitCode() != 0) {
			failed << id;
		}
	}
	progress.setValue(missingIds.size());
	progress.close();

	if (failed.isEmpty()) {
		settings.setValue(QStringLiteral("vscode/extensionsChecked"), true);
		SetStatus("Installed VS Code extensions for audio plugin development");
	} else {
		QMessageBox::warning(
			this, QStringLiteral("Visual Studio Code extensions"),
			QStringLiteral("Could not install: %1\n\nVS Code will still open; "
						   "it may prompt you to install the recommended "
						   "extensions from the workspace.")
				.arg(failed.join(QStringLiteral(", "))));
	}
}

void MainWindow::OnLaunchIde() {
	const ExporterPage::IdeChoice* selected = exporterPage_->SelectedIde();
	if (!selected) {
		SetStatus("Choose an installed IDE in the Exporter first");
		return;
	}
	const QString chosenId = selected->id;

	// 1) The project folder on this machine (prompted on first use).
	Path folder = ResolveProjectFolder();
	if (folder.Empty()) {
		SetStatus("No project folder chosen - IDE launch cancelled");
		return;
	}

	// 2) IDE lock: the folder may already be set up for a different IDE.
	QString launchId = chosenId;
	const String activeIde = controller_.GetProject().build.activeIde;
	if (!activeIde.Empty() && Qs(activeIde) != chosenId) {
		const QString otherName = exporterPage_->DisplayName(Qs(activeIde));
		const QString chosenName = exporterPage_->DisplayName(chosenId);
		QMessageBox msg(this);
		msg.setIcon(QMessageBox::Warning);
		msg.setWindowTitle(
			QStringLiteral("Project folder already set up for %1").arg(otherName));
		msg.setText(QStringLiteral(
						"This project folder is already being developed in %1.\n\n"
						"Switching to %2 in the same folder can leave stale build "
						"files behind (out/, .vscode/, generated solution).\n\n"
						"Continue in %1, switch this folder to %2, or pick a new "
						"project folder to start from scratch.")
						.arg(otherName, chosenName));
		auto* continueBtn = msg.addButton(
			QStringLiteral("Continue in %1").arg(otherName),
			QMessageBox::AcceptRole);
		auto* switchBtn = msg.addButton(
			QStringLiteral("Switch to %1").arg(chosenName),
			QMessageBox::ActionRole);
		auto* newFolderBtn = msg.addButton(
			QStringLiteral("New Project Folder..."), QMessageBox::ActionRole);
		msg.addButton(QMessageBox::Cancel);
		msg.exec();
		if (msg.clickedButton() == continueBtn) {
			const int otherIdx = exporterPage_->IndexOfIde(Qs(activeIde));
			if (otherIdx < 0 || !exporterPage_->Ides()[otherIdx].found) {
				SetStatus(otherName + " is not installed - cannot continue there");
				return;
			}
			launchId = Qs(activeIde);
			exporterPage_->SetSelectedIndex(otherIdx);
			SelectIde(otherIdx); // keep the launcher selection in sync
		} else if (msg.clickedButton() == switchBtn) {
			launchId = chosenId;
		} else if (msg.clickedButton() == newFolderBtn) {
			const QString chosen = QFileDialog::getExistingDirectory(
				this, QStringLiteral("Choose New Project Folder"),
				Qs(folder.ToString()));
			if (chosen.isEmpty()) {
				SetStatus("IDE launch cancelled");
				return;
			}
			auto& build = controller_.GetProject().build;
			build.projectFolder = String(chosen.toStdString());
			build.activeIde = String(); // fresh folder: no IDE lock
			folder = Path(build.projectFolder);
			if (setupPage_) {
				setupPage_->SetLoading(true);
				setupPage_->SetProjectFolderText(chosen);
				setupPage_->SetLoading(false);
			}
			RefreshProjectIdeLabel();
			ReloadAssetsFromDisk();
			launchId = chosenId;
		} else {
			SetStatus("IDE launch cancelled");
			return;
		}
	}

	// 3) Export the bundle into the project folder (no wipe: IDE edits and
	// build outputs in the folder survive re-launches).
	QString exportError;
	const Path outDir = ExportForIde(folder, launchId, &exportError);
	if (outDir.Empty()) {
		SetStatus("Export failed - cannot launch IDE: " + exportError);
		// Show the offending fields on the Plugin Setup page (same as OnExport).
		if (setupPage_)
			setupPage_->RefreshValidation(controller_.GetProject().description);
		return;
	}

	// 4) Record which IDE this folder is set up for.
	{
		auto& build = controller_.GetProject().build;
		if (build.activeIde != String(launchId.toStdString())) {
			build.activeIde = String(launchId.toStdString());
			RefreshProjectIdeLabel();
			PersistBuildSettings();
		}
	}

	// 5) Launch the IDE on exactly this project.
	const int launchIdx = exporterPage_->IndexOfIde(launchId);
	if (launchIdx < 0) {
		SetStatus("Exported to " + Qs(outDir.ToString()) + " but IDE not found");
		return;
	}
	const ExporterPage::IdeChoice& ide = exporterPage_->Ides()[launchIdx];
	const QString dir = Qs(outDir.ToString());
	const QString exe = ide.exePath;

	bool started = false;
	if (ide.id == QStringLiteral("vs2026")) {
		// Prefer the preset-generated solution; configure first when no
		// configure has run yet so VS opens a real .sln/.slnx, not the folder.
		// (VS 2026's CMake generator emits .slnx, older ones .sln.)
		const QDir buildDir(dir + QStringLiteral("/out/build/vs2026-x64"));
		const QStringList slnFilters = QStringList() << QStringLiteral("*.sln")
													 << QStringLiteral("*.slnx");
		QStringList slns = buildDir.entryList(slnFilters, QDir::Files);
		if (slns.isEmpty()) {
			QString cfgErr;
			if (RunCMakeConfigure(dir, QStringLiteral("vs2026-x64"), &cfgErr)) {
				slns = buildDir.entryList(slnFilters, QDir::Files);
			} else {
				SetStatus(QStringLiteral("CMake configure failed (%1) - opening folder instead")
							.arg(cfgErr));
			}
		}
		const QString target =
			!slns.isEmpty() ? buildDir.filePath(slns.first()) : dir;
		started = QProcess::startDetached(exe, QStringList() << target);
	} else if (ide.id == QStringLiteral("vscode")) {
		EnsureVsCodeExtensions(exe);
		// Open the .code-workspace file so VS Code shows THIS project, not
		// whatever workspace was open last. --reuse-window focuses the
		// existing window (preserving Copilot chat sessions) instead of
		// opening a new window with a fresh session context.
		const QString ws = dir + QStringLiteral("/") +
						   Qs(controller_.GetProject().description.name) +
						   QStringLiteral(".code-workspace");
		started = QProcess::startDetached(
			exe, QStringList() << QStringLiteral("--reuse-window")
							   << (QFileInfo::exists(ws) ? ws : dir));
	} else if (ide.id == QStringLiteral("xcode")) {
		// Xcode cannot open a CMake folder: configure first so a real
		// .xcodeproj exists, then open it.
		const QDir buildDir(dir + QStringLiteral("/out/build/xcode"));
		QStringList projs = buildDir.entryList(
			QStringList() << QStringLiteral("*.xcodeproj"), QDir::Dirs);
		if (projs.isEmpty()) {
			QString cfgErr;
			if (RunCMakeConfigure(dir, QStringLiteral("xcode"), &cfgErr)) {
				projs = buildDir.entryList(
					QStringList() << QStringLiteral("*.xcodeproj"), QDir::Dirs);
			} else {
				SetStatus(QStringLiteral("CMake configure failed (%1) - opening folder instead")
							.arg(cfgErr));
			}
		}
		const QString target =
			!projs.isEmpty() ? buildDir.filePath(projs.first()) : dir;
		started = QProcess::startDetached(QStringLiteral("open"),
									  QStringList() << QStringLiteral("-a") << exe << target);
	}
	if (started)
		SetStatus("Exported to " + dir + " and launched " + ide.name);
	else
		SetStatus("Exported to " + dir + " but could not launch " + ide.name);
}

void MainWindow::RefreshDesigner() {
	if (!designerPage_) return;
	// Before the first generation, show a ratio-shaped concept frame instead of
	// the default placeholder items (the "black boxes").
	if (!hasGenerated_) {
		designerPage_->ApplyConceptPreview();
		return;
	}
	// Show the actual generated image (the real AI result) in the center, in
	// place of the ratio placeholder. Prefer the selected variation, else the
	// newest one with a decodable image. A restored session can hold variations
	// whose image files are missing or corrupt (e.g. a truncated stub write);
	// with nothing usable to show, keep the concept frame rather than falling
	// through to the placeholder view-model's black boxes.
	const ai::Variation* sel = session_->Selected();
	if (sel && designerPage_->Preview()->SetImage(VariationImage(sel->id))) return;
	for (usize i = session_->NumVariations(); i-- > 0;) {
		const ai::Variation* var = session_->VariationAt(i);
		if (var && designerPage_->Preview()->SetImage(VariationImage(var->id))) return;
	}
	designerPage_->ApplyConceptPreview();
}

void MainWindow::RefreshSetup() {
	UpdateProjectFileWatcher();
	if (!setupPage_) return;
	setupPage_->LoadFromProject(controller_.GetProject());

	// Restore the launcher selection from the project's saved IDE so a
	// project set up for VS Code shows "Launch Visual Studio Code" on open
	// instead of "No IDE selected" (selection itself is session state).
	if (!controller_.GetProject().build.activeIde.Empty()) {
		const int idx = exporterPage_->IndexOfIde(
			Qs(controller_.GetProject().build.activeIde));
		if (idx >= 0 && exporterPage_->Ides()[idx].found)
			exporterPage_->SetSelectedIndex(idx);
	}
	exporterPage_->RefreshIdeLauncher(
		Qs(controller_.GetProject().build.projectFolder));
	RefreshProjectIdeLabel();
	setupPage_->RefreshValidation(controller_.GetProject().description);
}

void MainWindow::UpdateProjectFileWatcher() {
	if (!projectWatcher_) {
		projectWatcher_ = new QFileSystemWatcher(this);
		connect(projectWatcher_, &QFileSystemWatcher::fileChanged, this,
				&MainWindow::OnProjectFileChangedExternally);
	}
	const QStringList watchedFiles = projectWatcher_->files();
	if (!watchedFiles.isEmpty()) projectWatcher_->removePaths(watchedFiles);
	if (!projectPath_.Empty())
		projectWatcher_->addPath(
			QString::fromUtf8(projectPath_.ToString().CStr()));
}

// The .aeproj was edited outside the Designer (e.g. an AI assistant in
// VS Code changing Plugin Setup settings): reload description/build into
// the form. Our own autosave writes are ignored by comparing the incoming
// sections against the in-memory project, so this never loops.
void MainWindow::OnProjectFileChangedExternally(const QString& path) {
	// Editors that save via rename drop the watch; re-arm it.
	if (projectWatcher_ && !projectWatcher_->files().contains(path) &&
		!projectPath_.Empty())
		projectWatcher_->addPath(path);
	if (projectPath_.Empty()) return;
	if (path != QString::fromUtf8(projectPath_.ToString().CStr())) return;
	auto loaded = Project::Load(projectPath_);
	if (!loaded) return;
	auto subDump = [](const Project& p, const char* key) {
		const Json j = p.ToJson();
		const Json* sub = j.Find(key);
		return sub ? sub->Dump().Std() : std::string();
	};
	Project& cur = controller_.GetProject();
	if (subDump(loaded.Value(), "description") ==
			subDump(cur, "description") &&
		subDump(loaded.Value(), "build") == subDump(cur, "build"))
		return;
	const String oldFolder = cur.build.projectFolder;
	cur.description = loaded.Value().description;
	cur.build = loaded.Value().build;
	RefreshSetup();
	if (cur.build.projectFolder != oldFolder) ReloadAssetsFromDisk();
	SetStatus("Plugin Setup reloaded from disk (external edit)");
}

void MainWindow::RefreshAssets() {
	if (!assetsPage_) return;
	// Show every generated Plugin UI (session variation) at its original
	// dimensions. The newest (first) one is the Master and gets a ribbon.
	std::vector<AssetsPage::VariationCard> cards;
	const usize n = session_->NumVariations();
	QString proj = Qs(controller_.GetProject().description.name).trimmed();
	if (proj.isEmpty()) proj = QStringLiteral("Untitled");
	for (usize i = 0; i < n; ++i) {
		if (loadProgress_)
			UpdateLoading(QStringLiteral("Building asset gallery..."),
						  static_cast<int>(i + 1), static_cast<int>(n));
		const ai::Variation* var = session_->VariationAt(i);
		if (!var) continue;
		// Skip blank variations (no decodable image, e.g. a leftover stub
		// write): a blank project must not show a phantom "no preview"
		// card - same rule as the Designer variation strip.
		const std::vector<u8>& img = VariationImage(var->id);
		if (img.empty() ||
			QImage::fromData(img.data(), static_cast<int>(img.size())).isNull())
			continue;
		AssetsPage::VariationCard card;
		card.image = img;
		card.caption = QStringLiteral("%1-%2").arg(proj).arg(var->id);
		if (var->width > 0 && var->height > 0)
			card.caption += QStringLiteral("  (%1 x %2)")
						.arg(var->width)
						.arg(var->height);
		cards.push_back(std::move(card));
	}
	assetsPage_->RefreshAssets(cards);
}

void MainWindow::OnAttachReference() {
	const QString file = QFileDialog::getOpenFileName(
		this, "Attach Plugin UI Reference", QString(),
		"Images (*.png *.jpg *.jpeg *.webp *.bmp)");
	if (file.isEmpty()) return;

	QFile f(file);
	if (!f.open(QIODevice::ReadOnly)) {
		SetStatus("Could not read the selected image");
		return;
	}
	const QByteArray bytes = f.readAll();
	f.close();
	if (bytes.isEmpty()) {
		SetStatus("The selected image is empty");
		return;
	}
	designerPage_->SetAttachment(std::vector<u8>(bytes.begin(), bytes.end()),
				  QFileInfo(file).fileName());
}

void MainWindow::OnGenerate() {
	const QString promptText = designerPage_->PromptText();
	if (promptText.isEmpty()) {
		SetStatus("Enter a prompt first");
		return;
	}
	// Not connected: the offline stub provider serves generation (demo mode).
	// Show the fractal-noise loading animation in the center while the (blocking)
	// generation runs, so the user sees the process has started.
	designerPage_->Preview()->StartLoading(designerPage_->SelectedRatioW(), designerPage_->SelectedRatioH());
	SetStatus("Generating...");
	QApplication::processEvents();
	// Honor the chosen Plugin Ratio: the decoded image (and thus the decomposed
	// root panel + preview) takes the selected aspect ratio. For real
	// gpt-image-2 custom sizes the provider returns a PNG at this ratio too.
	pipeline_->SetDecoder(RatioDecoder(designerPage_->SelectedRatioW(), designerPage_->SelectedRatioH()));
	// Send the chosen preset/custom size to the model so the generated PNG is
	// produced at exactly these dimensions (not just resized locally).
	// The selected model decides text-to-image vs edit: the edit model needs the
	// current (selected) variation's PNG as a reference image.
	const String model = designerPage_ ? String(designerPage_->ModelId().toStdString()) : String("openai/gpt-image-2");
	const bool isEdit = model.Std().find("/edit") != std::string::npos;
	std::vector<u8> referencePng;
	if (!designerPage_->UploadedReferencePng().empty()) {
		// A user-attached reference always wins: send it to the edit model.
		referencePng = designerPage_->UploadedReferencePng();
	} else if (isEdit) {
		const ai::Variation* sel = session_->Selected();
		if (!sel) sel = session_->NumVariations() > 0
							? session_->VariationAt(session_->NumVariations() - 1)
							: nullptr;
		if (sel) referencePng = VariationImage(sel->id);
		if (referencePng.empty()) {
			SetStatus("Generate an image first before using the edit model");
			return;
		}
	}
	// Capture the generation inputs by value so the worker never touches UI
	// members after we re-enter the event loop below.
	const String genPrompt = String(promptText.toStdString());
	const int genW = static_cast<int>(designerPage_->SelectedRatioW());
	const int genH = static_cast<int>(designerPage_->SelectedRatioH());
	const int genPreset = designerPage_->SelectedRatio();
	const String genQuality =
		designerPage_ ? String(designerPage_->QualityId().toStdString()) : String();
	auto genFuture = std::async(
		std::launch::async, [this, genPrompt, model, genW, genH, genQuality,
							 referencePng, genPreset]() {
			return session_->Generate(genPrompt, model, genW, genH, genQuality,
									  referencePng, genPreset);
		});
	// Keep the main event loop running so the fractal-noise animation keeps
	// painting while the worker performs the (long) blocking generation.
	while (genFuture.wait_for(std::chrono::seconds(0)) !=
		   std::future_status::ready) {
		QApplication::processEvents(QEventLoop::AllEvents, 50);
		QThread::msleep(16);
	}
	auto id = genFuture.get();
	if (!id) {
		// Surface the real reason in the chat (not just the status bar) so a
		// failed generation never looks like "nothing happened".
		designerPage_->Preview()->StopLoading();
		const QString err = QString::fromStdString(id.Error().Message().Std());
		designerPage_->AppendChat("? Generation failed: " + err);
		SetStatus("Generation failed: " + err);
		return;
	}
	hasGenerated_ = true;
	designerPage_->Preview()->StopLoading();

	// Persist the library + PNGs first, then reload the on-disk images into the
	// side map so the freshly written "<Project>-<id>.png" is available to the
	// strip and center preview even when the provider left pngBytes empty.
	SaveSession();
	ReloadVariationImages();
	// Rebuild the carousel with the newest variation at the left.
	RebuildVariationList(true);
	// Refresh the MASTER PLUGIN UI gallery so the new variation shows there too.
	RefreshAssets();
	// Show the freshly generated image in the center preview.
	RefreshDesigner();
	designerPage_->ClearPrompt();
	// The attached reference is consumed by this edit; reset the composer.
	designerPage_->ClearAttachment();
}

void MainWindow::UpdateSessionPath() {
	// Keep the .aigen library next to the project it belongs to. When a project
	// file is saved, key the library on the .aeproj file STEM (stable across
	// name edits) so the same library is found again on reopen - otherwise the
	// id counter would reset and new images would overwrite old ones. With no
	// saved project, fall back to a per-project file under the working directory
	// keyed by the project name.
	if (!projectPath_.Empty()) {
		QString stem = QString::fromUtf8(projectPath_.Stem().CStr()).trimmed();
		if (stem.isEmpty()) stem = QStringLiteral("Untitled");
		stem.replace(QRegularExpression(QStringLiteral("[^A-Za-z0-9._-]+")),
					 QStringLiteral("_"));
		sessionPath_ =
			Path(projectPath_.Parent()).Child(String(stem.toStdString() + ".aigen"));
		return;
	}
	const auto& desc = controller_.GetProject().description;
	QString name = Qs(desc.name).trimmed();
	if (name.isEmpty()) name = QStringLiteral("Untitled");
	name.replace(QRegularExpression(QStringLiteral("[^A-Za-z0-9._-]+")),
				 QStringLiteral("_"));
	const Path dir = File::CurrentWorkingDirectory().Value();
	sessionPath_ = dir.Child(String(name.toStdString() + ".aigen"));
}

void MainWindow::LoadSession() {
	// Backgrounds live on disk beside the project (independent of the .aigen
	// manifest), so always reload them for the current project.
	SyncAssetsContext();
	if (assetsPage_) {
		assetsPage_->LoadBackgrounds();
		assetsPage_->LoadElements();
		assetsPage_->LoadCustomElements();
	}
	if (sessionPath_.Empty() || !File::Exists(sessionPath_)) return;
	auto res = session_->Load(sessionPath_);
	if (res) {
		// The manifest no longer embeds full PNGs (that made it huge/slow); the
		// images live as files in "UI Generation/<Project>DesigneUi". Reload each
		// variation's full bytes from disk so the strip thumbnails and center
		// preview work after reopening a project.
		ReloadVariationImages();
		// A restored library with at least one usable image means we have
		// real variations to show: switch the center out of the
		// pre-generation concept placeholder and onto the newest
		// variation's image. Blank/undecodable variations alone keep the
		// default preset card (no image in the preview).
		for (usize i = 0; i < session_->NumVariations(); ++i) {
			const ai::Variation* var = session_->VariationAt(i);
			if (!var) continue;
			const std::vector<u8>& img = VariationImage(var->id);
			if (!img.empty() &&
				!QImage::fromData(img.data(),
								  static_cast<int>(img.size()))
					 .isNull()) {
				hasGenerated_ = true;
				break;
			}
		}
		// The carousel may not exist yet during construction; the caller
		// rebuilds it after the page is built.
		if (designerPage_) RebuildVariationList(false);
	} else {
		SetStatus("Could not load variation history");
	}
}

void MainWindow::ReloadVariationImages() {
	// The session stores variations as const pointers, so we cannot mutate their
	// pngBytes in place. Instead, match each on-disk "<Project>-<id>.<ext>" file
	// back to its variation and stash the bytes in a side map keyed by id; the
	// strip/preview consult this map when a variation's own bytes are empty.
	loadedImages_.clear();
	const Path genDir = UiGenDir();
	if (genDir.Empty()) return;
	auto& desc = controller_.GetProject().description;
	QString name = Qs(desc.name).trimmed();
	if (name.isEmpty()) name = QStringLiteral("Untitled");
	name.replace(QRegularExpression(QStringLiteral("[^A-Za-z0-9._-]+")),
				 QStringLiteral("_"));
	const std::string stem = name.toStdString();
	for (usize i = 0; i < session_->NumVariations(); ++i) {
		if (loadProgress_)
			UpdateLoading(QStringLiteral("Loading generated images..."),
						  static_cast<int>(i + 1),
						  static_cast<int>(session_->NumVariations()));
		const ai::Variation* var = session_->VariationAt(i);
		if (!var) continue;
		for (const char* ext : { "png", "jpg" }) {
			const std::string file = stem + "-" + std::to_string(var->id) +
									 "." + ext;
			const Path p = genDir.Child(String(file));
			if (!File::Exists(p)) continue;
			auto bytes = File::ReadAllBytes(p);
			if (bytes.HasValue() && !bytes.Value().empty()) {
				loadedImages_[var->id] = std::move(bytes.Value());
			}
			break;
		}
	}
}

const std::vector<u8>& MainWindow::VariationImage(u32 id) const {
	static const std::vector<u8> kEmpty;
	auto it = loadedImages_.find(id);
	if (it != loadedImages_.end()) return it->second;
	// Freshly generated variations still hold their bytes in memory (the side
	// map is only populated from disk on reopen).
	for (usize i = 0; i < session_->NumVariations(); ++i) {
		const ai::Variation* var = session_->VariationAt(i);
		if (var && var->id == id) return var->pngBytes;
	}
	return kEmpty;
}

void MainWindow::SaveSession() {
	if (sessionPath_.Empty()) return;
	auto res = session_->Save(sessionPath_);
	if (!res) SetStatus("Could not save variation history");

	// Also write every generated image as a real .png into the per-project
	// "UI Generation/<Project>DesigneUi" folder so the art is usable outside
	// the app (not only embedded in the .aigen library).
	const Path genDir = UiGenDir();
	if (genDir.Empty()) return;
	// Project name stem for the file names (same sanitizing as UiGenDir).
	auto& desc = controller_.GetProject().description;
	QString name = Qs(desc.name).trimmed();
	if (name.isEmpty()) name = QStringLiteral("Untitled");
	name.replace(QRegularExpression(QStringLiteral("[^A-Za-z0-9._-]+")),
				 QStringLiteral("_"));
	for (usize i = 0; i < session_->NumVariations(); ++i) {
		const ai::Variation* var = session_->VariationAt(i);
		if (!var || var->pngBytes.empty()) continue;
		// Name files "<Project>-<id>.<ext>". We request PNG from the models, but
		// detect the real format from the bytes so a JPEG (or other) result is
		// still saved with the correct extension.
		std::string ext = "png";
		const auto& b = var->pngBytes;
		if (b.size() >= 3 && b[0] == 0xFF && b[1] == 0xD8 && b[2] == 0xFF)
			ext = "jpg";
		else if (b.size() >= 8 && b[0] == 0x89 && b[1] == 'P' && b[2] == 'N' &&
				 b[3] == 'G')
			ext = "png";
		const std::string file = name.toStdString() + "-" +
								 std::to_string(var->id) + "." + ext;
		File::WriteAllBytes(genDir.Child(String(file)), var->pngBytes);
	}
}

Path MainWindow::UiGenDir() {
	// Base directory: the project folder when set, else beside the saved
	// .aeproj, else the working directory (see AssetsBaseDir).
	const Path base = AssetsBaseDir();
	// Project name for the inner folder.
	auto& desc = controller_.GetProject().description;
	QString name = Qs(desc.name).trimmed();
	if (name.isEmpty()) name = QStringLiteral("Untitled");
	name.replace(QRegularExpression(QStringLiteral("[^A-Za-z0-9._-]+")),
				 QStringLiteral("_"));
	const Path genRoot = base.Child(String("UI Generation"));
	const Path inner = genRoot.Child(String(name.toStdString() + "DesigneUi"));
	if (!File::CreateDirectories(inner)) return Path();
	return inner;
}

void MainWindow::OnExtractBackground(int row) {
	if (!providerPage_ || !providerPage_->Connected()) {
		SetStatus("Fal.ai key not connected - connect on the AI Provider page to extract");
		return;
	}
	// Check that the currently selected model is an edit model.
	const QString selectedModel = designerPage_ ? designerPage_->ModelId() : QString();
	if (!selectedModel.contains("/edit", Qt::CaseInsensitive)) {
		// Show a green popup message asking the user to choose an edit model.
		QMessageBox msgBox(this);
		msgBox.setWindowTitle("Edit Model Required");
		msgBox.setText("Please Choose one of Edit Models in Model Picker");
		msgBox.setIcon(QMessageBox::Information);
		msgBox.setStandardButtons(QMessageBox::Ok);
		msgBox.exec();
		return;
	}

	const ai::Variation* var = session_->VariationAt(row);
	if (!var) return;

	// Nano Banana 3 variations only exist at fixed 1K ratio sizes, and only a
	// nano edit model can reproduce those exact sizes (and vice versa: a nano
	// model would snap a non-nano variation to a different size). Restrict
	// extraction to the matching model family so every extracted background
	// has exactly the same size as its source variation.
	const bool varNano = var->model.StartsWith("google/nano-banana-3") ||
						 DesignerPage::IsNanoRatioPreset(var->ratioPreset);
	if (varNano != designerPage_->IsNanoModel()) {
		QMessageBox msgBox(this);
		msgBox.setWindowTitle("Matching Model Required");
		msgBox.setText(varNano
						   ? QStringLiteral("This variation was generated with Nano Banana 3, which only produces fixed sizes. To extract a background at the exact same size, please select 'nano-banana-3 (edit)' in the Model Picker.")
						   : QStringLiteral("This variation was not generated with Nano Banana 3, so a Nano Banana model cannot reproduce its exact size. Please select a non-Nano edit model in the Model Picker."));
		msgBox.setIcon(QMessageBox::Information);
		msgBox.setStandardButtons(QMessageBox::Ok);
		msgBox.exec();
		return;
	}

	// 8-second throttle between extractions.
	const auto now = std::chrono::steady_clock::now();
	if (lastExtractTime_ != std::chrono::steady_clock::time_point{} &&
		std::chrono::duration_cast<std::chrono::milliseconds>(now -
															   lastExtractTime_)
				.count() < 8000) {
		SetStatus("Please wait a few seconds before extracting another background");
		return;
	}
	lastExtractTime_ = now;

	const std::vector<u8> ref = VariationImage(var->id);
	if (ref.empty()) {
		SetStatus("That variation has no image to extract from");
		return;
	}

	// Use the currently selected model from the picker.
	const String model = String(selectedModel.toStdString());
	// Background-extraction prompt history (kept for reference/rollback):
	// v1 (original): worked well in general and preserved panel structure,
	// but its "keep knob tick rings" instruction made models convert knob
	// value arcs into invented dashed tick rings:
	// "Reconstruct this image as a clean, empty plugin front-panel background
	// ONLY. Completely remove and erase every functional and interactive
	// control: all knobs, rotary dials, faders, sliders, buttons, switches,
	// LEDs, meters, and every knob cap and pointer. Also remove ALL text,
	// fonts, labels, titles, numbers, values, logos, icons, gain lines,
	// waveforms and visual EQ curves. The result must contain NO controls and
	// NO text of any kind. Keep ONLY the static background plate: base color,
	// gradients, texture, panel outlines and frames. Keep decorative
	// non-interactive markings that are part of the panel itself, such as
	// slider slot tracks, tick marks, knob tick rings, dial markings, scale
	// dots, graduations and radial scales. Do NOT add any new dots, controls,
	// icons or text that are not already in the original. Preserve the exact
	// layout, colors and dimensions of the original background."
	// v2 (strict scale-aware): fixed the invented rings, but its strict
	// remove-everything wording over-flattened the panel (top bars, display
	// recesses and meter scales were deleted; value-arc ghosts remained):
	// "Reconstruct this image as a clean, empty plugin front-panel background
	// ONLY. Completely remove and erase every functional and interactive
	// control: all knobs, rotary dials, faders, sliders, buttons, switches,
	// LEDs, meters, and every knob cap and pointer. Also remove ALL text,
	// fonts, labels, titles, numbers, values, logos, icons, gain lines,
	// waveforms and visual EQ curves. The result must contain NO controls and
	// NO text of any kind. Keep ONLY the static background plate: base color,
	// gradients, texture, panel outlines and frames. Keep ONLY static printed
	// panel markings that are already in the original and are independent of
	// any control's current value: for example meter scales, slider slot
	// tracks, and printed knob scales - a complete, evenly spaced ring or arc
	// of identical dots, dashes or tick marks around a knob, or a thin printed
	// arc line with a fixed tick, drawn flat on the panel surface. Preserve
	// such printed scales exactly as they are (same position, size, spacing
	// and style - dots stay dots, dashes stay dashes); remove only their
	// numbers and text labels. REMOVE every knob's colored value/indicator
	// arc - the single continuous glowing or colored segment attached to the
	// knob whose length or endpoint shows its current setting. Do NOT turn a
	// value arc into tick marks, and do NOT invent, complete or add any dots,
	// dashes, tick rings or scales around a knob that does not already have a
	// printed scale in the original - leave that area as plain empty panel.
	// If a circular marking is a single continuous segment, treat it as a
	// value arc and remove it. Do NOT add any new dots, controls, icons or
	// text that are not already in the original. Preserve the exact layout,
	// colors and dimensions of the original background."
	// v3 (universal, active): keep the panel exactly, only empty the controls.
	const String genPrompt = String(
		"Recreate this exact plugin panel as a clean, empty background plate. "
		"Keep the panel itself exactly as it is - every fixed shape, plate, bar, "
		"frame, section, recess, slot, track and printed marking stays in the "
		"same place, size and style, only emptied of content. Remove only the "
		"interactive controls and everything that shows their current state: all "
		"knobs, dials, faders, sliders, buttons, switches and toggles, their caps "
		"and pointers, all value/indicator arcs (the single colored segment "
		"around a knob showing its current setting - remove it completely, "
		"leaving plain panel with no arc, outline or ring), all LED and meter "
		"level fills, all displayed values, and all dynamic graphics such as EQ "
		"curves, waveforms and spectrum displays. Remove all text, numbers, "
		"labels, titles, logos and icons wherever they appear, including inside "
		"bars and displays - but keep the underlying empty plates, bars and "
		"display recesses themselves. Printed static scales that are part of the "
		"panel (meter tick scales, slider slot tracks, and printed knob scales - "
		"a complete evenly spaced ring/arc of identical dots, dashes or ticks, or "
		"a thin printed arc line with a fixed tick, drawn flat on the panel) stay "
		"exactly as they are; remove only their numbers. Do not invent, complete "
		"or add any dots, dashes, tick rings, scales or outlines around controls "
		"that do not already have a printed scale in the original. Do not "
		"flatten, merge or redesign panel areas, and do not leave ghost outlines "
		"of removed controls. Preserve the exact layout, colors, gradients, "
		"textures and dimensions of the original panel.");
	// Match the SOURCE variation's actual created size, not the current preset
	// (which may be a different orientation). The PNG's real pixel size is the
	// ground truth: the stored width/height are the REQUESTED dims, which can
	// differ from what the model returned (nano-banana snaps to its nearest
	// allowed ratio, and legacy variations predate the true-size presets).
	// Fall back to the stored dims, then to the active preset, only if the
	// image cannot be decoded.
	int genW = 0;
	int genH = 0;
	{
		QImage dim = QImage::fromData(ref.data(), static_cast<int>(ref.size()));
		if (!dim.isNull()) {
			genW = dim.width();
			genH = dim.height();
		}
	}
	if (genW <= 0 || genH <= 0) {
		genW = var->width;
		genH = var->height;
	}
	if (genW <= 0 || genH <= 0) {
		genW = static_cast<int>(designerPage_->SelectedRatioW());
		genH = static_cast<int>(designerPage_->SelectedRatioH());
	}
	const String genQuality =
		designerPage_ ? String(designerPage_->QualityId().toStdString()) : String();

	designerPage_->Preview()->StartLoading(genW, genH);
	SetStatus("Extracting background...");
	QApplication::processEvents();

	auto fut = std::async(std::launch::async,
						  [this, genPrompt, model, genW, genH, genQuality,
						   ref]() {
							  ai::GenerationRequest req;
							  req.prompt = genPrompt;
							  req.model = model;
							  req.transparent = true;
							  req.referencePng = ref;
							  req.width = genW;
							  req.height = genH;
							  req.quality = genQuality;
							  return pipeline_->GenerateUi(req);
						  });
	while (fut.wait_for(std::chrono::seconds(0)) !=
		   std::future_status::ready) {
		QApplication::processEvents(QEventLoop::AllEvents, 50);
		QThread::msleep(16);
	}
	auto res = fut.get();
	designerPage_->Preview()->StopLoading();
	if (!res) {
		SetStatus("Background extraction failed: " +
				  QString::fromStdString(res.Error().Message().Std()));
		return;
	}
	assetsPage_->AddBackground(res.Value().pngBytes);
	assetsPage_->SaveBackground(res.Value().pngBytes);
	assetsPage_->RefreshBackgrounds();
	// Show the freshly extracted background in the center preview (without
	// adding it to the variations carousel).
	designerPage_->Preview()->SetImage(res.Value().pngBytes);
	SetStatus("Background added to Assets > UI Backgrounds");
}

void MainWindow::OnExtractElements(int row) {
	if (!providerPage_ || !providerPage_->Connected()) {
		SetStatus("Fal.ai key not connected - connect on the AI Provider page to extract");
		return;
	}
	// Check that the currently selected model is an edit model.
	const QString selectedModel = designerPage_ ? designerPage_->ModelId() : QString();
	if (!selectedModel.contains("/edit", Qt::CaseInsensitive)) {
		QMessageBox msgBox(this);
		msgBox.setWindowTitle("Edit Model Required");
		msgBox.setText("Please Choose one of Edit Models in Model Picker");
		msgBox.setIcon(QMessageBox::Information);
		msgBox.setStandardButtons(QMessageBox::Ok);
		msgBox.exec();
		return;
	}

	const ai::Variation* var = session_->VariationAt(row);
	if (!var) return;

	// Same model-family restriction as background extraction: only the
	// matching family can reproduce the variation's exact size.
	const bool varNano = var->model.StartsWith("google/nano-banana-3") ||
						 DesignerPage::IsNanoRatioPreset(var->ratioPreset);
	if (varNano != designerPage_->IsNanoModel()) {
		QMessageBox msgBox(this);
		msgBox.setWindowTitle("Matching Model Required");
		msgBox.setText(varNano
						   ? QStringLiteral("This variation was generated with Nano Banana 3, which only produces fixed sizes. To extract its UI elements at the exact same size, please select 'nano-banana-3 (edit)' in the Model Picker.")
						   : QStringLiteral("This variation was not generated with Nano Banana 3, so a Nano Banana model cannot reproduce its exact size. Please select a non-Nano edit model in the Model Picker."));
		msgBox.setIcon(QMessageBox::Information);
		msgBox.setStandardButtons(QMessageBox::Ok);
		msgBox.exec();
		return;
	}

	// UI elements need true transparent output; only gpt-image-2 and
	// nano-banana-3 edit endpoints support it (Flux has no such parameter).
	const bool supportsTransparent =
		selectedModel.startsWith("openai/gpt-image-2") ||
		selectedModel.startsWith("google/nano-banana-3");
	if (!supportsTransparent) {
		QMessageBox msgBox(this);
		msgBox.setWindowTitle("Transparent Output Required");
		msgBox.setText("Extract UI Elements needs a model with transparent PNG output. Please select 'gpt-image-2 (edit)' or 'nano-banana-3 (edit)' in the Model Picker.");
		msgBox.setIcon(QMessageBox::Information);
		msgBox.setStandardButtons(QMessageBox::Ok);
		msgBox.exec();
		return;
	}

	// 8-second throttle between extractions.
	const auto now = std::chrono::steady_clock::now();
	if (lastElementsTime_ != std::chrono::steady_clock::time_point{} &&
		std::chrono::duration_cast<std::chrono::milliseconds>(now -
														   lastElementsTime_)
				.count() < 8000) {
		SetStatus("Please wait a few seconds before extracting another set of UI elements");
		return;
	}
	lastElementsTime_ = now;

	const std::vector<u8> ref = VariationImage(var->id);
	if (ref.empty()) {
		SetStatus("That variation has no image to extract from");
		return;
	}

	const String model = String(selectedModel.toStdString());
	// Mirror of the background prompt: keep only the functional elements,
	// cut out in place onto transparency (printed panel markings stay on the
	// background layer, value arcs stay with the elements).
	const String genPrompt = String(
		"Cut out only the functional UI elements from this plugin panel and "
		"place them on a fully transparent background (true alpha channel - "
		"not white, black, checkerboard or any painted background). Keep "
		"every element exactly as it is, in the same position, size, "
		"orientation and appearance as in the original - do not move, "
		"resize, rotate, redraw or reinterpret anything - so this layer "
		"aligns pixel-perfectly over the original panel. Keep only the "
		"interactive controls and everything that shows their current "
		"state: all knobs and dials with their caps, pointers and colored "
		"value/indicator arcs, all fader and slider handles, all buttons, "
		"switches and toggles, all lit LEDs and indicator lights, all meter "
		"faces, needles and level fills, and all dynamic display graphics "
		"such as EQ curves, waveforms and spectrum displays. Remove "
		"everything else completely: the entire panel background with all "
		"plates, bars, frames, sections, recesses, slots, tracks, printed "
		"scales, tick marks, screws, decorative lines and cast shadows. "
		"Remove all text, numbers, labels, titles, logos and icons wherever "
		"they appear, including printed scale numbers, displayed values and "
		"text on buttons. Do not add any new elements, markings or "
		"outlines, and do not leave ghost outlines of removed parts. "
		"Preserve each element's exact colors, shading and highlights. The "
		"result must contain only the functional elements, floating on "
		"transparency, in their original positions.");
	// Match the SOURCE variation's actual created size (same rule as
	// background extraction): actual PNG pixels first, then stored dims,
	// then the active preset only as a last resort.
	int genW = 0;
	int genH = 0;
	{
		QImage dim = QImage::fromData(ref.data(), static_cast<int>(ref.size()));
		if (!dim.isNull()) {
			genW = dim.width();
			genH = dim.height();
		}
	}
	if (genW <= 0 || genH <= 0) {
		genW = var->width;
		genH = var->height;
	}
	if (genW <= 0 || genH <= 0) {
		genW = static_cast<int>(designerPage_->SelectedRatioW());
		genH = static_cast<int>(designerPage_->SelectedRatioH());
	}
	const String genQuality =
		designerPage_ ? String(designerPage_->QualityId().toStdString()) : String();

	designerPage_->Preview()->StartLoading(genW, genH);
	SetStatus("Extracting UI elements...");
	QApplication::processEvents();

	auto fut = std::async(std::launch::async,
						  [this, genPrompt, model, genW, genH, genQuality,
						   ref]() {
							  ai::GenerationRequest req;
							  req.prompt = genPrompt;
							  req.model = model;
							  req.transparent = true;
							  req.transparentBackground = true;
							  req.referencePng = ref;
							  req.width = genW;
							  req.height = genH;
							  req.quality = genQuality;
							  return pipeline_->GenerateUi(req);
						  });
	while (fut.wait_for(std::chrono::seconds(0)) !=
		   std::future_status::ready) {
		QApplication::processEvents(QEventLoop::AllEvents, 50);
		QThread::msleep(16);
	}
	auto res = fut.get();
	designerPage_->Preview()->StopLoading();
	if (!res) {
		SetStatus("UI elements extraction failed: " +
				  QString::fromStdString(res.Error().Message().Std()));
		return;
	}
	assetsPage_->AddElements(res.Value().pngBytes);
	assetsPage_->SaveElements(res.Value().pngBytes);
	assetsPage_->RefreshElements();
	// Show the freshly extracted elements in the center preview (without
	// adding them to the variations carousel).
	designerPage_->Preview()->SetImage(res.Value().pngBytes);
	SetStatus("UI Elements added to Assets > UI Elements");
}

void MainWindow::RebuildVariationList(bool selectNewest) {
	if (!designerPage_) return;
	// Build the strip cards from the session (newest leftmost); the Designer
	// page owns the strip widgets and only renders the cards it is given.
	std::vector<DesignerPage::VariationCard> cards;
	const usize n = session_->NumVariations();
	for (usize i = n; i-- > 0;) {
		if (loadProgress_)
			UpdateLoading(QStringLiteral("Building variation thumbnails..."),
						  static_cast<int>(n - i), static_cast<int>(n));
		const ai::Variation* var = session_->VariationAt(i);
		if (!var) continue;

		// Prefer the size the user actually requested for this generation; for
		// legacy variations that predate stored dimensions, recover the real
		// pixel size from the PNG itself (not the decomposer's panel size, which
		// can differ from the generated image).
		f32 vw = var->width > 0 ? static_cast<f32>(var->width) : 0.0f;
		f32 vh = var->height > 0 ? static_cast<f32>(var->height) : 0.0f;
		const std::vector<u8>& img = VariationImage(var->id);
		// Skip blank variations (e.g. created by the offline stub provider
		// before a key was connected): no decodable image, no card.
		if (img.empty() ||
			QImage::fromData(img.data(), static_cast<int>(img.size())).isNull())
			continue;
		if (vw <= 0.0f || vh <= 0.0f) {
			QImage dim = QImage::fromData(img.data(),
										  static_cast<int>(img.size()));
			if (!dim.isNull()) {
				vw = static_cast<f32>(dim.width());
				vh = static_cast<f32>(dim.height());
			}
		}
		if (vw <= 0.0f || vh <= 0.0f) {
			vw = var->tree.root.w;
			vh = var->tree.root.h;
		}
		if (vw <= 0.0f || vh <= 0.0f) {
			vw = designerPage_->SelectedRatioW();
			vh = designerPage_->SelectedRatioH();
		}
		// Title = "<Project>-<id>.<ext>" (same naming as the exported files).
		QString proj = Qs(controller_.GetProject().description.name).trimmed();
		if (proj.isEmpty()) proj = QStringLiteral("Untitled");
		proj.replace(QRegularExpression(QStringLiteral("[^A-Za-z0-9._-]+")),
					 QStringLiteral("_"));
		std::string ext = "png";
		const auto& b = img;
		if (b.size() >= 3 && b[0] == 0xFF && b[1] == 0xD8 && b[2] == 0xFF)
			ext = "jpg";
		const QString caption = QStringLiteral("%1-%2.%3")
									.arg(proj)
									.arg(var->id)
									.arg(QString::fromStdString(ext));
		DesignerPage::VariationCard card;
		card.caption = caption;
		card.tip = Qs(var->prompt);
		card.row = static_cast<int>(i);
		card.image = img;
		card.vw = vw;
		card.vh = vh;
		cards.push_back(std::move(card));
	}
	designerPage_->RebuildVariationList(cards, selectNewest);
}


void MainWindow::OnSettingsChanged() {
	if (!setupPage_ || setupPage_->Loading()) return;
	auto& desc = controller_.GetProject().description;
	desc.name = String(setupPage_->Name().toStdString());
	desc.vendor = String(setupPage_->Vendor().toStdString());
	desc.version = String(setupPage_->Version().toStdString());
	desc.bundleId = String(setupPage_->BundleId().toStdString());
	desc.uniqueId = String(setupPage_->UniqueId().toStdString());
	desc.pluginDescription = String(setupPage_->Description().toStdString());
	desc.copyright = String(setupPage_->Copyright().toStdString());
	desc.website = String(setupPage_->Website().toStdString());
	desc.email = String(setupPage_->Email().toStdString());
	desc.manufacturerCode = String(setupPage_->ManufacturerCode().toStdString());
	desc.auExportPrefix = String(setupPage_->AuExportPrefix().toStdString());
	desc.lv2Uri = String(setupPage_->Lv2Uri().toStdString());
	desc.auSubtype = String(setupPage_->AuSubtype().toStdString());
	desc.clapFeatures = String(setupPage_->ClapFeatures().toStdString());
	desc.teamId = String(setupPage_->TeamId().toStdString());
	desc.minMacOs = String(setupPage_->MinMacOs().toStdString());
	desc.minWindows = String(setupPage_->MinWindows().toStdString());
	if (setupPage_) {
		auto& build = controller_.GetProject().build;
		const String newFolder =
			String(setupPage_->ProjectFolder().toStdString());
		if (newFolder != build.projectFolder) {
			build.projectFolder = newFolder;
			build.activeIde = String(); // new folder: no IDE attached yet
			RefreshProjectIdeLabel();
			ReloadAssetsFromDisk();
		}
	}
	if (setupPage_)
		controller_.GetProject().build.buildType =
			String(setupPage_->BuildType().toStdString());
	if (setupPage_)
		controller_.GetProject().build.vst3SdkDir =
			String(setupPage_->Vst3SdkDir().toStdString());
	if (setupPage_)
		controller_.GetProject().build.aaxSdkDir =
			String(setupPage_->AaxSdkDir().toStdString());
	if (setupPage_)
		controller_.GetProject().build.clapSdkDir =
			String(setupPage_->ClapSdkDir().toStdString());
	if (setupPage_)
		controller_.GetProject().build.auSdkDir =
			String(setupPage_->AuSdkDir().toStdString());
	if (setupPage_) desc.aaxManufacturerId = static_cast<u32>(setupPage_->AaxManufacturerId());
	if (setupPage_) desc.aaxProductId = static_cast<u32>(setupPage_->AaxProductId());
	if (setupPage_) desc.latencySamples = static_cast<u32>(setupPage_->LatencySamples());
	if (setupPage_) desc.tailSamples = static_cast<u32>(setupPage_->TailSamples());
	if (setupPage_) desc.supportsPresets = setupPage_->SupportsPresets();
	if (setupPage_) desc.channelLayout = String(setupPage_->ChannelLayout().toStdString());
	if (setupPage_) desc.auMainType = String(setupPage_->AuMainType().toStdString());
	desc.vst3Category = String(setupPage_->Vst3Categories().join(",").toStdString());
	desc.aaxCategory = String(setupPage_->AaxCategories().join(",").toStdString());
	if (setupPage_) desc.numInputs = static_cast<u32>(setupPage_->NumInputs());
	if (setupPage_) desc.numOutputs = static_cast<u32>(setupPage_->NumOutputs());
	if (setupPage_) desc.isSynth = setupPage_->IsSynth();
	if (setupPage_) desc.midiInputs = static_cast<u32>(setupPage_->MidiInputs());
	if (setupPage_) desc.midiOutputs = static_cast<u32>(setupPage_->MidiOutputs());
	desc.midiInput = setupPage_->MidiInput() || setupPage_->MidiInputs() > 0;
	desc.midiOutput = setupPage_->MidiOutput() || setupPage_->MidiOutputs() > 0;

	plugin::PluginFormat f = plugin::PluginFormat::None;
	if (setupPage_->FmtVst3()) f = f | plugin::PluginFormat::Vst3;
	if (setupPage_->FmtAu()) f = f | plugin::PluginFormat::AudioUnit;
	if (setupPage_->FmtAax()) f = f | plugin::PluginFormat::Aax;
	if (setupPage_->FmtClap()) f = f | plugin::PluginFormat::Clap;
	if (setupPage_->FmtStandalone())
		f = f | plugin::PluginFormat::Standalone;
	desc.formats = f;

	// Keep the Identity "Formats" summary label in sync with the checkboxes.
	setupPage_->SetFormatsSummary(desc);

	// The library file is keyed by project name; retarget it and re-save so the
	// history stays with the project after a rename.
	UpdateSessionPath();
	SaveSession();

	// Auto-save the project file when one already exists; otherwise keep the
	// in-memory project dirty so the next explicit Save writes it out.
	if (!projectPath_.Empty()) {
		if (controller_.SaveProject(projectPath_)) {
			projectDirty_ = false;
			if (appMenuBar_) appMenuBar_->AddRecentProject(projectPath_);
		} else {
			projectDirty_ = true;
		}
	} else {
		projectDirty_ = true;
	}
	UpdateWindowTitle();
	setupPage_->RefreshValidation(desc);
}

void MainWindow::OnExport() {
	// Validate the effective identity (unset AAX ids / AU subtype are
	// auto-derived by ExportBundle, so they must not block the export).
	plugin::PluginDescription effective =
		controller_.GetProject().description;
	plugin::EnsureDerivedIds(effective);
	const plugin::ExportReport report =
		plugin::ValidateExport(effective);
	if (!report.IsOk()) {
		QStringList lines;
		for (plugin::ExportIssue issue : report.issues)
			lines << QString::fromUtf8(plugin::ToString(issue));
		SetStatus("Cannot export - " + lines.join(", "));
		setupPage_->RefreshValidation(controller_.GetProject().description);
		return;
	}

	// Let the user choose where the export bundle goes (a persistent folder,
	// not a temp dir that vanishes on reboot). The bundle lands in a
	// <chosen>/<PluginName> subfolder so re-exporting never clobbers
	// unrelated files in the chosen folder.
	const String pf = controller_.GetProject().build.projectFolder;
	const QString defaultDir = !pf.Empty()
								   ? Qs(pf)
								   : (!projectPath_.Empty()
										  ? Qs(projectPath_.Parent())
										  : QString());
	const QString chosen = QFileDialog::getExistingDirectory(
		this, "Choose Export Folder", defaultDir);
	if (chosen.isEmpty()) return; // cancelled
	const QString pluginName =
		Qs(controller_.GetProject().description.name).trimmed();
	const std::string folderName = pluginName.isEmpty()
									   ? std::string("Plugin")
									   : pluginName.toStdString();
	const Path work = Path(chosen.toStdString()).Child(String(folderName));
	File::RemoveAll(work);
	File::CreateDirectories(work);

	if (controller_.EnsureStarterParameter()) projectDirty_ = true;

	ExportRequest req;
	req.project = controller_.GetProject();
	req.aeu = controller_.GetAeu();
	req.outputDir = work;
	if (const ExporterPage::IdeChoice* sel = exporterPage_->SelectedIde())
		req.ideId = String(sel->id.toStdString());
	req.clapIncludeDir = FindClapIncludeDir();
	req.uiGenerationDir = UiGenerationRoot();
	req.sliceToolPath = FindSliceToolPath();
	auto manifest = ExportBundle::Export(req);
	if (!manifest) {
		SetStatus("Export failed: " + Qs(manifest.Error().Message()));
		return;
	}
	if (!manifest.Value().backedUpFiles.empty()) {
		QStringList names;
		for (const Path& bak : manifest.Value().backedUpFiles)
			names << Qs(bak.Filename());
		QMessageBox::information(
			this, QStringLiteral("Export complete"),
			QStringLiteral("Exported build skeleton to %1.\n\n"
						   "%2 file(s) had hand-fixes and were backed up to "
						   ".pre-export.bak before being overwritten:\n%3\n\n"
						   "Review the backups and re-apply any fixes you want "
						   "to keep.")
				.arg(Qs(work.ToString()))
				.arg(manifest.Value().backedUpFiles.size())
				.arg(names.join("\n")));
	} else {
		SetStatus("Exported build skeleton to " + Qs(work.ToString()));
	}
}

void MainWindow::SetStatus(const QString& text) {
	statusBar()->showMessage(text);
}

bool MainWindow::eventFilter(QObject* watched, QEvent* event) {
	// Designer-page widgets install the DesignerPage as their filter now;
	// nothing installs MainWindow, so just defer to the base class.
	return QMainWindow::eventFilter(watched, event);
}

void MainWindow::resizeEvent(QResizeEvent* event) {
	QMainWindow::resizeEvent(event);
	if (designerPage_) designerPage_->PositionAttachPreview();
}

} // namespace ae::designer

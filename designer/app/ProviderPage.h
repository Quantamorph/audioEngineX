// audioEngine Designer - AI Provider page (BYOK Fal.ai connection form).
//
// Owns the API-key / base-URL fields and the connection status line. The
// connect/test actions stay in MainWindow (they rebuild the generation
// pipeline and session); this page only reports the entered credentials
// and reflects connection state.

#pragma once

#include <QWidget>

class QLineEdit;
class QLabel;

namespace ae::designer {

class ProviderPage final : public QWidget {
	Q_OBJECT

public:
	explicit ProviderPage(QWidget* parent = nullptr);

	// Entered credentials (the API key is never persisted anywhere).
	[[nodiscard]] QString ApiKey() const;
	[[nodiscard]] QString BaseUrl() const;

	// Connection state: SetConnected also refreshes the status text.
	[[nodiscard]] bool Connected() const { return connected_; }
	void SetConnected(bool connected);
	void RefreshStatus(); // status text from the connected flag

	// Transient status feedback (validation / credential-test results).
	void ShowError(const QString& text); // red status line
	void ShowOk(const QString& text);    // green status line

signals:
	void connectRequested();
	void testRequested();

private:
	QLineEdit* apiKeyEdit_ = nullptr;
	QLineEdit* baseUrlEdit_ = nullptr;
	QLabel* statusLabel_ = nullptr;
	bool connected_ = false;
};

} // namespace ae::designer

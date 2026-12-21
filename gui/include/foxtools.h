// SPDX-License-Identifier: LicenseRef-AGPL-3.0-only-OpenSSL
// Fox Remote fuer Windows: Werkzeuge rund um die PS5 – Payloads fuer „PS5 ohne PSN“,
// Verbindungstest fuer unterwegs und App-Update ueber GitHub (Design by Mr.Fox)

#ifndef FOXTOOLS_H
#define FOXTOOLS_H

#include <QObject>
#include <QString>
#include <QStringList>
#include <QMutex>

#include <atomic>
#include <functional>

class FoxTools : public QObject
{
	Q_OBJECT
	Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)
	Q_PROPERTY(QString log READ log NOTIFY logChanged)
	Q_PROPERTY(QString version READ version CONSTANT)
	Q_PROPERTY(int build READ build CONSTANT)
	Q_PROPERTY(QString chiakiVersion READ chiakiVersion CONSTANT)
	Q_PROPERTY(QString savedHost READ savedHost NOTIFY savedChanged)
	Q_PROPERTY(int savedLoaderPort READ savedLoaderPort NOTIFY savedChanged)
	Q_PROPERTY(int savedFtpPort READ savedFtpPort NOTIFY savedChanged)
	Q_PROPERTY(bool updateBusy READ updateBusy NOTIFY updateBusyChanged)

	public:
		explicit FoxTools(QObject *parent = nullptr);
		~FoxTools() override;

		/** Die eine Instanz; wird nie geloescht, damit laufende Hintergrund-Aufgaben sicher enden */
		static FoxTools *instance();

		bool busy() const { return busy_flag; }
		QString log() const;
		QString version() const;
		int build() const;
		QString chiakiVersion() const;
		QString savedHost() const;
		int savedLoaderPort() const;
		int savedFtpPort() const;
		bool updateBusy() const { return update_busy; }

		/** Merkt sich IP und Ports der PS5 fuers naechste Mal */
		Q_INVOKABLE void saveConsole(const QString &host, int loaderPort, int ftpPort);
		/** Status-Ampel: Payload-Loader, FTP-Server und websrv; Ergebnis per statusChecked() */
		Q_INVOKABLE void checkStatus(const QString &host, int loaderPort, int ftpPort);
		/** Startet ftpsrv ueber den Payload-Loader, falls kein FTP-Server laeuft */
		Q_INVOKABLE void startFtp(const QString &host, int loaderPort, int ftpPort);
		/** Startet websrv ueber den Payload-Loader, falls er nicht schon laeuft */
		Q_INVOKABLE void startWebsrv(const QString &host, int loaderPort);
		/** „OffAct“ oder „LinkDev“ auf den Fernseher bringen (laden, per FTP kopieren, per websrv starten) */
		Q_INVOKABLE void startHomebrew(const QString &name, const QString &host, int loaderPort, int ftpPort);
		/** rp-get-pin senden und Kopplungs-Code und Konto-ID aus der Ausgabe lesen */
		Q_INVOKABLE void getPin(const QString &host, int loaderPort);
		Q_INVOKABLE void stopPin();
		/** Fragt die PS5 wie die Konsolensuche: an, Ruhemodus oder keine Antwort */
		Q_INVOKABLE void pingConsole(const QString &host);
		Q_INVOKABLE void clearLog();
		Q_INVOKABLE void addLog(const QString &line);
		Q_INVOKABLE void openUrl(const QString &url);
		/** Sucht auf GitHub nach einer neueren Version */
		Q_INVOKABLE void checkUpdate(bool quiet);
		/** Laedt den Installer und startet ihn; Fox Remote beendet sich dafuer */
		Q_INVOKABLE void installUpdate(const QString &url);

	signals:
		void busyChanged();
		void logChanged();
		void savedChanged();
		void updateBusyChanged();
		void failed(const QString &message);
		/** Ports, die offen sind (0 = laeuft nicht) */
		void statusChecked(int loaderPort, int ftpPort, bool websrv);
		void serviceStarted(bool ftp);
		void homebrewStarted(const QString &name);
		void pinReceived(const QString &host, const QString &pin, const QString &accountId);
		void pinMissing();
		/** state: "ready", "standby" oder "none" */
		void pingResult(const QString &host, const QString &state);
		void updateAvailable(int build, const QString &notes, const QString &url);
		void updateNotAvailable(bool quiet);
		void updateFailed(const QString &message, bool quiet);
		void updateProgress(int percent);

	private:
		void runTask(std::function<void()> task);
		void setBusy(bool value);
		void appendLog(const QString &line);
		void post(std::function<void()> fn);

		bool busy_flag = false;
		bool update_busy = false;
		mutable QMutex log_mutex;
		QStringList log_lines;
		std::atomic<bool> pin_stop{false};
};

#endif // FOXTOOLS_H

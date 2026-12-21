// SPDX-License-Identifier: LicenseRef-AGPL-3.0-only-OpenSSL
// Fox Remote fuer Windows: Werkzeuge rund um die PS5 (Design by Mr.Fox)
//
// Die Payloads laedt Fox Remote zur Laufzeit direkt von den GitHub-Releases ihrer Entwickler:
// rp-get-pin von idlesauce, websrv, ftpsrv, OffAct und LinkDev von ps5-payload-dev.

// Vor allen anderen Headern, sonst stoert sich winsock2.h an windows.h
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <winsock2.h>
#else
#include <sys/socket.h>
#endif

#include "foxtools.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QDesktopServices>
#include <QDir>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QFile>
#include <QFileInfo>
#include <QHostAddress>
#include <QHostInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMetaObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QPointer>
#include <QProcess>
#include <QRegularExpression>
#include <QSet>
#include <QSettings>
#include <QStandardPaths>
#include <QTcpSocket>
#include <QThread>
#include <QThreadPool>
#include <QTime>
#include <QTimer>
#include <QUdpSocket>
#include <QUrl>

#include <zlib.h>

#include <algorithm>
#include <exception>

#ifndef FOX_BUILD
#define FOX_BUILD 0
#endif

#define FOX_REPO "Djlover007/Fox-Remote-Windows"

namespace
{

/** Fehler mit einer Meldung, die man so anzeigen kann */
struct FoxError
{
	QString message;
};

[[noreturn]] void fail(const QString &message)
{
	throw FoxError{message};
}

struct PayloadSource
{
	QString title;
	QString url;
	QString file;
};

/** Erzeugt den Kopplungs-Code ohne PSN und gibt Code und Konto-ID aus (idlesauce) */
const PayloadSource GET_PIN{QStringLiteral("rp-get-pin"),
	QStringLiteral("https://github.com/idlesauce/ps5-remoteplay-get-pin/releases/latest/download/rp-get-pin.elf"),
	QStringLiteral("rp-get-pin.elf")};
/** Webserver, der Homebrew wie OffAct und LinkDev auf dem Fernseher startet (ps5-payload-dev, GPLv3) */
const PayloadSource WEBSRV{QStringLiteral("websrv"),
	QStringLiteral("https://github.com/ps5-payload-dev/websrv/releases/latest/download/websrv-ps5.elf"),
	QStringLiteral("websrv-ps5.elf")};
/** Aktiviert ein PS5-Konto offline, mit einer selbst erzeugten Konto-ID (ps5-payload-dev, GPLv3) */
const PayloadSource OFFACT{QStringLiteral("OffAct"),
	QStringLiteral("https://github.com/ps5-payload-dev/offact/releases/latest/download/OffAct.zip"),
	QStringLiteral("OffAct.zip")};
/** Zeigt Kopplungs-Code und Konto-ID auf dem Fernseher (ps5-payload-dev, GPLv3) */
const PayloadSource LINKDEV{QStringLiteral("LinkDev"),
	QStringLiteral("https://github.com/ps5-payload-dev/linkdev/releases/latest/download/LinkDev.zip"),
	QStringLiteral("LinkDev.zip")};
/** FTP-Server fuer die PS5, falls etaHEN keinen laufen hat (ps5-payload-dev, GPLv3), Port 2121 */
const PayloadSource FTPSRV{QStringLiteral("ftpsrv"),
	QStringLiteral("https://github.com/ps5-payload-dev/ftpsrv/releases/latest/download/ftpsrv-ps5.elf"),
	QStringLiteral("ftpsrv-ps5.elf")};

constexpr int FTPSRV_PORT = 2121;
constexpr int DEFAULT_LOADER_PORT = 9021;
constexpr int DEFAULT_FTP_PORT = 1337;
constexpr int WEBSRV_PORT = 8080;
/** etaHEN: 1337, ftpsrv: 2121 */
const QList<int> FTP_PORTS{1337, 2121};
/** elfldr und etaHEN: 9021, manche etaHEN-Versionen: 9027 */
const QList<int> LOADER_PORTS{9021, 9027};
/** Nach so langer Zeit wird die gespeicherte Datei neu von GitHub geholt */
constexpr qint64 MAX_AGE_MS = 3LL * 24 * 60 * 60 * 1000;
/** So lange wartet Fox Remote auf Code und Konto-ID von rp-get-pin */
constexpr qint64 PIN_WAIT_MS = 25000;
/** rp-get-pin wartet 120 s auf das Koppeln, danach kommt sein Ergebnis */
constexpr qint64 PAYLOAD_RUN_MS = 150000;
constexpr int MAX_LOG_LINES = 200;

using LogFn = std::function<void(const QString &)>;

/** Eigene Threads fuer Fox Remote, damit lange Aufgaben (z. B. rp-get-pin) chiaki-ng nicht ausbremsen */
QThreadPool *foxPool()
{
	static QThreadPool *pool = []() {
		auto *p = new QThreadPool();
		p->setMaxThreadCount(4);
		return p;
	}();
	return pool;
}

QString sizeText(qint64 bytes)
{
	if(bytes >= 1024 * 1024)
		return QString::asprintf("%.1f MB", bytes / 1048576.0);
	return QStringLiteral("%1 KB").arg((bytes + 1023) / 1024);
}

QString portList(const QList<int> &ports)
{
	QStringList s;
	for(int p : ports)
		s << QString::number(p);
	return s.join(QStringLiteral(", "));
}

QList<int> withDefaults(int first, const QList<int> &defaults)
{
	QList<int> ports{first};
	for(int p : defaults)
		if(!ports.contains(p))
			ports << p;
	return ports;
}

/** HTTPS-Abruf (mit Weiterleitungen) im aktuellen Thread; leer bei Fehler */
QByteArray httpsGet(const QString &url, int timeout_ms, QString *error, int *status,
	const QByteArray &accept = QByteArrayLiteral("*/*"),
	const std::function<void(qint64, qint64)> &progress = {})
{
	QNetworkAccessManager nam;
	QNetworkRequest req{QUrl(url)};
	req.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("FoxRemote-Windows"));
	req.setRawHeader("Accept", accept);
	req.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
	req.setTransferTimeout(timeout_ms);
	QNetworkReply *reply = nam.get(req);
	QEventLoop loop;
	QObject::connect(reply, &QNetworkReply::finished, &loop, &QEventLoop::quit);
	if(progress)
		QObject::connect(reply, &QNetworkReply::downloadProgress, &loop, [&progress](qint64 received, qint64 total) {
			progress(received, total);
		});
	if(!reply->isFinished())
		loop.exec();
	if(status)
		*status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
	QByteArray data;
	if(reply->error() == QNetworkReply::NoError)
		data = reply->readAll();
	else if(error)
		*error = reply->errorString();
	delete reply;
	return data;
}

QString payloadDir()
{
	QString dir = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation) + QStringLiteral("/payloads");
	QDir().mkpath(dir);
	return dir;
}

/**
 * Gibt den Inhalt des Payloads zurueck: frisch von GitHub, oder den gespeicherten, wenn er noch
 * neu genug ist oder der Download nicht klappt.
 */
QByteArray fetchPayload(const PayloadSource &src, const LogFn &log)
{
	const QString path = payloadDir() + QLatin1Char('/') + src.file;
	const QFileInfo info(path);
	if(info.size() > 0 && info.lastModified().msecsTo(QDateTime::currentDateTime()) < MAX_AGE_MS)
	{
		QFile f(path);
		if(f.open(QIODevice::ReadOnly))
		{
			log(QStringLiteral("%1: gespeicherte Version (%2)").arg(src.title, sizeText(info.size())));
			return f.readAll();
		}
	}
	log(QStringLiteral("%1: wird von GitHub geladen …").arg(src.title));
	QString error;
	int status = 0;
	QByteArray data = httpsGet(src.url, 90000, &error, &status, QByteArrayLiteral("application/octet-stream"));
	if(status == 200 && data.size() >= 1024)
	{
		QFile out(path);
		if(out.open(QIODevice::WriteOnly | QIODevice::Truncate))
			out.write(data);
		log(QStringLiteral("%1: geladen (%2)").arg(src.title, sizeText(data.size())));
		return data;
	}
	const QString why = !error.isEmpty() ? error
		: (status && status != 200 ? QStringLiteral("HTTP %1").arg(status) : QStringLiteral("Datei zu klein"));
	if(info.size() > 0)
	{
		QFile f(path);
		if(f.open(QIODevice::ReadOnly))
		{
			log(QStringLiteral("%1: Download ging nicht (%2), nehme die gespeicherte Version").arg(src.title, why));
			return f.readAll();
		}
	}
	fail(QStringLiteral("%1 konnte nicht geladen werden (%2). Hat der PC Internet?").arg(src.title, why));
}

bool isOpen(const QString &host, int port, int timeout_ms)
{
	QTcpSocket s;
	s.connectToHost(host, static_cast<quint16>(port));
	const bool ok = s.waitForConnected(timeout_ms);
	s.abort();
	return ok;
}

/** Schreibseite schliessen: so weiss der Loader, dass der Payload komplett ist */
void halfClose(QTcpSocket &s)
{
	s.flush();
	const qintptr fd = s.socketDescriptor();
	if(fd == -1)
		return;
#ifdef _WIN32
	::shutdown(static_cast<SOCKET>(fd), SD_SEND);
#else
	::shutdown(static_cast<int>(fd), SHUT_WR);
#endif
}

void writeAll(QTcpSocket &s, const QByteArray &data, const QString &what)
{
	qint64 written = 0;
	while(written < data.size())
	{
		const qint64 n = s.write(data.constData() + written, data.size() - written);
		if(n < 0)
			fail(QStringLiteral("%1 abgebrochen: %2").arg(what, s.errorString()));
		written += n;
		while(s.bytesToWrite() > 0)
			if(!s.waitForBytesWritten(20000))
				fail(QStringLiteral("%1 abgebrochen: %2").arg(what, s.errorString()));
	}
}

/**
 * Schickt einen Payload an den ELF-Loader der PS5. Mit [on_line] wird danach die Ausgabe des
 * Payloads zeilenweise gelesen, bis die PS5 die Verbindung schliesst, [should_stop] true sagt oder
 * [max_ms] vorbei sind.
 */
void sendPayload(const QString &host, int port, const QByteArray &data, qint64 max_ms = 0,
	const std::function<bool()> &should_stop = {}, const LogFn &on_line = {})
{
	QTcpSocket s;
	s.connectToHost(host, static_cast<quint16>(port));
	if(!s.waitForConnected(5000))
		fail(QStringLiteral("Keine Verbindung zu %1:%2. Läuft der Payload-Loader (elfldr oder etaHEN) auf der PS5, "
			"und sind PC und PS5 im selben Netz?").arg(host).arg(port));
	writeAll(s, data, QStringLiteral("Senden an die PS5"));
	halfClose(s);
	if(!on_line)
	{
		// Kurz warten, damit der Loader alles abholt, bevor die Verbindung zugeht
		QThread::msleep(1500);
		s.abort();
		return;
	}
	QByteArray line;
	auto flush = [&]() {
		const QString text = QString::fromUtf8(line).trimmed();
		if(!text.isEmpty())
			on_line(text);
		line.clear();
	};
	QElapsedTimer timer;
	timer.start();
	while(timer.elapsed() < max_ms && !(should_stop && should_stop()))
	{
		if(s.bytesAvailable() > 0 || s.waitForReadyRead(500))
		{
			const QByteArray chunk = s.readAll();
			for(char c : chunk)
			{
				if(c == '\n' || c == '\r')
					flush();
				else if(c != '\0')
					line.append(c);
			}
			continue;
		}
		if(s.state() != QAbstractSocket::ConnectedState)
			break;
	}
	flush();
	s.abort();
}

/** Der erste offene Loader-Port: erst [port], dann die ueblichen */
int findLoaderPort(const QString &host, int port)
{
	const QList<int> ports = withDefaults(port, LOADER_PORTS);
	for(int p : ports)
		if(isOpen(host, p, 2500))
			return p;
	fail(QStringLiteral("Kein Payload-Loader auf %1 gefunden (Port %2). Ist die PS5 gejailbreakt und läuft elfldr oder etaHEN?")
		.arg(host, portList(ports)));
}

/** Einfache HTTP-Anfrage ueber einen Socket (websrv kann kein HTTPS); Statuscode oder -1 */
int httpStatus(const QString &host, int port, const QString &path, int timeout_ms)
{
	QTcpSocket s;
	s.connectToHost(host, static_cast<quint16>(port));
	if(!s.waitForConnected(qMin(timeout_ms, 5000)))
		return -1;
	const QByteArray request = "GET " + path.toUtf8() + " HTTP/1.0\r\nHost: " + host.toUtf8() + ':'
		+ QByteArray::number(port) + "\r\nConnection: close\r\n\r\n";
	s.write(request);
	if(!s.waitForBytesWritten(5000))
		return -1;
	QElapsedTimer timer;
	timer.start();
	while(!s.canReadLine())
	{
		const qint64 left = timeout_ms - timer.elapsed();
		if(left <= 0)
			return -1;
		if(!s.waitForReadyRead(static_cast<int>(qMin<qint64>(left, 1000))) && s.state() != QAbstractSocket::ConnectedState)
			break;
	}
	const QList<QByteArray> parts = s.readLine().split(' ');
	s.abort();
	if(parts.size() < 2)
		return -1;
	bool ok = false;
	const int code = parts[1].trimmed().toInt(&ok);
	return ok ? code : -1;
}

/** Startet websrv auf der PS5, falls es nicht schon laeuft */
void ensureWebsrv(const QString &host, int loader_port, const LogFn &log)
{
	if(httpStatus(host, WEBSRV_PORT, QStringLiteral("/version"), 2500) == 200)
	{
		log(QStringLiteral("websrv läuft schon auf der PS5"));
		return;
	}
	const QByteArray elf = fetchPayload(WEBSRV, log);
	const int port = findLoaderPort(host, loader_port);
	log(QStringLiteral("Starte websrv über Port %1 …").arg(port));
	sendPayload(host, port, elf);
	QElapsedTimer timer;
	timer.start();
	while(timer.elapsed() < 25000)
	{
		if(httpStatus(host, WEBSRV_PORT, QStringLiteral("/version"), 2500) == 200)
		{
			log(QStringLiteral("websrv läuft (Port %1)").arg(WEBSRV_PORT));
			return;
		}
		QThread::msleep(1000);
	}
	fail(QStringLiteral("websrv antwortet nicht auf Port %1. Starte die PS5 neu, jailbreake sie wieder und versuch es nochmal.")
		.arg(WEBSRV_PORT));
}

/**
 * Gibt den Port eines laufenden FTP-Servers zurueck; laeuft keiner, startet Fox Remote ftpsrv
 * ueber den Payload-Loader und wartet, bis er auf Port 2121 antwortet.
 */
int ensureFtp(const QString &host, int loader_port, int ftp_port, const LogFn &log)
{
	for(int p : withDefaults(ftp_port, FTP_PORTS))
	{
		if(isOpen(host, p, 2000))
		{
			log(QStringLiteral("FTP-Server läuft (Port %1)").arg(p));
			return p;
		}
	}
	log(QStringLiteral("Kein FTP-Server gefunden, starte ftpsrv …"));
	const QByteArray elf = fetchPayload(FTPSRV, log);
	const int port = findLoaderPort(host, loader_port);
	sendPayload(host, port, elf);
	QElapsedTimer timer;
	timer.start();
	while(timer.elapsed() < 20000)
	{
		if(isOpen(host, FTPSRV_PORT, 1500))
		{
			log(QStringLiteral("ftpsrv läuft (Port %1)").arg(FTPSRV_PORT));
			return FTPSRV_PORT;
		}
		QThread::msleep(1000);
	}
	fail(QStringLiteral("ftpsrv antwortet nicht auf Port %1. Starte die PS5 neu, jailbreake sie wieder und versuch es nochmal.")
		.arg(FTPSRV_PORT));
}

/**
 * Kleiner ZIP-Leser (gespeichert oder Deflate, ohne ZIP64), reicht fuer die Homebrew-Archive.
 * Gibt Pfad und Inhalt jeder Datei zurueck; null-Liste bei kaputtem Archiv.
 */
bool readZip(const QByteArray &zip, QList<QPair<QString, QByteArray>> *files)
{
	const qsizetype size = zip.size();
	auto u16 = [&zip](qsizetype off) -> quint32 {
		return quint32(quint8(zip[off])) | (quint32(quint8(zip[off + 1])) << 8);
	};
	auto u32 = [&u16](qsizetype off) -> quint32 { return u16(off) | (u16(off + 2) << 16); };
	// Ende des Inhaltsverzeichnisses suchen (steht in den letzten 64 KB)
	qsizetype eocd = -1;
	for(qsizetype i = size - 22; i >= 0 && i >= size - 65557; i--)
	{
		if(u32(i) == 0x06054b50)
		{
			eocd = i;
			break;
		}
	}
	if(eocd < 0)
		return false;
	const quint32 count = u16(eocd + 10);
	const qsizetype dir_size = u32(eocd + 12);
	qsizetype p = u32(eocd + 16);
	if(p + dir_size > size)
		return false;
	for(quint32 i = 0; i < count; i++)
	{
		if(p + 46 > size || u32(p) != 0x02014b50)
			return false;
		const quint32 method = u16(p + 10);
		const qsizetype packed = u32(p + 20);
		const qsizetype unpacked = u32(p + 24);
		const qsizetype name_len = u16(p + 28);
		const qsizetype local = u32(p + 42);
		const QString name = QString::fromUtf8(zip.mid(p + 46, name_len));
		p += 46 + name_len + u16(p + 30) + u16(p + 32);
		if(name.endsWith(QLatin1Char('/')))
			continue; // Ordner
		if(local + 30 > size || u32(local) != 0x04034b50)
			return false;
		const qsizetype data = local + 30 + u16(local + 26) + u16(local + 28);
		if(data + packed > size)
			return false;
		QByteArray out;
		if(method == 0)
			out = zip.mid(data, packed);
		else if(method == 8)
		{
			out.resize(unpacked);
			if(unpacked > 0)
			{
				z_stream zs = {};
				if(inflateInit2(&zs, -MAX_WBITS) != Z_OK)
					return false;
				zs.next_in = reinterpret_cast<Bytef *>(const_cast<char *>(zip.constData() + data));
				zs.avail_in = static_cast<uInt>(packed);
				zs.next_out = reinterpret_cast<Bytef *>(out.data());
				zs.avail_out = static_cast<uInt>(unpacked);
				const int result = inflate(&zs, Z_FINISH);
				const uLong written = zs.total_out;
				inflateEnd(&zs);
				if(result != Z_STREAM_END || written != static_cast<uLong>(unpacked))
					return false;
			}
		}
		else
			return false;
		files->append({name, out});
	}
	return true;
}

/** Liest ein Homebrew-ZIP (z. B. OffAct.zip) ein: Pfad im Ordner und Inhalt */
QList<QPair<QString, QByteArray>> unzipHomebrew(const QByteArray &zip_data, const QString &folder)
{
	QList<QPair<QString, QByteArray>> files;
	if(!readZip(zip_data, &files))
		fail(QStringLiteral("Das Archiv von %1 ist kaputt. Lösche den Ordner „payloads“ und versuch es nochmal.").arg(folder));
	for(auto &f : files)
		while(f.first.startsWith(QLatin1Char('/')))
			f.first.remove(0, 1);
	// Manche Archive haben noch einen Ordner mit dem Namen des Programms drumherum
	const QString prefix = folder + QLatin1Char('/');
	if(!files.isEmpty() && std::all_of(files.cbegin(), files.cend(), [&prefix](const auto &f) { return f.first.startsWith(prefix); }))
		for(auto &f : files)
			f.first = f.first.mid(prefix.size());
	files.erase(std::remove_if(files.begin(), files.end(), [](const auto &f) {
		return f.first.isEmpty() || f.first.contains(QStringLiteral(".."));
	}), files.end());
	return files;
}

/** Sehr einfacher FTP-Client (passiv, binaer), reicht fuer etaHEN und ftpsrv */
class FtpClient
{
	public:
		FtpClient(const QString &host, int port) : host(host), port(port) {}
		~FtpClient() { ctrl.abort(); }

		void login()
		{
			ctrl.connectToHost(host, static_cast<quint16>(port));
			if(!ctrl.waitForConnected(6000))
				fail(QStringLiteral("FTP: keine Verbindung zu %1:%2").arg(host).arg(port));
			if(readReply() != 220)
				fail(QStringLiteral("FTP: unerwartete Begrüßung: %1").arg(last));
			int code = command(QStringLiteral("USER anonymous"));
			if(code == 331 || code == 332)
				code = command(QStringLiteral("PASS fox@remote"));
			if(code != 230 && code != 202)
				fail(QStringLiteral("FTP-Anmeldung abgelehnt: %1").arg(last));
			if(command(QStringLiteral("TYPE I")) != 200)
				fail(QStringLiteral("FTP: Binärmodus geht nicht: %1").arg(last));
		}

		int command(const QString &cmd, int timeout_ms = 20000)
		{
			ctrl.write(cmd.toUtf8() + "\r\n");
			if(!ctrl.waitForBytesWritten(10000))
				fail(QStringLiteral("FTP: Senden abgebrochen (%1)").arg(ctrl.errorString()));
			return readReply(timeout_ms);
		}

		/** Liest eine (auch mehrzeilige) Antwort und gibt den dreistelligen Code zurueck */
		int readReply(int timeout_ms = 20000)
		{
			QElapsedTimer timer;
			timer.start();
			QString code;
			while(true)
			{
				while(!ctrl.canReadLine())
				{
					if(timer.elapsed() > timeout_ms)
						fail(QStringLiteral("FTP: keine Antwort von der PS5"));
					if(!ctrl.waitForReadyRead(500) && ctrl.state() != QAbstractSocket::ConnectedState && !ctrl.canReadLine())
						fail(QStringLiteral("FTP: Verbindung getrennt"));
				}
				const QString line = QString::fromUtf8(ctrl.readLine()).trimmed();
				if(line.size() < 3 || !line[0].isDigit() || !line[1].isDigit() || !line[2].isDigit())
					continue;
				if(code.isEmpty())
					code = line.left(3);
				if(line.left(3) == code && (line.size() == 3 || line[3] == QLatin1Char(' ')))
				{
					last = line;
					return code.toInt();
				}
			}
		}

		qint64 size(const QString &path)
		{
			if(command(QStringLiteral("SIZE ") + path) != 213)
				return -1;
			bool ok = false;
			const qint64 n = last.mid(4).trimmed().toLongLong(&ok);
			return ok ? n : -1;
		}

		/** Fehler heisst meist: den Ordner gibt es schon */
		void mkdir(const QString &path) { command(QStringLiteral("MKD ") + path); }

		void store(const QString &path, const QByteArray &data)
		{
			if(command(QStringLiteral("PASV")) != 227)
				fail(QStringLiteral("FTP: Passiv-Modus geht nicht: %1").arg(last));
			static const QRegularExpression re(QStringLiteral("(\\d+),\\s*(\\d+),\\s*(\\d+),\\s*(\\d+),\\s*(\\d+),\\s*(\\d+)"));
			const QRegularExpressionMatch m = re.match(last);
			if(!m.hasMatch())
				fail(QStringLiteral("FTP: Antwort nicht verstanden: %1").arg(last));
			const int data_port = m.captured(5).toInt() * 256 + m.captured(6).toInt();
			QTcpSocket d;
			// Die IP in der Antwort ist manchmal 0.0.0.0, deshalb immer die Adresse der PS5 nehmen
			d.connectToHost(host, static_cast<quint16>(data_port));
			if(!d.waitForConnected(8000))
				fail(QStringLiteral("FTP: Datenverbindung geht nicht (Port %1)").arg(data_port));
			const int code = command(QStringLiteral("STOR ") + path);
			if(code != 150 && code != 125)
				fail(QStringLiteral("FTP: Hochladen abgelehnt: %1").arg(last));
			writeAll(d, data, QStringLiteral("FTP-Übertragung"));
			d.disconnectFromHost();
			if(d.state() != QAbstractSocket::UnconnectedState)
				d.waitForDisconnected(15000);
			const int done = readReply(90000);
			if(done != 226 && done != 250)
				fail(QStringLiteral("FTP: Übertragung nicht bestätigt: %1").arg(last));
		}

		void quit()
		{
			try
			{
				command(QStringLiteral("QUIT"), 3000);
			}
			catch(const FoxError &) {}
			ctrl.abort();
		}

	private:
		QString host;
		int port;
		QTcpSocket ctrl;
		QString last;
};

/**
 * Uebertraegt ein Homebrew per FTP nach /data/homebrew/[folder] (dort sucht websrv danach)
 * und gibt den Pfad seiner .elf-Datei auf der PS5 zurueck.
 */
QString uploadHomebrew(const QString &host, int ftp_port, const QString &folder, const QByteArray &zip, const LogFn &log)
{
	const auto files = unzipHomebrew(zip, folder);
	auto elf = std::find_if(files.cbegin(), files.cend(), [](const auto &f) {
		return f.first.endsWith(QStringLiteral(".elf"), Qt::CaseInsensitive) && !f.first.contains(QLatin1Char('/'));
	});
	if(elf == files.cend())
		fail(QStringLiteral("Im Archiv von %1 ist keine .elf-Datei.").arg(folder));
	const QList<int> ports = withDefaults(ftp_port, FTP_PORTS);
	int port = 0;
	for(int p : ports)
	{
		if(isOpen(host, p, 2500))
		{
			port = p;
			break;
		}
	}
	if(!port)
		fail(QStringLiteral("Kein FTP-Server auf %1 gefunden (Port %2). Schalte FTP in etaHEN ein oder starte ftpsrv.")
			.arg(host, portList(ports)));
	const QString base = QStringLiteral("/data/homebrew/") + folder;
	FtpClient ftp(host, port);
	log(QStringLiteral("FTP: verbinde mit %1:%2 …").arg(host).arg(port));
	ftp.login();
	QSet<QString> made;
	for(const auto &f : files)
	{
		const QString remote = base + QLatin1Char('/') + f.first;
		QString dir;
		for(const QString &part : remote.left(remote.lastIndexOf(QLatin1Char('/'))).split(QLatin1Char('/'), Qt::SkipEmptyParts))
		{
			dir += QLatin1Char('/') + part;
			if(!made.contains(dir))
			{
				made.insert(dir);
				ftp.mkdir(dir);
			}
		}
		if(ftp.size(remote) == f.second.size())
		{
			log(QStringLiteral("FTP: %1 ist schon auf der PS5").arg(f.first));
			continue;
		}
		log(QStringLiteral("FTP: übertrage %1 (%2) …").arg(f.first, sizeText(f.second.size())));
		ftp.store(remote, f.second);
	}
	ftp.quit();
	return base + QLatin1Char('/') + elf->first;
}

/** Startet ein Homebrew ueber websrv auf dem Fernseher (ein laufendes Spiel wird beendet) */
void launchHomebrew(const QString &host, const QString &elf_path)
{
	const QString cwd = elf_path.left(elf_path.lastIndexOf(QLatin1Char('/')));
	const QString query = QStringLiteral("/hbldr?path=") + QString::fromLatin1(QUrl::toPercentEncoding(elf_path))
		+ QStringLiteral("&cwd=") + QString::fromLatin1(QUrl::toPercentEncoding(cwd));
	const int status = httpStatus(host, WEBSRV_PORT, query, 45000);
	if(status != 200)
		fail(status < 0 ? QStringLiteral("websrv hat nicht geantwortet.")
			: QStringLiteral("websrv konnte das Programm nicht starten (HTTP %1).").arg(status));
}

/** Fragt wie die Konsolensuche: „ready“ (an), „standby“ (Ruhemodus) oder „none“ */
QString pingPlayStation(const QString &host)
{
	QHostAddress address;
	if(!address.setAddress(host))
	{
		const QHostInfo info = QHostInfo::fromName(host);
		for(const QHostAddress &a : info.addresses())
		{
			if(a.protocol() == QAbstractSocket::IPv4Protocol)
			{
				address = a;
				break;
			}
		}
		if(address.isNull())
			return QStringLiteral("none");
	}
	QUdpSocket udp;
	if(udp.bind(QHostAddress::AnyIPv4, 0))
	{
		const QByteArray ps5 = "SRCH * HTTP/1.1\ndevice-discovery-protocol-version:00030010\n";
		const QByteArray ps4 = "SRCH * HTTP/1.1\ndevice-discovery-protocol-version:00020020\n";
		for(int attempt = 0; attempt < 3; attempt++)
		{
			udp.writeDatagram(ps5, address, 9302);
			udp.writeDatagram(ps4, address, 987);
			QElapsedTimer timer;
			timer.start();
			while(timer.elapsed() < 1000)
			{
				if(!udp.hasPendingDatagrams() && !udp.waitForReadyRead(200))
					continue;
				while(udp.hasPendingDatagrams())
				{
					QByteArray d(static_cast<int>(qMax<qint64>(0, udp.pendingDatagramSize())), 0);
					udp.readDatagram(d.data(), d.size());
					if(d.contains(" 200"))
						return QStringLiteral("ready");
					if(d.contains(" 620"))
						return QStringLiteral("standby");
				}
			}
		}
	}
	// Ohne Antwort auf die Suche: ein offener Remote-Play-Port heisst trotzdem „an“
	return isOpen(host, 9295, 1500) ? QStringLiteral("ready") : QStringLiteral("none");
}

} // namespace

FoxTools::FoxTools(QObject *parent) : QObject(parent) {}

FoxTools *FoxTools::instance()
{
	static FoxTools *tools = new FoxTools();
	return tools;
}

FoxTools::~FoxTools()
{
	pin_stop = true;
}

QString FoxTools::log() const
{
	QMutexLocker locker(&log_mutex);
	return log_lines.join(QLatin1Char('\n'));
}

QString FoxTools::version() const
{
	return QStringLiteral("1.%1").arg(FOX_BUILD);
}

int FoxTools::build() const
{
	return FOX_BUILD;
}

QString FoxTools::chiakiVersion() const
{
#ifdef CHIAKI_VERSION
	return QStringLiteral(CHIAKI_VERSION);
#else
	return QString();
#endif
}

QString FoxTools::savedHost() const
{
	QSettings s;
	return s.value(QStringLiteral("fox/host")).toString();
}

int FoxTools::savedLoaderPort() const
{
	QSettings s;
	return s.value(QStringLiteral("fox/loaderPort"), DEFAULT_LOADER_PORT).toInt();
}

int FoxTools::savedFtpPort() const
{
	QSettings s;
	return s.value(QStringLiteral("fox/ftpPort"), DEFAULT_FTP_PORT).toInt();
}

void FoxTools::saveConsole(const QString &host, int loaderPort, int ftpPort)
{
	QSettings s;
	s.setValue(QStringLiteral("fox/host"), host.trimmed());
	if(loaderPort > 0 && loaderPort < 65536)
		s.setValue(QStringLiteral("fox/loaderPort"), loaderPort);
	if(ftpPort > 0 && ftpPort < 65536)
		s.setValue(QStringLiteral("fox/ftpPort"), ftpPort);
	emit savedChanged();
}

void FoxTools::post(std::function<void()> fn)
{
	QMetaObject::invokeMethod(this, std::move(fn), Qt::QueuedConnection);
}

void FoxTools::appendLog(const QString &line)
{
	{
		QMutexLocker locker(&log_mutex);
		log_lines.append(QTime::currentTime().toString(QStringLiteral("HH:mm:ss")) + QStringLiteral("  ") + line);
		while(log_lines.size() > MAX_LOG_LINES)
			log_lines.removeFirst();
	}
	post([this]() { emit logChanged(); });
}

void FoxTools::addLog(const QString &line)
{
	appendLog(line);
}

void FoxTools::clearLog()
{
	{
		QMutexLocker locker(&log_mutex);
		log_lines.clear();
	}
	emit logChanged();
}

void FoxTools::setBusy(bool value)
{
	if(busy_flag == value)
		return;
	busy_flag = value;
	emit busyChanged();
}

void FoxTools::runTask(std::function<void()> task)
{
	if(busy_flag)
		return;
	setBusy(true);
	foxPool()->start([this, task]() {
		try
		{
			task();
		}
		catch(const FoxError &e)
		{
			appendLog(QStringLiteral("Fehler: ") + e.message);
			post([this, message = e.message]() { emit failed(message); });
		}
		catch(const std::exception &e)
		{
			const QString message = QString::fromLocal8Bit(e.what());
			appendLog(QStringLiteral("Fehler: ") + message);
			post([this, message]() { emit failed(message); });
		}
		catch(...)
		{
			appendLog(QStringLiteral("Fehler: unbekannt"));
			post([this]() { emit failed(QStringLiteral("Unbekannter Fehler")); });
		}
		post([this]() { setBusy(false); });
	});
}

void FoxTools::checkStatus(const QString &host_in, int loaderPort, int ftpPort)
{
	const QString host = host_in.trimmed();
	if(host.isEmpty() || host.contains(QLatin1Char(' ')))
		return;
	foxPool()->start([this, host, loaderPort, ftpPort]() {
		int loader = 0;
		for(int p : withDefaults(loaderPort > 0 ? loaderPort : DEFAULT_LOADER_PORT, LOADER_PORTS))
		{
			if(isOpen(host, p, 1500))
			{
				loader = p;
				break;
			}
		}
		int ftp = 0;
		for(int p : withDefaults(ftpPort > 0 ? ftpPort : DEFAULT_FTP_PORT, FTP_PORTS))
		{
			if(isOpen(host, p, 1500))
			{
				ftp = p;
				break;
			}
		}
		const bool websrv = httpStatus(host, WEBSRV_PORT, QStringLiteral("/version"), 1500) == 200;
		post([this, loader, ftp, websrv]() { emit statusChecked(loader, ftp, websrv); });
	});
}

void FoxTools::startFtp(const QString &host_in, int loaderPort, int ftpPort)
{
	const QString host = host_in.trimmed();
	const LogFn log = [this](const QString &l) { appendLog(l); };
	runTask([this, host, loaderPort, ftpPort, log]() {
		ensureFtp(host, loaderPort, ftpPort, log);
		post([this]() { emit serviceStarted(true); });
	});
}

void FoxTools::startWebsrv(const QString &host_in, int loaderPort)
{
	const QString host = host_in.trimmed();
	const LogFn log = [this](const QString &l) { appendLog(l); };
	runTask([this, host, loaderPort, log]() {
		ensureWebsrv(host, loaderPort, log);
		post([this]() { emit serviceStarted(false); });
	});
}

void FoxTools::startHomebrew(const QString &name, const QString &host_in, int loaderPort, int ftpPort)
{
	const QString host = host_in.trimmed();
	const bool offact = name.compare(QStringLiteral("OffAct"), Qt::CaseInsensitive) == 0;
	const PayloadSource src = offact ? OFFACT : LINKDEV;
	const QString folder = offact ? QStringLiteral("OffAct") : QStringLiteral("LinkDev");
	const LogFn log = [this](const QString &l) { appendLog(l); };
	runTask([this, host, loaderPort, ftpPort, src, folder, log]() {
		log(QStringLiteral("— %1 starten —").arg(folder));
		const QByteArray zip = fetchPayload(src, log);
		ensureWebsrv(host, loaderPort, log);
		// Laeuft kein FTP-Server, startet Fox Remote ftpsrv selbst
		const int port = ensureFtp(host, loaderPort, ftpPort, log);
		const QString elf = uploadHomebrew(host, port, folder, zip, log);
		log(QStringLiteral("Starte %1 auf der PS5 …").arg(folder));
		launchHomebrew(host, elf);
		log(QStringLiteral("%1 läuft jetzt auf dem Fernseher.").arg(folder));
		post([this, folder]() { emit homebrewStarted(folder); });
	});
}

void FoxTools::stopPin()
{
	pin_stop = true;
}

void FoxTools::getPin(const QString &host_in, int loaderPort)
{
	const QString host = host_in.trimmed();
	const LogFn log = [this](const QString &l) { appendLog(l); };
	runTask([this, host, loaderPort, log]() {
		log(QStringLiteral("— Code holen —"));
		const QByteArray elf = fetchPayload(GET_PIN, log);
		const int port = findLoaderPort(host, loaderPort);
		pin_stop = false;
		static const QRegularExpression pin_re(QStringLiteral("Pin\\s*code\\s*:\\s*(\\d{4})\\s*(\\d{4})"),
			QRegularExpression::CaseInsensitiveOption);
		static const QRegularExpression account_re(QStringLiteral("Account\\s*ID\\s*:\\s*([A-Za-z0-9+/=]{8,})"),
			QRegularExpression::CaseInsensitiveOption);
		QString pin;
		QString account;
		bool found = false;
		QElapsedTimer timer;
		timer.start();
		log(QStringLiteral("Sende rp-get-pin an %1:%2 …").arg(host).arg(port));
		// Ohne Code nach einer Weile aufgeben, statt zwei Minuten zu warten
		const auto should_stop = [&]() { return pin_stop.load() || (!found && timer.elapsed() > PIN_WAIT_MS); };
		// Liest auch nach dem Code weiter: so steht im Protokoll, ob das Koppeln geklappt hat
		sendPayload(host, port, elf, PAYLOAD_RUN_MS, should_stop, [&](const QString &line) {
			log(QStringLiteral("PS5: ") + line);
			QRegularExpressionMatch m = pin_re.match(line);
			if(m.hasMatch())
				pin = m.captured(1) + m.captured(2);
			m = account_re.match(line);
			if(m.hasMatch())
				account = m.captured(1);
			if(!found && !pin.isEmpty() && !account.isEmpty())
			{
				found = true;
				post([this, host, pin, account]() {
					setBusy(false);
					emit pinReceived(host, pin, account);
				});
			}
		});
		if(!found)
		{
			log(QStringLiteral("Kein Code in der Ausgabe gefunden."));
			post([this]() { emit pinMissing(); });
		}
		else
			log(QStringLiteral("rp-get-pin ist fertig."));
	});
}

void FoxTools::pingConsole(const QString &host_in)
{
	const QString host = host_in.trimmed();
	if(host.isEmpty())
		return;
	foxPool()->start([this, host]() {
		const QString state = pingPlayStation(host);
		post([this, host, state]() { emit pingResult(host, state); });
	});
}

void FoxTools::openUrl(const QString &url)
{
	QDesktopServices::openUrl(QUrl(url));
}

void FoxTools::checkUpdate(bool quiet)
{
	// Selbst gebaute Versionen (ohne Nummer) fragen beim Start nicht nach
	if(update_busy || (quiet && FOX_BUILD == 0))
		return;
	update_busy = true;
	emit updateBusyChanged();
	foxPool()->start([this, quiet]() {
		QString error;
		int status = 0;
		const QByteArray data = httpsGet(QStringLiteral("https://api.github.com/repos/" FOX_REPO "/releases/latest"),
			20000, &error, &status, QByteArrayLiteral("application/vnd.github+json"));
		post([this, quiet, data, error, status]() {
			update_busy = false;
			emit updateBusyChanged();
			if(data.isEmpty())
			{
				emit updateFailed(!error.isEmpty() ? error : QStringLiteral("HTTP %1").arg(status), quiet);
				return;
			}
			const QJsonObject release = QJsonDocument::fromJson(data).object();
			const int latest = release.value(QStringLiteral("tag_name")).toString().remove(QStringLiteral("build-")).toInt();
			QString url;
			const QJsonArray assets = release.value(QStringLiteral("assets")).toArray();
			for(const QJsonValue &a : assets)
			{
				const QJsonObject asset = a.toObject();
				if(asset.value(QStringLiteral("name")).toString().compare(QStringLiteral("FoxRemote-Setup.exe"), Qt::CaseInsensitive) == 0)
					url = asset.value(QStringLiteral("browser_download_url")).toString();
			}
			if(latest > FOX_BUILD && !url.isEmpty())
				emit updateAvailable(latest, release.value(QStringLiteral("body")).toString().trimmed(), url);
			else
				emit updateNotAvailable(quiet);
		});
	});
}

void FoxTools::installUpdate(const QString &url)
{
	if(update_busy || url.isEmpty())
		return;
	update_busy = true;
	emit updateBusyChanged();
	foxPool()->start([this, url]() {
		QString error;
		int status = 0;
		int last_percent = -1;
		const QByteArray data = httpsGet(url, 600000, &error, &status, QByteArrayLiteral("application/octet-stream"),
			[this, &last_percent](qint64 received, qint64 total) {
				if(total <= 0)
					return;
				const int percent = static_cast<int>(received * 100 / total);
				if(percent != last_percent)
				{
					last_percent = percent;
					post([this, percent]() { emit updateProgress(percent); });
				}
			});
		QString path;
		if(status == 200 && data.size() > 1024 * 1024)
		{
			path = QDir::tempPath() + QStringLiteral("/FoxRemote-Setup.exe");
			QFile out(path);
			if(!out.open(QIODevice::WriteOnly | QIODevice::Truncate) || out.write(data) != data.size())
			{
				error = QStringLiteral("Datei konnte nicht gespeichert werden");
				path.clear();
			}
		}
		else if(error.isEmpty())
			error = QStringLiteral("HTTP %1").arg(status);
		post([this, path, error]() {
			update_busy = false;
			emit updateBusyChanged();
			if(path.isEmpty())
			{
				emit updateFailed(error, false);
				return;
			}
			// Leise installieren; der Installer startet Fox Remote danach neu
			if(!QProcess::startDetached(path, {QStringLiteral("/SILENT"), QStringLiteral("/SUPPRESSMSGBOXES"),
					QStringLiteral("/NORESTART"), QStringLiteral("/CLOSEAPPLICATIONS")}))
			{
				emit updateFailed(QStringLiteral("Der Installer konnte nicht gestartet werden"), false);
				return;
			}
			QTimer::singleShot(300, qApp, []() { QCoreApplication::quit(); });
		});
	});
}

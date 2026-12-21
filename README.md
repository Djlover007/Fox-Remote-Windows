<p align="center"><img src="gui/foxremote.png" width="128" alt="Fox Remote"></p>

# Fox Remote für Windows

**Design by Mr.Fox** – deine PS5 (und PS4) per Remote Play auf dem PC spielen, auf Deutsch und auch ohne PSN.

## Download

👉 **[FoxRemote-Setup.exe](https://github.com/Djlover007/Fox-Remote-Windows/releases/latest/download/FoxRemote-Setup.exe)** (Installer, empfohlen – Updates kommen dann direkt aus der App)

Ohne Installation: [FoxRemote-Windows.zip](https://github.com/Djlover007/Fox-Remote-Windows/releases/latest/download/FoxRemote-Windows.zip) entpacken und `FoxRemote.exe` starten.

Windows 10 oder 11 (64 Bit). Zeigt das Fenster nur Schwarz, im Startmenü „Fox Remote (OpenGL)“ nehmen.

## Was drin ist

- **Remote Play** für PS5 und PS4: Bild, Ton, Controller (auch DualSense mit Haptik), Mikrofon
- **PS5 ohne PSN** für gejailbreakte Konsolen: Konto offline aktivieren (OffAct), Kopplungs-Code und Konto-ID automatisch per rp-get-pin holen und sofort koppeln, LinkDev als Ausweg, Status-Ampel für Payload-Loader, FTP und websrv
- **Unterwegs spielen** über dein eigenes VPN (FRITZ!Box/WireGuard oder Tailscale) mit Verbindungstest
- **Updates** direkt aus der App (Einstellungen › Allgemein › Nach Updates suchen)
- Deutsche Oberfläche, Fuchs-Design

Die Payloads lädt Fox Remote zur Laufzeit von den GitHub-Seiten ihrer Entwickler:
[rp-get-pin](https://github.com/idlesauce/ps5-remoteplay-get-pin) von idlesauce sowie
[websrv](https://github.com/ps5-payload-dev/websrv), [ftpsrv](https://github.com/ps5-payload-dev/ftpsrv),
[OffAct](https://github.com/ps5-payload-dev/offact) und [LinkDev](https://github.com/ps5-payload-dev/linkdev) von ps5-payload-dev.

⚠️ Melde eine gejailbreakte PS5 nicht beim PSN an, sonst droht eine Sperre.

## Grundlage und Lizenz

Fox Remote für Windows basiert auf [chiaki-ng](https://github.com/streetpea/chiaki-ng) von Street Pea
(Stand 1.10.1, Commit 75b4612), einem Fork von Chiaki von Florian Markl.
Lizenz: GNU Affero General Public License 3.0 mit OpenSSL-Ausnahme, siehe [COPYING](COPYING) und [LICENSES](LICENSES).

Die Android-Version gibt es unter [Djlover007/Fox-Remote](https://github.com/Djlover007/Fox-Remote).

## Selbst bauen

Der Build läuft bei jedem Push über GitHub Actions (`.github/workflows/build.yml`, MSYS2 x64) und legt
`FoxRemote-Setup.exe` und `FoxRemote-Windows.zip` als Release `build-N` ab.
Die deutschen Texte stehen in `gui/i18n/foxremote_de.ts` (neu erzeugen mit `gui/i18n/make_ts.py`).

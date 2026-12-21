// Fox Remote: PS5 ohne PSN – Konto offline aktivieren und per Payload koppeln (Design by Mr.Fox)
import QtQuick
import QtQuick.Layouts
import QtQuick.Controls
import QtQuick.Controls.Material

import org.streetpea.chiaking

import "controls" as C

DialogView {
    id: dialog
    property string presetHost: ""
    property int loaderPort: 0
    property int ftpPort: 0
    property bool websrvRunning: false
    property bool checked: false
    property bool checking: false
    property string pinText: ""
    property string accountText: ""
    readonly property color orange: "#F57C1F"
    readonly property var ps5Hosts: {
        let list = [];
        for (let i = 0; i < Chiaki.hosts.length; i++) {
            let h = Chiaki.hosts[i];
            if (h.ps5 && h.address && !h.duid && list.indexOf(h.address) < 0)
                list.push(h.address);
        }
        return list;
    }

    title: qsTr("PS5 ohne PSN")
    buttonVisible: false

    function host() {
        return hostField.text.trim();
    }

    function readConsole() {
        let h = host();
        if (!h || h.indexOf(" ") >= 0 || h === "255.255.255.255") {
            root.showInfoDialog(qsTr("Hat nicht geklappt"), qsTr("Bitte die IP-Adresse der PS5 eingeben"));
            return false;
        }
        Fox.saveConsole(h, parseInt(loaderField.text) || 9021, parseInt(ftpField.text) || 1337);
        return true;
    }

    function checkStatus() {
        let h = host();
        if (!h || h.indexOf(" ") >= 0)
            return;
        checking = true;
        Fox.checkStatus(h, parseInt(loaderField.text) || 9021, parseInt(ftpField.text) || 1337);
    }

    function openManual(pin, accountId) {
        root.showRegistDialog(host(), true, pin, accountId);
    }

    StackView.onActivated: {
        if (!hostField.text) {
            if (presetHost)
                hostField.text = presetHost;
            else if (Fox.savedHost)
                hostField.text = Fox.savedHost;
            else if (ps5Hosts.length > 0)
                hostField.text = ps5Hosts[0];
        }
        if (host())
            checkStatus();
    }


    Item {
        // Fox Remote: muss im Item stehen, DialogView nimmt nur Items auf
        Connections {
            target: Fox

            function onStatusChecked(loader, ftp, websrv) {
                dialog.checking = false;
                dialog.checked = true;
                dialog.loaderPort = loader;
                dialog.ftpPort = ftp;
                dialog.websrvRunning = websrv;
            }

            function onServiceStarted(ftp) {
                dialog.checkStatus();
            }

            function onFailed(message) {
                root.showInfoDialog(qsTr("Hat nicht geklappt"), message);
            }

            function onHomebrewStarted(name) {
                if (name === "OffAct")
                    root.showInfoDialog(qsTr("OffAct läuft"), qsTr("Schau jetzt auf den Fernseher: Wähle mit dem Controller dein Konto,\nbestätige die vorgeschlagene Konto-ID mit OK und schließe OffAct.\nStarte die PS5 danach neu, jailbreake sie wieder und mach mit Schritt 2 weiter."));
                else
                    root.showInfoDialog(qsTr("LinkDev läuft"), qsTr("Auf dem Fernseher stehen jetzt Konto-ID und Code.\nKlicke auf „Selbst eintippen“ und gib beides dort ein, solange die Zeit läuft."));
            }

            function onPinReceived(pinHost, pin, accountId) {
                dialog.pinText = pin.substring(0, 4) + " " + pin.substring(4);
                dialog.accountText = accountId;
                Fox.addLog(qsTr("Code und Konto-ID erhalten, kopple jetzt …"));
                let started = Chiaki.registerHost(pinHost, accountId, pin, "", false, 1000100, function(msg, ok, done) {
                    if (!done) {
                        Fox.addLog(msg);
                    } else if (ok) {
                        Fox.addLog(qsTr("Gekoppelt!"));
                        root.showInfoDialog(qsTr("Gekoppelt"), qsTr("Fox Remote ist jetzt mit deiner PS5 gekoppelt.\nDu findest sie in der Konsolenliste."));
                    } else {
                        Fox.addLog(qsTr("Koppeln nicht abgeschlossen. Für einen neuen Code einfach nochmal auf „Code holen“ klicken."));
                    }
                });
                if (!started)
                    dialog.openManual(pin, accountId);
            }

            function onPinMissing() {
                root.showConfirmDialog(qsTr("Kein Code empfangen"),
                    qsTr("Die PS5 hat keinen Code zurückgeschickt. Wenn auf der PS5 eine Meldung mit Code und Konto-ID erscheint,\ntippe beides selbst ein. Sonst schau ins Protokoll oder probier LinkDev.") + "\n\n" + qsTr("Jetzt selbst eintippen?"),
                    () => dialog.openManual("", ""));
            }
        }

        Flickable {
            id: flick
            anchors.fill: parent
            contentWidth: width
            contentHeight: content.implicitHeight + 60
            clip: true
            flickableDirection: Flickable.VerticalFlick
            ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }

            ColumnLayout {
                id: content
                width: Math.min(flick.width - 60, 1150)
                anchors.horizontalCenter: parent.horizontalCenter
                y: 20
                spacing: 16

                Label {
                    Layout.fillWidth: true
                    wrapMode: Text.Wrap
                    text: qsTr("Für gejailbreakte PS5: Konto ohne PSN-ID aktivieren und Fox Remote per Payload koppeln.")
                    color: Material.secondaryTextColor
                }

                // ---------- Deine PS5 ----------
                Label {
                    text: qsTr("Deine PS5")
                    font.bold: true
                    font.pixelSize: 24
                    color: dialog.orange
                }

                RowLayout {
                    spacing: 16
                    Label { text: qsTr("IP-Adresse:") }
                    C.TextField {
                        id: hostField
                        Layout.preferredWidth: 300
                        firstInFocusChain: true
                        placeholderText: "192.168.178.20"
                        echoMode: Chiaki.settings.streamerMode ? TextInput.Password : TextInput.Normal
                        onEditingFinished: dialog.checkStatus()
                    }
                    Label { text: qsTr("Payload-Port:") }
                    C.TextField {
                        id: loaderField
                        Layout.preferredWidth: 110
                        text: Fox.savedLoaderPort
                        validator: IntValidator { bottom: 1; top: 65535 }
                    }
                    Label { text: qsTr("FTP-Port:") }
                    C.TextField {
                        id: ftpField
                        Layout.preferredWidth: 110
                        text: Fox.savedFtpPort
                        validator: IntValidator { bottom: 1; top: 65535 }
                    }
                }

                Flow {
                    Layout.fillWidth: true
                    spacing: 10
                    visible: dialog.ps5Hosts.length > 0
                    Label {
                        text: qsTr("Gefunden:")
                        height: 48
                        verticalAlignment: Text.AlignVCenter
                    }
                    Repeater {
                        model: dialog.ps5Hosts
                        C.Button {
                            text: "PS5 " + (Chiaki.settings.streamerMode ? "…" : modelData)
                            flat: true
                            Material.roundedScale: Material.SmallScale
                            onClicked: {
                                hostField.text = modelData;
                                dialog.checkStatus();
                            }
                        }
                    }
                }

                // Status-Ampel
                RowLayout {
                    spacing: 30
                    Repeater {
                        model: [
                            { name: qsTr("Payload-Loader"), ok: dialog.loaderPort > 0, port: dialog.loaderPort, start: "" },
                            { name: qsTr("FTP-Server"), ok: dialog.ftpPort > 0, port: dialog.ftpPort, start: "ftp" },
                            { name: "websrv", ok: dialog.websrvRunning, port: 8080, start: "websrv" }
                        ]
                        Label {
                            required property var modelData
                            readonly property bool canStart: dialog.checked && !modelData.ok && modelData.start && dialog.loaderPort > 0 && !Fox.busy
                            textFormat: Text.StyledText
                            text: {
                                let dot = !dialog.checked || dialog.checking ? "<font color='#9E9E9E'>○</font>"
                                    : (modelData.ok ? "<font color='#4CAF50'>●</font>" : "<font color='#E57373'>●</font>");
                                let t = dot + "  " + modelData.name;
                                if (dialog.checked && !dialog.checking && modelData.ok)
                                    t += " (Port " + modelData.port + ")";
                                if (canStart)
                                    t += " – <u>" + qsTr("klicken zum Starten") + "</u>";
                                return t;
                            }
                            MouseArea {
                                anchors.fill: parent
                                enabled: parent.canStart
                                cursorShape: enabled ? Qt.PointingHandCursor : Qt.ArrowCursor
                                onClicked: {
                                    if (!dialog.readConsole())
                                        return;
                                    if (modelData.start === "ftp")
                                        Fox.startFtp(dialog.host(), parseInt(loaderField.text) || 9021, parseInt(ftpField.text) || 1337);
                                    else
                                        Fox.startWebsrv(dialog.host(), parseInt(loaderField.text) || 9021);
                                }
                            }
                        }
                    }
                    Item { Layout.fillWidth: true }
                    C.Button {
                        text: dialog.checking ? qsTr("Prüfe …") : qsTr("Prüfen")
                        enabled: !dialog.checking
                        flat: true
                        Material.roundedScale: Material.SmallScale
                        onClicked: dialog.checkStatus()
                    }
                }

                Label {
                    Layout.fillWidth: true
                    wrapMode: Text.Wrap
                    font.pixelSize: 16
                    color: Material.secondaryTextColor
                    text: qsTr("Auf der PS5 muss der Jailbreak laufen: der Payload-Loader (elfldr oder etaHEN, meist Port 9021) und für Schritt 1 ein FTP-Server (etaHEN 1337 oder ftpsrv 2121). PC und PS5 müssen im selben Netz sein.")
                }

                // ---------- Schritt 1 ----------
                Label {
                    Layout.topMargin: 10
                    text: qsTr("1. Konto offline aktivieren")
                    font.bold: true
                    font.pixelSize: 24
                    color: dialog.orange
                }
                Label {
                    Layout.fillWidth: true
                    wrapMode: Text.Wrap
                    text: qsTr("Nur einmal nötig. OffAct gibt deinem PS5-Konto eine Konto-ID, ganz ohne PSN.") + "\n"
                        + "① " + qsTr("Fox Remote startet OffAct auf dem Fernseher.") + "\n"
                        + "② " + qsTr("Wähle dort mit dem Controller dein Konto und bestätige die vorgeschlagene ID.") + "\n"
                        + "③ " + qsTr("Starte die PS5 danach einmal neu und jailbreake sie wieder.")
                }
                RowLayout {
                    spacing: 16
                    C.Button {
                        text: qsTr("OffAct starten")
                        enabled: !Fox.busy
                        Material.background: visualFocus ? Qt.lighter(dialog.orange, 1.25) : dialog.orange
                        Material.foreground: "white"
                        Material.roundedScale: Material.SmallScale
                        onClicked: {
                            if (dialog.readConsole())
                                Fox.startHomebrew("OffAct", dialog.host(), parseInt(loaderField.text) || 9021, parseInt(ftpField.text) || 1337);
                        }
                    }
                    BusyIndicator {
                        running: Fox.busy
                        visible: Fox.busy
                        Layout.preferredWidth: 48
                        Layout.preferredHeight: 48
                    }
                }
                Label {
                    Layout.fillWidth: true
                    wrapMode: Text.Wrap
                    font.pixelSize: 16
                    color: Material.secondaryTextColor
                    text: qsTr("Mit etaHEN geht es oft auch ohne: Toolbox › Remote Play aktiviert das gerade angemeldete Konto.")
                }

                // ---------- Schritt 2 ----------
                Label {
                    Layout.topMargin: 10
                    text: qsTr("2. Code holen und koppeln")
                    font.bold: true
                    font.pixelSize: 24
                    color: dialog.orange
                }
                Label {
                    Layout.fillWidth: true
                    wrapMode: Text.Wrap
                    text: qsTr("Fox Remote schickt den Payload rp-get-pin an die PS5, liest Code und Konto-ID aus und koppelt sofort. Verwendet wird das Konto, das auf der PS5 angemeldet ist.")
                }
                RowLayout {
                    spacing: 16
                    C.Button {
                        text: qsTr("Code holen und koppeln")
                        enabled: !Fox.busy
                        Material.background: visualFocus ? Qt.lighter(dialog.orange, 1.25) : dialog.orange
                        Material.foreground: "white"
                        Material.roundedScale: Material.SmallScale
                        onClicked: {
                            if (!dialog.readConsole())
                                return;
                            dialog.pinText = "";
                            dialog.accountText = "";
                            Fox.getPin(dialog.host(), parseInt(loaderField.text) || 9021);
                        }
                    }
                    Label {
                        visible: dialog.pinText !== ""
                        textFormat: Text.StyledText
                        text: "<b><font color='#F57C1F'>" + (Chiaki.settings.streamerMode ? "•••• ••••" : dialog.pinText) + "</font></b>   "
                            + qsTr("Konto-ID: %1").arg(Chiaki.settings.streamerMode ? "…" : dialog.accountText)
                    }
                }
                Label {
                    Layout.fillWidth: true
                    wrapMode: Text.Wrap
                    font.pixelSize: 16
                    color: Material.secondaryTextColor
                    text: qsTr("Klappt das nicht? LinkDev zeigt Code und Konto-ID auf dem Fernseher, die tippst du dann selbst ein.")
                }
                RowLayout {
                    spacing: 16
                    C.Button {
                        text: qsTr("LinkDev starten")
                        enabled: !Fox.busy
                        flat: true
                        Material.roundedScale: Material.SmallScale
                        onClicked: {
                            if (dialog.readConsole())
                                Fox.startHomebrew("LinkDev", dialog.host(), parseInt(loaderField.text) || 9021, parseInt(ftpField.text) || 1337);
                        }
                    }
                    C.Button {
                        text: qsTr("Selbst eintippen")
                        flat: true
                        lastInFocusChain: true
                        Material.roundedScale: Material.SmallScale
                        onClicked: dialog.openManual(dialog.pinText.replace(" ", ""), dialog.accountText)
                    }
                }

                // ---------- Protokoll ----------
                Label {
                    Layout.topMargin: 10
                    text: qsTr("Protokoll")
                    font.bold: true
                    font.pixelSize: 24
                    color: dialog.orange
                    visible: Fox.log !== ""
                }
                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 260
                    visible: Fox.log !== ""
                    color: "#0C0C0F"
                    radius: 8
                    Flickable {
                        id: logFlick
                        anchors.fill: parent
                        anchors.margins: 12
                        clip: true
                        contentWidth: width
                        contentHeight: logLabel.implicitHeight
                        ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }
                        Label {
                            id: logLabel
                            width: logFlick.width - 16
                            wrapMode: Text.Wrap
                            font.family: "Consolas"
                            font.pixelSize: 14
                            text: Chiaki.settings.streamerMode ? qsTr("(Protokoll im Streamer-Modus ausgeblendet)") : Fox.log
                            onTextChanged: logFlick.contentY = Math.max(0, logLabel.implicitHeight - logFlick.height)
                        }
                    }
                }

                // ---------- Gut zu wissen ----------
                Label {
                    Layout.topMargin: 10
                    text: qsTr("Gut zu wissen")
                    font.bold: true
                    font.pixelSize: 24
                    color: dialog.orange
                }
                Label {
                    Layout.fillWidth: true
                    wrapMode: Text.Wrap
                    font.pixelSize: 16
                    text: qsTr("Die Payloads lädt Fox Remote direkt von GitHub: rp-get-pin von idlesauce sowie websrv, ftpsrv, OffAct und LinkDev von ps5-payload-dev. Ein laufendes Spiel wird beendet, wenn OffAct oder LinkDev startet. Melde die gejailbreakte PS5 nicht beim PSN an, sonst droht eine Sperre. Unterwegs spielen über PSN geht mit einem offline aktivierten Konto nicht, zu Hause im Netz und per eigenem VPN schon.")
                }
            }
        }
    }
}

// Fox Remote: Unterwegs per VPN spielen, ganz ohne PSN (Design by Mr.Fox)
import QtQuick
import QtQuick.Layouts
import QtQuick.Controls
import QtQuick.Controls.Material

import org.streetpea.chiaking

import "controls" as C

DialogView {
    id: dialog
    property string presetHost: ""
    property string testState: ""
    property bool testing: false
    readonly property color orange: "#F57C1F"

    title: qsTr("Unterwegs spielen")
    buttonVisible: false

    StackView.onActivated: {
        if (!hostField.text && presetHost)
            hostField.text = presetHost;
    }


    Item {
        // Fox Remote: muss im Item stehen, DialogView nimmt nur Items auf
        Connections {
            target: Fox
            function onPingResult(host, state) {
                if (host !== hostField.text.trim())
                    return;
                dialog.testing = false;
                dialog.testState = state;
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
                    color: Material.secondaryTextColor
                    text: qsTr("Spiel deine PS5 von überall ohne PSN: Der PC verbindet sich per VPN mit deinem Heimnetz, als wärst du zu Hause.")
                }

                // ---------- Schritt 1 ----------
                Label {
                    text: qsTr("1. VPN zu Hause einrichten")
                    font.bold: true
                    font.pixelSize: 24
                    color: dialog.orange
                }
                Label {
                    Layout.fillWidth: true
                    wrapMode: Text.Wrap
                    textFormat: Text.StyledText
                    text: "<b>" + qsTr("Mit einer FRITZ!Box") + "</b><br>"
                        + qsTr("Die meisten FRITZ!Boxen haben WireGuard eingebaut: Internet › Freigaben › VPN (WireGuard) › Verbindung hinzufügen › „Einzelnes Gerät verbinden“. Die Einstellungsdatei speichern und in WireGuard für Windows mit „Tunnel aus Datei importieren“ laden.")
                }
                C.Button {
                    text: qsTr("WireGuard für Windows")
                    firstInFocusChain: true
                    Material.background: visualFocus ? Qt.lighter(dialog.orange, 1.25) : dialog.orange
                    Material.foreground: "white"
                    Material.roundedScale: Material.SmallScale
                    onClicked: Fox.openUrl("https://www.wireguard.com/install/")
                }
                Label {
                    Layout.fillWidth: true
                    wrapMode: Text.Wrap
                    textFormat: Text.StyledText
                    text: "<b>" + qsTr("Andere Router") + "</b><br>"
                        + qsTr("Tailscale ist einfach eingerichtet, braucht aber zu Hause ein Gerät, das immer läuft (z. B. ein alter PC oder ein Raspberry Pi) und dein Heimnetz als „Subnet Router“ freigibt.")
                }
                C.Button {
                    text: qsTr("Tailscale für Windows")
                    flat: true
                    Material.roundedScale: Material.SmallScale
                    onClicked: Fox.openUrl("https://tailscale.com/download/windows")
                }

                // ---------- Schritt 2 ----------
                Label {
                    Layout.topMargin: 10
                    text: qsTr("2. PS5 mit Heim-IP anlegen")
                    font.bold: true
                    font.pixelSize: 24
                    color: dialog.orange
                }
                Label {
                    Layout.fillWidth: true
                    wrapMode: Text.Wrap
                    text: qsTr("Die Suche klappt über VPN nicht, deshalb braucht Fox Remote die Adresse der PS5 zu Hause. Die steht auf der PS5 unter Einstellungen › Netzwerk › Verbindungsstatus. Gib der PS5 am besten im Router eine feste IP, damit sie sich nicht ändert.")
                }
                RowLayout {
                    spacing: 16
                    Label { text: qsTr("Heim-IP der PS5:") }
                    C.TextField {
                        id: hostField
                        Layout.preferredWidth: 300
                        placeholderText: "192.168.178.20"
                        echoMode: Chiaki.settings.streamerMode ? TextInput.Password : TextInput.Normal
                        onTextChanged: dialog.testState = ""
                    }
                    C.Button {
                        text: qsTr("Als Konsole anlegen")
                        enabled: hostField.text.trim() !== ""
                        flat: true
                        Material.roundedScale: Material.SmallScale
                        onClicked: root.showManualHostDialog(hostField.text.trim())
                    }
                }
                Label {
                    Layout.fillWidth: true
                    wrapMode: Text.Wrap
                    font.pixelSize: 16
                    color: Material.secondaryTextColor
                    text: qsTr("Wähle beim Anlegen unter „Gekoppelte Konsole“ deine schon gekoppelte PS5 aus. Ist sie noch nicht gekoppelt, mach das zu Hause einmal (oder über „PS5 ohne PSN“).")
                }
                RowLayout {
                    spacing: 16
                    C.Button {
                        text: dialog.testing ? qsTr("Frage die PS5 …") : qsTr("Ist die PS5 erreichbar?")
                        enabled: hostField.text.trim() !== "" && !dialog.testing
                        flat: true
                        Material.roundedScale: Material.SmallScale
                        onClicked: {
                            dialog.testing = true;
                            dialog.testState = "";
                            Fox.pingConsole(hostField.text.trim());
                        }
                    }
                    Label {
                        visible: dialog.testState !== ""
                        color: dialog.testState === "none" ? "#E57373" : "#4CAF50"
                        text: dialog.testState === "ready" ? qsTr("✓ Die PS5 ist an und erreichbar")
                            : dialog.testState === "standby" ? qsTr("✓ Die PS5 ist erreichbar und im Ruhemodus")
                            : qsTr("✗ Keine Antwort. Ist die PS5 an oder im Ruhemodus, stimmt die IP und läuft das VPN?")
                    }
                }

                // ---------- Schritt 3 ----------
                Label {
                    Layout.topMargin: 10
                    text: qsTr("3. Unterwegs spielen")
                    font.bold: true
                    font.pixelSize: 24
                    color: dialog.orange
                }
                Label {
                    Layout.fillWidth: true
                    wrapMode: Text.Wrap
                    text: qsTr("VPN in WireGuard oder Tailscale einschalten, Fox Remote öffnen und die angelegte Konsole anklicken. Aufwecken aus dem Ruhemodus klappt meist auch.")
                }
                Label {
                    Layout.fillWidth: true
                    wrapMode: Text.Wrap
                    font.pixelSize: 16
                    color: Material.secondaryTextColor
                    text: qsTr("Dein Internet zu Hause braucht genug Upload: etwa 10 Mbit/s für 720p, 15–20 für 1080p. Unterwegs am besten in den Einstellungen eine kleinere Auflösung wählen. Die PS5 muss dafür nie ins PSN, das passt gut zu einer gejailbreakten Konsole.")
                }
                C.Button {
                    text: qsTr("Zurück")
                    flat: true
                    lastInFocusChain: true
                    Material.roundedScale: Material.SmallScale
                    onClicked: dialog.close()
                }
            }
        }
    }
}

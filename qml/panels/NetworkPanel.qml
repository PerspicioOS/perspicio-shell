// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
import QtQuick
import Perspicio.UI
import PerspicioShell

PanelWindow {
    id: panel

    property string asking: ""    // rede que está pedindo a senha
    readonly property string settingsApp: "kcm_networkmanagement.desktop"

    heading: qsTr("Rede")
    headerExtras: SettingSwitch {
        visible: Network.hasWireless
        enabled: !Network.wirelessBlocked
        text: qsTr("Wi-Fi")
        checked: Network.wirelessEnabled
        onToggled: checked => Network.wirelessEnabled = checked
    }

    Component.onCompleted: Network.scan()
    Connections {
        target: Network
        function onConnected() { panel.asking = "" }
    }

    Text {
        width: parent.width
        leftPadding: 4
        bottomPadding: 4
        text: Network.wirelessBlocked ? qsTr("O Wi-Fi está bloqueado pelo teclado ou por uma chave do computador") : Network.summary
        textFormat: Text.PlainText
        wrapMode: Text.WordWrap
        color: Theme.subtext
        font.pixelSize: Theme.fontSmall
    }
    Text {
        width: parent.width
        leftPadding: 4
        bottomPadding: 4
        visible: text !== ""
        text: Network.error
        wrapMode: Text.WordWrap
        color: Theme.danger
        font.pixelSize: Theme.fontSmall
    }

    ListView {
        id: list
        width: parent.width
        height: Math.min(contentHeight, 304)
        visible: count > 0
        clip: true
        spacing: 2
        boundsBehavior: Flickable.StopAtBounds
        model: Network.networks

        delegate: Column {
            id: item
            required property string ssid
            required property string strengthIcon
            required property bool secured
            required property bool supported
            required property bool known
            required property bool active
            required property bool connecting
            readonly property bool open: panel.asking === ssid

            function submit() {
                if (Network.passwordIsValid(password.text))
                    Network.connectTo(ssid, password.text)
            }

            width: list.width
            spacing: 4

            PanelRow {
                icon: item.strengthIcon
                text: item.ssid
                checked: item.active
                onClicked: {
                    if (item.active)
                        Network.disconnectWifi()
                    else if (!item.supported)
                        ShellControl.launch(panel.settingsApp)
                    else if (item.known || !item.secured)
                        Network.connectTo(item.ssid)
                    else
                        panel.asking = item.open ? "" : item.ssid
                }
                Text {
                    visible: text !== ""
                    text: item.active ? qsTr("Desconectar") : item.connecting ? qsTr("Conectando…")
                        : !item.supported ? qsTr("Configurar") : ""
                    color: Theme.subtext
                    font.pixelSize: Theme.fontCaption
                }
                Glyph { visible: item.secured && !item.active; name: "lock"; size: 14; color: Theme.subtext }
            }
            Row {
                visible: item.open && !item.known
                width: parent.width
                spacing: 8
                bottomPadding: 6
                GlassTextField {
                    id: password
                    width: parent.width - connectButton.width - parent.spacing
                    height: connectButton.height
                    echoMode: TextInput.Password
                    placeholderText: qsTr("Senha da rede")
                    inputMethodHints: Qt.ImhSensitiveData | Qt.ImhNoPredictiveText | Qt.ImhNoAutoUppercase
                    onAccepted: item.submit()
                    onVisibleChanged: { clear(); if (visible) forceActiveFocus() }
                }
                PillButton {
                    id: connectButton
                    text: qsTr("Conectar")
                    primary: true
                    enabled: Network.passwordIsValid(password.text) && !item.connecting
                    opacity: enabled ? 1 : Theme.opacityDisabled
                    onClicked: item.submit()
                }
            }
        }
    }
    Text {
        visible: Network.hasWireless && Network.wirelessEnabled && list.count === 0
        width: parent.width
        horizontalAlignment: Text.AlignHCenter
        topPadding: 10
        bottomPadding: 14
        text: qsTr("Procurando redes…")
        color: Theme.subtext
        font.pixelSize: Theme.fontSmall
    }
    PanelRow {
        visible: ShellControl.hasApp(panel.settingsApp)
        icon: "computer"
        text: qsTr("Configurações de rede")
        onClicked: { ShellControl.launch(panel.settingsApp); Panels.close() }
    }
}

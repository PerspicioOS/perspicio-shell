// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
import QtQuick
import Perspicio.UI
import PerspicioShell

// Bateria e sessão. Sair, reiniciar e desligar pedem uma confirmação no próprio painel.
PanelWindow {
    id: panel

    property string confirming: ""
    readonly property var questions: ({
        logout: { title: qsTr("Sair da sessão?"), button: qsTr("Sair"), run: () => Session.logout() },
        reboot: { title: qsTr("Reiniciar o computador?"), button: qsTr("Reiniciar"), run: () => Session.reboot() },
        powerOff: { title: qsTr("Desligar o computador?"), button: qsTr("Desligar"), run: () => Session.powerOff() }
    })

    heading: confirming !== "" ? questions[confirming].title : Battery.present ? qsTr("Bateria: %1%").arg(Battery.percentage) : qsTr("Energia")
    contentWidth: 240

    function run(action) { Panels.close(); action() }

    Text {
        visible: Battery.present && text !== "" && panel.confirming === ""
        width: parent.width
        leftPadding: 4
        bottomPadding: 4
        text: Battery.description
        wrapMode: Text.WordWrap
        color: Theme.subtext
        font.pixelSize: Theme.fontSmall
    }
    Column {
        visible: panel.confirming === ""
        width: parent.width
        spacing: 2
        PanelRow { icon: "lock"; text: qsTr("Bloquear"); onClicked: panel.run(() => Session.lock()) }
        PanelRow { visible: Session.canSuspend; icon: "suspend"; text: qsTr("Suspender"); onClicked: panel.run(() => Session.suspend()) }
        PanelRow { icon: "logout"; text: qsTr("Sair"); onClicked: panel.confirming = "logout" }
        PanelRow { visible: Session.canReboot; icon: "restart"; text: qsTr("Reiniciar"); onClicked: panel.confirming = "reboot" }
        PanelRow { visible: Session.canPowerOff; icon: "power"; text: qsTr("Desligar"); onClicked: panel.confirming = "powerOff" }
    }
    Column {
        visible: panel.confirming !== ""
        width: parent.width
        spacing: 12
        Text {
            width: parent.width
            leftPadding: 4
            text: qsTr("Os aplicativos abertos serão fechados. Quem tiver algo por salvar vai perguntar antes.")
            wrapMode: Text.WordWrap
            color: Theme.subtext
            font.pixelSize: Theme.fontSmall
        }
        Row {
            anchors.right: parent.right
            spacing: 8
            PillButton { text: qsTr("Cancelar"); onClicked: panel.confirming = "" }
            PillButton {
                text: panel.confirming !== "" ? panel.questions[panel.confirming].button : ""
                primary: true
                onClicked: panel.run(panel.questions[panel.confirming].run)
            }
        }
        Item { width: 1; height: 1 }
    }
}

// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
import QtQuick
import Perspicio.UI
import PerspicioShell

PanelWindow {
    id: panel
    heading: qsTr("Notificações")
    contentWidth: 330
    headerExtras: SettingSwitch {
        text: qsTr("Não perturbe")
        checked: Notifications.doNotDisturb
        onToggled: checked => Notifications.doNotDisturb = checked
    }

    ListView {
        id: list
        width: parent.width
        height: Math.min(contentHeight, 400)
        visible: count > 0
        clip: true
        spacing: 6
        boundsBehavior: Flickable.StopAtBounds
        model: Notifications
        delegate: Rectangle {
            id: card
            required property int notificationId
            required property string appName
            required property string iconName
            required property string summary
            required property string body
            required property var actions
            required property date time

            width: list.width
            height: content.height + 20
            radius: Theme.itemRadius
            color: Theme.fieldBg

            TapHandler { onTapped: Notifications.invoke(card.notificationId, "default") }
            NotificationContent {
                id: content
                x: 10; y: 10
                width: parent.width - 20
                notificationId: card.notificationId
                appName: card.appName
                iconName: card.iconName
                summary: card.summary
                body: card.body
                actions: card.actions
                time: card.time
            }
            IconButton {
                anchors { right: parent.right; top: parent.top; margins: 4 }
                width: 24; height: 24
                scale: 0.8
                icon: "close"
                accessibleName: qsTr("Dispensar")
                onClicked: Notifications.dismiss(card.notificationId)
            }
        }
    }
    EmptyState {
        width: parent.width
        height: 90
        visible: list.count === 0
        message: qsTr("Nenhuma notificação")
    }
    Row {
        visible: list.count > 0
        anchors.right: parent.right
        topPadding: 6
        PillButton { text: qsTr("Limpar tudo"); onClicked: Notifications.clear() }
    }
}

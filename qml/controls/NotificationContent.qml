// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
import QtQuick
import Perspicio.UI
import PerspicioShell

// Conteúdo de uma notificação, igual no aviso flutuante e na lista. Só texto puro.
Item {
    id: item

    required property int notificationId
    required property string appName
    required property string iconName
    required property string summary
    required property string body
    required property var actions
    required property date time
    property int maximumLines: 4

    implicitHeight: Math.max(picture.height, texts.height)

    AppIcon { id: picture; size: 32; name: item.iconName; visible: item.iconName !== "" }
    Column {
        id: texts
        anchors { left: picture.visible ? picture.right : parent.left; leftMargin: picture.visible ? 12 : 0; right: parent.right }
        spacing: 3

        Text {
            width: parent.width - 26
            text: (item.appName !== "" ? item.appName + " · " : "") + item.time.toLocaleTimeString(Qt.locale(), Locale.ShortFormat)
            textFormat: Text.PlainText
            elide: Text.ElideRight
            color: Theme.subtext
            font.pixelSize: Theme.fontCaption
        }
        Text {
            width: parent.width
            visible: text !== ""
            text: item.summary
            textFormat: Text.PlainText
            wrapMode: Text.Wrap
            maximumLineCount: 2
            elide: Text.ElideRight
            color: Theme.text
            font { pixelSize: Theme.fontBody; bold: true }
        }
        Text {
            width: parent.width
            visible: text !== ""
            text: item.body
            textFormat: Text.PlainText
            wrapMode: Text.Wrap
            maximumLineCount: item.maximumLines
            elide: Text.ElideRight
            color: Theme.text
            font.pixelSize: Theme.fontSmall
        }
        Flow {
            width: parent.width
            topPadding: 5
            spacing: 8
            visible: item.actions.length > 0
            Repeater {
                model: item.actions
                delegate: PillButton {
                    required property var modelData
                    text: modelData.text
                    onClicked: Notifications.invoke(item.notificationId, modelData.key)
                }
            }
        }
    }
}

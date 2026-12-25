// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
import QtQuick
import Perspicio.UI
import PerspicioShell

// Linha clicável dos painéis, com as medidas do SidebarItem da Perspicio UI (que usa imagens, e não
// ícones de traço). Os filhos ficam à direita do texto.
Rectangle {
    id: row

    property string icon
    property string text
    property bool danger: false
    property bool checked: false
    default property alias extras: extrasRow.data
    signal clicked()

    width: parent ? parent.width : 0
    implicitHeight: Theme.sidebarItemHeight
    radius: Theme.itemRadius
    opacity: enabled ? 1 : Theme.opacityDisabled
    color: tap.pressed ? Theme.selected : (hover.hovered && enabled ? Theme.hover : "transparent")

    activeFocusOnTab: true
    Accessible.role: Accessible.Button
    Accessible.name: text
    Accessible.onPressAction: clicked()
    Keys.onPressed: event => {
        if (event.key === Qt.Key_Space || event.key === Qt.Key_Return || event.key === Qt.Key_Enter) {
            row.clicked()
            event.accepted = true
        }
    }

    Glyph {
        id: glyph
        x: 10
        anchors.verticalCenter: parent.verticalCenter
        name: row.icon
        size: 18
        color: row.danger ? Theme.danger : Theme.text
    }
    Text {
        anchors { left: glyph.right; leftMargin: 10; right: extrasRow.left; rightMargin: 6; verticalCenter: parent.verticalCenter }
        text: row.text
        textFormat: Text.PlainText
        elide: Text.ElideRight
        color: row.danger ? Theme.danger : Theme.text
        font.pixelSize: Theme.fontBody
    }
    Row {
        id: extrasRow
        anchors { right: parent.right; rightMargin: 10; verticalCenter: parent.verticalCenter }
        spacing: 8
        Glyph { visible: row.checked; name: "check"; size: 16; color: Theme.accent }
    }

    HoverHandler { id: hover; cursorShape: Qt.PointingHandCursor }
    TapHandler { id: tap; onTapped: row.clicked() }
    FocusRing { shown: row.activeFocus; radius: row.radius + 3 }
}

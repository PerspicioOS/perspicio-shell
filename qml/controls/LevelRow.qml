// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
import QtQuick
import Perspicio.UI
import PerspicioShell

// Ícone, GlassSlider e porcentagem: volume e brilho
Item {
    id: row

    property string icon
    property string accessibleName: ""    // vazio: o ícone é só decorativo
    property string label
    property real value: 0
    property real from: 0
    property bool dimmed: false
    signal iconClicked()
    signal moved(real value)

    width: parent ? parent.width : 0
    implicitHeight: 40

    IconButton {
        id: button
        anchors.verticalCenter: parent.verticalCenter
        icon: row.icon
        accessibleName: row.accessibleName
        enabled: row.accessibleName !== ""
        onClicked: row.iconClicked()
    }
    GlassSlider {
        id: slider
        anchors { left: button.right; leftMargin: 8; right: percent.left; rightMargin: 8; verticalCenter: parent.verticalCenter }
        opacity: row.dimmed ? Theme.opacityDisabled : 1
        from: row.from
        to: 1
        stepSize: 0.01
        Accessible.name: row.label
        onMoved: row.moved(value)
        // Enquanto está sendo arrastado, manda ele; fora disso, acompanha o sistema
        Binding on value { when: !slider.pressed; value: row.value }
    }
    Text {
        id: percent
        anchors { right: parent.right; rightMargin: 4; verticalCenter: parent.verticalCenter }
        width: 38
        horizontalAlignment: Text.AlignRight
        text: Math.round(row.value * 100) + "%"
        color: Theme.subtext
        font.pixelSize: Theme.fontSmall
    }
}

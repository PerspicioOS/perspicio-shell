// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
import QtQuick
import Perspicio.UI
import PerspicioShell

PanelWindow {
    id: panel
    heading: qsTr("Brilho")
    contentWidth: 260
    Component.onCompleted: Brightness.refresh()

    Repeater {
        id: displays
        model: Brightness.displays
        delegate: Column {
            id: item
            required property var modelData
            required property int index
            width: parent.width
            Text {
                visible: displays.count > 1
                leftPadding: 4
                text: item.modelData.label
                textFormat: Text.PlainText
                color: Theme.subtext
                font.pixelSize: Theme.fontCaption
            }
            LevelRow {
                icon: "brightness"
                label: item.modelData.label
                from: 0.01
                value: item.modelData.ratio
                onMoved: value => Brightness.set(item.index, value)
            }
        }
    }
    EmptyState {
        width: parent.width
        height: 60
        visible: displays.count === 0
        message: qsTr("Nenhuma tela com brilho ajustável")
    }
}

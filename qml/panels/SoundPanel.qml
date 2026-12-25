// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
import QtQuick
import Perspicio.UI
import PerspicioShell

PanelWindow {
    id: panel
    heading: qsTr("Som")
    contentWidth: 260

    LevelRow {
        visible: Audio.available
        icon: Audio.muted ? "volume-muted" : Audio.volume < 0.5 ? "volume-1" : "volume-2"
        accessibleName: Audio.muted ? qsTr("Ativar o som") : qsTr("Deixar mudo")
        value: Audio.volume
        dimmed: Audio.muted
        onIconClicked: Audio.muted = !Audio.muted
        onMoved: value => Audio.volume = value
    }
    Separator { width: parent.width; visible: outputs.count > 1 }
    Repeater {
        id: outputs
        model: Audio.outputs
        delegate: PanelRow {
            required property var modelData
            required property int index
            visible: outputs.count > 1
            icon: "volume-0"
            text: modelData.name
            checked: modelData.current
            onClicked: Audio.selectOutput(index)
        }
    }
    EmptyState {
        width: parent.width
        height: 60
        visible: !Audio.available
        message: qsTr("Nenhuma saída de som encontrada")
    }
}

// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
import QtQuick
import Perspicio.UI
import PerspicioShell

// Um aplicativo na dock: só o ícone, com o nome na dica e uma bolinha branca enquanto estiver aberto.
Item {
    id: item

    required property int index
    required property string appId
    required property string name
    required property string iconName
    required property bool pinned
    required property bool canPin
    required property int windows
    required property bool active
    required property bool attention

    property bool menuOpen: false
    property Item row
    readonly property bool dragging: drag.active
    signal menuRequested()

    width: 44
    height: 40
    z: dragging ? 1 : 0
    Accessible.role: Accessible.Button
    Accessible.name: windows > 0 ? qsTr("%1, em execução").arg(name) : name
    Accessible.onPressAction: DockModel.activate(index)

    // Reordenação: o item segue o mouse e troca de lugar ao passar da metade do vizinho
    property real _startX: 0
    function _swap() {
        const center = _startX + drag.activeTranslation.x + width / 2
        for (const other of row.children) {
            if (other === item || other.index === undefined)
                continue
            const middle = other.x + other.width / 2
            if ((other.index === index + 1 && center > middle) || (other.index === index - 1 && center < middle)) {
                DockModel.move(index, other.index)
                return
            }
        }
    }

    Item {
        id: body
        x: drag.active ? item._startX + drag.activeTranslation.x - item.x : 0
        width: parent.width
        height: parent.height

        AppIcon {
            id: picture
            anchors.centerIn: parent
            size: 26
            name: item.iconName
            // Sem quadrado de destaque, quem responde ao mouse é o próprio ícone
            scale: tap.pressed ? 0.94 : hover.hovered || item.dragging ? 1.12 : 1
            Behavior on scale { NumberAnimation { duration: Theme.durationPress } }
        }
        // Aberto, mesmo minimizado: bolinha branca. Pedindo atenção: a mesma, em vermelho.
        // No tema claro, um halo escuro leve a separa do vidro, que também é claro.
        Rectangle {
            anchors { horizontalCenter: parent.horizontalCenter; bottom: parent.bottom; bottomMargin: -2 }
            visible: item.windows > 0
            width: 6
            height: 6
            radius: 3
            color: Theme.dark ? "transparent" : Qt.rgba(0, 0, 0, 0.35)
            Rectangle {
                anchors.centerIn: parent
                width: 4
                height: 4
                radius: 2
                color: item.attention ? Theme.danger : "#FFFFFF"
            }
        }
    }

    HoverHandler { id: hover }
    TapHandler { id: tap; longPressThreshold: 0; onTapped: { Panels.close(); DockModel.activate(item.index) } }
    TapHandler { acceptedButtons: Qt.MiddleButton; onTapped: DockModel.launchNew(item.index) }
    TapHandler { acceptedButtons: Qt.RightButton; onTapped: item.menuRequested() }
    DragHandler {
        id: drag
        target: null
        yAxis.enabled: false
        onActiveChanged: if (active) item._startX = item.x
        onActiveTranslationChanged: if (active) item._swap()
    }
    Tip {
        above: true
        shown: hover.hovered && !item.dragging && !item.menuOpen && !tap.pressed
        text: item.name
    }
}

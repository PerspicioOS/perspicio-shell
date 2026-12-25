// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
// Mesmo desenho do IconButton da PStore e do Pulse, e do ToolbarButton da Perspicio UI (que só
// aceita ícones de texto): 34 × 34, raio 10
import QtQuick
import Perspicio.UI
import PerspicioShell

Rectangle {
    id: btn

    property string icon
    property string accessibleName
    signal clicked()

    implicitWidth: Theme.toolbarButtonSize
    implicitHeight: Theme.toolbarButtonSize
    radius: Theme.itemRadius
    color: tap.pressed ? Theme.selected : (hover.hovered ? Theme.hover : "transparent")

    activeFocusOnTab: true
    Accessible.role: Accessible.Button
    Accessible.name: accessibleName
    Accessible.onPressAction: clicked()
    Keys.onPressed: event => {
        if (event.key === Qt.Key_Space || event.key === Qt.Key_Return || event.key === Qt.Key_Enter) {
            btn.clicked()
            event.accepted = true
        }
    }

    Glyph { anchors.centerIn: parent; name: btn.icon; size: 18 }
    HoverHandler { id: hover; cursorShape: Qt.PointingHandCursor }
    // Toma o clique só para si: em volta pode haver outra área clicável, como o cartão de um aviso
    TapHandler { id: tap; gesturePolicy: TapHandler.ReleaseWithinBounds; onTapped: btn.clicked() }
    FocusRing { shown: btn.activeFocus; radius: btn.radius + 3 }
}

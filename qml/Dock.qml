// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
import QtQuick
import QtQml
import Perspicio.UI
import org.kde.layershell 1.0 as LayerShell
import PerspicioShell

// Dock de um monitor: a dock em si, a faixa de 1 px que a chama de volta quando está escondida e a
// decisão de quando esconder. Só aplicativos fixados e em execução.
QtObject {
    id: root

    required property var targetScreen
    readonly property bool busy: dock.hovered || dock.menuOpen || dock.dragging || edgeHover.hovered
    property bool called: false      // trazida de volta pelo mouse
    readonly property bool shown: DockModel.count > 0 && (!overlap.covered || called)

    onBusyChanged: if (busy) leave.stop(); else if (called) leave.restart()

    readonly property Overlap overlap: Overlap {
        id: overlap
        area: root.targetScreen ? Qt.rect(root.targetScreen.virtualX + (root.targetScreen.width - dock.width) / 2,
                                          root.targetScreen.virtualY + root.targetScreen.height - dock.height - dock.margin,
                                          dock.width, dock.height + dock.margin) : Qt.rect(0, 0, 0, 0)
        onCoveredChanged: if (covered && root.busy) root.called = true; else if (!covered) root.called = false
    }
    // Um pouco de folga antes de esconder, para o mouse poder escapar por um instante
    readonly property Timer leave: Timer { id: leave; interval: 600; onTriggered: root.called = false }

    readonly property DockWindow dock: DockWindow {
        id: dock
        screen: root.targetScreen
        visible: root.shown
    }

    readonly property Window edge: Window {
        id: edge
        screen: root.targetScreen
        visible: DockModel.count > 0 && overlap.covered
        width: dock.width
        height: 1
        color: "transparent"
        flags: Qt.FramelessWindowHint
        title: qsTr("Borda da dock")
        LayerShell.Window.scope: "dock"
        LayerShell.Window.layer: LayerShell.Window.LayerTop
        LayerShell.Window.anchors: LayerShell.Window.AnchorBottom
        LayerShell.Window.exclusionZone: -1
        LayerShell.Window.keyboardInteractivity: LayerShell.Window.KeyboardInteractivityNone

        HoverHandler { id: edgeHover }
        // Encostar de passagem não chama a dock
        Timer { interval: 120; running: edgeHover.hovered; onTriggered: root.called = true }
    }
}

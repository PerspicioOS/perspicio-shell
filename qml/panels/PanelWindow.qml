// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
import QtQuick
import Perspicio.UI
import org.kde.layershell 1.0 as LayerShell
import PerspicioShell

// Base dos painéis flutuantes: a GlassWindow da biblioteca (vidro, desfoque, borda e cantos), presa
// logo abaixo da barra. Fecha com Esc, ao clicar fora ou ao abrir outro painel.
GlassWindow {
    id: panel

    property string heading
    property int contentWidth: 300
    readonly property int gap: 6
    property bool ownEscape: false    // o próprio painel decide o que Esc faz
    default property alias body: column.data
    property alias headerExtras: headerRow.data

    resizable: false
    width: contentWidth + Theme.dialogPadding + 2
    height: column.height + (heading !== "" ? header.height : 0) + 24
    title: heading
    x: screen ? screen.virtualX + screen.width - width - gap : 0    // só informa o Qt; quem posiciona é o KWin
    y: screen ? screen.virtualY + 28 + gap : 0

    LayerShell.Window.scope: "perspicio-panel"
    LayerShell.Window.layer: LayerShell.Window.LayerTop
    LayerShell.Window.anchors: LayerShell.Window.AnchorTop | LayerShell.Window.AnchorRight
    LayerShell.Window.margins.top: gap
    // Centralizado no botão que o abriu, sem passar da borda da tela
    LayerShell.Window.margins.right: Panels.anchor > 0 && screen
        ? Math.max(gap, Math.min(screen.width - width - gap, screen.width - Panels.anchor - width / 2)) : gap
    LayerShell.Window.keyboardInteractivity: LayerShell.Window.KeyboardInteractivityOnDemand

    property bool _wasActive: false
    onActiveChanged: {
        if (active)
            _wasActive = true
        else if (_wasActive)
            Panels.close()
    }
    Component.onCompleted: ShellControl.prepare(panel, Qt.TopEdge)

    Shortcut { enabled: !panel.ownEscape; sequences: [StandardKey.Cancel]; onActivated: Panels.close() }

    Item {
        id: header
        visible: panel.heading !== ""
        x: 12
        y: 8
        width: parent.width - 24
        height: 40
        Text {
            anchors { left: parent.left; leftMargin: 4; right: headerRow.left; rightMargin: 8; verticalCenter: parent.verticalCenter }
            text: panel.heading
            color: Theme.text
            font { pixelSize: Theme.fontLarge; bold: true }
            elide: Text.ElideRight
        }
        Row {
            id: headerRow
            anchors { right: parent.right; verticalCenter: parent.verticalCenter }
            spacing: 4
        }
    }
    Column {
        id: column
        x: 12
        y: panel.heading !== "" ? header.y + header.height : 11
        width: parent.width - 24
        spacing: 4
    }
}

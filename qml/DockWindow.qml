// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
import QtQuick
import QtQuick.Controls.Basic
import Perspicio.UI
import org.kde.layershell 1.0 as LayerShell
import PerspicioShell

GlassWindow {
    id: dock

    readonly property alias hovered: hover.hovered
    readonly property bool menuOpen: menu.visible
    property bool dragging: false
    readonly property int margin: 10

    // Largura máxima dos ícones; se houver mais aplicativos do que cabem, a dock rola
    readonly property real available: (screen?.width ?? 0) * 0.94 - 18

    resizable: false
    width: Math.min(available, strip.width) + 18
    height: 52
    // Quem posiciona a dock é o KWin; x e y só contam ao Qt onde ela está, para os menus e as dicas
    // abrirem do lado certo
    x: screen ? screen.virtualX + Math.round((screen.width - width) / 2) : 0
    y: screen ? screen.virtualY + screen.height - height - margin : 0
    title: qsTr("Dock")

    LayerShell.Window.scope: "dock"
    LayerShell.Window.layer: LayerShell.Window.LayerTop
    LayerShell.Window.anchors: LayerShell.Window.AnchorBottom
    LayerShell.Window.margins.bottom: margin
    LayerShell.Window.keyboardInteractivity: LayerShell.Window.KeyboardInteractivityNone
    Component.onCompleted: ShellControl.prepare(dock, Qt.BottomEdge)

    HoverHandler { id: hover }

    Flickable {
        anchors { fill: parent; leftMargin: 8; rightMargin: 8 }
        contentWidth: strip.width
        interactive: strip.width > width
        clip: interactive
        boundsBehavior: Flickable.StopAtBounds

        Row {
            id: strip
            y: 5
            spacing: 4
            Repeater {
                model: DockModel
                delegate: DockItem {
                    menuOpen: dock.menuOpen
                    row: strip
                    onDraggingChanged: dock.dragging = dragging
                    onMenuRequested: menu.openFor(this)
                }
            }
        }
    }

    GlassMenu {
        id: menu

        property int row: -1
        property string appId
        property bool pinned: false
        property bool canPin: true
        property bool running: false
        property var windows: []

        popupType: Popup.Window    // o menu é maior do que a dock e precisa sair dela
        // Altura calculada, e não medida: aberto, o menu precisa já nascer no lugar certo, longe do mouse
        readonly property int rows: (windows.length > 1 ? windows.length : 0) + (canPin ? 2 : 0) + (running ? 1 : 0)
        height: rows * Theme.menuItemHeight + (separator.visible ? separator.height : 0) + 2 * Theme.menuPadding
        x: parent ? Math.round((parent.width - width) / 2) : 0
        y: -height - 12

        function openFor(item) {
            Panels.close()
            currentIndex = -1
            row = item.index
            appId = item.appId
            pinned = item.pinned
            canPin = item.canPin
            running = item.windows > 0
            windows = DockModel.windowList(item.index)
            parent = item
            open()
        }

        Instantiator {
            model: menu.windows.length > 1 ? menu.windows : []
            delegate: GlassMenuItem {
                required property var modelData
                text: modelData.title
                onTriggered: DockModel.activateWindow(modelData.id)
            }
            onObjectAdded: (index, object) => menu.insertItem(index, object)
            onObjectRemoved: (index, object) => menu.removeItem(object)
        }
        GlassMenuSeparator { id: separator; visible: menu.windows.length > 1 }
        GlassMenuItem {
            text: menu.running ? qsTr("Nova janela") : qsTr("Abrir")
            visible: menu.canPin
            onTriggered: DockModel.launchNew(menu.row)
        }
        GlassMenuItem {
            text: menu.pinned ? qsTr("Desafixar da dock") : qsTr("Fixar na dock")
            visible: menu.canPin
            onTriggered: DockModel.setPinned(menu.appId, !menu.pinned)
        }
        GlassMenuItem {
            text: menu.windows.length > 1 ? qsTr("Fechar todas") : qsTr("Fechar")
            visible: menu.running
            onTriggered: DockModel.closeAll(menu.row)
        }
    }
}

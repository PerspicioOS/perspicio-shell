// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
import QtQuick
import Perspicio.UI
import PerspicioShell

// Ícones da bandeja do sistema, à esquerda dos indicadores
Row {
    id: tray

    required property var window

    spacing: 2

    Repeater {
        model: Tray
        delegate: Rectangle {
            id: cell

            required property int index
            required property string title
            required property string iconName
            required property bool shown
            required property string service
            required property string menuPath
            required property bool itemIsMenu

            // Posição na área de trabalho, para o programa abrir a janela dele por perto
            function globalX() { return Math.round((tray.window.screen?.virtualX ?? 0) + mapToItem(null, 0, 0).x) }
            function globalY() { return Math.round((tray.window.screen?.virtualY ?? 0) + tray.window.height) }
            function openMenu() {
                Panels.close()
                if (menuPath !== "")
                    menuLoader.open()
                else
                    Tray.contextMenu(index, globalX(), globalY())
            }

            visible: shown
            width: 26
            height: 22
            radius: Theme.menuItemRadius
            color: hover.hovered ? Theme.hover : "transparent"
            Accessible.role: Accessible.Button
            Accessible.name: title

            AppIcon { anchors.centerIn: parent; name: cell.iconName; size: 16 }
            HoverHandler { id: hover }
            TapHandler {
                onTapped: {
                    Panels.close()
                    if (cell.itemIsMenu)
                        cell.openMenu()
                    else
                        Tray.activate(cell.index, cell.globalX(), cell.globalY())
                }
            }
            TapHandler { acceptedButtons: Qt.RightButton; onTapped: cell.openMenu() }
            TapHandler {
                acceptedButtons: Qt.MiddleButton
                onTapped: Tray.secondaryActivate(cell.index, cell.globalX(), cell.globalY())
            }
            WheelHandler {
                acceptedDevices: PointerDevice.Mouse | PointerDevice.TouchPad
                onWheel: event => Tray.scroll(cell.index, event.angleDelta.y || event.angleDelta.x, !event.angleDelta.y)
            }
            Tip { shown: hover.hovered && Panels.current === "" && !menuLoader.menu; text: cell.title }

            TrayMenu { id: menuLoader; anchorItem: cell; service: cell.service; path: cell.menuPath }
        }
    }
}

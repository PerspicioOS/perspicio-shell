// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
import QtQuick
import QtQuick.Controls.Basic
import Perspicio.UI
import org.kde.layershell 1.0 as LayerShell
import PerspicioShell

// Lançador: pesquisa e grade em ordem alfabética, no canto superior esquerdo. Digitar já pesquisa;
// setas escolhem, Enter abre, Esc limpa a pesquisa e depois fecha.
PanelWindow {
    id: launcher

    readonly property int columns: 4

    title: qsTr("Aplicativos")
    contentWidth: 396
    ownEscape: true
    x: screen ? screen.virtualX + gap : 0
    LayerShell.Window.anchors: LayerShell.Window.AnchorTop | LayerShell.Window.AnchorLeft
    LayerShell.Window.margins.left: gap

    function launch(row) {
        apps.launch(row)
        Panels.close()
    }

    LauncherModel { id: apps; query: search.text; onQueryChanged: grid.currentIndex = 0 }

    SearchField {
        id: search
        width: parent.width
        placeholderText: qsTr("Pesquisar aplicativos")
        focus: true
        Component.onCompleted: forceActiveFocus()
        onAccepted: if (grid.count > 0) launcher.launch(Math.max(0, grid.currentIndex))
        Keys.onPressed: event => {
            event.accepted = true
            switch (event.key) {
            case Qt.Key_Down: grid.moveCurrentIndexDown(); break
            case Qt.Key_Up: grid.moveCurrentIndexUp(); break
            case Qt.Key_PageDown: grid.currentIndex = Math.min(grid.count - 1, grid.currentIndex + 4 * launcher.columns); break
            case Qt.Key_PageUp: grid.currentIndex = Math.max(0, grid.currentIndex - 4 * launcher.columns); break
            case Qt.Key_Tab: grid.moveCurrentIndexRight(); break
            case Qt.Key_Backtab: grid.moveCurrentIndexLeft(); break
            // Sem texto, as setas laterais andam na grade; com texto, movem o cursor da pesquisa
            case Qt.Key_Right: if (text === "") grid.moveCurrentIndexRight(); else event.accepted = false; break
            case Qt.Key_Left: if (text === "") grid.moveCurrentIndexLeft(); else event.accepted = false; break
            case Qt.Key_Escape: if (text !== "") clear(); else Panels.close(); break
            default: event.accepted = false
            }
        }
    }
    Item { width: 1; height: 4 }
    GridView {
        id: grid
        width: parent.width
        height: Math.min(4.5 * cellHeight, (launcher.screen?.height ?? 768) - 160)
        cellWidth: Math.floor(width / launcher.columns)
        cellHeight: 92
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        keyNavigationEnabled: false    // quem recebe as teclas é a pesquisa
        model: apps
        currentIndex: 0
        highlightMoveDuration: 0

        delegate: Rectangle {
            id: cell
            required property int index
            required property string appId
            required property string name
            required property string iconName

            width: grid.cellWidth - 4
            height: grid.cellHeight - 4
            radius: Theme.menuRadius
            color: tap.pressed ? Theme.selected : (GridView.isCurrentItem || hover.hovered ? Theme.hover : "transparent")
            Accessible.role: Accessible.Button
            Accessible.name: name
            Accessible.onPressAction: launcher.launch(index)

            AppIcon { id: picture; anchors.horizontalCenter: parent.horizontalCenter; y: 10; size: 40; name: cell.iconName }
            Text {
                anchors { top: picture.bottom; topMargin: 5; left: parent.left; right: parent.right; margins: 4 }
                text: cell.name
                textFormat: Text.PlainText
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.Wrap
                maximumLineCount: 2
                elide: Text.ElideRight
                lineHeight: 0.9
                color: Theme.text
                font.pixelSize: Theme.fontCaption
            }
            HoverHandler { id: hover }
            TapHandler { id: tap; onTapped: launcher.launch(cell.index) }
            TapHandler {
                acceptedButtons: Qt.RightButton
                onTapped: point => { menu.row = cell.index; menu.appId = cell.appId; menu.popup(cell, point.position.x, point.position.y) }
            }
        }
        ScrollBar.vertical: ScrollBar { policy: grid.contentHeight > grid.height ? ScrollBar.AsNeeded : ScrollBar.AlwaysOff }

        EmptyState {
            anchors.fill: parent
            visible: grid.count === 0
            message: qsTr("Nenhum aplicativo encontrado")
        }
    }
    GlassMenu {
        id: menu
        property int row: -1
        property string appId
        readonly property bool pinned: appId !== "" && visible && DockModel.isPinned(appId)
        GlassMenuItem { text: qsTr("Abrir"); onTriggered: launcher.launch(menu.row) }
        GlassMenuItem {
            text: menu.pinned ? qsTr("Desafixar da dock") : qsTr("Fixar na dock")
            onTriggered: DockModel.setPinned(menu.appId, !DockModel.isPinned(menu.appId))
        }
    }
}

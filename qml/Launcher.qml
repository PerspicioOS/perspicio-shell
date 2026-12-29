// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
import QtQuick
import QtQuick.Controls.Basic
import Perspicio.UI
import org.kde.layershell 1.0 as LayerShell
import PerspicioShell

// Superfície temporária por monitor. Não reserva espaço, não copia o papel de
// parede e não altera a geometria das janelas nem a dock.
Window {
    id: launcher
    objectName: "launcherWindow"

    width: screen ? screen.width : 0
    height: screen ? screen.height : 0
    x: screen ? screen.virtualX : 0
    y: screen ? screen.virtualY : 0
    flags: Qt.FramelessWindowHint
    color: "transparent"
    title: qsTr("Aplicativos")

    LayerShell.Window.scope: "perspicio-launcher"
    LayerShell.Window.layer: LayerShell.Window.LayerOverlay
    LayerShell.Window.anchors: LayerShell.Window.AnchorTop | LayerShell.Window.AnchorBottom
                               | LayerShell.Window.AnchorLeft | LayerShell.Window.AnchorRight
    LayerShell.Window.exclusionZone: -1
    // O mesmo modo de foco dos painéis: permite sair também clicando em outro monitor.
    LayerShell.Window.keyboardInteractivity: LayerShell.Window.KeyboardInteractivityOnDemand

    readonly property bool compact: width < 640 || height < 500
    readonly property int margin: Math.max(12, Math.min(64, Math.floor(width * 0.045)))
    readonly property int gridSpace: Math.max(1, Math.min(1600, width - margin * 2))
    readonly property int columns: Math.max(1, Math.floor(gridSpace / (compact ? 104 : 128)))
    readonly property int pageStep: Math.max(1, Math.floor(grid.height / grid.cellHeight)) * columns
    property bool _wasActive: false

    function closeLauncher() {
        if (Panels.isOpen("launcher", screen))
            Panels.close()
        else
            close()
    }
    onActiveChanged: {
        if (active) {
            _wasActive = true
            if (!menu.opened) search.forceActiveFocus()
        } else if (_wasActive && visible && !menu.opened && Panels.isOpen("launcher", screen)) {
            Panels.close()
        }
    }
    onClosing: if (Panels.isOpen("launcher", screen)) Panels.close()

    function launch(row) {
        // Nunca usa um índice inválido (por exemplo, após uma mudança do catálogo).
        const id = apps.appId(row)
        launchId(id)
    }
    function launchId(id) {
        if (id === "") return
        ShellControl.launch(id)
        closeLauncher()
    }
    function moveSelection(delta) {
        if (grid.count === 0) return
        grid.currentIndex = Math.max(0, Math.min(grid.count - 1, grid.currentIndex + delta))
        grid.positionViewAtIndex(grid.currentIndex, GridView.Contain)
    }

    // Desfoque nativo por superfície; sem capturas da tela, shaders ou texturas
    // de fundo adicionais. Quando indisponível, aplica o tom opaco da biblioteca
    // para que texto e ícones continuem legíveis sobre qualquer janela.
    WindowBlur {
        id: blur
        window: launcher
        radius: 0
        onAvailableChanged: if (launcher.visible) commitBlur.restart()
    }
    Timer {
        id: commitBlur
        interval: 80
        onTriggered: ShellControl.commit(launcher)
    }
    onWidthChanged: if (visible) commitBlur.restart()
    onHeightChanged: if (visible) commitBlur.restart()
    onVisibleChanged: {
        if (visible) {
            search.forceActiveFocus()
            commitBlur.restart()
        } else {
            commitBlur.stop()
        }
    }

    Rectangle {
        id: backdrop
        anchors.fill: parent
        readonly property color glass: Theme.windowBackground(blur.available)
        color: blur.available && !Theme.reduceTransparency ? glass
            : Qt.rgba(glass.r, glass.g, glass.b, 1)

        // Um grab passivo não disputa o clique com o delegate ou com o menu.
        // Só a área livre fora da grade e do cabeçalho pode fechar a janela.
        // Inclusive o canto do antigo botão da barra superior.
        TapHandler {
            acceptedButtons: Qt.LeftButton
            gesturePolicy: TapHandler.DragThreshold
            onTapped: point => {
                if (menu.visible)
                    return
                const pos = point.position
                if (header.contains(header.mapFromItem(backdrop, pos))
                        || grid.contains(grid.mapFromItem(backdrop, pos)))
                    return
                launcher.closeLauncher()
            }
        }
    }

    LauncherModel {
        id: apps
        objectName: "launcherModel"
        query: search.text
        onQueryChanged: {
            grid.currentIndex = count > 0 ? 0 : -1
            grid.positionViewAtBeginning()
        }
    }

    Item {
        id: header
        anchors { top: parent.top; topMargin: launcher.compact ? 16 : 32
                  horizontalCenter: parent.horizontalCenter }
        width: launcher.gridSpace
        height: Math.max(Theme.searchHeight, Theme.toolbarButtonSize)

        Text {
            anchors { left: parent.left; verticalCenter: parent.verticalCenter }
            visible: header.width >= 850
            text: launcher.title
            color: Theme.text
            font { pixelSize: Theme.fontHeader; weight: Font.DemiBold }
        }

        SearchField {
            id: search
            objectName: "launcherSearch"
            anchors.verticalCenter: parent.verticalCenter
            x: Math.max(0, Math.min((header.width - width) / 2, dismiss.x - 12 - width))
            width: Math.max(1, Math.min(440, header.width - Theme.toolbarButtonSize - 12))
            placeholderText: qsTr("Pesquisar aplicativos")
            focus: true
            Component.onCompleted: forceActiveFocus()
            onAccepted: if (grid.count > 0) launcher.launch(Math.max(0, grid.currentIndex))
            Keys.onPressed: event => {
                event.accepted = true
                switch (event.key) {
                case Qt.Key_Down: launcher.moveSelection(launcher.columns); break
                case Qt.Key_Up: launcher.moveSelection(-launcher.columns); break
                case Qt.Key_PageDown: launcher.moveSelection(launcher.pageStep); break
                case Qt.Key_PageUp: launcher.moveSelection(-launcher.pageStep); break
                case Qt.Key_Tab: launcher.moveSelection(event.modifiers & Qt.ShiftModifier ? -1 : 1); break
                case Qt.Key_Backtab: launcher.moveSelection(-1); break
                case Qt.Key_Right: if (text === "") launcher.moveSelection(1); else event.accepted = false; break
                case Qt.Key_Left: if (text === "") launcher.moveSelection(-1); else event.accepted = false; break
                case Qt.Key_Escape: if (text !== "") clear(); else launcher.closeLauncher(); break
                default: event.accepted = false
                }
            }
        }

        IconButton {
            id: dismiss
            objectName: "launcherClose"
            anchors { right: parent.right; verticalCenter: parent.verticalCenter }
            width: Theme.toolbarButtonSize
            height: width
            icon: "close"
            accessibleName: qsTr("Fechar lançador")
            activeFocusOnTab: false    // Tab continua navegando pelos aplicativos.
            onClicked: launcher.closeLauncher()
        }
    }

    GridView {
        id: grid
        objectName: "launcherGrid"
        anchors { top: header.bottom; topMargin: launcher.compact ? 16 : 36
                  horizontalCenter: parent.horizontalCenter }
        width: cellWidth * launcher.columns
        readonly property real availableHeight: Math.max(0, parent.height - header.y - header.height
                                                        - anchors.topMargin - (launcher.compact ? 12 : 24))
        // Linhas completas no repouso, sem metade de um ícone na borda da tela.
        height: Math.min(availableHeight, Math.max(cellHeight, Math.floor(availableHeight / cellHeight) * cellHeight))
        cellWidth: Math.max(1, Math.floor(launcher.gridSpace / launcher.columns))
        cellHeight: launcher.compact ? 100 : 116
        clip: true
        cacheBuffer: 0    // Só renderiza o necessário à área visível (e o item atual).
        boundsBehavior: Flickable.StopAtBounds
        keyNavigationEnabled: false
        model: apps
        currentIndex: count > 0 ? 0 : -1
        highlightMoveDuration: 0
        onCountChanged: {
            if (count === 0) currentIndex = -1
            else if (currentIndex < 0 || currentIndex >= count) currentIndex = 0
        }

        delegate: Rectangle {
            id: cell
            objectName: "launcherCell"
            required property int index
            required property string appId
            required property string name
            required property string iconName
            property string pressedId
            property string menuId

            width: Math.max(1, grid.cellWidth - 8)
            height: grid.cellHeight - 6
            radius: Theme.menuRadius
            color: tap.pressed ? Theme.selected : (GridView.isCurrentItem || hover.hovered ? Theme.hover : "transparent")
            Accessible.role: Accessible.Button
            Accessible.name: name
            Accessible.onPressAction: launcher.launchId(cell.appId)

            AppIcon {
                id: picture
                anchors.horizontalCenter: parent.horizontalCenter
                y: launcher.compact ? 8 : 10
                size: Math.min(launcher.compact ? 48 : 60, Math.max(1, cell.width - 12))
                name: cell.iconName
            }
            Text {
                anchors { top: picture.bottom; topMargin: 6; left: parent.left; right: parent.right; margins: 5 }
                text: cell.name
                textFormat: Text.PlainText
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.Wrap
                maximumLineCount: 2
                elide: Text.ElideRight
                color: Theme.text
                font.pixelSize: Theme.fontSmall
            }
            HoverHandler { id: hover; cursorShape: Qt.PointingHandCursor }
            TapHandler {
                id: tap
                acceptedButtons: Qt.LeftButton
                // Grab passivo: a rolagem por arraste continua disponível.
                gesturePolicy: TapHandler.DragThreshold
                onPressedChanged: if (pressed) cell.pressedId = cell.appId
                onTapped: if (cell.pressedId === cell.appId) launcher.launchId(cell.pressedId)
            }
            TapHandler {
                id: contextTap
                acceptedButtons: Qt.RightButton
                onPressedChanged: if (pressed) cell.menuId = cell.appId
                onTapped: point => {
                    if (cell.menuId !== cell.appId) return
                    menu.appId = cell.menuId
                    const p = cell.mapToItem(launcher.contentItem, point.position.x, point.position.y)
                    menu.popup(launcher.contentItem, p.x, p.y)
                }
            }
        }
        ScrollBar.vertical: ScrollBar {
            id: scroll
            width: 8
            padding: 2
            hoverEnabled: true
            policy: grid.contentHeight > grid.height ? ScrollBar.AlwaysOn : ScrollBar.AlwaysOff
            background: null
            contentItem: Rectangle {
                implicitWidth: 4
                radius: width / 2
                color: Theme.subtext
                opacity: scroll.pressed || scroll.hovered ? 0.75 : 0.35
            }
        }

        EmptyState {
            objectName: "launcherEmpty"
            anchors.fill: parent
            visible: grid.count === 0
            message: qsTr("Nenhum aplicativo encontrado")
        }
    }

    GlassMenu {
        id: menu
        objectName: "launcherMenu"
        // Não cria outra superfície Wayland nem disputa o foco com o lançador.
        popupType: Popup.Item
        // As duas ações estão sempre visíveis. O ListView do Menu pode iniciar
        // com contentHeight zero até o primeiro polish; reserve a altura real
        // desde a abertura, sem depender da criação tardia das linhas.
        height: count * Theme.menuItemHeight + topPadding + bottomPadding
        property string appId
        readonly property bool pinned: appId !== "" && visible && DockModel.isPinned(appId)
        onClosed: if (launcher.visible) search.forceActiveFocus()
        GlassMenuItem { text: qsTr("Abrir"); onTriggered: launcher.launchId(menu.appId) }
        GlassMenuItem {
            text: menu.pinned ? qsTr("Desafixar da dock") : qsTr("Fixar na dock")
            onTriggered: DockModel.setPinned(menu.appId, !DockModel.isPinned(menu.appId))
        }
    }
}

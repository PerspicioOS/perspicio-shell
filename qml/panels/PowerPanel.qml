// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
import QtQuick
import Perspicio.UI
import org.kde.layershell 1.0 as LayerShell
import PerspicioShell

// Ações de energia e sessão no centro do monitor escolhido. A superfície
// temporária não reserva área útil e não mantém uma cópia do fundo.
Window {
    id: panel
    objectName: "powerWindow"
    width: screen ? screen.width : 0
    height: screen ? screen.height : 0
    x: screen ? screen.virtualX : 0
    y: screen ? screen.virtualY : 0
    flags: Qt.FramelessWindowHint
    color: "transparent"
    title: qsTr("Energia e sessão")

    LayerShell.Window.scope: "perspicio-power"
    LayerShell.Window.layer: LayerShell.Window.LayerOverlay
    LayerShell.Window.anchors: LayerShell.Window.AnchorTop | LayerShell.Window.AnchorBottom
                               | LayerShell.Window.AnchorLeft | LayerShell.Window.AnchorRight
    LayerShell.Window.exclusionZone: -1
    LayerShell.Window.keyboardInteractivity: LayerShell.Window.KeyboardInteractivityOnDemand

    // O próprio serviço valida capacidades, autorização e encerramento
    // cooperativo. A injeção é usada pelos testes sem executar ações reais.
    property var sessionActions: Session
    property bool dispatched: false
    property bool _wasActive: false

    readonly property int padding: panel.width < 700 ? 16 : Theme.dialogPadding
    readonly property int gap: 8
    readonly property int actionCount: 2 + Number(sessionActions.canPowerOff)
                                        + Number(sessionActions.canReboot) + Number(sessionActions.canSuspend)
    readonly property int usableWidth: Math.max(1, width - 24 - padding * 2)
    readonly property int columns: Math.max(1, Math.min(actionCount,
        Math.floor((usableWidth + gap) / (88 + gap))))
    readonly property int tileWidth: Math.max(1, Math.min(112,
        Math.floor((usableWidth - gap * (columns - 1)) / columns)))
    readonly property int rows: Math.ceil(actionCount / columns)
    readonly property int tileHeight: Math.max(68, Math.min(100,
        Math.floor((height - 24 - padding * 2 - gap * (rows - 1)) / rows)))

    function dismiss() {
        if (Panels.isOpen("power", screen))
            Panels.close()
        else
            close()
    }

    function run(action) {
        // Nenhuma ação padrão, nenhuma contagem regressiva, nenhuma segunda
        // confirmação. Uma única ação explícita por abertura do painel.
        if (!visible || dispatched)
            return
        const service = sessionActions
        let execute
        switch (action) {
        case "powerOff": if (service.canPowerOff) execute = () => service.powerOff(); break
        case "reboot": if (service.canReboot) execute = () => service.reboot(); break
        case "suspend": if (service.canSuspend) execute = () => service.suspend(); break
        case "logout": execute = () => service.logout(); break
        case "lock": execute = () => service.lock(); break
        }
        if (!execute)
            return
        dispatched = true
        dismiss()
        execute()
    }

    function navigate(delta) {
        const tiles = [off, restart, suspend, logout, lock].filter(tile => tile.visible && tile.enabled)
        if (tiles.length === 0)
            return
        const current = tiles.findIndex(tile => tile.activeFocus)
        const next = current < 0 ? (delta < 0 ? tiles.length - 1 : 0)
            : (current + delta % tiles.length + tiles.length) % tiles.length
        tiles[next].forceActiveFocus()
    }

    onActiveChanged: {
        if (active) {
            _wasActive = true
            keyboard.forceActiveFocus()
        } else if (_wasActive && visible && Panels.isOpen("power", screen)) {
            Panels.close()
        }
    }
    onClosing: if (Panels.isOpen("power", screen)) Panels.close()

    WindowBlur {
        id: blur
        window: panel
        radius: 0
        onAvailableChanged: if (panel.visible) commitBlur.restart()
    }
    Timer {
        id: commitBlur
        interval: 80
        onTriggered: ShellControl.commit(panel)
    }
    onWidthChanged: if (visible) commitBlur.restart()
    onHeightChanged: if (visible) commitBlur.restart()
    onVisibleChanged: {
        if (visible) {
            dispatched = false
            keyboard.forceActiveFocus()
            commitBlur.restart()
        } else {
            commitBlur.stop()
        }
    }
    Connections {
        target: panel.sessionActions
        // Se um botão deixar de estar disponível, Enter não deve acionar
        // outro por ter recebido o foco automaticamente.
        function onChanged() { if (panel.visible) keyboard.forceActiveFocus() }
    }

    Item {
        id: keyboard
        anchors.fill: parent
        focus: true

        Keys.onPressed: event => {
            switch (event.key) {
            case Qt.Key_Escape: panel.dismiss(); break
            case Qt.Key_Tab: panel.navigate(event.modifiers & Qt.ShiftModifier ? -1 : 1); break
            case Qt.Key_Backtab:
            case Qt.Key_Left: panel.navigate(-1); break
            case Qt.Key_Right: panel.navigate(1); break
            case Qt.Key_Up: panel.navigate(-panel.columns); break
            case Qt.Key_Down: panel.navigate(panel.columns); break
            // Foco neutro ao abrir: Enter e Espaço não fazem nada até que
            // o usuário escolha deliberadamente um botão pelo teclado.
            case Qt.Key_Return:
            case Qt.Key_Enter:
            case Qt.Key_Space: break
            default: event.accepted = false; return
            }
            event.accepted = true
        }

        Rectangle {
            id: backdrop
            anchors.fill: parent
            readonly property color base: Theme.windowBackground(false)
            color: Theme.reduceTransparency ? Qt.rgba(base.r, base.g, base.b, 1) : Theme.scrim
            TapHandler {
                gesturePolicy: TapHandler.ReleaseWithinBounds
                onTapped: point => {
                    // Não fecha nem executa nada ao clicar no espaço entre botões.
                    const position = card.mapFromItem(backdrop, point.position.x, point.position.y)
                    if (!card.contains(position)) panel.dismiss()
                }
            }
        }

        GlassPanel {
            id: card
            objectName: "powerCard"
            anchors.centerIn: parent
            width: actions.implicitWidth + panel.padding * 2
            height: actions.implicitHeight + panel.padding * 2
            readonly property color glass: Theme.windowBackground(blur.available)
            color: blur.available && !Theme.reduceTransparency ? glass
                : Qt.rgba(glass.r, glass.g, glass.b, 1)

            Grid {
                id: actions
                objectName: "powerActions"
                anchors.centerIn: parent
                columns: panel.columns
                spacing: panel.gap

                ActionTile {
                    id: off
                    objectName: "powerOff"
                    action: "powerOff"; icon: "power"; label: qsTr("Desligar")
                    visible: panel.sessionActions.canPowerOff
                }
                ActionTile {
                    id: restart
                    objectName: "powerReboot"
                    action: "reboot"; icon: "restart"; label: qsTr("Reiniciar")
                    visible: panel.sessionActions.canReboot
                }
                ActionTile {
                    id: suspend
                    objectName: "powerSuspend"
                    action: "suspend"; icon: "suspend"; label: qsTr("Suspender")
                    visible: panel.sessionActions.canSuspend
                }
                ActionTile {
                    id: logout
                    objectName: "powerLogout"
                    action: "logout"; icon: "logout"; label: qsTr("Sair")
                }
                ActionTile {
                    id: lock
                    objectName: "powerLock"
                    action: "lock"; icon: "lock"; label: qsTr("Bloquear")
                }
            }
        }
    }

    component ActionTile: Rectangle {
        id: tile
        required property string action
        required property string icon
        required property string label
        width: panel.tileWidth
        height: panel.tileHeight
        radius: Theme.menuRadius
        color: tap.pressed ? Theme.selected : hover.hovered ? Theme.hover : Theme.fieldBg
        activeFocusOnTab: true
        Accessible.role: Accessible.Button
        Accessible.name: label
        Accessible.onPressAction: if (visible && enabled) panel.run(action)
        Keys.onPressed: event => {
            if (event.key === Qt.Key_Return || event.key === Qt.Key_Enter || event.key === Qt.Key_Space) {
                if (!event.isAutoRepeat && tile.visible && tile.enabled)
                    panel.run(tile.action)
                event.accepted = true
            } else {
                event.accepted = false
            }
        }

        Glyph {
            id: symbol
            anchors.horizontalCenter: parent.horizontalCenter
            y: Math.max(8, Math.floor((tile.height - size - caption.implicitHeight - 10) / 2))
            name: tile.icon
            size: tile.height < 90 ? 25 : 30
        }
        Text {
            id: caption
            anchors { top: symbol.bottom; topMargin: 10; left: parent.left; right: parent.right; margins: 4 }
            text: tile.label
            color: Theme.text
            font.pixelSize: Theme.fontBody
            horizontalAlignment: Text.AlignHCenter
            maximumLineCount: 1
            elide: Text.ElideRight
        }
        FocusRing { shown: tile.activeFocus; radius: tile.radius + 3 }
        HoverHandler { id: hover; cursorShape: Qt.PointingHandCursor }
        TapHandler {
            id: tap
            gesturePolicy: TapHandler.ReleaseWithinBounds
            onTapped: panel.run(tile.action)
        }
    }
}

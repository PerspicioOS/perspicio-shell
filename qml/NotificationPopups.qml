// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
import QtQuick
import QtQml
import Perspicio.UI
import org.kde.layershell 1.0 as LayerShell
import PerspicioShell

// Avisos flutuantes, um abaixo do outro no canto superior direito. Cada um é uma janela pequena: o
// espaço entre eles continua clicável. Nenhum toma o foco do que a pessoa está fazendo.
QtObject {
    id: root

    readonly property int limit: 4
    property var windows: []

    function arrange() {
        let y = 8
        let shown = 0
        for (const popup of windows) {
            popup.fits = shown < limit
            popup.offset = y
            if (popup.fits) {
                y += popup.height + 8
                ++shown
            }
        }
    }
    function add(popup) { windows = [popup, ...windows]; arrange() }
    function remove(popup) { windows = windows.filter(other => other !== popup); arrange() }

    readonly property Instantiator items: Instantiator {
        model: Notifications
        delegate: QtObject {
            id: entry
            required property int notificationId
            required property string appName
            required property string iconName
            required property string summary
            required property string body
            required property var actions
            required property date time
            required property bool critical
            required property bool popup

            // A janela só existe enquanto o aviso está flutuando
            readonly property Instantiator window: Instantiator {
                active: entry.popup
                delegate: root.popupComponent
                onObjectAdded: (index, object) => object.entry = entry
            }
        }
    }

    readonly property Component popupComponent: Component {
        GlassWindow {
            id: win

            property var entry: null
            property int offset: 8
            property bool fits: true

            resizable: false
            // Com um painel aberto no mesmo canto, os avisos esperam ele fechar
            visible: entry !== null && fits && (Panels.current === "" || Panels.current === "launcher")
            screen: Panels.lastScreen ?? Application.screens[0]
            width: 360
            height: content.height + 28
            title: qsTr("Notificação")

            LayerShell.Window.scope: "notification"
            // Avisos comuns não cobrem a tela cheia nem os menus; os críticos, sim
            LayerShell.Window.layer: entry?.critical ? LayerShell.Window.LayerOverlay : LayerShell.Window.LayerTop
            LayerShell.Window.anchors: LayerShell.Window.AnchorTop | LayerShell.Window.AnchorRight
            LayerShell.Window.margins.top: offset
            LayerShell.Window.margins.right: 8
            LayerShell.Window.keyboardInteractivity: LayerShell.Window.KeyboardInteractivityNone

            onHeightChanged: root.arrange()
            onOffsetChanged: Qt.callLater(ShellControl.commit, win)    // a margem nova só vale depois de enviada
            Component.onCompleted: { ShellControl.prepare(win, Qt.RightEdge); root.add(win) }
            Component.onDestruction: root.remove(win)

            HoverHandler { onHoveredChanged: if (win.entry) Notifications.hold(win.entry.notificationId, hovered) }
            TapHandler { onTapped: if (win.entry) Notifications.invoke(win.entry.notificationId, "default") }
            NotificationContent {
                id: content
                x: 14; y: 13
                width: parent.width - 28
                notificationId: win.entry?.notificationId ?? 0
                appName: win.entry?.appName ?? ""
                iconName: win.entry?.iconName ?? ""
                summary: win.entry?.summary ?? ""
                body: win.entry?.body ?? ""
                actions: win.entry?.actions ?? []
                time: win.entry?.time ?? new Date()
            }
            IconButton {
                anchors { right: parent.right; top: parent.top; margins: 6 }
                width: 24; height: 24
                scale: 0.8
                icon: "close"
                accessibleName: qsTr("Dispensar")
                onClicked: if (win.entry) Notifications.dismiss(win.entry.notificationId)
            }
        }
    }
}

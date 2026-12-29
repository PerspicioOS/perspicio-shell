// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
import QtQuick
import QtQml
import Perspicio.UI
import org.kde.layershell 1.0 as LayerShell
import PerspicioShell

// Uma única superfície, criada quando o nível muda, descartada após a indicação.
QtObject {
    id: root
    property var window: null

    function show(kind, percent, muted) {
        const target = Panels.lastScreen
        if (!target) return
        if (window && window.screen?.name !== target.name) expire()
        if (!window) window = surface.createObject(root, { screen: target })
        if (!window) return
        window.kind = kind
        window.percent = percent
        window.muted = muted
        window.visible = true
        timeout.restart()
    }
    function expire() {
        timeout.stop()
        if (!window) return
        window.visible = false
        window.destroy()
        window = null
    }

    readonly property Timer timeout: Timer { interval: 1400; onTriggered: root.expire() }
    readonly property Connections audio: Connections {
        target: Audio
        function onLevelChanged(percent, muted) {
            if (Panels.current !== "sound") root.show("volume", percent, muted)
        }
    }
    readonly property Connections brightness: Connections {
        target: Brightness
        function onLevelChanged(percent) {
            if (Panels.current !== "brightness") root.show("brightness", percent, false)
        }
    }
    readonly property Connections screens: Connections {
        target: Application
        function onScreensChanged() {
            if (root.window && !Panels.findScreen(root.window.screen?.name ?? "")) root.expire()
        }
    }

    readonly property Component surface: Component {
        GlassWindow {
            id: win
            property string kind
            property int percent
            property bool muted
            width: 264
            height: 64
            title: kind === "brightness" ? qsTr("Brilho") : qsTr("Volume")
            flags: Qt.Window | Qt.FramelessWindowHint | Qt.WindowTransparentForInput | Qt.WindowDoesNotAcceptFocus
            resizable: false
            LayerShell.Window.scope: "perspicio-osd"
            LayerShell.Window.layer: LayerShell.Window.LayerOverlay
            LayerShell.Window.anchors: LayerShell.Window.AnchorBottom
            LayerShell.Window.margins.bottom: 92
            LayerShell.Window.exclusionZone: -1
            LayerShell.Window.keyboardInteractivity: LayerShell.Window.KeyboardInteractivityNone
            Component.onCompleted: ShellControl.prepare(win, Qt.BottomEdge)

            Glyph {
                id: glyph
                anchors { left: parent.left; leftMargin: 15; verticalCenter: parent.verticalCenter }
                size: 25
                name: win.kind === "brightness" ? "brightness" : win.muted ? "volume-muted"
                    : win.percent > 60 ? "volume-2" : win.percent > 0 ? "volume-1" : "volume-0"
            }
            Text {
                id: label
                anchors { left: glyph.right; leftMargin: 12; top: parent.top; topMargin: 10 }
                text: win.title
                font.pixelSize: Theme.fontSmall
                color: Theme.text
            }
            Text {
                id: value
                anchors { right: parent.right; rightMargin: 15; verticalCenter: label.verticalCenter }
                text: win.muted ? qsTr("Mudo") : win.percent + "%"
                color: Theme.subtext
                font.pixelSize: Theme.fontSmall
            }
            GlassProgressBar {
                anchors { left: label.left; right: value.right; top: label.bottom; topMargin: 8 }
                value: win.muted ? 0 : Math.max(0, Math.min(1, win.percent / 100))
                running: false
            }
        }
    }
}

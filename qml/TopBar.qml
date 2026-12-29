// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
import QtQuick
import Perspicio.UI
import org.kde.layershell 1.0 as LayerShell
import PerspicioShell

// Barra superior: lançador à esquerda, centro livre, indicadores à direita.
Window {
    id: bar

    readonly property int barHeight: 28

    width: screen ? screen.width : 0
    height: barHeight
    x: screen ? screen.virtualX : 0    // só informa o Qt; quem posiciona é o KWin
    y: screen ? screen.virtualY : 0
    color: "transparent"
    flags: Qt.FramelessWindowHint
    title: qsTr("Barra superior")

    LayerShell.Window.scope: "dock"
    LayerShell.Window.layer: LayerShell.Window.LayerTop
    LayerShell.Window.anchors: LayerShell.Window.AnchorTop | LayerShell.Window.AnchorLeft | LayerShell.Window.AnchorRight
    LayerShell.Window.exclusionZone: barHeight    // janelas maximizadas começam abaixo da barra
    LayerShell.Window.keyboardInteractivity: LayerShell.Window.KeyboardInteractivityNone

    function toggle(name, item) {
        Panels.toggle(name, bar.screen, item ? item.mapToItem(null, item.width / 2, 0).x : 0)
    }

    Component.onCompleted: ShellControl.prepare(bar, Qt.TopEdge)

    WindowBlur {
        window: bar
        radius: 0
        onAvailableChanged: Theme.blur = available
    }

    Rectangle {
        anchors.fill: parent
        color: Theme.windowBg
        Separator { anchors { left: parent.left; right: parent.right; bottom: parent.bottom } }
    }
    TapHandler { onTapped: Panels.close() }    // só o fundo: cada botão toma o próprio clique

    BarButton {
        anchors { left: parent.left; leftMargin: 4; verticalCenter: parent.verticalCenter }
        name: "launcher"
        icon: "apps"
        iconSize: 14
        iconColor: Theme.subtext    // neutro e discreto
        text: qsTr("Aplicativos")
        showText: false
        onClicked: bar.toggle("launcher", null)
    }

    Row {
        anchors { right: parent.right; rightMargin: 4; verticalCenter: parent.verticalCenter }
        spacing: 2

        TrayIcons { window: bar }

        BarButton {
            name: "network"
            icon: Network.icon
            text: qsTr("Rede: %1").arg(Network.summary)
            visible: Network.available
            onClicked: bar.toggle("network", this)
        }
        BarButton {
            name: "sound"
            icon: soundIcon(Audio.volume, Audio.muted)
            text: Audio.muted ? qsTr("Som: mudo") : qsTr("Som: %1%").arg(Math.round(Audio.volume * 100))
            visible: Audio.available
            onClicked: bar.toggle("sound", this)
            onScrolled: steps => Audio.volume = Audio.volume + steps * 0.05
            onMiddleClicked: Audio.muted = !Audio.muted
        }
        BarButton {
            readonly property var display: Brightness.displays[0] ?? null
            name: "brightness"
            icon: "brightness"
            text: qsTr("Brilho: %1%").arg(Math.round((display?.ratio ?? 0) * 100))
            visible: display !== null
            onClicked: bar.toggle("brightness", this)
            onScrolled: steps => Brightness.set(0, Math.max(0.01, display.ratio + steps * 0.05))
        }
        // Indicador de estado, independente do botão de energia. charging do
        // UPower inclui carga em andamento, carga completa e espera na tomada.
        Item {
            id: batteryIndicator
            objectName: "batteryIndicator"
            visible: Battery.present && (Battery.percentage <= 20 || Battery.charging)
            implicitWidth: 32
            implicitHeight: 22
            readonly property string description: qsTr("Bateria: %1%. %2").arg(Battery.percentage).arg(Battery.description)
            readonly property string icon: "battery-" + Battery.percentage + (Battery.charging ? "-charging" : "")
            Accessible.role: Accessible.StaticText
            Accessible.name: description
            Glyph { anchors.centerIn: parent; name: batteryIndicator.icon; size: 18 }
            HoverHandler { id: batteryHover }
            Tip { shown: batteryHover.hovered && Panels.current === ""; text: batteryIndicator.description }
        }
        BarButton {
            objectName: "powerButton"
            name: "power"
            icon: "power"
            iconSize: 15
            // O nível continua consultável mesmo quando o indicador está oculto.
            text: Battery.present ? qsTr("Energia e sessão — %1").arg(batteryIndicator.description)
                                  : qsTr("Energia e sessão")
            onClicked: bar.toggle("power", this)
        }
        BarButton {
            name: "notifications"
            icon: Notifications.doNotDisturb ? "bell-off" : "bell"
            text: Notifications.count > 0 ? qsTr("Notificações: %1").arg(Notifications.count) : qsTr("Notificações")
            badge: Notifications.count > 0
            onClicked: bar.toggle("notifications", this)
        }
        BarButton {
            name: "calendar"
            label: Clock.now.toLocaleString(Qt.locale(), "ddd d MMM") + "   "
                   + Clock.now.toLocaleTimeString(Qt.locale(), Locale.ShortFormat)
            text: Clock.now.toLocaleDateString(Qt.locale(), Locale.LongFormat)
            onClicked: bar.toggle("calendar", this)
        }
    }

    function soundIcon(volume, muted) {
        return muted ? "volume-muted" : volume <= 0.005 ? "volume-0" : volume < 0.5 ? "volume-1" : "volume-2"
    }
}

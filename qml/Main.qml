// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
import QtQuick
import QtQml
import Perspicio.UI
import PerspicioShell

// Raiz da shell: um conjunto de superfícies por monitor e um painel aberto por vez.
QtObject {
    id: root

    // Monitor da janela ou do painel em uso; é nele que a tecla Meta abre o lançador
    readonly property Connections requests: Connections {
        target: ShellControl
        function onToggleRequested(panel) { Panels.toggle(panel, Panels.lastScreen) }
    }

    readonly property Instantiator screens: Instantiator {
        model: Application.screens
        delegate: QtObject {
            id: shell
            required property var modelData

            readonly property Backdrop backdrop: Backdrop { screen: shell.modelData; visible: true }
            readonly property TopBar bar: TopBar { screen: shell.modelData; visible: true }
            readonly property Dock dock: Dock { targetScreen: shell.modelData }
        }
    }

    readonly property PanelLoader panel: PanelLoader {}
    readonly property NotificationPopups popups: NotificationPopups {}
    readonly property OnScreenDisplay osd: OnScreenDisplay {}
}

// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
import QtQuick
import QtQml
import PerspicioShell

// Cria o painel só quando é aberto e o descarta ao fechar: fechado, ele não ocupa memória.
QtObject {
    id: root

    readonly property var components: ({
        launcher: launcher, network: network, sound: sound, brightness: brightness,
        notifications: notifications, calendar: calendar, power: power
    })
    property var window: null

    readonly property Component launcher: Component { Launcher {} }
    readonly property Component network: Component { NetworkPanel {} }
    readonly property Component sound: Component { SoundPanel {} }
    readonly property Component brightness: Component { BrightnessPanel {} }
    readonly property Component notifications: Component { NotificationsPanel {} }
    readonly property Component calendar: Component { CalendarPanel {} }
    readonly property Component power: Component { PowerPanel {} }

    readonly property Connections watcher: Connections {
        target: Panels
        function onCurrentChanged() {
            if (root.window) {
                root.window.visible = false
                root.window.destroy()
                root.window = null
            }
            const component = root.components[Panels.current]
            if (component && Panels.screen) {
                root.window = component.createObject(root, { screen: Panels.screen, visible: true })
                if (!root.window) Panels.close()
            }
        }
    }
}

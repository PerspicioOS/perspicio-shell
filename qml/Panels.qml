// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
pragma Singleton
import QtQuick

// Qual painel está aberto, em que monitor e em que ponto da barra. Só um por vez.
QtObject {
    id: root

    property string current: ""
    property string screenName: ""
    readonly property var screen: findScreen(screenName)
    property real anchor: 0          // centro do botão, em pixels a partir da esquerda; 0 = canto padrão
    property string lastScreenName: ""
    readonly property var lastScreen: findScreen(lastScreenName) ?? Application.screens[0] ?? null

    function findScreen(name) {
        return Application.screens.find(s => s.name === name) ?? null
    }

    onScreenChanged: if (current !== "" && screen === null) close()

    function toggle(name, onScreen, x) {
        const target = findScreen(onScreen?.name ?? "") ?? Application.screens[0]
        if (!target || !["launcher", "network", "sound", "brightness", "notifications", "calendar", "power"].includes(name))
            return
        if (isOpen(name, target)) {
            close()
            return
        }
        current = ""
        screenName = target.name
        lastScreenName = target.name
        anchor = x ?? 0
        current = name
    }

    // Pelo nome do monitor: o Qt devolve um objeto diferente para a mesma tela a cada consulta
    function isOpen(name, onScreen) { return current === name && screen?.name === onScreen?.name }

    function close() { current = "" }
}

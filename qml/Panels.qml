// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
pragma Singleton
import QtQuick

// Qual painel está aberto, em que monitor e em que ponto da barra. Só um por vez.
QtObject {
    id: root

    property string current: ""
    property var screen: null
    property real anchor: 0          // centro do botão, em pixels a partir da esquerda; 0 = canto padrão
    property var lastScreen: null    // último monitor usado

    function toggle(name, onScreen, x) {
        const target = onScreen ?? Application.screens[0]
        if (isOpen(name, target)) {
            close()
            return
        }
        current = ""
        screen = target
        lastScreen = target
        anchor = x ?? 0
        current = name
    }

    // Pelo nome do monitor: o Qt devolve um objeto diferente para a mesma tela a cada consulta
    function isOpen(name, onScreen) { return current === name && screen?.name === onScreen?.name }

    function close() { current = "" }
}

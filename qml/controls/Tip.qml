// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
import QtQuick
import QtQuick.Controls.Basic
import Perspicio.UI

// Dica de ferramenta. Mesmo visual da proposta "ProposalToolTip" da Perspicio UI Gallery, já usada no
// PShot. Quando a dica entrar na biblioteca, este arquivo deve ser trocado pelo componente dela.
// Diferença: abre numa janela própria, porque a barra e a dock são menores do que a dica.
ToolTip {
    id: tip

    property bool shown: false
    property bool above: false

    popupType: Popup.Window
    visible: shown && text !== ""
    delay: 600
    timeout: 5000
    x: Math.round((parent.width - width) / 2)
    y: above ? -height - 10 : parent.height + 8
    // Tamanho inteiro e conhecido antes de abrir. Se a janela arredondar a largura, o x muda com a dica já
    // aberta, e o Qt reenvia a posição sem o y: a primeira dica da dock aparecia no topo da tela.
    width: Math.ceil(measure.width) + leftPadding + rightPadding
    height: Math.ceil(measure.height) + topPadding + bottomPadding
    margins: -1
    padding: 0
    leftPadding: 10
    rightPadding: 10
    topPadding: 6
    bottomPadding: 6
    contentItem: Text {
        text: tip.text
        color: Theme.text
        font.pixelSize: Theme.fontCaption
    }
    Text { id: measure; visible: false; text: tip.text; font.pixelSize: Theme.fontCaption }
    background: Rectangle {
        radius: Theme.menuItemRadius
        color: Theme.menuBg
        border.color: Theme.border
    }
}

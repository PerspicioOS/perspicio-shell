// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
import QtQuick
import Perspicio.UI
import PerspicioShell

// Botão da barra superior: ícone de traço ou texto curto, destaque só com o mouse ou o painel aberto.
Rectangle {
    id: btn

    property string name             // painel que ele abre
    property string icon
    property string label
    property string text             // dica e nome para leitores de tela
    property bool showText: true
    property bool badge: false
    property real iconSize: 16
    property color iconColor: Theme.text
    readonly property bool open: name !== "" && Panels.isOpen(name, Window.window?.screen)
    signal clicked()
    signal middleClicked()
    signal scrolled(real steps)

    implicitWidth: (label !== "" ? caption.implicitWidth : iconSize) + 14
    implicitHeight: 22
    radius: Theme.menuItemRadius
    color: open || tap.pressed ? Theme.selected : (hover.hovered ? Theme.hover : "transparent")

    Accessible.role: Accessible.Button
    Accessible.name: text
    Accessible.onPressAction: clicked()

    Glyph {
        anchors.centerIn: parent
        visible: btn.icon !== ""
        name: btn.icon
        size: btn.iconSize
        color: btn.iconColor
    }
    Text {
        id: caption
        anchors.centerIn: parent
        visible: text !== ""
        text: btn.label
        color: Theme.text
        font.pixelSize: Theme.fontSmall
        font.features: { "tnum": 1 }
    }
    Rectangle {
        visible: btn.badge
        width: 6; height: 6; radius: 3
        x: parent.width / 2 + 4
        y: 3
        color: Theme.accent
    }

    HoverHandler { id: hover }
    // O botão toma o clique só para si. Com a política padrão, o Qt entrega o mesmo clique também ao fundo
    // da barra, que fecha os painéis: o painel abria e era fechado logo em seguida.
    TapHandler {
        id: tap
        gesturePolicy: TapHandler.ReleaseWithinBounds
        longPressThreshold: 0    // um clique demorado também vale
        onTapped: btn.clicked()
    }
    TapHandler {
        acceptedButtons: Qt.MiddleButton
        gesturePolicy: TapHandler.ReleaseWithinBounds
        onTapped: btn.middleClicked()
    }
    WheelHandler {
        acceptedDevices: PointerDevice.Mouse | PointerDevice.TouchPad
        onWheel: event => btn.scrolled(event.angleDelta.y / 120)
    }
    Tip { shown: hover.hovered && Panels.current === ""; text: btn.text }
}

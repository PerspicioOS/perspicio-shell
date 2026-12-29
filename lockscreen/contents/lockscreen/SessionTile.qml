// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
import QtQuick
import QtQuick.Controls

// Shared visual language of the power panel, independent of the action backend.
Button {
    id: tile
    property string symbol: "suspend"
    property color ink: "#f3f5f8"
    property color tileColor: "#30343a"
    property color hoverColor: "#424953"
    property color pressedColor: "#506a85"
    property color focusColor: "#62b7e9"
    property real tileRadius: 13
    property real captionSize: 13
    implicitWidth: 112
    implicitHeight: 84
    padding: 4
    hoverEnabled: true
    autoRepeat: false
    Accessible.name: text
    Keys.onReturnPressed: event => {
        if (!event.isAutoRepeat && tile.enabled && tile.visible) tile.clicked()
    }
    Keys.onEnterPressed: event => {
        if (!event.isAutoRepeat && tile.enabled && tile.visible) tile.clicked()
    }
    background: Rectangle {
        radius: tile.tileRadius
        color: tile.down ? tile.pressedColor : tile.hovered ? tile.hoverColor : tile.tileColor
        border.width: tile.visualFocus ? 2 : 0
        border.color: tile.focusColor
    }
    contentItem: Item {
        Canvas {
            id: glyph
            anchors.horizontalCenter: parent.horizontalCenter
            y: Math.max(2, (parent.height - height - caption.implicitHeight - 8) / 2)
            width: 26
            height: 26
            property string kind: tile.symbol
            property color pen: tile.ink
            onKindChanged: requestPaint()
            onPenChanged: requestPaint()
            onPaint: {
                const c = getContext("2d")
                c.clearRect(0, 0, width, height)
                c.strokeStyle = pen
                c.lineWidth = 2
                c.lineCap = "round"
                c.lineJoin = "round"
                c.beginPath()
                switch (kind) {
                case "user":
                    c.arc(9, 7, 3.6, 0, Math.PI * 2)
                    c.moveTo(2, 21)
                    c.lineTo(2, 19.6)
                    c.bezierCurveTo(2, 13, 16, 13, 16, 19.6)
                    c.lineTo(16, 21)
                    c.moveTo(17, 10)
                    c.lineTo(24, 10)
                    c.moveTo(21, 7)
                    c.lineTo(24, 10)
                    c.lineTo(21, 13)
                    break
                case "power":
                    c.arc(13, 13, 9, -Math.PI / 3, 4 * Math.PI / 3)
                    c.moveTo(13, 2)
                    c.lineTo(13, 12)
                    break
                case "restart":
                    c.arc(13, 13, 9, -0.65, Math.PI * 1.7)
                    c.moveTo(22, 3)
                    c.lineTo(22, 10)
                    c.lineTo(15, 10)
                    break
                case "hibernate":
                    c.moveTo(3, 17)
                    c.lineTo(3, 21)
                    c.lineTo(23, 21)
                    c.lineTo(23, 17)
                    c.moveTo(13, 3)
                    c.lineTo(13, 16)
                    c.moveTo(8, 11)
                    c.lineTo(13, 16)
                    c.lineTo(18, 11)
                    break
                default:
                    c.moveTo(12, 3)
                    c.bezierCurveTo(2, 4, 1, 17, 10, 22)
                    c.bezierCurveTo(16, 25, 23, 20, 23, 14)
                    c.bezierCurveTo(16, 19, 7, 10, 12, 3)
                    c.closePath()
                }
                c.stroke()
            }
        }
        Text {
            id: caption
            anchors { top: glyph.bottom; topMargin: 8; left: parent.left; right: parent.right }
            text: tile.text
            color: tile.ink
            font.pixelSize: tile.captionSize
            horizontalAlignment: Text.AlignHCenter
            elide: Text.ElideRight
        }
    }
}

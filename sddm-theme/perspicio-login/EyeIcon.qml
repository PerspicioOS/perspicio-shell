// SPDX-License-Identifier: MIT
import QtQuick
Canvas {
    width: 20
    height: 20
    property bool crossed: false
    property color ink: "#f3f5f8"
    onCrossedChanged: requestPaint()
    onInkChanged: requestPaint()
    onPaint: {
        const c = getContext("2d")
        c.clearRect(0, 0, width, height)
        c.lineWidth = 1.65
        c.strokeStyle = ink
        c.lineCap = "round"
        c.lineJoin = "round"
        c.beginPath()
        if (!crossed) {
            c.moveTo(1.5, 10)
            c.bezierCurveTo(6, 2.5, 14, 2.5, 18.5, 10)
            c.bezierCurveTo(14, 17.5, 6, 17.5, 1.5, 10)
            c.closePath()
            c.stroke()
            c.beginPath()
            c.arc(10, 10, 2.8, 0, Math.PI * 2)
        } else {
            c.moveTo(7, 5)
            c.bezierCurveTo(11, 3.4, 15.4, 5.5, 18.5, 10)
            c.quadraticCurveTo(17.1, 12.1, 15.2, 13.4)
            c.moveTo(12.8, 15.2)
            c.bezierCurveTo(8.4, 17, 4.5, 14.4, 1.5, 10)
            c.quadraticCurveTo(2.8, 8, 4.5, 6.7)
            c.moveTo(7.3, 9.2)
            c.quadraticCurveTo(6.7, 12.7, 10.6, 12.7)
            c.moveTo(2, 2)
            c.lineTo(18, 18)
        }
        c.stroke()
    }
}

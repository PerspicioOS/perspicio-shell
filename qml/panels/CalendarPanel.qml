// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
import QtQuick
import QtQuick.Controls.Basic
import Perspicio.UI
import PerspicioShell

PanelWindow {
    id: panel

    property int month: Clock.now.getMonth()
    property int year: Clock.now.getFullYear()

    function shift(delta) {
        const date = new Date(year, month + delta, 1)
        month = date.getMonth()
        year = date.getFullYear()
    }
    function capitalized(text) { return text.charAt(0).toUpperCase() + text.slice(1) }

    contentWidth: 270
    heading: capitalized(Qt.locale().standaloneMonthName(month)) + " " + year
    headerExtras: [
        IconButton { icon: "back"; accessibleName: qsTr("Mês anterior"); onClicked: panel.shift(-1) },
        IconButton { icon: "forward"; accessibleName: qsTr("Próximo mês"); onClicked: panel.shift(1) }
    ]

    DayOfWeekRow {
        width: parent.width
        padding: 0
        delegate: Text {
            required property string narrowName
            text: narrowName
            horizontalAlignment: Text.AlignHCenter
            color: Theme.subtext
            font.pixelSize: Theme.fontCaption
        }
    }
    MonthGrid {
        id: grid
        width: parent.width
        height: 6 * 34
        padding: 0
        spacing: 0
        month: panel.month
        year: panel.year
        delegate: Item {
            id: cell
            required property var model
            readonly property bool today: model.day === Clock.now.getDate() && model.month === Clock.now.getMonth()
                                          && model.year === Clock.now.getFullYear()
            Rectangle {
                anchors.centerIn: parent
                width: 30; height: 30; radius: 15
                color: cell.today ? Theme.accent : "transparent"
            }
            Text {
                anchors.centerIn: parent
                text: cell.model.day
                opacity: cell.model.month === grid.month ? 1 : Theme.opacityDisabled
                color: cell.today ? Theme.accentText : Theme.text
                font.pixelSize: Theme.fontSmall
            }
        }
    }
    PanelRow {
        visible: panel.month !== Clock.now.getMonth() || panel.year !== Clock.now.getFullYear()
        icon: "check"
        text: qsTr("Voltar para hoje")
        onClicked: { panel.month = Clock.now.getMonth(); panel.year = Clock.now.getFullYear() }
    }
}

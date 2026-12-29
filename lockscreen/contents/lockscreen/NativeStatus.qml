// SPDX-License-Identifier: MIT
// Reuse existing Breeze status components to preserve the lock-screen clock
// configuration and battery information without starting additional services.
import QtQuick
import org.kde.breeze.components

Item {
    id: status
    property bool showClock: false
    Clock {
        visible: status.showClock
        anchors.top: parent.top
        anchors.horizontalCenter: parent.horizontalCenter
    }
    Battery {
        anchors.top: parent.top
        anchors.right: parent.right
    }
}

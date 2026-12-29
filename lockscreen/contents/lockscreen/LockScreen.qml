// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
import QtQuick
import org.kde.plasma.private.sessions 2.0
import org.kde.plasma.private.keyboardindicator as KeyboardIndicator
import org.kde.plasma.workspace.components 2.0 as Workspace

// Entry point of Plasma/Shell API 2 on Debian 13. The compositor owns the
// window, input isolation, PAM authenticators and the release of the lock.
Item {
    id: root
    implicitWidth: 800
    implicitHeight: 600
    // Assets already installed by plasma-desktop-data, not copies.
    property url nativeAssets: "file:///usr/share/plasma/shells/org.kde.plasma.desktop/contents/lockscreen/"
    property bool locked: false
    property bool viewVisible: false
    property bool suspendToRamSupported: false
    property bool suspendToDiskSupported: false
    signal suspendToRam()
    signal suspendToDisk()

    SessionManagement { id: sessions }
    KeyboardIndicator.KeyState { id: caps; key: Qt.Key_CapsLock }
    Workspace.KeyboardLayoutSwitcher {
        id: layouts
        visible: false
        acceptedButtons: Qt.NoButton
    }
    LockView {
        id: screen
        anchors.fill: parent
        auth: authenticator
        userName: kscreenlocker_userName
        avatarPath: kscreenlocker_userImage
        locked: root.locked
        viewVisible: root.viewVisible
        wallpaperAvailable: typeof wallpaper !== "undefined" && wallpaper !== null
        mediaSource: typeof config !== "undefined" && config && config.showMediaControls
            ? String(root.nativeAssets) + "MediaControls.qml"
            : ""
        canSwitchUser: sessions.canSwitchUser
        canSuspend: root.suspendToRamSupported
        canHibernate: root.suspendToDiskSupported
        capsLock: caps.locked
        canChangeLayout: layouts.hasMultipleKeyboardLayouts
        layoutName: layouts.layoutNames.shortName || layouts.layoutNames.longName || ""
        canShowKeyboard: keyboard.status === Loader.Ready
        keyboardHeight: keyboard.item && keyboard.item.active ? keyboard.item.height : 0
        onVerified: {
            // KScreenLocker independently rejects QQmlEngine::quit unless
            // PAM reports that the session is unlocked.
            if (authenticator.unlocked)
                Qt.quit()
        }
        onNextLayout: layouts.keyboardLayout.switchToNextLayout()
        onSwitchUser: if (sessions.canSwitchUser) sessions.switchUser()
        onSuspend: if (root.suspendToRamSupported) root.suspendToRam()
        onHibernate: if (root.suspendToDiskSupported) root.suspendToDisk()
        onToggleKeyboard: {
            if (keyboard.status !== Loader.Ready)
                return
            if (Qt.inputMethod.visible) Qt.inputMethod.hide()
            else Qt.inputMethod.show()
        }
    }
    // Optional Qt virtual keyboard. A missing module does not prevent
    // loading the keyboard-free lock screen. No separate process is started.
    Loader {
        id: keyboard
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        active: root.viewVisible
        source: "VirtualKeyboard.qml"
        visible: item !== null && item.active
    }
    // Status helpers from the installed desktop are optional. Avoid overlap
    // with the login card on very short screens or with a virtual keyboard.
    Loader {
        active: root.viewVisible && root.height >= 600 && root.height - screen.cardHeight >= 240 && screen.keyboardHeight === 0
        x: 24
        y: 20
        width: Math.max(1, root.width - 48)
        height: 100
        source: "NativeStatus.qml"
        onLoaded: item.showClock = typeof config !== "undefined" && config
                                      && Boolean(config.alwaysShowClock)
    }
    // Preserve native volume/brightness feedback without reimplementing
    // its D-Bus endpoints. The greeter finds objectName onScreenDisplay.
    Loader {
        active: root.viewVisible
        source: String(root.nativeAssets) + "LockOsd.qml"
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.bottom: parent.bottom
        anchors.bottomMargin: 20 + screen.keyboardHeight
    }
    Connections {
        target: sessions
        function onAboutToSuspend() { screen.clearInput() }
    }
}

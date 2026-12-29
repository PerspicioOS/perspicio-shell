// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
import QtQuick
import QtQuick.Layouts
import QtQuick.Window
import Perspicio.UI

// Only a view of the authenticators supplied by KScreenLocker. No PAM,
// D-Bus unlock, password storage, or authentication decision in this item.
Item {
    id: view
    required property var auth
    required property string userName
    property string avatarPath: ""
    property bool locked: false
    property bool viewVisible: false
    property bool wallpaperAvailable: false
    property bool canSwitchUser: false
    property bool canSuspend: false
    property bool canHibernate: false
    property bool capsLock: false
    property string layoutName: ""
    property bool canChangeLayout: false
    property bool canShowKeyboard: false
    property real keyboardHeight: 0
    readonly property real cardHeight: card.height
    property url mediaSource: ""
    property string message: ""
    property bool failed: false
    property bool submitting: false
    property bool reveal: false
    property bool ready: locked && viewVisible
    // PAM retains previous prompt strings. Only the latest prompt signal
    // authorizes a response; after a submission or busy transition, wait.
    property bool pendingPrompt: Boolean(auth && !auth.busy && auth.state === 1
                                        && (auth.promptForSecret || auth.prompt))
    property bool secretPrompt: true
    property string promptText: ""
    property bool initialized: false
    readonly property bool unlocked: Boolean(auth && auth.unlocked)
    readonly property bool awaitingPrompt: pendingPrompt
    readonly property bool canRespond: ready && !unlocked && !submitting && !retry.running
                                       && !auth.busy && auth.state === 1 && awaitingPrompt
    signal verified()
    signal switchUser()
    signal suspend()
    signal hibernate()
    signal nextLayout()
    signal toggleKeyboard()

    // PT and EN independent of the KDE translation domain.
    readonly property bool pt: Qt.locale().name.toLowerCase().startsWith("pt")
    function tr(portuguese, english) { return pt ? portuguese : english }
    function clearInput() {
        secret.text = ""
        secret.clear()
        reveal = false
    }
    function focusInput() {
        if (ready && !unlocked && secret.enabled)
            secret.forceActiveFocus()
    }
    function start() {
        if (ready && !unlocked && !retry.running && auth.state === 0) {
            pendingPrompt = false
            auth.startAuthenticating()
        }
    }
    function submit() {
        if (!ready)
            return
        if (unlocked) {
            // PAM may succeed without a prompt. Require an explicit action in
            // this case, as the native locker does. Host also verifies unlocked.
            clearInput()
            verified()
            return
        }
        if (!canRespond)
            return
        submitting = true
        pendingPrompt = false
        failed = false
        message = ""
        const response = secret.text
        clearInput()
        unlockButton.forceActiveFocus()
        auth.respond(response)
    }
    onReadyChanged: {
        if (!initialized) return
        if (ready) {
            start()
            focusInput()
        } else {
            retry.stop()
            clearInput()
            submitting = false
        }
    }
    onCanRespondChanged: if (initialized && canRespond) focusInput()
    Component.onCompleted: {
        initialized = true
        promptText = auth.promptForSecret || auth.prompt || ""
        if (ready) {
            start()
            focusInput()
        }
    }
    onVisibleChanged: if (initialized && !visible) clearInput()
    Connections {
        target: view.Window.window
        function onActiveChanged() {
            if (!view.Window.window.active)
                view.clearInput()
        }
    }

    Timer {
        id: retry
        interval: 3000
        repeat: false
        onTriggered: view.start()
    }
    Connections {
        target: view.auth
        function onBusyChanged() {
            if (view.auth.busy) {
                view.pendingPrompt = false
                view.clearInput()
            }
        }
        function onPromptChanged() {
            view.pendingPrompt = true
            view.secretPrompt = false
            view.promptText = view.auth.prompt
            view.clearInput()
            view.submitting = false
            view.focusInput()
        }
        function onPromptForSecretChanged() {
            view.pendingPrompt = true
            view.secretPrompt = true
            view.promptText = view.auth.promptForSecret
            view.clearInput()
            view.submitting = false
            view.focusInput()
        }
        function onInfoMessageChanged() {
            if (view.auth.infoMessage)
                view.message = view.auth.infoMessage
        }
        function onErrorMessageChanged() {
            if (view.auth.errorMessage)
                view.message = view.auth.errorMessage
        }
        function onNoninteractiveInfo(kind, backend) {
            if (backend && backend.infoMessage)
                view.message = backend.infoMessage
        }
        function onNoninteractiveError(kind, backend) {
            if (backend && backend.errorMessage)
                view.message = backend.errorMessage
        }
        function onFailed(kind) {
            if (kind !== 0)
                return
            view.clearInput()
            view.submitting = false
            view.failed = true
            view.pendingPrompt = false
            view.message = view.tr("Não foi possível desbloquear. Tente novamente.",
                                   "Unlocking failed. Try again.")
            if (view.ready && !view.unlocked)
                retry.restart()
        }
        function onSucceeded() {
            retry.stop()
            view.clearInput()
            view.submitting = false
            view.message = ""
            view.failed = false
            if (view.ready && view.auth.unlocked && view.auth.hadPrompt)
                view.verified()
            else
                unlockButton.forceActiveFocus()
        }
    }

    // Actual wallpaper, if present, is supplied behind this item by KScreenLocker.
    // Never capture the desktop, open external URLs or allocate a blurred screen texture.
    Rectangle {
        anchors.fill: parent
        visible: !view.wallpaperAvailable
        gradient: Gradient {
            GradientStop { position: 0.0; color: "#15253d" }
            GradientStop { position: 0.65; color: "#1d3242" }
            GradientStop { position: 1.0; color: "#111820" }
        }
    }
    Rectangle {
        anchors.fill: parent
        color: Qt.rgba(0.02, 0.04, 0.08, view.wallpaperAvailable ? 0.57 : 0.12)
    }

    // Flickable only for very small heights / virtual keyboard; no scrolling at normal sizes.
    Flickable {
        id: viewport
        width: parent.width
        height: Math.max(1, parent.height - view.keyboardHeight)
        contentWidth: width
        contentHeight: Math.max(height, card.height + 24)
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        interactive: contentHeight > height
        visible: view.ready

        GlassPanel {
            id: card
            objectName: "lockCard"
            width: Math.max(1, Math.min(400, viewport.width - 24))
            height: content.implicitHeight + padding * 2
            x: Math.round((viewport.width - width) / 2)
            y: Math.round((viewport.contentHeight - height) / 2)
            readonly property int padding: width < 320 ? 14 : Theme.dialogPadding + 4
            color: Theme.windowBackground(false)

            ColumnLayout {
                id: content
                width: Math.max(1, parent.width - card.padding * 2)
                x: card.padding
                y: card.padding
                spacing: 15

                Rectangle {
                    Layout.alignment: Qt.AlignHCenter
                    Layout.preferredWidth: 76
                    Layout.preferredHeight: 76
                    radius: width / 2
                    color: Theme.accent
                    Text {
                        anchors.centerIn: parent
                        text: view.userName.trim().slice(0, 1).toUpperCase() || "•"
                        font.pixelSize: 36
                        color: Theme.accentText
                        visible: avatar.status !== Image.Ready
                    }
                    Image {
                        id: avatar
                        anchors.fill: parent
                        // Only the local path supplied by the native locker.
                        source: view.avatarPath.startsWith("/") ?
                                "file://" + view.avatarPath.split("/").map(encodeURIComponent).join("/") : ""
                        sourceSize.width: 96
                        sourceSize.height: 96
                        fillMode: Image.PreserveAspectCrop
                        asynchronous: true
                        cache: false
                        visible: status === Image.Ready
                    }
                    clip: true
                }
                Text {
                    Layout.fillWidth: true
                    text: view.userName || view.tr("Sessão bloqueada", "Session locked")
                    textFormat: Text.PlainText
                    horizontalAlignment: Text.AlignHCenter
                    wrapMode: Text.Wrap
                    font.pixelSize: Theme.fontHeader
                    font.weight: Font.DemiBold
                    color: Theme.text
                }
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 6
                    GlassTextField {
                        id: secret
                        objectName: "lockInput"
                        Layout.fillWidth: true
                        Layout.minimumWidth: 1
                        enabled: view.canRespond
                        visible: !view.unlocked
                        echoMode: view.secretPrompt && !view.reveal ? TextInput.Password : TextInput.Normal
                        // Never persist or offer text to predictive keyboards.
                        inputMethodHints: Qt.ImhSensitiveData | Qt.ImhNoPredictiveText
                                          | Qt.ImhNoAutoUppercase
                                          | (echoMode === TextInput.Password ? Qt.ImhHiddenText : 0)
                        placeholderText: view.promptText
                                         || view.tr("Senha", "Password")
                        Accessible.name: placeholderText
                        selectByMouse: false
                        onAccepted: view.submit()
                        Keys.onPressed: event => {
                            if (view.secretPrompt && (event.matches(StandardKey.Copy)
                                || event.matches(StandardKey.Cut))) {
                                event.accepted = true
                            }
                        }
                        Keys.onEscapePressed: view.clearInput()
                        onActiveFocusChanged: if (!activeFocus) view.reveal = false
                    }
                    ToolbarButton {
                        objectName: "revealPassword"
                        visible: !view.unlocked && view.secretPrompt
                        enabled: view.canRespond
                        glyph: ""
                        // A lightweight, theme-aware icon. Its appearance describes
                        // the available action, just like the accessible label.
                        Canvas {
                            anchors.centerIn: parent
                            width: 20
                            height: 20
                            property bool hideAction: view.reveal
                            property color ink: Theme.text
                            onHideActionChanged: requestPaint()
                            onInkChanged: requestPaint()
                            onPaint: {
                                const ctx = getContext("2d")
                                ctx.clearRect(0, 0, width, height)
                                ctx.strokeStyle = ink
                                ctx.lineWidth = 1.65
                                ctx.lineCap = "round"
                                ctx.lineJoin = "round"
                                ctx.beginPath()
                                if (!hideAction) {
                                    ctx.moveTo(1.5, 10)
                                    ctx.bezierCurveTo(6, 2.5, 14, 2.5, 18.5, 10)
                                    ctx.bezierCurveTo(14, 17.5, 6, 17.5, 1.5, 10)
                                    ctx.closePath()
                                    ctx.stroke()
                                    ctx.beginPath()
                                    ctx.arc(10, 10, 2.8, 0, 2 * Math.PI)
                                    ctx.stroke()
                                } else {
                                    // Split the eye outline around the diagonal,
                                    // so it reads clearly at toolbar icon size.
                                    ctx.moveTo(7, 5)
                                    ctx.bezierCurveTo(11, 3.4, 15.4, 5.5, 18.5, 10)
                                    ctx.quadraticCurveTo(17.1, 12.1, 15.2, 13.4)
                                    ctx.moveTo(12.8, 15.2)
                                    ctx.bezierCurveTo(8.4, 17, 4.5, 14.4, 1.5, 10)
                                    ctx.quadraticCurveTo(2.8, 8, 4.5, 6.7)
                                    ctx.moveTo(7.3, 9.2)
                                    ctx.quadraticCurveTo(6.7, 12.7, 10.6, 12.7)
                                    ctx.moveTo(2, 2)
                                    ctx.lineTo(18, 18)
                                    ctx.stroke()
                                }
                            }
                        }
                        accessibleName: view.reveal ? view.tr("Ocultar senha", "Hide password")
                                                    : view.tr("Mostrar senha", "Show password")
                        onClicked: {
                            if (!view.canRespond)
                                return
                            view.reveal = !view.reveal
                            secret.forceActiveFocus()
                        }
                    }
                    PillButton {
                        id: unlockButton
                        objectName: "unlockButton"
                        Layout.fillWidth: view.unlocked
                        Layout.preferredHeight: Theme.fieldHeight
                        primary: true
                        text: view.unlocked ? view.tr("Desbloquear", "Unlock") : "→"
                        Accessible.name: view.tr("Desbloquear", "Unlock")
                        enabled: view.unlocked || view.canRespond
                        opacity: enabled ? 1 : Theme.opacityDisabledButton
                        onClicked: view.submit()
                    }
                }
                Text {
                    objectName: "lockMessage"
                    Layout.fillWidth: true
                    visible: text.length > 0
                    text: view.message || (view.capsLock ?
                            view.tr("Caps Lock ativado", "Caps Lock is on") : "")
                    textFormat: Text.PlainText
                    horizontalAlignment: Text.AlignHCenter
                    wrapMode: Text.Wrap
                    font.pixelSize: Theme.fontSmall
                    color: view.failed ? Theme.danger : Theme.subtext
                }
                Text {
                    Layout.fillWidth: true
                    visible: view.ready && !view.unlocked && !view.awaitingPrompt
                             && !view.failed && !view.message
                    text: view.tr("Aguardando autenticação…", "Waiting for authentication…")
                    color: Theme.subtext
                    horizontalAlignment: Text.AlignHCenter
                    font.pixelSize: Theme.fontSmall
                    wrapMode: Text.Wrap
                }
                Loader {
                    Layout.fillWidth: true
                    Layout.preferredHeight: item && item.visible ? item.implicitHeight : 0
                    source: view.mediaSource
                    active: view.ready && String(view.mediaSource).length > 0
                    visible: active && status === Loader.Ready
                }
                PillButton {
                    Layout.alignment: Qt.AlignHCenter
                    visible: view.canChangeLayout
                    text: view.layoutName
                    Accessible.name: view.tr("Alterar teclado", "Change keyboard layout")
                    onClicked: { view.clearInput(); view.nextLayout(); view.focusInput() }
                }
                Grid {
                    id: sessionTiles
                    Layout.alignment: Qt.AlignHCenter
                    visible: count > 0
                    readonly property int count: Number(view.canSwitchUser)
                        + Number(view.canSuspend) + Number(view.canHibernate)
                    columns: Math.max(1, Math.min(count,
                        Math.floor((content.width + spacing) / (98 + spacing))))
                    readonly property real tileWidth: Math.max(1, Math.min(112,
                        Math.floor((content.width - spacing * (columns - 1)) / columns)))
                    spacing: 8
                    LockActionTile {
                        width: sessionTiles.tileWidth
                        objectName: "lockSwitchUser"
                        visible: view.canSwitchUser
                        symbol: "user"
                        text: view.tr("Trocar usuário", "Switch user")
                        onClicked: if (view.canSwitchUser) { view.clearInput(); view.switchUser() }
                    }
                    LockActionTile {
                        width: sessionTiles.tileWidth
                        objectName: "lockSuspend"
                        visible: view.canSuspend
                        symbol: "suspend"
                        text: view.tr("Suspender", "Sleep")
                        onClicked: if (view.canSuspend) { view.clearInput(); view.suspend() }
                    }
                    LockActionTile {
                        width: sessionTiles.tileWidth
                        objectName: "lockHibernate"
                        visible: view.canHibernate
                        symbol: "hibernate"
                        text: view.tr("Hibernar", "Hibernate")
                        onClicked: if (view.canHibernate) { view.clearInput(); view.hibernate() }
                    }
                }
            }
        }
    }

    component LockActionTile: SessionTile {
        height: 80
        ink: Theme.text
        tileColor: Theme.fieldBg
        hoverColor: Theme.hover
        pressedColor: Theme.selected
        focusColor: Theme.accent
        tileRadius: Theme.menuRadius
        captionSize: Theme.fontSmall
    }
}

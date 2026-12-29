// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Window
import Qt.labs.folderlistmodel

// SDDM owns authentication, session launch, and power authorization.
// This component only displays the local login UI and sends explicit requests.
FocusScope {
    id: root
    width: 1366
    height: 768
    focus: true
    readonly property bool pt: Qt.locale().name.toLowerCase().startsWith("pt")
    readonly property color ink: "#f3f5f8"
    readonly property color muted: "#c0cbd8"
    readonly property color accent: "#60c6f1"
    property bool submitting: false
    property bool reveal: false
    property string message: ""
    property date now: new Date()
    function tr(ptText, enText) { return pt ? ptText : enText }
    function clearSecret() { password.clear(); reveal = false }
    function focusLogin() {
        if (!submitting) {
            if (username.text.trim().length > 0) password.forceActiveFocus()
            else username.forceActiveFocus()
        }
    }
    function submit() {
        if (submitting || !username.text.trim() || sessions.currentIndex < 0
                || sessions.currentIndex >= sessions.count)
            return
        submitting = true
        message = ""
        const value = password.text
        clearSecret()
        sddm.login(username.text.trim(), value, sessions.currentIndex)
    }
    function power(action) {
        if (submitting) return
        clearSecret()
        if (action === "power" && sddm.canPowerOff) sddm.powerOff()
        else if (action === "restart" && sddm.canReboot) sddm.reboot()
        else if (action === "suspend" && sddm.canSuspend) sddm.suspend()
        else if (action === "hibernate" && sddm.canHibernate) sddm.hibernate()
    }
    Component.onCompleted: focusLogin()
    onVisibleChanged: if (!visible) clearSecret()
    Connections {
        target: root.Window.window
        function onActiveChanged() { if (!root.Window.window.active) root.clearSecret() }
    }
    Connections {
        target: sddm
        function onLoginFailed() {
            root.submitting = false
            root.clearSecret()
            root.message = root.tr("Não foi possível entrar. Tente novamente.", "Login failed. Try again.")
            root.focusLogin()
        }
        function onLoginSucceeded() { root.clearSecret() }
    }
    Timer {
        interval: 1000
        repeat: true
        running: root.visible
        onTriggered: root.now = new Date()
    }

    Rectangle {
        anchors.fill: parent
        gradient: Gradient {
            GradientStop { position: 0; color: "#0b1839" }
            GradientStop { position: 0.57; color: "#164a80" }
            GradientStop { position: 1; color: "#12304c" }
        }
    }
    FolderListModel {
        id: brandImages
        folder: "file:///usr/share/wallpapers/Perspicio-Dark/contents/images"
        nameFilters: ["*.jpg", "*.jpeg", "*.png", "*.webp", "*.JPG", "*.PNG"]
        showDirs: false
        showHidden: false
        sortField: FolderListModel.Name
    }
    Image {
        id: background
        anchors.fill: parent
        readonly property string configured: typeof config !== "undefined" && config
            ? String(config.background || "") : ""
        source: configured.startsWith("/") ? "file://" + configured
            : configured.startsWith("file:///") ? configured
            : brandImages.count > 0 ? brandImages.get(0, "fileURL") : ""
        asynchronous: true
        cache: false
        fillMode: Image.PreserveAspectCrop
        sourceSize.width: Math.min(3840, root.width)
        sourceSize.height: Math.min(2160, root.height)
        visible: status === Image.Ready
    }
    Rectangle { anchors.fill: parent; color: "#28000000" }

    Flickable {
        id: viewport
        anchors { top: parent.top; left: parent.left; right: parent.right; bottom: sessionBar.top; bottomMargin: 4 }
        contentWidth: width
        contentHeight: Math.max(height, clock.height + card.height + 56)
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        interactive: contentHeight > height

        Column {
            id: clock
            width: parent.width
            y: Math.min(48, Math.max(12, (viewport.contentHeight - card.height - implicitHeight) / 4))
            spacing: 4
            Text {
                width: parent.width
                text: Qt.formatTime(root.now, "HH:mm")
                font.pixelSize: root.height < 540 ? 48 : 64
                font.weight: Font.Light
                horizontalAlignment: Text.AlignHCenter
                color: root.ink
            }
            Text {
                width: parent.width
                text: Qt.locale().toString(root.now, root.pt ? "dddd, d 'de' MMMM 'de' yyyy" : "dddd, MMMM d, yyyy")
                font.pixelSize: root.height < 540 ? 15 : 20
                horizontalAlignment: Text.AlignHCenter
                color: root.ink
                wrapMode: Text.Wrap
            }
        }
        Rectangle {
            id: card
            width: Math.max(1, Math.min(400, viewport.width - 24))
            height: form.implicitHeight + 36
            x: Math.round((viewport.width - width) / 2)
            y: Math.max(clock.y + clock.height + 18, Math.round((viewport.contentHeight - height) / 2))
            radius: 19
            color: "#d0212a38"
            border.width: 1
            border.color: "#426075"
            ColumnLayout {
                id: form
                anchors { top: parent.top; left: parent.left; right: parent.right; margins: 18 }
                spacing: 12
                Rectangle {
                    Layout.alignment: Qt.AlignHCenter
                    Layout.preferredWidth: 76
                    Layout.preferredHeight: 76
                    radius: 38
                    color: root.accent
                    Text {
                        anchors.centerIn: parent
                        text: username.text.trim().slice(0, 1).toUpperCase() || "•"
                        font.pixelSize: 36
                        color: "#10283a"
                    }
                }
                LoginField {
                    id: username
                    objectName: "loginUser"
                    Layout.fillWidth: true
                    Layout.preferredHeight: 38
                    text: userModel.lastUser || ""
                    placeholderText: root.tr("Usuário", "Username")
                    Accessible.name: placeholderText
                    horizontalAlignment: TextInput.AlignHCenter
                    font.weight: Font.DemiBold
                    hoverEnabled: true
                    background: Rectangle {
                        radius: 12
                        color: username.activeFocus || username.hovered ? "#39475b" : "transparent"
                        border.width: username.activeFocus ? 2 : 0
                        border.color: root.accent
                    }
                    enabled: !root.submitting
                    inputMethodHints: Qt.ImhNoPredictiveText | Qt.ImhNoAutoUppercase
                    onTextEdited: { root.clearSecret(); root.message = "" }
                    onAccepted: password.forceActiveFocus()
                }
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 6
                    LoginField {
                        id: password
                        objectName: "loginPassword"
                        Layout.fillWidth: true
                        Layout.minimumWidth: 1
                        Layout.preferredHeight: 38
                        enabled: !root.submitting
                        echoMode: root.reveal ? TextInput.Normal : TextInput.Password
                        placeholderText: root.tr("Senha", "Password")
                        Accessible.name: placeholderText
                        selectByMouse: false
                        inputMethodHints: Qt.ImhSensitiveData | Qt.ImhNoPredictiveText
                                          | Qt.ImhNoAutoUppercase | (root.reveal ? 0 : Qt.ImhHiddenText)
                        Keys.onPressed: event => {
                            if (event.matches(StandardKey.Copy) || event.matches(StandardKey.Cut)) event.accepted = true
                        }
                        Keys.onEscapePressed: root.clearSecret()
                        onAccepted: root.submit()
                        onActiveFocusChanged: if (!activeFocus) root.reveal = false
                    }
                    Button {
                        objectName: "loginReveal"
                        Layout.preferredWidth: 34
                        Layout.preferredHeight: 38
                        focusPolicy: Qt.TabFocus
                        enabled: !root.submitting
                        hoverEnabled: true
                        text: root.reveal ? root.tr("Ocultar senha", "Hide password") : root.tr("Mostrar senha", "Show password")
                        Accessible.name: text
                        background: Rectangle {
                            radius: 10
                            color: parent.hovered ? "#425269" : "transparent"
                            border.width: parent.visualFocus ? 1 : 0
                            border.color: root.accent
                        }
                        contentItem: Item { EyeIcon { anchors.centerIn: parent; crossed: root.reveal } }
                        onClicked: { password.forceActiveFocus(); root.reveal = !root.reveal }
                    }
                    Button {
                        objectName: "loginSubmit"
                        Layout.preferredWidth: 46
                        Layout.preferredHeight: 38
                        text: "→"
                        Accessible.name: root.tr("Entrar", "Sign in")
                        enabled: !root.submitting && username.text.trim().length > 0 && sessions.currentIndex >= 0
                        background: Rectangle {
                            radius: 19
                            color: parent.enabled ? root.accent : "#456173"
                            border.width: parent.visualFocus ? 2 : 0
                            border.color: "#ffffff"
                        }
                        contentItem: Text {
                            text: parent.text
                            color: "#10283a"
                            font.pixelSize: 23
                            horizontalAlignment: Text.AlignHCenter
                            verticalAlignment: Text.AlignVCenter
                        }
                        onClicked: root.submit()
                    }
                }
                Text {
                    Layout.fillWidth: true
                    visible: text.length > 0
                    text: root.message || (root.submitting ? root.tr("Entrando…", "Signing in…") :
                          (typeof keyboard !== "undefined" && keyboard.capsLock ? root.tr("Caps Lock ativado", "Caps Lock is on") : ""))
                    color: root.message ? "#ffb0b8" : root.muted
                    font.pixelSize: 12
                    horizontalAlignment: Text.AlignHCenter
                    wrapMode: Text.Wrap
                }
                Grid {
                    id: actions
                    Layout.alignment: Qt.AlignHCenter
                    visible: count > 0
                    readonly property int count: Number(sddm.canPowerOff) + Number(sddm.canReboot)
                        + Number(sddm.canSuspend) + Number(sddm.canHibernate)
                    columns: Math.max(1, Math.min(count, Math.floor((form.width + spacing) / (96 + spacing))))
                    readonly property int tileWidth: Math.max(1, Math.min(112,
                        Math.floor((form.width - spacing * (columns - 1)) / columns)))
                    spacing: 8
                    SessionTile { width: actions.tileWidth; visible: sddm.canPowerOff; enabled: !root.submitting; symbol: "power"; text: root.tr("Desligar", "Shut down"); onClicked: root.power("power") }
                    SessionTile { width: actions.tileWidth; visible: sddm.canReboot; enabled: !root.submitting; symbol: "restart"; text: root.tr("Reiniciar", "Restart"); onClicked: root.power("restart") }
                    SessionTile { width: actions.tileWidth; visible: sddm.canSuspend; enabled: !root.submitting; symbol: "suspend"; text: root.tr("Suspender", "Sleep"); onClicked: root.power("suspend") }
                    SessionTile { width: actions.tileWidth; visible: sddm.canHibernate; enabled: !root.submitting; symbol: "hibernate"; text: root.tr("Hibernar", "Hibernate"); onClicked: root.power("hibernate") }
                }
            }
        }
    }
    Item {
        id: sessionBar
        anchors { horizontalCenter: parent.horizontalCenter; bottom: parent.bottom; bottomMargin: 13 }
        width: Math.min(parent.width - 20, 326)
        height: 38
        ComboBox {
            id: sessions
            objectName: "loginSession"
            anchors.fill: parent
            model: sessionModel
            textRole: "name"
            currentIndex: count > 0 ? Math.max(0, Math.min(count - 1, sessionModel.lastIndex)) : -1
            enabled: !root.submitting && count > 0
            displayText: root.tr("Sessão", "Session") + " · " + (currentIndex >= 0 ? currentText : root.tr("Indisponível", "Unavailable"))
            Accessible.name: displayText
            hoverEnabled: true
            onActivated: { root.clearSecret(); root.message = "" }
            background: Rectangle {
                color: sessions.hovered || sessions.popup.visible ? "#dc263544" : "#96212a38"
                radius: 19
                border.width: sessions.visualFocus ? 1 : 0
                border.color: root.accent
            }
            contentItem: Text {
                leftPadding: 13
                rightPadding: 30
                text: sessions.displayText
                color: root.muted
                font.pixelSize: 13
                elide: Text.ElideRight
                horizontalAlignment: Text.AlignHCenter
                verticalAlignment: Text.AlignVCenter
            }
            delegate: ItemDelegate {
                width: sessions.popup.width - 8
                text: model.name
                highlighted: sessions.highlightedIndex === index
                hoverEnabled: true
                contentItem: Text {
                    text: parent.text
                    font.pixelSize: 13
                    color: root.ink
                    elide: Text.ElideRight
                    verticalAlignment: Text.AlignVCenter
                }
                background: Rectangle {
                    radius: 9
                    color: parent.highlighted || parent.hovered ? "#40546b" : "transparent"
                }
            }
            popup: Popup {
                y: -height - 6
                width: sessions.width
                implicitHeight: Math.min(list.implicitHeight + 8, Math.max(48, root.height - 65))
                padding: 4
                contentItem: ListView {
                    id: list
                    clip: true
                    implicitHeight: contentHeight
                    model: sessions.popup.visible ? sessions.delegateModel : null
                    currentIndex: sessions.highlightedIndex
                    ScrollIndicator.vertical: ScrollIndicator {}
                }
                background: Rectangle {
                    color: "#f0253444"
                    radius: 13
                    border.color: "#536475"
                }
            }
            indicator: Text {
                x: sessions.width - width - 12
                y: (sessions.height - height) / 2
                text: "⌄"
                color: root.muted
                font.pixelSize: 16
            }
        }
    }
    component LoginField: TextField {
        color: root.ink
        placeholderTextColor: root.muted
        selectionColor: "#496d8a"
        selectedTextColor: root.ink
        font.pixelSize: 15
        background: Rectangle {
            radius: 12
            color: "#39475b"
            border.width: parent.activeFocus ? 2 : 1
            border.color: parent.activeFocus ? root.accent : "#536475"
        }
    }
}

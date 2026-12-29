// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
import QtQuick
import QtQuick.Controls.Basic
import Perspicio.UI
import org.kde.layershell 1.0 as LayerShell
import PerspicioShell

// Papel de parede. Fica atrás de tudo e não participa do espaço reservado pela barra.
Window {
    id: win

    width: screen ? screen.width : 0
    height: screen ? screen.height : 0
    color: "#06132E"    // azul profundo da identidade do Perspicio OS, enquanto a imagem carrega
    flags: Qt.FramelessWindowHint
    title: qsTr("Área de trabalho")

    LayerShell.Window.scope: "desktop"
    LayerShell.Window.layer: LayerShell.Window.LayerBackground
    LayerShell.Window.anchors: LayerShell.Window.AnchorTop | LayerShell.Window.AnchorBottom
                               | LayerShell.Window.AnchorLeft | LayerShell.Window.AnchorRight
    LayerShell.Window.exclusionZone: -1
    LayerShell.Window.keyboardInteractivity: LayerShell.Window.KeyboardInteractivityNone

    Image {
        readonly property size pixels: Qt.size(Math.ceil(win.width * Screen.devicePixelRatio),
                                               Math.ceil(win.height * Screen.devicePixelRatio))
        anchors.fill: parent
        asynchronous: true
        retainWhileLoading: true
        cache: false
        fillMode: Image.PreserveAspectCrop
        // Decodificada já no tamanho da tela: não guarda a imagem 4K inteira na memória
        sourceSize: pixels
        source: win.width > 0 ? Wallpaper.image(Wallpaper.source, pixels, Theme.dark) : ""

    }

    TapHandler {
        acceptedButtons: Qt.LeftButton
        onTapped: if (!desktopMenu.opened) Panels.close()
    }
    TapHandler {
        acceptedButtons: Qt.RightButton
        onTapped: (point, button) => {
            Panels.close()
            Panels.lastScreenName = win.screen?.name ?? ""
            // Popup item stays on this background, without a second layer or keyboard grab.
            desktopMenu.popup(win.contentItem,
                Math.max(0, Math.min(point.position.x, win.width - desktopMenu.width)),
                Math.max(0, Math.min(point.position.y, win.height - desktopMenu.implicitHeight)))
        }
    }
    GlassMenu {
        id: desktopMenu
        objectName: "desktopMenu"
        popupType: Popup.Item
        GlassMenuItem { text: qsTr("Abrir pasta da área de trabalho"); onTriggered: ShellControl.openDesktop() }
        GlassMenuSeparator {}
        GlassMenuItem { text: qsTr("Alterar papel de parede"); onTriggered: ShellControl.openSettings("appearance") }
        GlassMenuItem { text: qsTr("Configurações de tela"); onTriggered: ShellControl.openSettings("display") }
        GlassMenuItem { text: qsTr("Configurações"); onTriggered: ShellControl.openSettings("system") }
    }
}

// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
import QtQuick
import PerspicioShell

// Ícone de aplicativo do tema do sistema (veja src/ui/iconprovider.cpp)
Image {
    property string name
    property real size: 26

    width: size
    height: size
    sourceSize: Qt.size(Math.ceil(size * Screen.devicePixelRatio), Math.ceil(size * Screen.devicePixelRatio))
    cache: false   // provider retains only a bounded set; closed panels release their textures
    source: name === "" ? "" : "image://appicon/" + name
        + (name.startsWith("@") ? "" : "?generation=" + ShellControl.iconRevision)
    fillMode: Image.PreserveAspectFit
}

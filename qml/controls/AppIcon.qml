// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
import QtQuick

// Ícone de aplicativo do tema do sistema (veja src/ui/iconprovider.cpp)
Image {
    property string name
    property real size: 26

    width: size
    height: size
    sourceSize: Qt.size(Math.ceil(size * Screen.devicePixelRatio), Math.ceil(size * Screen.devicePixelRatio))
    source: name === "" ? "" : "image://appicon/" + name
    fillMode: Image.PreserveAspectFit
}

// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#pragma once

#include <QQuickImageProvider>

// Ícones de aplicativos: "image://appicon/<nome>[?rev]". Além dos nomes do tema e de caminhos,
// entende "@janela/<id>", "@aviso/<id>/…" e "@bandeja/<rev>/<item>", que vêm de outros programas.
// Roda na linha da interface, como pede o QIcon.
class IconProvider : public QQuickImageProvider
{
public:
    IconProvider() : QQuickImageProvider(QQuickImageProvider::Pixmap) {}
    QPixmap requestPixmap(const QString &id, QSize *size, const QSize &requestedSize) override;
};

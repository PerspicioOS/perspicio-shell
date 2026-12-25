// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#pragma once

#include <QQuickImageProvider>

// Ícones de traço da barra: "image://glyph/nome/RRGGBB". Mesma linguagem dos da PStore e do Pulse
// (grade de 24 × 24, traço arredondado de 1,8).
class GlyphProvider : public QQuickImageProvider
{
public:
    GlyphProvider() : QQuickImageProvider(QQuickImageProvider::Image) {}
    QImage requestImage(const QString &id, QSize *size, const QSize &requestedSize) override;
    static bool has(const QString &name);
};

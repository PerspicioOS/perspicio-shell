// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#pragma once

#include <QQuickImageProvider>
#include <QCache>
#include <QMetaObject>

// Ícones de aplicativos: "image://appicon/<nome>[?rev]". Além dos nomes do tema e de caminhos,
// entende "@janela/<id>", "@aviso/<id>/…" e "@bandeja/<rev>/<item>", que vêm de outros programas.
// Roda na linha da interface, como pede o QIcon.
class IconProvider : public QQuickImageProvider
{
public:
    static constexpr qsizetype budget = 2 * 1024 * 1024;
    IconProvider();
    ~IconProvider() override;
    qsizetype cacheCost() const { return m_pixmaps.totalCost(); }
    qsizetype cacheCount() const { return m_pixmaps.size(); }
    QPixmap requestPixmap(const QString &id, QSize *size, const QSize &requestedSize) override;
    void invalidate();
private:
    QCache<QString, QPixmap> m_pixmaps{budget};
    QStringList m_theme;
    QMetaObject::Connection m_catalogChange;
    QMetaObject::Connection m_paletteChange;
};

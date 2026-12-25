// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#pragma once

#include "windows/windowsource.h"

#include <QtQml/qqmlregistration.h>

// Ocultação inteligente: diz se alguma janela visível da área de trabalho atual cobre a área dada.
class Overlap : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(QRect area READ area WRITE setArea NOTIFY areaChanged)
    Q_PROPERTY(bool covered READ covered NOTIFY coveredChanged)

public:
    explicit Overlap(QObject *parent = nullptr);
    Overlap(WindowSource *source, QObject *parent);

    QRect area() const { return m_area; }
    void setArea(const QRect &area);
    bool covered() const { return m_covered; }

signals:
    void areaChanged();
    void coveredChanged();

private:
    void update();

    WindowSource *m_source;
    QRect m_area;
    bool m_covered = false;
};

// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#include "windows/overlap.h"

Overlap::Overlap(QObject *parent)
    : Overlap(WindowSource::instance(), parent)
{
}

Overlap::Overlap(WindowSource *source, QObject *parent)
    : QObject(parent)
    , m_source(source)
{
    connect(m_source, &WindowSource::changed, this, &Overlap::update);
}

void Overlap::setArea(const QRect &area)
{
    if (area == m_area)
        return;
    m_area = area;
    emit areaChanged();
    update();
}

void Overlap::update()
{
    bool covered = false;
    if (!m_area.isEmpty()) {
        const QList<WindowInfo> windows = m_source->windows();
        covered = std::any_of(windows.cbegin(), windows.cend(), [this](const WindowInfo &window) {
            return !window.minimized && window.onCurrentDesktop && window.geometry.intersects(m_area);
        });
    }
    if (covered != m_covered) {
        m_covered = covered;
        emit coveredChanged();
    }
}

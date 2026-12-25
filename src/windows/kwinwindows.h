// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#pragma once

#include "windows/windowsource.h"

#include <QHash>
#include <QTimer>

namespace KWayland::Client {
class PlasmaVirtualDesktopManagement;
class PlasmaWindow;
class PlasmaWindowManagement;
}

// Janelas do KWin pelo protocolo org_kde_plasma_window_management, o mesmo da barra de tarefas do
// Plasma. É uma interface restrita: o KWin só a oferece ao programa cujo arquivo .desktop a declara
// em X-KDE-Wayland-Interfaces (data/org.perspicioos.shell.desktop).
class KWinWindows : public WindowSource
{
    Q_OBJECT
public:
    explicit KWinWindows(QObject *parent = nullptr);

    QList<WindowInfo> windows() const override;
    void activate(quint64 id) override;
    void minimize(quint64 id) override;
    void close(quint64 id) override;
    QIcon icon(quint64 id) const override;

private:
    void add(KWayland::Client::PlasmaWindow *window);
    void watchDesktop(const QString &id);

    KWayland::Client::PlasmaWindowManagement *m_management = nullptr;
    KWayland::Client::PlasmaVirtualDesktopManagement *m_desktops = nullptr;
    QHash<quint64, KWayland::Client::PlasmaWindow *> m_windows;
    quint64 m_lastId = 0;
    QTimer m_notify;
};

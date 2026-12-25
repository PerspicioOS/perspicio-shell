// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#include "windows/kwinwindows.h"

#include <KWayland/Client/connection_thread.h>
#include <KWayland/Client/plasmavirtualdesktop.h>
#include <KWayland/Client/plasmawindowmanagement.h>
#include <KWayland/Client/registry.h>

#include <QGuiApplication>

using namespace KWayland::Client;

WindowSource *WindowSource::instance()
{
    static WindowSource *source = new KWinWindows(qApp);
    return source;
}

KWinWindows::KWinWindows(QObject *parent)
    : WindowSource(parent)
{
    m_notify.setSingleShot(true);
    m_notify.setInterval(0);
    connect(&m_notify, &QTimer::timeout, this, &WindowSource::changed);

    ConnectionThread *connection = ConnectionThread::fromApplication(this);
    if (!connection)
        return;
    auto *registry = new Registry(this);
    registry->create(connection);
    connect(registry, &Registry::plasmaVirtualDesktopManagementAnnounced, this, [this, registry](quint32 name, quint32 version) {
        m_desktops = registry->createPlasmaVirtualDesktopManagement(name, version, this);
        connect(m_desktops, &PlasmaVirtualDesktopManagement::desktopCreated, this, &KWinWindows::watchDesktop);
    });
    connect(registry, &Registry::plasmaWindowManagementAnnounced, this, [this, registry](quint32 name, quint32 version) {
        m_management = registry->createPlasmaWindowManagement(name, version, this);
        connect(m_management, &PlasmaWindowManagement::windowCreated, this, &KWinWindows::add);
        // Se o KWin sair, a biblioteca apaga as janelas; o systemd reinicia a shell depois
    });
    connect(registry, &Registry::interfacesAnnounced, this, [this] {
        if (!m_management)
            qWarning("O KWin não liberou a lista de janelas. Confira se org.perspicioos.shell.desktop está "
                     "instalado e aponta para este executável.");
    });
    registry->setup();
    connection->roundtrip();
}

void KWinWindows::watchDesktop(const QString &id)
{
    if (PlasmaVirtualDesktop *desktop = m_desktops->getVirtualDesktop(id)) {
        connect(desktop, &PlasmaVirtualDesktop::activated, &m_notify, qOverload<>(&QTimer::start));
        connect(desktop, &PlasmaVirtualDesktop::deactivated, &m_notify, qOverload<>(&QTimer::start));
    }
}

void KWinWindows::add(PlasmaWindow *window)
{
    const quint64 id = ++m_lastId;
    m_windows.insert(id, window);
    const auto remove = [this, id] {
        if (m_windows.remove(id))
            m_notify.start();
    };
    connect(window, &PlasmaWindow::unmapped, this, remove);
    connect(window, &QObject::destroyed, this, remove);

    const auto notify = qOverload<>(&QTimer::start);
    connect(window, &PlasmaWindow::titleChanged, &m_notify, notify);
    connect(window, &PlasmaWindow::appIdChanged, &m_notify, notify);
    connect(window, &PlasmaWindow::resourceNameChanged, &m_notify, notify);
    connect(window, &PlasmaWindow::activeChanged, &m_notify, notify);
    connect(window, &PlasmaWindow::minimizedChanged, &m_notify, notify);
    connect(window, &PlasmaWindow::demandsAttentionChanged, &m_notify, notify);
    connect(window, &PlasmaWindow::skipTaskbarChanged, &m_notify, notify);
    connect(window, &PlasmaWindow::geometryChanged, &m_notify, notify);
    connect(window, &PlasmaWindow::plasmaVirtualDesktopEntered, &m_notify, notify);
    connect(window, &PlasmaWindow::plasmaVirtualDesktopLeft, &m_notify, notify);
    m_notify.start();
}

QList<WindowInfo> KWinWindows::windows() const
{
    QStringList current;
    if (m_desktops) {
        for (const PlasmaVirtualDesktop *desktop : m_desktops->desktops()) {
            if (desktop->isActive())
                current.append(desktop->id());
        }
    }
    QList<WindowInfo> list;
    for (auto it = m_windows.cbegin(); it != m_windows.cend(); ++it) {
        const PlasmaWindow *w = it.value();
        if (w->skipTaskbar())
            continue;
        const QStringList desktops = w->plasmaVirtualDesktops();    // vazio = em todas
        const bool here = desktops.isEmpty() || current.isEmpty()
            || std::any_of(desktops.cbegin(), desktops.cend(), [&](const QString &d) { return current.contains(d); });
        list.append({it.key(), w->appId(), w->resourceName(), w->title(), w->geometry(), w->isActive(),
                     w->isMinimized(), w->isDemandingAttention(), here});
    }
    std::sort(list.begin(), list.end(), [](const WindowInfo &a, const WindowInfo &b) { return a.id < b.id; });
    return list;
}

void KWinWindows::activate(quint64 id)
{
    if (PlasmaWindow *window = m_windows.value(id))
        window->requestActivate();
}

void KWinWindows::minimize(quint64 id)
{
    PlasmaWindow *window = m_windows.value(id);
    if (window && !window->isMinimized())
        window->requestToggleMinimized();
}

void KWinWindows::close(quint64 id)
{
    if (PlasmaWindow *window = m_windows.value(id))
        window->requestClose();
}

QIcon KWinWindows::icon(quint64 id) const
{
    const PlasmaWindow *window = m_windows.value(id);
    return window ? window->icon() : QIcon();
}

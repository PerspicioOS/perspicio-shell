// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#include "services/session.h"

#include "core/dbus.h"
#include "services/notifications.h"
#include <QDBusServiceWatcher>

using namespace Qt::StringLiterals;

static QDBusMessage logind(const QString &method, const QVariantList &arguments = {})
{
    return DBus::method(u"org.freedesktop.login1"_s, u"/org/freedesktop/login1"_s,
                        u"org.freedesktop.login1.Manager"_s, method, arguments);
}

Session::Session(QObject *parent)
    : QObject(parent)
{
    auto *watcher = new QDBusServiceWatcher(u"org.freedesktop.login1"_s, QDBusConnection::systemBus(),
                                            QDBusServiceWatcher::WatchForOwnerChange, this);
    connect(watcher, &QDBusServiceWatcher::serviceOwnerChanged, this, &Session::refresh);
    refresh();
}

void Session::refresh()
{
    ++m_generation;
    m_suspend = m_powerOff = m_reboot = false;
    emit changed();
    query(u"CanSuspend"_s, &m_suspend);
    query(u"CanPowerOff"_s, &m_powerOff);
    query(u"CanReboot"_s, &m_reboot);
}

void Session::query(const QString &method, bool *target)
{
    const auto generation = m_generation;
    DBus::call(QDBusConnection::systemBus(), this, logind(method), [this, target, generation](const QDBusMessage &reply) {
        if (generation != m_generation)
            return;
        // "challenge": permitido depois de uma senha, pedida pelo polkit
        const QString answer = reply.type() == QDBusMessage::ReplyMessage && reply.signature() == "s"_L1
            ? reply.arguments().value(0).toString() : QString();
        *target = answer == "yes"_L1 || answer == "challenge"_L1;
        emit changed();
    }, 5000);
}

void Session::fail(const QString &message)
{
    emit operationFailed(message);
    Notifications::instance()->notify(u"Perspicio Shell"_s, 0, u"dialog-error"_s,
                                       tr("Não foi possível confirmar a operação"), message);
}

void Session::request(const QDBusConnection &bus, const QDBusMessage &message, const QString &error)
{
    if (m_pending)
        return;
    m_pending = true;
    DBus::call(bus, this, message, [this, error](const QDBusMessage &reply) {
        m_pending = false;
        if (reply.type() != QDBusMessage::ReplyMessage)
            fail(error);
    }, 120000);
}

void Session::lock()
{
    if (m_pending)
        return;
    m_pending = true;
    DBus::call(QDBusConnection::systemBus(), this,
               DBus::method(u"org.freedesktop.login1"_s, u"/org/freedesktop/login1/session/auto"_s,
                            u"org.freedesktop.login1.Session"_s, u"Lock"_s),
               [this](const QDBusMessage &reply) {
                   m_pending = false;
                   if (reply.type() == QDBusMessage::ReplyMessage)
                       return; // pedido aceito; não significa que a tela já foi bloqueada
                   request(QDBusConnection::sessionBus(),
                           DBus::method(u"org.freedesktop.ScreenSaver"_s, u"/ScreenSaver"_s,
                                        u"org.freedesktop.ScreenSaver"_s, u"Lock"_s),
                           tr("O serviço de bloqueio de tela não confirmou o pedido."));
               }, 5000);
}

void Session::suspend()
{
    if (!m_suspend) {
        fail(tr("A suspensão não está disponível."));
        return;
    }
    request(QDBusConnection::systemBus(), logind(u"Suspend"_s, {true}),
            tr("O serviço de energia não confirmou a suspensão."));
}

void Session::shutdown(const QString &method)
{
    // Nunca recorrer a PowerOff/Reboot/TerminateSession diretamente: isso
    // contornaria o encerramento cooperativo dos aplicativos.
    request(QDBusConnection::sessionBus(),
            DBus::method(u"org.kde.Shutdown"_s, u"/Shutdown"_s, u"org.kde.Shutdown"_s, method),
            tr("O serviço de sessão não confirmou o encerramento. Nada será forçado."));
}

void Session::logout() { shutdown(u"logout"_s); }
void Session::reboot()
{
    if (m_reboot)
        shutdown(u"logoutAndReboot"_s);
    else
        fail(tr("A reinicialização não está disponível."));
}
void Session::powerOff()
{
    if (m_powerOff)
        shutdown(u"logoutAndShutdown"_s);
    else
        fail(tr("O desligamento não está disponível."));
}

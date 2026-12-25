// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#include "services/session.h"

#include "core/dbus.h"

using namespace Qt::StringLiterals;

static QDBusMessage logind(const QString &method, const QVariantList &arguments = {})
{
    return DBus::method(u"org.freedesktop.login1"_s, u"/org/freedesktop/login1"_s,
                        u"org.freedesktop.login1.Manager"_s, method, arguments);
}

Session::Session(QObject *parent)
    : QObject(parent)
{
    query(u"CanSuspend"_s, &m_suspend);
    query(u"CanPowerOff"_s, &m_powerOff);
    query(u"CanReboot"_s, &m_reboot);
}

void Session::query(const QString &method, bool *target)
{
    DBus::call(QDBusConnection::systemBus(), this, logind(method), [this, target](const QDBusMessage &reply) {
        // "challenge": permitido depois de uma senha, pedida pelo polkit
        const QString answer = reply.arguments().value(0).toString();
        *target = answer == "yes"_L1 || answer == "challenge"_L1;
        emit changed();
    });
}

void Session::lock()
{
    DBus::call(QDBusConnection::systemBus(), this,
               DBus::method(u"org.freedesktop.login1"_s, u"/org/freedesktop/login1/session/auto"_s,
                            u"org.freedesktop.login1.Session"_s, u"Lock"_s),
               [this](const QDBusMessage &reply) {
                   if (reply.type() != QDBusMessage::ErrorMessage)
                       return;
                   // Sem uma sessão reconhecida pelo logind, pede direto ao bloqueio de tela do KWin
                   DBus::call(QDBusConnection::sessionBus(), this,
                              DBus::method(u"org.freedesktop.ScreenSaver"_s, u"/ScreenSaver"_s,
                                           u"org.freedesktop.ScreenSaver"_s, u"Lock"_s));
               });
}

void Session::suspend()
{
    DBus::call(QDBusConnection::systemBus(), this, logind(u"Suspend"_s, {true}));
}

void Session::shutdown(const QString &method)
{
    DBus::call(QDBusConnection::sessionBus(), this,
               DBus::method(u"org.kde.Shutdown"_s, u"/Shutdown"_s, u"org.kde.Shutdown"_s, method));
}

void Session::logout() { shutdown(u"logout"_s); }
void Session::reboot() { shutdown(u"logoutAndReboot"_s); }
void Session::powerOff() { shutdown(u"logoutAndShutdown"_s); }

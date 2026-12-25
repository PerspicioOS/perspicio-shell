// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#pragma once

#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QVariantMap>

#include <functional>

// Chamadas assíncronas do D-Bus: a interface nunca espera um serviço responder.
namespace DBus {

inline QString properties() { return QStringLiteral("org.freedesktop.DBus.Properties"); }

inline void call(const QDBusConnection &bus, QObject *context, const QDBusMessage &message,
                 const std::function<void(const QDBusMessage &)> &done = {}, int timeout = -1)
{
    auto *watcher = new QDBusPendingCallWatcher(bus.asyncCall(message, timeout), context);
    QObject::connect(watcher, &QDBusPendingCallWatcher::finished, context, [watcher, done] {
        watcher->deleteLater();
        if (done)
            done(watcher->reply());
    });
}

inline QDBusMessage method(const QString &service, const QString &path, const QString &interface,
                           const QString &name, const QVariantList &arguments = {})
{
    QDBusMessage message = QDBusMessage::createMethodCall(service, path, interface, name);
    message.setArguments(arguments);
    return message;
}

// Lê todas as propriedades de um objeto; em caso de erro, entrega um mapa vazio
inline void getAll(const QDBusConnection &bus, QObject *context, const QString &service, const QString &path,
                   const QString &interface, const std::function<void(const QVariantMap &)> &done)
{
    call(bus, context, method(service, path, properties(), QStringLiteral("GetAll"), {interface}),
         [done](const QDBusMessage &reply) {
             done(reply.type() == QDBusMessage::ReplyMessage && !reply.arguments().isEmpty()
                      ? qdbus_cast<QVariantMap>(reply.arguments().constFirst()) : QVariantMap());
         }, 5000);
}

}

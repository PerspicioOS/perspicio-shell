// SPDX-License-Identifier: MIT
#include "core/sessionenv.h"

#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusReply>
#include <QDBusVariant>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QRegularExpression>
#include <QSaveFile>
#include <QSet>

using namespace Qt::StringLiterals;

namespace {
QDBusMessage manager(const QString &method)
{
    return QDBusMessage::createMethodCall(u"org.freedesktop.systemd1"_s, u"/org/freedesktop/systemd1"_s,
                                          u"org.freedesktop.systemd1.Manager"_s, method);
}
bool validKey(const QString &key)
{
    static const QRegularExpression pattern(u"^[A-Za-z_][A-Za-z0-9_]{0,127}$"_s);
    return pattern.match(key).hasMatch();
}
}

bool SessionEnvironment::save(const QString &path, const QStringList &keys)
{
    if (keys.size() > 512)
        return false;
    auto message = QDBusMessage::createMethodCall(u"org.freedesktop.systemd1"_s, u"/org/freedesktop/systemd1"_s,
                                                  u"org.freedesktop.DBus.Properties"_s, u"Get"_s);
    message << u"org.freedesktop.systemd1.Manager"_s << u"Environment"_s;
    const QDBusReply<QDBusVariant> reply = QDBusConnection::sessionBus().call(message, QDBus::Block, 5000);
    if (!reply.isValid())
        return false;
    const QVariant value = reply.value().variant();
    if (!value.canConvert<QStringList>())
        return false;
    QJsonObject snapshot;
    for (const QString &key : keys) {
        if (!validKey(key))
            return false;
        snapshot.insert(key, QJsonValue::Null);
    }
    for (const QString &entry : value.toStringList()) {
        const auto at = entry.indexOf(u'=');
        if (at > 0 && snapshot.contains(entry.left(at)))
            snapshot.insert(entry.left(at), entry.mid(at + 1));
    }
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly))
        return false;
    file.setPermissions(QFileDevice::ReadOwner | QFileDevice::WriteOwner);
    const QByteArray bytes = QJsonDocument(snapshot).toJson(QJsonDocument::Compact);
    return bytes.size() <= 1024 * 1024 && file.write(bytes) == bytes.size() && file.commit();
}

bool SessionEnvironment::restore(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly) || file.size() > 1024 * 1024)
        return false;
    QJsonParseError error;
    const auto doc = QJsonDocument::fromJson(file.readAll(), &error);
    if (error.error != QJsonParseError::NoError || !doc.isObject() || doc.object().size() > 512)
        return false;
    QStringList absent, original, activation;
    const auto snapshot = doc.object();
    for (auto it = snapshot.begin(); it != snapshot.end(); ++it) {
        if (!validKey(it.key()) || (!it.value().isNull() && !it.value().isString()))
            return false;
        const QString assignment = it.key() + u'=' + it.value().toString();
        if (it.value().isNull())
            absent << it.key();
        else
            original << assignment;
        // D-Bus has no method to read/unset activation variables; use the
        // previous systemd environment as the best available restoration.
        // PLASMA_DEFAULT_SHELL foi alterado exclusivamente no systemd.
        // Não criar uma variável que não pode ser removida no barramento D-Bus.
        if (it.key() != u"PLASMA_DEFAULT_SHELL"_s)
            activation << assignment;
    }
    auto message = manager(u"UnsetAndSetEnvironment"_s);
    message << absent << original;
    const auto reply = QDBusConnection::sessionBus().call(message, QDBus::Block, 5000);
    QProcess process;
    process.start(u"/usr/bin/dbus-update-activation-environment"_s, activation);
    if (!process.waitForFinished(5000)) {
        process.kill();
        process.waitForFinished(1000);
        return false;
    }
    return reply.type() == QDBusMessage::ReplyMessage && process.exitStatus() == QProcess::NormalExit && process.exitCode() == 0;
}

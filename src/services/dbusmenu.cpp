// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#include "services/dbusmenu.h"

#include "core/dbus.h"

#include <QDBusMetaType>
#include <QDateTime>

using namespace Qt::StringLiterals;

static const QString kInterface = u"com.canonical.dbusmenu"_s;

const QDBusArgument &operator>>(const QDBusArgument &argument, DBusMenuNode &node)
{
    argument.beginStructure();
    argument >> node.id >> node.properties;
    argument.beginArray();
    while (!argument.atEnd()) {
        QDBusVariant child;
        argument >> child;
        DBusMenuNode parsed;
        child.variant().value<QDBusArgument>() >> parsed;
        node.children.append(parsed);
    }
    argument.endArray();
    argument.endStructure();
    return argument;
}

QDBusArgument &operator<<(QDBusArgument &argument, const DBusMenuNode &node)
{
    // Só define a assinatura (ia{sv}av); a shell não envia menus
    argument.beginStructure();
    argument << node.id << node.properties;
    argument.beginArray(qMetaTypeId<QDBusVariant>());
    argument.endArray();
    argument.endStructure();
    return argument;
}

DBusMenu::DBusMenu(QObject *parent)
    : QObject(parent)
{
    qDBusRegisterMetaType<DBusMenuNode>();
}

QString DBusMenu::label(const QString &text)
{
    QString out;
    for (qsizetype i = 0; i < text.size(); ++i) {
        if (text.at(i) == u'_') {
            if (i + 1 < text.size() && text.at(i + 1) == u'_')
                ++i;    // "__" é um sublinhado de verdade
            else
                continue;
        }
        out.append(text.at(i));
    }
    return out;
}

QVariantList DBusMenu::items(const DBusMenuNode &node, int depth)
{
    QVariantList list;
    for (const DBusMenuNode &child : node.children) {
        const QVariantMap &p = child.properties;
        if (!p.value(u"visible"_s, true).toBool())
            continue;
        const bool separator = p.value(u"type"_s).toString() == "separator"_L1;
        QString text = label(p.value(u"label"_s).toString());
        // O GlassMenuItem não tem indicador próprio (decisão da biblioteca): a marca vai no texto
        if (!p.value(u"toggle-type"_s).toString().isEmpty() && p.value(u"toggle-state"_s).toInt() == 1)
            text.prepend(u"✓ "_s);
        list.append(QVariantMap{
            {u"id"_s, child.id},
            {u"text"_s, text},
            {u"enabled"_s, p.value(u"enabled"_s, true).toBool()},
            {u"separator"_s, separator},
            {u"children"_s, depth < 4 ? items(child, depth + 1) : QVariantList()},
        });
    }
    return list;
}

void DBusMenu::load(const QString &service, const QString &path)
{
    m_service = service;
    m_path = path;
    const QDBusConnection bus = QDBusConnection::sessionBus();
    // AboutToShow deixa o programa atualizar o menu; quem não o implementa responde com erro, sem problema
    DBus::call(bus, this, DBus::method(service, path, kInterface, u"AboutToShow"_s, {0}), [this, bus](const QDBusMessage &) {
        DBus::call(bus, this, DBus::method(m_service, m_path, kInterface, u"GetLayout"_s, {0, -1, QStringList()}),
                   [this](const QDBusMessage &reply) {
                       if (reply.type() != QDBusMessage::ReplyMessage || reply.signature() != "u(ia{sv}av)"_L1)
                           return;
                       DBusMenuNode root;
                       reply.arguments().at(1).value<QDBusArgument>() >> root;
                       event(0, u"opened"_s);
                       emit ready(items(root));
                   }, 3000);
    }, 1000);
}

void DBusMenu::event(int id, const QString &name)
{
    DBus::call(QDBusConnection::sessionBus(), this,
               DBus::method(m_service, m_path, kInterface, u"Event"_s,
                            {id, name, QVariant::fromValue(QDBusVariant(0)),
                             QVariant::fromValue(uint(QDateTime::currentSecsSinceEpoch()))}));
}

void DBusMenu::trigger(int id) { event(id, u"clicked"_s); }

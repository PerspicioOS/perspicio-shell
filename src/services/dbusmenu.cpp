// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#include "services/dbusmenu.h"

#include "core/dbus.h"

#include <QDBusMetaType>
#include <QDateTime>

using namespace Qt::StringLiterals;

static const QString kInterface = u"com.canonical.dbusmenu"_s;

namespace {
constexpr int maxDepth = 5;
constexpr int maxNodes = 256;

// Limit both retained properties and depth/node count before recursing.
bool parseNode(const QDBusArgument &argument, DBusMenuNode &node, int depth, int &remaining)
{
    if (remaining-- <= 0 || depth > maxDepth || argument.currentSignature() != "(ia{sv}av)"_L1)
        return false;
    argument.beginStructure();
    argument >> node.id;
    argument.beginMap();
    for (int fields = 0; !argument.atEnd() && fields < 32; ++fields) {
        QString key;
        QDBusVariant value;
        argument.beginMapEntry();
        argument >> key >> value;
        argument.endMapEntry();
        if (key == "label"_L1 || key == "type"_L1 || key == "toggle-type"_L1)
            node.properties.insert(key, value.variant().toString().left(512));
        else if (key == "visible"_L1 || key == "enabled"_L1)
            node.properties.insert(key, value.variant().toBool());
        else if (key == "toggle-state"_L1)
            node.properties.insert(key, value.variant().toInt());
    }
    argument.endMap();
    argument.beginArray();
    while (!argument.atEnd() && remaining > 0 && depth < maxDepth) {
        QDBusVariant child;
        argument >> child;
        DBusMenuNode parsed;
        if (parseNode(child.variant().value<QDBusArgument>(), parsed, depth + 1, remaining))
            node.children.append(parsed);
    }
    argument.endArray();
    argument.endStructure();
    return true;
}

QVariantList boundedItems(const DBusMenuNode &node, int depth, int &remaining);
}

const QDBusArgument &operator>>(const QDBusArgument &argument, DBusMenuNode &node)
{
    int remaining = maxNodes;
    node = {};
    parseNode(argument, node, 0, remaining);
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
    for (qsizetype i = 0; i < qMin<qsizetype>(text.size(), 512); ++i) {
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

namespace {
QVariantList boundedItems(const DBusMenuNode &node, int depth, int &remaining)
{
    QVariantList list;
    for (const DBusMenuNode &child : node.children) {
        if (remaining-- <= 0)
            break;
        const QVariantMap &p = child.properties;
        if (!p.value(u"visible"_s, true).toBool())
            continue;
        const bool separator = p.value(u"type"_s).toString() == "separator"_L1;
        QString text = DBusMenu::label(p.value(u"label"_s).toString());
        // O GlassMenuItem não tem indicador próprio (decisão da biblioteca): a marca vai no texto
        if (!p.value(u"toggle-type"_s).toString().isEmpty() && p.value(u"toggle-state"_s).toInt() == 1)
            text.prepend(u"✓ "_s);
        list.append(QVariantMap{
            {u"id"_s, child.id},
            {u"text"_s, text},
            {u"enabled"_s, p.value(u"enabled"_s, true).toBool()},
            {u"separator"_s, separator},
            {u"children"_s, depth < 4 ? boundedItems(child, depth + 1, remaining) : QVariantList()},
        });
    }
    return list;
}

}

QVariantList DBusMenu::items(const DBusMenuNode &node, int depth)
{
    int remaining = maxNodes;
    return boundedItems(node, depth, remaining);
}

void DBusMenu::load(const QString &service, const QString &path)
{
    const quint64 generation = ++m_generation;
    m_enabled.clear();
    m_service = service;
    m_path = path;
    const QDBusConnection bus = QDBusConnection::sessionBus();
    // AboutToShow deixa o programa atualizar o menu; quem não o implementa responde com erro, sem problema
    DBus::call(bus, this, DBus::method(service, path, kInterface, u"AboutToShow"_s, {0}), [this, bus, service, path, generation](const QDBusMessage &) {
        if (generation != m_generation)
            return;
        const QStringList fields{u"label"_s, u"visible"_s, u"enabled"_s, u"type"_s, u"toggle-type"_s, u"toggle-state"_s};
        DBus::call(bus, this, DBus::method(service, path, kInterface, u"GetLayout"_s, {0, maxDepth, fields}),
                   [this, generation](const QDBusMessage &reply) {
                       if (generation != m_generation)
                           return;
                       if (reply.type() != QDBusMessage::ReplyMessage || reply.signature() != "u(ia{sv}av)"_L1)
                           return;
                       DBusMenuNode root;
                       reply.arguments().at(1).value<QDBusArgument>() >> root;
                       const QVariantList result = items(root);
                       const auto collect = [this](const auto &self, const QVariantList &entries, bool enabled) -> void {
                           for (const QVariant &entry : entries) {
                               const QVariantMap map = entry.toMap();
                               const bool active = enabled && map.value(u"enabled"_s).toBool();
                               const auto children = map.value(u"children"_s).toList();
                               if (active && children.isEmpty() && !map.value(u"separator"_s).toBool())
                                   m_enabled.insert(map.value(u"id"_s).toInt());
                               self(self, children, active);
                           }
                       };
                       collect(collect, result, true);
                       event(0, u"opened"_s);
                       emit ready(result);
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

void DBusMenu::trigger(int id) { if (m_enabled.contains(id)) event(id, u"clicked"_s); }

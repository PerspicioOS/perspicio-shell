// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#pragma once

#include <QDBusArgument>
#include <QObject>
#include <QSet>
#include <QVariantList>
#include <QtQml/qqmlregistration.h>

struct DBusMenuNode {
    int id = 0;
    QVariantMap properties;
    QList<DBusMenuNode> children;
};
Q_DECLARE_METATYPE(DBusMenuNode)
const QDBusArgument &operator>>(const QDBusArgument &argument, DBusMenuNode &node);
QDBusArgument &operator<<(QDBusArgument &argument, const DBusMenuNode &node);

// Lê o menu de um ícone da bandeja (com.canonical.dbusmenu) para ser desenhado com o GlassMenu
class DBusMenu : public QObject
{
    Q_OBJECT
    QML_ELEMENT

public:
    explicit DBusMenu(QObject *parent = nullptr);

    // Responde com ready(itens). Cada item: {id, text, enabled, separator, children}
    Q_INVOKABLE void load(const QString &service, const QString &path);
    Q_INVOKABLE void trigger(int id);

    static QVariantList items(const DBusMenuNode &node, int depth = 0);
    static QString label(const QString &text);    // tira a marca de atalho: "_Sair" -> "Sair"

signals:
    void ready(const QVariantList &items);

private:
    void event(int id, const QString &name);
    QString m_service;
    QString m_path;
    quint64 m_generation = 0;
    QSet<int> m_enabled;
};

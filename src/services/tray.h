// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#pragma once

#include <QAbstractListModel>
#include <QDBusContext>
#include <QIcon>
#include <QTimer>
#include <QtQml/qqmlregistration.h>

class QJSEngine;
class QQmlEngine;

// Um ícone da bandeja (StatusNotifierItem) de outro programa
class TrayItem : public QObject
{
    Q_OBJECT
public:
    TrayItem(const QString &service, const QString &path, QObject *parent);

    QString service;
    QString path;
    QString title;
    QString status;            // Passive, Active ou NeedsAttention
    QString menuPath;
    bool itemIsMenu = false;
    QIcon icon;
    int revision = 0;          // muda junto com o ícone, para a imagem ser pedida de novo

    QString key() const { return service + path; }

signals:
    void updated();

private slots:
    void scheduleReload() { m_reload.start(); }

private:
    void reload();
    QTimer m_reload;
    QString m_interface;
};

// Bandeja do sistema. Quem registra os ícones é o org.kde.StatusNotifierWatcher (kded6, do KDE); a
// shell é só quem mostra ("host").
class Tray : public QAbstractListModel
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON

public:
    static Tray *create(QQmlEngine *, QJSEngine *);
    static Tray *instance();
    explicit Tray(QObject *parent);    // sem valor padrão: o QML precisa usar create()

    int rowCount(const QModelIndex &parent = {}) const override { return parent.isValid() ? 0 : m_items.size(); }
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;
    QIcon icon(const QString &key) const;

    Q_INVOKABLE void activate(int row, int x, int y);
    Q_INVOKABLE void secondaryActivate(int row, int x, int y);
    Q_INVOKABLE void scroll(int row, int delta, bool horizontal);
    Q_INVOKABLE void contextMenu(int row, int x, int y);    // só para quem não oferece um menu por D-Bus

private slots:
    void itemRegistered(const QString &id);
    void itemUnregistered(const QString &id);

private:
    void attach();
    void call(int row, const QString &method, const QVariantList &arguments);

    QList<TrayItem *> m_items;
};

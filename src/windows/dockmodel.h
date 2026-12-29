// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#pragma once

#include "apps/appcatalog.h"
#include "windows/windowsource.h"

#include <QAbstractListModel>
#include <QtQml/qqmlregistration.h>

class QJSEngine;
class QQmlEngine;

// Itens da dock: aplicativos fixados e em execução. As janelas de um mesmo aplicativo ficam num só item.
class DockModel : public QAbstractListModel
{
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(int count READ count NOTIFY countChanged)

public:
    enum Role { AppIdRole = Qt::UserRole + 1, NameRole, IconRole, PinnedRole, CanPinRole, WindowsRole,
                ActiveRole, AttentionRole };

    struct Entry {
        QString key;                // identificador .desktop ou, sem ele, "janela:" + nome informado
        QString name;
        QString icon;
        bool pinned = false;
        QList<WindowInfo> windows;  // da mais recente para a mais antiga
        bool operator==(const Entry &other) const;
    };

    // Um só modelo para todos os monitores
    static DockModel *create(QQmlEngine *, QJSEngine *);
    static DockModel *instance();
    DockModel(AppCatalog *catalog, WindowSource *source, QObject *parent = nullptr);

    int count() const { return m_entries.size(); }
    int rowCount(const QModelIndex &parent = {}) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    // Clique: abre, ativa, alterna entre as janelas do aplicativo ou, se já está à frente, minimiza
    Q_INVOKABLE void activate(int row);
    Q_INVOKABLE void launchNew(int row);
    Q_INVOKABLE void closeAll(int row);
    Q_INVOKABLE void activateWindow(const QString &id);
    Q_INVOKABLE QVariantList windowList(int row) const;    // para o menu: [{id, title}]

    Q_INVOKABLE void move(int from, int to);
    Q_INVOKABLE void setPinned(const QString &appId, bool pinned);
    Q_INVOKABLE bool isPinned(const QString &appId) const { return m_pinned.contains(appId); }

signals:
    void countChanged();
    void pinnedChanged();

private:
    void refresh();
    void refreshWindows();
    void rebuild(const QList<WindowInfo> &windows);
    Entry pinnedEntry(const QString &id) const;
    void savePinned();

    AppCatalog *m_catalog;
    WindowSource *m_source;
    QStringList m_pinned;
    QList<Entry> m_entries;
    QList<WindowInfo> m_previousWindows;
    QHash<quint64, quint64> m_lastUse;    // janela -> ordem de uso
    quint64 m_useCounter = 0;

    QML_SINGLETON
};

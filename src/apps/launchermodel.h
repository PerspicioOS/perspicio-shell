// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#pragma once

#include "apps/appcatalog.h"
#include "core/text.h"

#include <QAbstractListModel>
#include <QtQml/qqmlregistration.h>

// Lista do lançador: todos os aplicativos ou, com texto na pesquisa, os que combinam (melhores antes)
class LauncherModel : public QAbstractListModel
{
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(QString query READ query WRITE setQuery NOTIFY queryChanged)
    Q_PROPERTY(int count READ count NOTIFY countChanged)

public:
    enum Role { AppIdRole = Qt::UserRole + 1, NameRole, IconRole, GenericRole };

    explicit LauncherModel(QObject *parent = nullptr);
    LauncherModel(AppCatalog *catalog, QObject *parent);

    QString query() const { return m_query; }
    void setQuery(const QString &query);
    int count() const { return m_shown.size(); }

    int rowCount(const QModelIndex &parent = {}) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    Q_INVOKABLE void launch(int row);
    Q_INVOKABLE QString appId(int row) const;

signals:
    void queryChanged();
    void countChanged();

private:
    void reload();
    void filter(bool reload = false);
    void applyRows(const QList<int> &rows);

    AppCatalog *m_catalog;
    QList<AppInfo> m_apps;
    QList<Text::AppText> m_texts;
    QList<int> m_shown;
    QString m_query;
    QStringList m_words;
    bool m_filtered = false;
};

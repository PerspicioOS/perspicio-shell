// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#include "apps/launchermodel.h"

LauncherModel::LauncherModel(QObject *parent)
    : LauncherModel(AppCatalog::instance(), parent)
{
}

LauncherModel::LauncherModel(AppCatalog *catalog, QObject *parent)
    : QAbstractListModel(parent)
    , m_catalog(catalog)
{
    connect(m_catalog, &AppCatalog::changed, this, &LauncherModel::reload);
    reload();
}

void LauncherModel::reload()
{
    m_apps = m_catalog->all();
    m_texts.clear();
    m_texts.reserve(m_apps.size());
    for (const AppInfo &app : std::as_const(m_apps)) {
        QStringList keywords;
        for (const QString &keyword : app.keywords)
            keywords.append(Text::normalized(keyword));
        m_texts.append({Text::normalized(app.name), Text::normalized(app.generic), keywords,
                        Text::normalized(app.command)});
    }
    filter();
}

void LauncherModel::filter()
{
    const QStringList words = Text::normalized(m_query).split(QLatin1Char(' '), Qt::SkipEmptyParts);
    QList<QPair<int, int>> scored;    // pontos, linha
    for (int i = 0; i < m_apps.size(); ++i) {
        const int score = words.isEmpty() ? 1 : Text::matchScore(words, m_texts.at(i));
        if (score > 0)
            scored.append({score, i});
    }
    // m_apps já está em ordem alfabética, então o empate é resolvido por ela
    std::stable_sort(scored.begin(), scored.end(), [](const auto &a, const auto &b) { return a.first > b.first; });

    beginResetModel();
    m_shown.clear();
    for (const auto &item : std::as_const(scored))
        m_shown.append(item.second);
    endResetModel();
    emit countChanged();
}

void LauncherModel::setQuery(const QString &query)
{
    if (query == m_query)
        return;
    m_query = query;
    emit queryChanged();
    filter();
}

int LauncherModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : m_shown.size();
}

QVariant LauncherModel::data(const QModelIndex &index, int role) const
{
    if (!checkIndex(index, CheckIndexOption::IndexIsValid))
        return {};
    const AppInfo &app = m_apps.at(m_shown.at(index.row()));
    switch (role) {
    case AppIdRole: return app.id;
    case Qt::DisplayRole:
    case NameRole: return app.name;
    case IconRole: return app.icon;
    case GenericRole: return app.generic;
    }
    return {};
}

QHash<int, QByteArray> LauncherModel::roleNames() const
{
    return {{AppIdRole, "appId"}, {NameRole, "name"}, {IconRole, "iconName"}, {GenericRole, "generic"}};
}

QString LauncherModel::appId(int row) const
{
    return row >= 0 && row < m_shown.size() ? m_apps.at(m_shown.at(row)).id : QString();
}

void LauncherModel::launch(int row)
{
    if (const QString id = appId(row); !id.isEmpty())
        m_catalog->launch(id);
}

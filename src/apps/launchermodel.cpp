// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#include "apps/launchermodel.h"
#include <numeric>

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
    // Substitui o conjunto de dados dentro de um reset: índices antigos nunca
    // passam a apontar para outro aplicativo durante a atualização do catálogo.
    const auto apps = m_catalog->all();
    beginResetModel();
    m_apps = apps;
    m_texts.clear();
    m_texts.reserve(m_apps.size());
    for (const AppInfo &app : std::as_const(m_apps)) {
        QStringList keywords;
        for (const QString &keyword : app.keywords)
            keywords.append(Text::normalized(keyword));
        m_texts.append({Text::normalized(app.name), Text::normalized(app.generic), keywords,
                        Text::normalized(app.command)});
    }
    m_shown.clear();
    m_words.clear();
    m_filtered = false;
    filter(true);
    endResetModel();
    emit countChanged();
}

static bool extends(const QStringList &previous, const QStringList &next)
{
    if (previous.isEmpty() || next.size() < previous.size())
        return false;
    for (qsizetype i = 0; i < previous.size() - 1; ++i)
        if (previous.at(i) != next.at(i))
            return false;
    // The last word may grow, and additional words can only reduce the set.
    return next.at(previous.size() - 1).startsWith(previous.constLast());
}

void LauncherModel::filter(bool reload)
{
    const QStringList words = Text::normalized(m_query).split(QLatin1Char(' '), Qt::SkipEmptyParts);
    if (m_filtered && words == m_words)
        return;
    QList<int> rows;
    if (words.isEmpty()) {
        rows.resize(m_apps.size());
        std::iota(rows.begin(), rows.end(), 0);
    } else {
        const bool narrow = m_filtered && extends(m_words, words);
        QList<QPair<int, int>> scored;
        const auto score = [&](int i) {
            const int points = Text::matchScore(words, m_texts.at(i));
            if (points > 0)
                scored.append({points, i});
        };
        if (narrow) {
            scored.reserve(m_shown.size());
            for (int row : std::as_const(m_shown))
                score(row);
        } else {
            scored.reserve(m_apps.size());
            for (int i = 0; i < m_apps.size(); ++i)
                score(i);
        }
        // Ranking é idêntico ao anterior; o índice original desempata mesmo
        // quando os candidatos vêm de uma pesquisa já ordenada por relevância.
        std::sort(scored.begin(), scored.end(), [](const auto &a, const auto &b) {
            return a.first != b.first ? a.first > b.first : a.second < b.second;
        });
        rows.reserve(scored.size());
        for (const auto &item : std::as_const(scored))
            rows.append(item.second);
    }
    m_words = words;
    m_filtered = true;
    if (reload)
        m_shown = std::move(rows);
    else
        applyRows(rows);
}

void LauncherModel::applyRows(const QList<int> &rows)
{
    if (m_shown == rows)
        return;
    const auto before = m_shown.size();
    // Typical edits narrow or widen the ordered result. Detect a subsequence
    // with a linear pass, grouping changes and avoiding per-row hash storage.
    const auto gaps = [](const QList<int> &large, const QList<int> &small, QList<QPair<int, int>> &ranges) {
        int matched = 0;
        for (int i = 0; i < large.size();) {
            if (matched < small.size() && large.at(i) == small.at(matched)) {
                ++matched;
                ++i;
                continue;
            }
            const int first = i;
            while (i < large.size() && (matched >= small.size() || large.at(i) != small.at(matched)))
                ++i;
            ranges.append({first, i - 1});
            if (ranges.size() > 32)
                return false; // avoid quadratic shifts for very fragmented changes
        }
        return matched == small.size();
    };

    QList<QPair<int, int>> ranges;
    if (rows.size() < m_shown.size() && gaps(m_shown, rows, ranges)) {
        for (auto it = ranges.crbegin(); it != ranges.crend(); ++it) {
            beginRemoveRows({}, it->first, it->second);
            m_shown.remove(it->first, it->second - it->first + 1);
            endRemoveRows();
        }
    } else if (rows.size() > m_shown.size() && gaps(rows, m_shown, ranges)) {
        for (const auto &range : std::as_const(ranges)) {
            beginInsertRows({}, range.first, range.second);
            m_shown.insert(range.first, range.second - range.first + 1, 0);
            for (int j = range.first; j <= range.second; ++j)
                m_shown[j] = rows.at(j);
            endInsertRows();
        }
    } else {
        // A new relevance order is cheaper to replace in one operation.
        beginResetModel();
        m_shown = rows;
        endResetModel();
    }
    if (before != m_shown.size())
        emit countChanged();
}

void LauncherModel::setQuery(const QString &query)
{
    if (query == m_query)
        return;
    m_query = query;
    filter();
    emit queryChanged();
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

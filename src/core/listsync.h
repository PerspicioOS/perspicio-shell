// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#pragma once

#include <QAbstractListModel>
#include <QList>

#include <algorithm>
#include <functional>

// Leva a lista de um modelo ao conteúdo novo mexendo só no que mudou, para a interface não
// recriar linhas (e não perder, por exemplo, a senha que está sendo digitada numa delas).
template<typename T, typename Key>
void syncList(QList<T> &current, const QList<T> &next, Key key,
              const std::function<void(int, int)> &insert, const std::function<void()> &inserted,
              const std::function<void(int, int)> &remove, const std::function<void()> &removed,
              const std::function<void(int, int)> &move, const std::function<void()> &moved,
              const std::function<void(int)> &changed)
{
    for (int i = current.size() - 1; i >= 0; --i) {
        const bool keep = std::any_of(next.cbegin(), next.cend(), [&](const T &n) { return key(n) == key(current[i]); });
        if (!keep) {
            remove(i, i);
            current.removeAt(i);
            removed();
        }
    }
    for (int i = 0; i < next.size(); ++i) {
        int at = -1;
        for (int j = i; j < current.size() && at < 0; ++j) {
            if (key(current[j]) == key(next[i]))
                at = j;
        }
        if (at < 0) {
            insert(i, i);
            current.insert(i, next[i]);
            inserted();
            continue;
        }
        if (at != i) {
            move(at, i);
            current.move(at, i);
            moved();
        }
        if (!(current[i] == next[i])) {
            current[i] = next[i];
            changed(i);
        }
    }
}

// Atalho para usar dentro de um QAbstractListModel
#define SYNC_LIST(current, next, key)                                                              \
    syncList<typename std::decay_t<decltype(current)>::value_type>(                                 \
        current, next, key,                                                                        \
        [this](int a, int b) { beginInsertRows({}, a, b); }, [this] { endInsertRows(); },           \
        [this](int a, int b) { beginRemoveRows({}, a, b); }, [this] { endRemoveRows(); },           \
        [this](int from, int to) { beginMoveRows({}, from, from, {}, to > from ? to + 1 : to); }, [this] { endMoveRows(); }, \
        [this](int row) { emit dataChanged(index(row), index(row)); })

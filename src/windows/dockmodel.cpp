// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#include "windows/dockmodel.h"

#include "core/listsync.h"
#include "core/settings.h"

#include <QCoreApplication>
#include <QQmlEngine>

using namespace Qt::StringLiterals;

static bool sameWindows(const QList<WindowInfo> &a, const QList<WindowInfo> &b)
{
    return std::equal(a.cbegin(), a.cend(), b.cbegin(), b.cend(), [](const WindowInfo &x, const WindowInfo &y) {
        return x.id == y.id && x.active == y.active && x.minimized == y.minimized && x.attention == y.attention
            && x.title == y.title;    // a posição não interessa aos itens: mover janelas não redesenha a dock
    });
}

bool DockModel::Entry::operator==(const Entry &other) const
{
    return key == other.key && name == other.name && icon == other.icon && pinned == other.pinned
        && sameWindows(windows, other.windows);
}

DockModel::DockModel(AppCatalog *catalog, WindowSource *source, QObject *parent)
    : QAbstractListModel(parent)
    , m_catalog(catalog)
    , m_source(source)
{
    m_pinned = Settings::instance().hasPinned() ? Settings::instance().pinned() : catalog->defaultPinned();
    connect(m_catalog, &AppCatalog::changed, this, &DockModel::refresh);
    connect(m_source, &WindowSource::changed, this, &DockModel::refreshWindows);
    refresh();
}

DockModel *DockModel::instance()
{
    static DockModel *model = new DockModel(AppCatalog::instance(), WindowSource::instance(), qApp);
    return model;
}

DockModel *DockModel::create(QQmlEngine *, QJSEngine *)
{
    QQmlEngine::setObjectOwnership(instance(), QQmlEngine::CppOwnership);
    return instance();
}

DockModel::Entry DockModel::pinnedEntry(const QString &id) const
{
    const AppInfo app = m_catalog->find(id);
    return {app.id.isEmpty() ? QString() : id, app.name, app.icon, true, {}};
}

void DockModel::refresh()
{
    rebuild(m_source->windows());
}

void DockModel::refreshWindows()
{
    const auto windows = m_source->windows();
    const bool same = std::equal(windows.cbegin(), windows.cend(), m_previousWindows.cbegin(), m_previousWindows.cend(),
        [](const WindowInfo &a, const WindowInfo &b) {
            return a.id == b.id && a.appId == b.appId && a.resourceName == b.resourceName && a.title == b.title
                && a.active == b.active && a.minimized == b.minimized && a.attention == b.attention;
        });
    // Overlap still receives the original events, including geometry and
    // desktops. No change in the dock visibility policy/timing.
    if (!same)
        rebuild(windows);
}

void DockModel::rebuild(const QList<WindowInfo> &windows)
{
    m_previousWindows = windows;
    QHash<quint64, quint64> lastUse;
    for (const WindowInfo &window : windows) {
        quint64 use = m_lastUse.value(window.id, 0);
        if (window.active || use == 0)
            use = ++m_useCounter;
        lastUse.insert(window.id, use);
    }
    m_lastUse = lastUse;

    QList<Entry> next;
    // A ordem na tela é preservada; fixados desinstalados somem, mas voltam se forem reinstalados
    for (const Entry &entry : std::as_const(m_entries)) {
        if (m_pinned.contains(entry.key)) {
            if (const Entry fresh = pinnedEntry(entry.key); !fresh.key.isEmpty())
                next.append(fresh);
        } else {
            Entry kept = entry;
            kept.pinned = false;
            kept.windows.clear();
            if (!kept.key.startsWith("janela:"_L1)) {
                const auto app = m_catalog->find(kept.key);
                if (!app.id.isEmpty()) {
                    kept.name = app.name;
                    kept.icon = app.icon;
                }
            }
            next.append(kept);
        }
    }
    const auto indexOf = [&next](const QString &key) {
        for (int i = 0; i < next.size(); ++i) {
            if (next.at(i).key == key)
                return i;
        }
        return -1;
    };
    for (int i = 0; i < m_pinned.size(); ++i) {
        if (indexOf(m_pinned.at(i)) >= 0)
            continue;
        if (const Entry fresh = pinnedEntry(m_pinned.at(i)); !fresh.key.isEmpty()) {
            int at = 0;    // logo depois do fixado anterior
            for (int j = i - 1; j >= 0 && at == 0; --j)
                at = indexOf(m_pinned.at(j)) + 1;
            next.insert(at, fresh);
        }
    }
    for (const WindowInfo &window : windows) {
        QString key = m_catalog->resolve(window.appId, window.resourceName);
        const bool known = !key.isEmpty();
        if (!known)
            key = u"janela:"_s + (window.appId.isEmpty() ? window.resourceName : window.appId);
        int at = indexOf(key);
        if (at < 0) {
            Entry entry;
            entry.key = key;
            const AppInfo app = known ? m_catalog->find(key) : AppInfo();
            entry.name = known ? app.name : window.title;
            // "@janela": o ícone vem da própria janela (veja ui/imageproviders)
            entry.icon = known ? app.icon : u"@janela/%1"_s.arg(window.id);
            next.append(entry);
            at = next.size() - 1;
        }
        next[at].windows.append(window);
    }
    for (int i = next.size() - 1; i >= 0; --i) {
        if (!next.at(i).pinned && next.at(i).windows.isEmpty())
            next.removeAt(i);
    }
    for (Entry &entry : next) {
        std::sort(entry.windows.begin(), entry.windows.end(), [this](const WindowInfo &a, const WindowInfo &b) {
            return m_lastUse.value(a.id) > m_lastUse.value(b.id);
        });
    }

    const int before = m_entries.size();
    SYNC_LIST(m_entries, next, [](const Entry &entry) { return entry.key; });
    if (before != m_entries.size())
        emit countChanged();
}

int DockModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : m_entries.size();
}

QVariant DockModel::data(const QModelIndex &index, int role) const
{
    if (!checkIndex(index, CheckIndexOption::IndexIsValid))
        return {};
    const Entry &entry = m_entries.at(index.row());
    const auto any = [&entry](bool WindowInfo::*flag) {
        return std::any_of(entry.windows.cbegin(), entry.windows.cend(), [flag](const WindowInfo &w) { return w.*flag; });
    };
    switch (role) {
    case AppIdRole: return entry.key;
    case Qt::DisplayRole:
    case NameRole: return entry.name;
    case IconRole: return entry.icon;
    case PinnedRole: return entry.pinned;
    case CanPinRole: return !entry.key.startsWith("janela:"_L1);
    case WindowsRole: return entry.windows.size();
    case ActiveRole: return any(&WindowInfo::active);
    case AttentionRole: return any(&WindowInfo::attention);
    }
    return {};
}

QHash<int, QByteArray> DockModel::roleNames() const
{
    return {{AppIdRole, "appId"}, {NameRole, "name"}, {IconRole, "iconName"}, {PinnedRole, "pinned"},
            {CanPinRole, "canPin"}, {WindowsRole, "windows"}, {ActiveRole, "active"}, {AttentionRole, "attention"}};
}

void DockModel::activate(int row)
{
    if (row < 0 || row >= m_entries.size())
        return;
    const Entry &entry = m_entries.at(row);
    if (entry.windows.isEmpty()) {
        m_catalog->launch(entry.key);
        return;
    }
    const WindowInfo &recent = entry.windows.constFirst();
    if (!recent.active)
        m_source->activate(recent.id);
    else if (entry.windows.size() == 1)
        m_source->minimize(recent.id);
    else
        m_source->activate(entry.windows.constLast().id);    // a usada há mais tempo: dá a volta em todas
}

void DockModel::launchNew(int row)
{
    if (row >= 0 && row < m_entries.size())
        m_catalog->launch(m_entries.at(row).key);
}

void DockModel::closeAll(int row)
{
    if (row < 0 || row >= m_entries.size())
        return;
    const QList<WindowInfo> windows = m_entries.at(row).windows;
    for (const WindowInfo &window : windows)
        m_source->close(window.id);
}

void DockModel::activateWindow(const QString &id) { m_source->activate(id.toULongLong()); }

QVariantList DockModel::windowList(int row) const
{
    QVariantList list;
    if (row >= 0 && row < m_entries.size()) {
        for (const WindowInfo &window : m_entries.at(row).windows)
            list.append(QVariantMap{{u"id"_s, QString::number(window.id)}, {u"title"_s, window.title}});
    }
    return list;
}

void DockModel::move(int from, int to)
{
    if (from == to || from < 0 || to < 0 || from >= m_entries.size() || to >= m_entries.size())
        return;
    beginMoveRows({}, from, from, {}, to > from ? to + 1 : to);
    m_entries.move(from, to);
    endMoveRows();
    savePinned();
}

void DockModel::setPinned(const QString &appId, bool pinned)
{
    if (pinned == m_pinned.contains(appId) || (pinned && m_catalog->find(appId).id.isEmpty()))
        return;
    if (pinned)
        m_pinned.append(appId);
    else
        m_pinned.removeAll(appId);
    refresh();
    savePinned();
    emit pinnedChanged();
}

void DockModel::savePinned()
{
    // Ordem da tela; quem está fixado mas desinstalado no momento vai para o fim
    QStringList order;
    for (const Entry &entry : std::as_const(m_entries)) {
        if (entry.pinned)
            order.append(entry.key);
    }
    for (const QString &id : std::as_const(m_pinned)) {
        if (!order.contains(id))
            order.append(id);
    }
    m_pinned = order;
    Settings::instance().setPinned(m_pinned);
}

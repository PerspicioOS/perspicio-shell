// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#include "services/tray.h"

#include "core/dbus.h"
#include "core/text.h"

#include <QCoreApplication>
#include <QDBusArgument>
#include <QDBusConnectionInterface>
#include <QDBusMetaType>
#include <QDBusObjectPath>
#include <QDBusServiceWatcher>
#include <QDirIterator>
#include <QPixmap>
#include <QQmlEngine>
#include <QtEndian>

using namespace Qt::StringLiterals;

static const QString kWatcher = u"org.kde.StatusNotifierWatcher"_s;
static const QString kWatcherPath = u"/StatusNotifierWatcher"_s;

// ---------- Ícones ----------

static QIcon pixmapIcon(const QVariant &value)
{
    QIcon icon;
    if (!value.canConvert<QDBusArgument>())
        return icon;
    const QDBusArgument argument = value.value<QDBusArgument>();
    if (argument.currentSignature() != "a(iiay)"_L1)
        return icon;
    argument.beginArray();
    while (!argument.atEnd()) {
        int width = 0, height = 0;
        QByteArray data;
        argument.beginStructure();
        argument >> width >> height >> data;
        argument.endStructure();
        // Dados de outro programa: tamanho conferido antes de usar
        if (width <= 0 || height <= 0 || width > 512 || height > 512 || data.size() != qsizetype(width) * height * 4)
            continue;
        QImage image(width, height, QImage::Format_ARGB32);
        const auto *source = reinterpret_cast<const uchar *>(data.constData());
        for (int y = 0; y < height; ++y)
            qFromBigEndian<quint32>(source + qsizetype(y) * width * 4, width, image.scanLine(y));
        icon.addPixmap(QPixmap::fromImage(image));
    }
    argument.endArray();
    return icon;
}

static QIcon namedIcon(const QString &name, const QString &themePath)
{
    if (name.isEmpty())
        return {};
    if (name.startsWith(u'/'))
        return QIcon(name);
    if (!themePath.isEmpty()) {
        // Pasta de ícones do próprio programa; a busca é limitada para não varrer pastas enormes
        QDirIterator files(themePath, {name + u".svg"_s, name + u".png"_s, name + u".svgz"_s}, QDir::Files,
                           QDirIterator::Subdirectories);
        QIcon icon;
        for (int i = 0; i < 16 && files.hasNext(); ++i)
            icon.addFile(files.next());
        if (!icon.isNull())
            return icon;
    }
    return QIcon::fromTheme(name);
}

// ---------- Item ----------

TrayItem::TrayItem(const QString &service, const QString &path, QObject *parent)
    : QObject(parent)
    , service(service)
    , path(path)
    , m_interface(u"org.kde.StatusNotifierItem"_s)
{
    m_reload.setSingleShot(true);
    m_reload.setInterval(20);
    connect(&m_reload, &QTimer::timeout, this, &TrayItem::reload);
    QDBusConnection bus = QDBusConnection::sessionBus();
    for (const QString &signal : {u"NewTitle"_s, u"NewIcon"_s, u"NewAttentionIcon"_s, u"NewOverlayIcon"_s,
                                  u"NewStatus"_s, u"NewMenu"_s, u"NewToolTip"_s})
        bus.connect(service, path, m_interface, signal, this, SLOT(scheduleReload()));
    reload();
}

void TrayItem::reload()
{
    DBus::getAll(QDBusConnection::sessionBus(), this, service, path, m_interface, [this](const QVariantMap &p) {
        if (p.isEmpty())
            return;
        title = Text::plain(p.value(u"Title"_s).toString(), 80);
        if (title.isEmpty())
            title = Text::plain(p.value(u"Id"_s).toString(), 80);
        status = p.value(u"Status"_s).toString();
        menuPath = p.value(u"Menu"_s).value<QDBusObjectPath>().path();
        if (menuPath == "/NO_DBUSMENU"_L1 || menuPath == "/"_L1)
            menuPath.clear();
        itemIsMenu = p.value(u"ItemIsMenu"_s).toBool();

        const QString themePath = p.value(u"IconThemePath"_s).toString();
        QIcon next;
        if (status == "NeedsAttention"_L1) {
            next = namedIcon(p.value(u"AttentionIconName"_s).toString(), themePath);
            if (next.isNull())
                next = pixmapIcon(p.value(u"AttentionIconPixmap"_s));
        }
        if (next.isNull())
            next = namedIcon(p.value(u"IconName"_s).toString(), themePath);
        if (next.isNull())
            next = pixmapIcon(p.value(u"IconPixmap"_s));
        icon = next;
        ++revision;
        emit updated();
    });
}

// ---------- Bandeja ----------

Tray::Tray(QObject *parent)
    : QAbstractListModel(parent)
{
    QDBusConnection bus = QDBusConnection::sessionBus();
    const QString host = u"org.kde.StatusNotifierHost-%1"_s.arg(QCoreApplication::applicationPid());
    bus.registerService(host);
    bus.connect(kWatcher, kWatcherPath, kWatcher, u"StatusNotifierItemRegistered"_s, this, SLOT(itemRegistered(QString)));
    bus.connect(kWatcher, kWatcherPath, kWatcher, u"StatusNotifierItemUnregistered"_s, this, SLOT(itemUnregistered(QString)));
    auto *watcher = new QDBusServiceWatcher(kWatcher, bus, QDBusServiceWatcher::WatchForOwnerChange, this);
    connect(watcher, &QDBusServiceWatcher::serviceRegistered, this, &Tray::attach);
    connect(watcher, &QDBusServiceWatcher::serviceUnregistered, this, [this] {
        beginResetModel();
        qDeleteAll(m_items);
        m_items.clear();
        endResetModel();
    });
    attach();
}

Tray *Tray::instance()
{
    static Tray *tray = new Tray(qApp);
    return tray;
}

Tray *Tray::create(QQmlEngine *, QJSEngine *)
{
    QQmlEngine::setObjectOwnership(instance(), QQmlEngine::CppOwnership);
    return instance();
}

void Tray::attach()
{
    const QDBusConnection bus = QDBusConnection::sessionBus();
    const QString host = u"org.kde.StatusNotifierHost-%1"_s.arg(QCoreApplication::applicationPid());
    DBus::call(bus, this, DBus::method(kWatcher, kWatcherPath, kWatcher, u"RegisterStatusNotifierHost"_s, {host}));
    DBus::getAll(bus, this, kWatcher, kWatcherPath, kWatcher, [this](const QVariantMap &values) {
        const QStringList ids = values.value(u"RegisteredStatusNotifierItems"_s).toStringList();
        for (const QString &id : ids)
            itemRegistered(id);
    });
}

void Tray::itemRegistered(const QString &id)
{
    // O observador do KDE entrega "serviço/caminho/do/objeto"
    const qsizetype slash = id.indexOf(u'/');
    const QString service = slash < 0 ? id : id.left(slash);
    const QString path = slash < 0 ? u"/StatusNotifierItem"_s : id.mid(slash);
    for (const TrayItem *item : std::as_const(m_items)) {
        if (item->key() == service + path)
            return;
    }
    auto *item = new TrayItem(service, path, this);
    connect(item, &TrayItem::updated, this, [this, item] {
        const int row = m_items.indexOf(item);
        emit dataChanged(index(row), index(row));
    });
    beginInsertRows({}, m_items.size(), m_items.size());
    m_items.append(item);
    endInsertRows();
}

void Tray::itemUnregistered(const QString &id)
{
    for (int row = m_items.size() - 1; row >= 0; --row) {
        TrayItem *item = m_items.at(row);
        if (item->key() != id && item->service != id)
            continue;
        beginRemoveRows({}, row, row);
        m_items.removeAt(row);
        endRemoveRows();
        item->deleteLater();
    }
}

QVariant Tray::data(const QModelIndex &index, int role) const
{
    if (!checkIndex(index, CheckIndexOption::IndexIsValid))
        return {};
    const TrayItem *item = m_items.at(index.row());
    switch (role) {
    case Qt::DisplayRole:
    case Qt::UserRole + 1: return item->title;
    case Qt::UserRole + 2: return u"@bandeja/%1/%2"_s.arg(item->revision).arg(item->key());
    // "Passive" é como o programa diz que não tem nada a mostrar agora
    case Qt::UserRole + 3: return item->status != "Passive"_L1 && !item->icon.isNull();
    case Qt::UserRole + 4: return item->service;
    case Qt::UserRole + 5: return item->menuPath;
    case Qt::UserRole + 6: return item->itemIsMenu;
    }
    return {};
}

QHash<int, QByteArray> Tray::roleNames() const
{
    return {{Qt::UserRole + 1, "title"}, {Qt::UserRole + 2, "iconName"}, {Qt::UserRole + 3, "shown"},
            {Qt::UserRole + 4, "service"}, {Qt::UserRole + 5, "menuPath"}, {Qt::UserRole + 6, "itemIsMenu"}};
}

QIcon Tray::icon(const QString &key) const
{
    for (const TrayItem *item : m_items) {
        if (item->key() == key)
            return item->icon;
    }
    return {};
}

void Tray::call(int row, const QString &method, const QVariantList &arguments)
{
    if (const TrayItem *item = m_items.value(row))
        DBus::call(QDBusConnection::sessionBus(), this,
                   DBus::method(item->service, item->path, u"org.kde.StatusNotifierItem"_s, method, arguments));
}

void Tray::activate(int row, int x, int y) { call(row, u"Activate"_s, {x, y}); }
void Tray::secondaryActivate(int row, int x, int y) { call(row, u"SecondaryActivate"_s, {x, y}); }
void Tray::contextMenu(int row, int x, int y) { call(row, u"ContextMenu"_s, {x, y}); }

void Tray::scroll(int row, int delta, bool horizontal)
{
    call(row, u"Scroll"_s, {delta, horizontal ? u"horizontal"_s : u"vertical"_s});
}

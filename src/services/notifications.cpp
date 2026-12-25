// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#include "services/notifications.h"

#include "apps/appcatalog.h"
#include "core/settings.h"
#include "core/text.h"

#include <QCoreApplication>
#include <QDBusArgument>
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QQmlEngine>
#include <QUrl>

using namespace Qt::StringLiterals;

Notifications::Notifications(QObject *parent)
    : QAbstractListModel(parent)
    , m_doNotDisturb(Settings::instance().doNotDisturb())
{
}

Notifications *Notifications::instance()
{
    static Notifications *server = new Notifications(qApp);
    return server;
}

Notifications *Notifications::create(QQmlEngine *, QJSEngine *)
{
    QQmlEngine::setObjectOwnership(instance(), QQmlEngine::CppOwnership);
    return instance();
}

bool Notifications::registerService()
{
    QDBusConnection bus = QDBusConnection::sessionBus();
    auto *interface = new NotificationsInterface(this);
    connect(this, &Notifications::closed, interface, &NotificationsInterface::NotificationClosed);
    connect(this, &Notifications::actionInvoked, interface, &NotificationsInterface::ActionInvoked);
    return bus.registerObject(u"/org/freedesktop/Notifications"_s, interface,
                              QDBusConnection::ExportAllSlots | QDBusConnection::ExportAllSignals)
        && bus.registerService(u"org.freedesktop.Notifications"_s);
}

uint NotificationsInterface::Notify(const QString &app_name, uint replaces_id, const QString &app_icon, const QString &summary,
                                    const QString &body, const QStringList &actions, const QVariantMap &hints, int expire_timeout)
{
    return Notifications::instance()->notify(app_name, replaces_id, app_icon, summary, body, actions, hints, expire_timeout);
}

void NotificationsInterface::CloseNotification(uint id)
{
    Notifications::instance()->close(id, Notifications::ClosedByApp);
}

QStringList NotificationsInterface::GetCapabilities() const
{
    // body-markup: aceitamos a marcação (para os programas escaparem o texto direito) e a retiramos
    return {u"actions"_s, u"body"_s, u"body-markup"_s, u"icon-static"_s, u"persistence"_s};
}

QString NotificationsInterface::GetServerInformation()
{
    // Quatro textos de resposta: montada à mão porque um slot só devolve um
    const QString name = u"Perspicio Shell"_s;
    if (calledFromDBus()) {
        setDelayedReply(true);
        connection().send(message().createReply({name, u"Perspicio OS"_s, QStringLiteral(PERSPICIO_SHELL_VERSION), u"1.2"_s}));
    }
    return name;
}

// Imagem enviada no próprio aviso: (largura, altura, bytes por linha, alfa, bits, canais, dados)
static QImage decodeImage(const QVariant &hint)
{
    if (!hint.canConvert<QDBusArgument>())
        return {};
    const QDBusArgument argument = hint.value<QDBusArgument>();
    if (argument.currentSignature() != "(iiibiiay)"_L1)
        return {};
    int width = 0, height = 0, stride = 0, bits = 0, channels = 0;
    bool alpha = false;
    QByteArray data;
    argument.beginStructure();
    argument >> width >> height >> stride >> alpha >> bits >> channels >> data;
    argument.endStructure();
    // Os números vêm de outro programa: tudo é conferido antes de ler os dados
    const bool sane = width > 0 && height > 0 && width <= 1024 && height <= 1024 && bits == 8
        && channels == (alpha ? 4 : 3) && stride >= width * channels && stride <= 8192
        && data.size() >= qsizetype(stride) * (height - 1) + width * channels;
    if (!sane)
        return {};
    const QImage image(reinterpret_cast<const uchar *>(data.constData()), width, height, stride,
                       alpha ? QImage::Format_RGBA8888 : QImage::Format_RGB888);
    return image.scaled(96, 96, Qt::KeepAspectRatio, Qt::SmoothTransformation).copy();
}

static QString iconName(const QString &value)
{
    return value.startsWith("file:"_L1) ? QUrl(value).toLocalFile() : value;
}

uint Notifications::notify(const QString &appName, uint replaces, const QString &appIcon, const QString &summary,
                           const QString &body, const QStringList &actions, const QVariantMap &hints, int timeout)
{
    const int replaced = replaces ? indexOf(replaces) : -1;
    Notification item;
    if (replaced >= 0) {
        item.id = replaces;
    } else {
        do {
            ++m_lastId;
        } while (m_lastId == 0 || indexOf(m_lastId) >= 0);
        item.id = m_lastId;
    }

    AppInfo app;
    if (const QString entry = hints.value(u"desktop-entry"_s).toString(); !entry.isEmpty())
        app = AppCatalog::instance()->find(AppCatalog::instance()->resolve(entry));
    item.appName = Text::plain(app.name.isEmpty() ? appName : app.name, 60);
    item.summary = Text::plain(summary, 160);
    item.body = Text::plain(body);
    item.actions = actions.size() % 2 ? QStringList() : actions.mid(0, 8);
    item.time = QDateTime::currentDateTime();
    item.critical = hints.value(u"urgency"_s).toInt() == 2;
    item.popup = item.critical || !m_doNotDisturb;

    QImage image;
    for (const QString &key : {u"image-data"_s, u"image_data"_s}) {
        if (image.isNull() && hints.contains(key))
            image = decodeImage(hints.value(key));
    }
    const QString imagePath = iconName(hints.value(u"image-path"_s, hints.value(u"image_path"_s)).toString());
    if (!image.isNull()) {
        m_images.insert(item.id, image);
        item.icon = u"@aviso/%1/%2"_s.arg(item.id).arg(item.time.toMSecsSinceEpoch());
    } else {
        m_images.remove(item.id);
        item.icon = !imagePath.isEmpty() ? imagePath : !appIcon.isEmpty() ? iconName(appIcon) : app.icon;
    }

    if (replaced >= 0) {
        m_items[replaced] = item;
        emit dataChanged(index(replaced), index(replaced));
    } else {
        beginInsertRows({}, 0, 0);
        m_items.prepend(item);
        endInsertRows();
        while (m_items.size() > historyLimit)
            close(m_items.constLast().id, Expired);
        emit countChanged();
    }
    if (item.popup)
        armTimer(item.id, timeout < 0 ? (item.critical ? 0 : defaultTimeout) : timeout);
    return item.id;
}

int Notifications::indexOf(uint id) const
{
    for (int i = 0; i < m_items.size(); ++i) {
        if (m_items.at(i).id == id)
            return i;
    }
    return -1;
}

void Notifications::armTimer(uint id, int timeout)
{
    QTimer *&timer = m_timers[id];
    if (!timer) {
        timer = new QTimer(this);
        timer->setSingleShot(true);
        connect(timer, &QTimer::timeout, this, [this, id] { expire(id); });
    }
    timer->stop();
    if (timeout > 0)
        timer->start(qMax(1000, timeout));
}

void Notifications::hold(uint id, bool held)
{
    QTimer *timer = m_timers.value(id);
    if (!timer || timer->interval() <= 0)
        return;
    if (held)
        timer->stop();
    else
        timer->start(2500);
}

void Notifications::expire(uint id)
{
    // Sai da tela, mas continua na lista até ser lido. As ações ainda valem nesse meio-tempo.
    const int row = indexOf(id);
    if (row < 0)
        return;
    m_items[row].popup = false;
    delete m_timers.take(id);
    emit dataChanged(index(row), index(row));
}

void Notifications::close(uint id, CloseReason reason)
{
    const int row = indexOf(id);
    if (row < 0)
        return;
    if (QTimer *timer = m_timers.take(id))
        timer->deleteLater();
    m_images.remove(id);
    beginRemoveRows({}, row, row);
    m_items.removeAt(row);
    endRemoveRows();
    emit countChanged();
    emit closed(id, reason);
}

void Notifications::clear()
{
    while (!m_items.isEmpty())
        close(m_items.constFirst().id, Dismissed);
}

void Notifications::invoke(uint id, const QString &action)
{
    const int row = indexOf(id);
    if (row < 0)
        return;
    const QStringList &actions = m_items.at(row).actions;
    for (int i = 0; i + 1 < actions.size(); i += 2) {
        if (actions.at(i) == action) {
            emit actionInvoked(id, action);
            break;
        }
    }
    close(id, Dismissed);
}

void Notifications::setDoNotDisturb(bool on)
{
    if (on == m_doNotDisturb)
        return;
    m_doNotDisturb = on;
    Settings::instance().setDoNotDisturb(on);
    emit doNotDisturbChanged();
}

QVariant Notifications::data(const QModelIndex &index, int role) const
{
    if (!checkIndex(index, CheckIndexOption::IndexIsValid))
        return {};
    const Notification &n = m_items.at(index.row());
    switch (role) {
    case Qt::UserRole + 1: return n.id;
    case Qt::UserRole + 2: return n.appName;
    case Qt::UserRole + 3: return n.icon;
    case Qt::DisplayRole:
    case Qt::UserRole + 4: return n.summary;
    case Qt::UserRole + 5: return n.body;
    case Qt::UserRole + 6: {
        QVariantList list;
        for (int i = 0; i + 1 < n.actions.size(); i += 2) {
            if (n.actions.at(i) != "default"_L1)
                list.append(QVariantMap{{u"key"_s, n.actions.at(i)}, {u"text"_s, Text::plain(n.actions.at(i + 1), 40)}});
        }
        return list;
    }
    case Qt::UserRole + 7: return n.time;
    case Qt::UserRole + 8: return n.critical;
    case Qt::UserRole + 9: return n.popup;
    }
    return {};
}

QHash<int, QByteArray> Notifications::roleNames() const
{
    return {{Qt::UserRole + 1, "notificationId"}, {Qt::UserRole + 2, "appName"}, {Qt::UserRole + 3, "iconName"},
            {Qt::UserRole + 4, "summary"}, {Qt::UserRole + 5, "body"}, {Qt::UserRole + 6, "actions"},
            {Qt::UserRole + 7, "time"}, {Qt::UserRole + 8, "critical"}, {Qt::UserRole + 9, "popup"}};
}

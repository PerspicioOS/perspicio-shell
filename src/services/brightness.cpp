// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#include "services/brightness.h"

#include "core/dbus.h"
#include "services/notifications.h"
#include <cmath>
#include <QPointer>
#include <QRegularExpression>

#include <QDBusServiceWatcher>
#include <QDir>
#include <QFile>

using namespace Qt::StringLiterals;

static const QString kService = u"org.kde.ScreenBrightness"_s;
static const QString kPath = u"/org/kde/ScreenBrightness"_s;
static const QString kDisplay = u"org.kde.ScreenBrightness.Display"_s;
static const QString kBacklight = u"/sys/class/backlight"_s;

static int readNumber(const QString &path)
{
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? file.readAll().trimmed().toInt() : 0;
}

Brightness::Brightness(QObject *parent)
    : QObject(parent)
{
    QDBusConnection bus = QDBusConnection::sessionBus();
    bus.connect(kService, kPath, kService, u"BrightnessChanged"_s, this, SLOT(brightnessChanged(QString,int)));
    bus.connect(kService, kPath, kService, u"BrightnessRangeChanged"_s, this, SLOT(rangeChanged(QString,int,int)));
    bus.connect(kService, kPath, kService, u"DisplayAdded"_s, this, SLOT(reload()));
    bus.connect(kService, kPath, kService, u"DisplayRemoved"_s, this, SLOT(reload()));
    auto *watcher = new QDBusServiceWatcher(kService, bus, QDBusServiceWatcher::WatchForOwnerChange, this);
    connect(watcher, &QDBusServiceWatcher::serviceOwnerChanged, this, &Brightness::reload);
    reload();
}

void Brightness::clear()
{
    const QList<BrightnessDisplay *> old = m_displays;
    m_displays.clear();
    emit displaysChanged();
    for (BrightnessDisplay *display : old)
        display->deleteLater();
}

BrightnessDisplay *Brightness::find(const QString &id) const
{
    for (BrightnessDisplay *display : m_displays) {
        if (display->id == id)
            return display;
    }
    return nullptr;
}

void Brightness::reload()
{
    const QDBusConnection bus = QDBusConnection::sessionBus();
    const quint64 generation = ++m_generation;
    DBus::getAll(bus, this, kService, kPath, kService, [this, bus, generation](const QVariantMap &values) {
        if (generation != m_generation)
            return;
        m_kde = values.contains(u"DisplaysDBusNames"_s);
        if (!m_kde) {
            loadBacklight();
            return;
        }
        clear();
        const QStringList names = values.value(u"DisplaysDBusNames"_s).toStringList();
        for (const QString &name : names.mid(0, 32)) {
            if (!QRegularExpression(u"^[A-Za-z0-9_]{1,128}$"_s).match(name).hasMatch())
                continue;
            DBus::getAll(bus, this, kService, kPath + u'/' + name, kDisplay, [this, name, generation](const QVariantMap &display) {
                if (generation != m_generation || !m_kde || display.isEmpty() || find(name))
                    return;
                auto *item = new BrightnessDisplay(this);
                item->id = name;
                item->m_label = display.value(u"Label"_s).toString();
                item->m_max = qMax(0, display.value(u"MaxBrightness"_s).toInt());
                item->m_value = qBound(0, display.value(u"Brightness"_s).toInt(), item->m_max);
                // A tela do próprio computador primeiro
                m_displays.insert(display.value(u"IsInternal"_s).toBool() ? 0 : m_displays.size(), item);
                emit displaysChanged();
            });
        }
    });
}

void Brightness::loadBacklight()
{
    clear();
    const QStringList devices = QDir(kBacklight).entryList(QDir::Dirs | QDir::NoDotAndDotDot);
    if (devices.isEmpty())
        return;
    // Mais de um controle para a mesma tela: o do firmware é o preferido pelo kernel, depois o da placa
    QString best = devices.constFirst();
    int bestRank = 9;
    for (const QString &device : devices) {
        QFile file(kBacklight + u'/' + device + "/type"_L1);
        const QByteArray type = file.open(QIODevice::ReadOnly) ? file.readAll().trimmed() : QByteArray();
        const int rank = type == "firmware" ? 0 : type == "platform" ? 1 : 2;
        if (rank < bestRank) {
            bestRank = rank;
            best = device;
        }
    }
    auto *item = new BrightnessDisplay(this);
    item->id = best;
    item->m_label = tr("Tela integrada");
    item->m_max = readNumber(kBacklight + u'/' + best + "/max_brightness"_L1);
    item->m_value = readNumber(kBacklight + u'/' + best + "/brightness"_L1);
    m_displays = {item};
    emit displaysChanged();
}

void Brightness::refresh()
{
    if (m_kde || m_displays.isEmpty())
        return;
    BrightnessDisplay *display = m_displays.constFirst();
    display->m_value = readNumber(kBacklight + u'/' + display->id + "/brightness"_L1);
    emit display->changed();
}

void Brightness::set(int index, double ratio)
{
    BrightnessDisplay *display = m_displays.value(index);
    if (!display || display->m_max <= 0 || !std::isfinite(ratio))
        return;
    // No logind, zero pode apagar a tela de vez: o mínimo é 1%
    const int lowest = m_kde ? 0 : qMax(1, display->m_max / 100);
    const int value = qBound(lowest, qRound(qBound(0.0, ratio, 1.0) * display->m_max), display->m_max);
    const auto request = ++display->request;
    const auto generation = m_generation;
    const auto complete = [this, guard = QPointer<BrightnessDisplay>(display), request, generation, value](const QDBusMessage &reply) {
        if (!guard || generation != m_generation || guard->request != request)
            return;
        if (reply.type() != QDBusMessage::ReplyMessage) {
            Notifications::instance()->notify(u"Perspicio Shell"_s, 0, u"dialog-error"_s,
                                               tr("Não foi possível ajustar o brilho"), {});
            reload();
            return;
        }
        if (guard->m_value != value) {
            guard->m_value = qBound(0, value, guard->m_max);
            emit guard->changed();
            emit levelChanged(qRound(guard->ratio() * 100));
        }
    };
    if (m_kde) {
        constexpr uint suppressIndicator = 1;
        DBus::call(QDBusConnection::sessionBus(), this,
                   DBus::method(kService, kPath + u'/' + display->id, kDisplay, u"SetBrightness"_s,
                                {value, QVariant::fromValue(suppressIndicator)}), complete, 5000);
    } else {
        DBus::call(QDBusConnection::systemBus(), this,
                   DBus::method(u"org.freedesktop.login1"_s, u"/org/freedesktop/login1/session/auto"_s,
                                u"org.freedesktop.login1.Session"_s, u"SetBrightness"_s,
                                {u"backlight"_s, display->id, QVariant::fromValue(uint(value))}), complete, 5000);
    }
}

void Brightness::brightnessChanged(const QString &name, int value)
{
    BrightnessDisplay *display = find(name);
    if (display && display->m_value != qBound(0, value, display->m_max)) {
        ++display->request; // um evento real posterior vence qualquer resposta anterior
        value = qBound(0, value, display->m_max);
        display->m_value = value;
        emit display->changed();
        if (display->m_max > 0)
            emit levelChanged(qRound(display->ratio() * 100));
    }
}

void Brightness::rangeChanged(const QString &name, int max, int value)
{
    if (BrightnessDisplay *display = find(name)) {
        ++display->request;
        display->m_max = qMax(0, max);
        display->m_value = qBound(0, value, display->m_max);
        emit display->changed();
    }
}

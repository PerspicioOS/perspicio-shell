// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#include "services/battery.h"

#include "core/dbus.h"

#include <QDBusServiceWatcher>

using namespace Qt::StringLiterals;

static const QString kService = u"org.freedesktop.UPower"_s;
static const QString kPath = u"/org/freedesktop/UPower/devices/DisplayDevice"_s;
static const QString kInterface = u"org.freedesktop.UPower.Device"_s;

Battery::Battery(QObject *parent)
    : QObject(parent)
{
    QDBusConnection bus = QDBusConnection::systemBus();
    bus.connect(kService, kPath, DBus::properties(), u"PropertiesChanged"_s, this,
                SLOT(propertiesChanged(QString,QVariantMap,QStringList)));
    auto *watcher = new QDBusServiceWatcher(kService, bus, QDBusServiceWatcher::WatchForOwnerChange, this);
    connect(watcher, &QDBusServiceWatcher::serviceRegistered, this, &Battery::reload);
    connect(watcher, &QDBusServiceWatcher::serviceUnregistered, this, [this] { apply({{u"IsPresent"_s, false}}); });
    reload();
}

void Battery::reload()
{
    DBus::getAll(QDBusConnection::systemBus(), this, kService, kPath, kInterface,
                 [this](const QVariantMap &values) { apply(values); });
}

void Battery::propertiesChanged(const QString &interface, const QVariantMap &values, const QStringList &)
{
    if (interface == kInterface)
        apply(values);
}

void Battery::apply(const QVariantMap &values)
{
    m_present = values.value(u"IsPresent"_s, m_present).toBool();
    m_percentage = qBound(0, qRound(values.value(u"Percentage"_s, m_percentage).toDouble()), 100);
    m_state = values.value(u"State"_s, m_state).toUInt();
    m_toEmpty = values.value(u"TimeToEmpty"_s, m_toEmpty).toLongLong();
    m_toFull = values.value(u"TimeToFull"_s, m_toFull).toLongLong();
    emit changed();
}

QString Battery::description() const
{
    const auto time = [](qint64 seconds) {
        const qint64 minutes = seconds / 60;
        return minutes >= 60 ? tr("%1 h %2 min").arg(minutes / 60).arg(minutes % 60) : tr("%1 min").arg(minutes);
    };
    switch (m_state) {
    case Charging: return m_toFull > 0 ? tr("Carregando, faltam %1").arg(time(m_toFull)) : tr("Carregando");
    case FullyCharged: return tr("Carga completa");
    case PendingCharge: return tr("Na tomada, sem carregar");
    case Discharging:
    case PendingDischarge: return m_toEmpty > 0 ? tr("Restam cerca de %1").arg(time(m_toEmpty)) : tr("Usando a bateria");
    case Empty: return tr("Bateria vazia");
    }
    return {};
}

// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#include "services/clock.h"

#include <QDBusConnection>

#include <ctime>

using namespace Qt::StringLiterals;

Clock::Clock(QObject *parent)
    : QObject(parent)
{
    m_timer.setSingleShot(true);
    m_timer.setTimerType(Qt::PreciseTimer);
    connect(&m_timer, &QTimer::timeout, this, &Clock::update);
    QDBusConnection bus = QDBusConnection::systemBus();
    bus.connect(u"org.freedesktop.login1"_s, u"/org/freedesktop/login1"_s, u"org.freedesktop.login1.Manager"_s,
                u"PrepareForSleep"_s, this, SLOT(prepareForSleep(bool)));
    bus.connect(u"org.freedesktop.timedate1"_s, u"/org/freedesktop/timedate1"_s,
                u"org.freedesktop.DBus.Properties"_s, u"PropertiesChanged"_s, this, SLOT(timezoneChanged()));
    update();
}

int Clock::untilNextMinute(const QDateTime &now)
{
    const QTime time = now.time();
    return 60000 - (time.second() * 1000 + time.msec());
}

void Clock::update()
{
    m_now = QDateTime::currentDateTime();
    m_timer.start(untilNextMinute(m_now) + 5);
    emit changed();
}

void Clock::prepareForSleep(bool sleeping)
{
    if (!sleeping)
        update();
}

void Clock::timezoneChanged()
{
    ::tzset();
    update();
}

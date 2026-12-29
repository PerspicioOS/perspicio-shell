// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#include "core/settings.h"

using namespace Qt::StringLiterals;

Settings::Settings()
    : m_file(QSettings::NativeFormat, QSettings::UserScope, u"Perspicio"_s, u"Shell"_s)
{
}

Settings &Settings::instance()
{
    static Settings settings;
    return settings;
}

bool Settings::hasPinned() const { return m_file.contains(u"dock/pinned"_s); }

QStringList Settings::pinned() const { return m_file.value(u"dock/pinned"_s).toStringList(); }

void Settings::setPinned(const QStringList &ids) { m_file.setValue(u"dock/pinned"_s, ids); }

QString Settings::wallpaper() const { return m_file.value(u"desktop/wallpaper"_s).toString(); }

bool Settings::setWallpaper(const QString &path)
{
    m_file.setValue(u"desktop/wallpaper"_s, path);
    m_file.sync();
    return m_file.status() == QSettings::NoError;
}

bool Settings::doNotDisturb() const { return m_file.value(u"notifications/doNotDisturb"_s, false).toBool(); }

void Settings::setDoNotDisturb(bool on) { m_file.setValue(u"notifications/doNotDisturb"_s, on); }

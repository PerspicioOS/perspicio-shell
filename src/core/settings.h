// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#pragma once

#include <QSettings>

// Preferências da shell, em ~/.config/Perspicio/Shell.conf. Nada do Plasma é alterado.
class Settings
{
public:
    static Settings &instance();

    // Aplicativos fixados na dock, na ordem escolhida. hasPinned() é falso no primeiro uso.
    bool hasPinned() const;
    QStringList pinned() const;
    void setPinned(const QStringList &ids);

    QString wallpaper() const;
    bool setWallpaper(const QString &path);

    bool doNotDisturb() const;
    void setDoNotDisturb(bool on);

private:
    Settings();
    mutable QSettings m_file;
};

// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#include "ui/themedefaults.h"

#include <KConfig>
#include <KConfigGroup>

#include <QDir>
#include <QRegularExpression>
#include <QStandardPaths>

using namespace Qt::StringLiterals;

static void copyGroup(const KConfigGroup &from, KConfigGroup to)
{
    const QMap<QString, QString> entries = from.entryMap();
    for (auto it = entries.cbegin(); it != entries.cend(); ++it)
        to.writeEntry(it.key(), it.value());
    for (const QString &name : from.groupList())
        copyGroup(from.group(name), to.group(name));
}

bool ThemeDefaults::prepare(const QString &folder)
{
    const QString theme = KConfig(u"kdeglobals"_s).group(u"KDE"_s).readEntry("LookAndFeelPackage", u"org.kde.breeze.desktop"_s);
    const QString path = QStandardPaths::locate(QStandardPaths::GenericDataLocation,
                                                u"plasma/look-and-feel/%1/contents/defaults"_s.arg(theme));
    if (path.isEmpty() || !QDir().mkpath(folder))
        return false;

    // Formato do arquivo: grupos [arquivo][grupo]. Só interessa o que a sessão usa.
    const KConfig defaults(path, KConfig::SimpleConfig);
    for (const QString &file : {u"kdeglobals"_s, u"kwinrc"_s, u"kcminputrc"_s}) {
        KConfig target(folder + u'/' + file, KConfig::SimpleConfig);
        const KConfigGroup source = defaults.group(file);
        for (const QString &name : source.groupList())
            copyGroup(source.group(name), target.group(name));

        const QString scheme = file == "kdeglobals"_L1 ? source.group(u"General"_s).readEntry("ColorScheme") : QString();
        const QString colors = scheme.isEmpty() ? QString()
            : QStandardPaths::locate(QStandardPaths::GenericDataLocation, u"color-schemes/%1.colors"_s.arg(scheme));
        if (!colors.isEmpty()) {
            const KConfig palette(colors, KConfig::SimpleConfig);
            for (const QString &name : palette.groupList()) {
                if (name.startsWith("Colors:"_L1) || name.startsWith("ColorEffects:"_L1) || name == "WM"_L1)
                    copyGroup(palette.group(name), target.group(name));
            }
        }
        target.sync();
    }
    return true;
}

// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#include "ui/iconprovider.h"

#include "services/notifications.h"
#include "services/tray.h"
#include "windows/windowsource.h"

#include <QFileInfo>
#include <QIcon>

using namespace Qt::StringLiterals;

QPixmap IconProvider::requestPixmap(const QString &id, QSize *size, const QSize &requestedSize)
{
    const QSize box = requestedSize.width() > 0 ? requestedSize : QSize(64, 64);
    QIcon icon;
    if (id.startsWith("@janela/"_L1))
        icon = WindowSource::instance()->icon(id.section(u'/', 1, 1).toULongLong());
    else if (id.startsWith("@aviso/"_L1))
        icon = QPixmap::fromImage(Notifications::instance()->image(id.section(u'/', 1, 1).toUInt()));
    else if (id.startsWith("@bandeja/"_L1))
        icon = Tray::instance()->icon(id.section(u'/', 2));
    else if (id.startsWith(u'/'))
        icon = QFileInfo(id).isFile() ? QIcon(id) : QIcon();
    else
        icon = QIcon::fromTheme(id);
    if (icon.isNull() || icon.availableSizes().contains(QSize(0, 0)))
        icon = QIcon::fromTheme(u"application-x-executable"_s);

    QPixmap pixmap = icon.pixmap(box, 1.0);
    if (pixmap.isNull()) {
        pixmap = QPixmap(box);
        pixmap.fill(Qt::transparent);
    }
    if (size)
        *size = pixmap.size();
    return pixmap;
}

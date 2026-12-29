// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#include "ui/iconprovider.h"
#include "core/safeicon.h"
#include "apps/appcatalog.h"
#include <QGuiApplication>
#include <QPalette>

#include "services/notifications.h"
#include "services/tray.h"
#include "windows/windowsource.h"

#include <QFileInfo>
#include <QIcon>

using namespace Qt::StringLiterals;

IconProvider::IconProvider() : QQuickImageProvider(QQuickImageProvider::Pixmap)
{
    m_catalogChange = QObject::connect(AppCatalog::instance(), &AppCatalog::changed, qApp, [this] { invalidate(); });
    m_paletteChange = QObject::connect(qGuiApp, &QGuiApplication::paletteChanged, qApp, [this] { invalidate(); });
}

IconProvider::~IconProvider()
{
    QObject::disconnect(m_catalogChange);
    QObject::disconnect(m_paletteChange);
}

void IconProvider::invalidate()
{
    m_pixmaps.clear();
    m_theme.clear();
}

QPixmap IconProvider::requestPixmap(const QString &rawId, QSize *size, const QSize &requestedSize)
{
    const QString id = rawId.section(u"?generation="_s, 0, 0);
    const QSize box = requestedSize.isValid() && !requestedSize.isEmpty() ? requestedSize.boundedTo(QSize(512, 512)) : QSize(64, 64);
    // Qt icons from other processes carry their own revisions. Local file
    // icons must go through the Stage 1 validation every time they are loaded.
    const bool cacheable = !id.isEmpty() && id.size() <= 512 && !id.startsWith(u'@') && !id.startsWith(u'/');
    QString key;
    if (cacheable) {
        QStringList theme{QIcon::themeName(), QIcon::fallbackThemeName()};
        theme << QIcon::themeSearchPaths() << QIcon::fallbackSearchPaths();
        if (theme != m_theme) {
            m_pixmaps.clear();
            m_theme = theme;
        }
        key = id + u'\n' + QString::number(box.width()) + u'x' + QString::number(box.height());
        if (const QPixmap *cached = m_pixmaps.object(key)) {
            if (size) *size = cached->size();
            return *cached;
        }
    }
    QIcon icon;
    if (id.startsWith("@janela/"_L1))
        icon = WindowSource::instance()->icon(id.section(u'/', 1, 1).toULongLong());
    else if (id.startsWith("@aviso/"_L1))
        icon = QPixmap::fromImage(Notifications::instance()->image(id.section(u'/', 1, 1).toUInt()));
    else if (id.startsWith("@bandeja/"_L1))
        icon = Tray::instance()->icon(id.section(u'/', 2));
    else if (id.startsWith(u'/'))
        icon = SafeIcon::fromFile(id);
    else
        icon = QIcon::fromTheme(id);
    if (icon.isNull() || icon.availableSizes().contains(QSize(0, 0)))
        icon = QIcon::fromTheme(u"application-x-executable"_s);

    QPixmap pixmap = icon.pixmap(box, 1.0);
    if (pixmap.isNull()) {
        pixmap = QPixmap(box);
        pixmap.fill(Qt::transparent);
    }
    if (cacheable) {
        const qsizetype cost = qsizetype(pixmap.width()) * pixmap.height() * qMax(4, (pixmap.depth() + 7) / 8)
            + 256 + key.size() * qsizetype(sizeof(QChar));
        if (cost <= budget)
            m_pixmaps.insert(key, new QPixmap(pixmap), cost);
    }
    if (size)
        *size = pixmap.size();
    return pixmap;
}
